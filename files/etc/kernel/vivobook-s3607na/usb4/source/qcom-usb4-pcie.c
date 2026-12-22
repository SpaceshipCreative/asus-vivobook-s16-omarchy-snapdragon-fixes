// SPDX-License-Identifier: GPL-2.0
/*
 * Qualcomm Glymur USB4 host router: the PCIe root complex behind it
 *
 * Each host router carries the PCIe tunnels of its domain into a root complex
 * of its own in the SoC, described as a child node of the router. That root
 * complex has no link of its own, so it is only a device while a tunnel
 * exists: it is created when the connection manager has made the first PCIe
 * tunnel and the router reports it, and removed with the last one and before
 * the router stops. The connection manager's calls only count the tunnels; a
 * work item creates and removes the device.
 *
 * The root complex's driver unbinds from the device when the PCIe link is
 * lost, because only a new start of the controller trains it again. If the
 * tunnel is still there (the device behind it dropped the link, it was not
 * unplugged), the work item removes the device and creates a new one.
 *
 * Across system suspend the root complex and the devices behind it stay, with
 * a router that is kept: as a child of the router it is suspended before the
 * router is halted and resumed after the router has restored the tunnel. The
 * work item does nothing from the start of the transition to its end; a
 * tunnel that is gone when the system wakes has its root complex removed
 * then.
 *
 * The router also provides the root complex with two resets: the hold on its
 * side of the pipe interface, and PERST#, which it passes down the tunnel.
 * Both are router registers and only usable while the router runs, which is
 * always the case while the root complex exists.
 *
 * Register use follows the Windows driver of the root complex
 * (qcppx8480.sys).
 */

#include <linux/bits.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/jiffies.h>
#include <linux/module.h>
#include <linux/notifier.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/spinlock.h>

#include <dt-bindings/reset/qcom,glymur-usb4.h>

#include "qcom-usb4-pcie.h"

/* Adapter block: bit 22 is set on a v2 router once the pipe is released. */
#define QCOM_USB4_PCIE_ADAPTER_CTRL	0xe000
#define QCOM_USB4_PCIE_ADAPTER_V2_RUN	BIT(22)
/* PERST# requests; the router clears a bit when it has acted on it. */
#define QCOM_USB4_PCIE_PERST		0xe008
#define QCOM_USB4_PCIE_PERST_ASSERT	BIT(0)
#define QCOM_USB4_PCIE_PERST_DEASSERT	BIT(1)
#define QCOM_USB4_PCIE_PERST_TIMEOUT_US	10000

/* Pipe hold and tunnel events. */
#define QCOM_USB4_PCIE_PIPE_HOLD	0x82000
#define QCOM_USB4_PCIE_EVENT_STATUS	0x8200c
#define QCOM_USB4_PCIE_EVENT_TUNNEL_UP	BIT(2)
#define QCOM_USB4_PCIE_EVENT_CLEAR	0x82014
#define QCOM_USB4_PCIE_EVENT_ALL	0x3f

#define QCOM_USB4_PCIE_PIPE_SETTLE_US	5000
#define QCOM_USB4_PCIE_TUNNEL_WAIT_MS	500
#define QCOM_USB4_PCIE_START_ATTEMPTS	3
#define QCOM_USB4_PCIE_RETRY_MS		1000

static int qcom_usb4_pcie_perst(struct qcom_usb4_pcie *pcie, u32 request)
{
	void __iomem *reg = pcie->router + QCOM_USB4_PCIE_PERST;
	u32 val;

	writel(readl(reg) | request, reg);
	return readl_poll_timeout(reg, val, !(val & request), 100,
				  QCOM_USB4_PCIE_PERST_TIMEOUT_US);
}

/*
 * The resets are used by the root complex's driver while it probes and is
 * removed. Both happen with the router running: the root complex is created
 * by the work below and removed before the router stops. @running covers a
 * use outside that, which fails instead of touching a stopped router, and
 * @halted a use while the router is halted for system sleep.
 */
static int qcom_usb4_pcie_reset_assert(struct reset_controller_dev *rcdev,
				       unsigned long id)
{
	struct qcom_usb4_pcie *pcie = container_of(rcdev, struct qcom_usb4_pcie, rcdev);

	if (!READ_ONCE(pcie->running) || READ_ONCE(pcie->halted))
		return -ENODEV;

	switch (id) {
	case QCOM_GLYMUR_USB4_PCIE_PIPE:
		writel(1, pcie->router + QCOM_USB4_PCIE_PIPE_HOLD);
		readl(pcie->router + QCOM_USB4_PCIE_PIPE_HOLD);
		return 0;
	case QCOM_GLYMUR_USB4_PCIE_PERST:
		return qcom_usb4_pcie_perst(pcie, QCOM_USB4_PCIE_PERST_ASSERT);
	}
	return -EINVAL;
}

static int qcom_usb4_pcie_reset_deassert(struct reset_controller_dev *rcdev,
					 unsigned long id)
{
	struct qcom_usb4_pcie *pcie = container_of(rcdev, struct qcom_usb4_pcie, rcdev);
	void __iomem *ctrl = pcie->router + QCOM_USB4_PCIE_ADAPTER_CTRL;

	if (!READ_ONCE(pcie->running) || READ_ONCE(pcie->halted))
		return -ENODEV;

	switch (id) {
	case QCOM_GLYMUR_USB4_PCIE_PIPE:
		writel(0, pcie->router + QCOM_USB4_PCIE_PIPE_HOLD);
		readl(pcie->router + QCOM_USB4_PCIE_PIPE_HOLD);
		usleep_range(QCOM_USB4_PCIE_PIPE_SETTLE_US,
			     QCOM_USB4_PCIE_PIPE_SETTLE_US + 500);
		if (pcie->v2)
			writel(readl(ctrl) | QCOM_USB4_PCIE_ADAPTER_V2_RUN, ctrl);
		return 0;
	case QCOM_GLYMUR_USB4_PCIE_PERST:
		return qcom_usb4_pcie_perst(pcie, QCOM_USB4_PCIE_PERST_DEASSERT);
	}
	return -EINVAL;
}

static const struct reset_control_ops qcom_usb4_pcie_reset_ops = {
	.assert = qcom_usb4_pcie_reset_assert,
	.deassert = qcom_usb4_pcie_reset_deassert,
};

/* Called with @lock held. */
static void qcom_usb4_pcie_down(struct qcom_usb4_pcie *pcie)
{
	struct platform_device *pdev = pcie->pdev;

	if (!pdev)
		return;
	/* Cleared first: this unbind is not one for the notifier to act on. */
	WRITE_ONCE(pcie->pdev, NULL);
	of_platform_device_destroy(&pdev->dev, NULL);
	dev_dbg(pcie->dev, "tunnelled PCIe root complex removed\n");
}

/* Whether a root complex should exist. Takes @state_lock. */
static bool qcom_usb4_pcie_wanted(struct qcom_usb4_pcie *pcie)
{
	bool wanted;

	spin_lock(&pcie->state_lock);
	wanted = pcie->running && pcie->tunnels;
	spin_unlock(&pcie->state_lock);
	return wanted;
}

/* A system sleep transition is under way. Takes @state_lock. */
static bool qcom_usb4_pcie_asleep(struct qcom_usb4_pcie *pcie)
{
	bool asleep;

	spin_lock(&pcie->state_lock);
	asleep = pcie->asleep;
	spin_unlock(&pcie->state_lock);
	return asleep;
}

/*
 * Wait for the router to report the tunnel. The connection manager tells us
 * of a tunnel before it sets up its paths; the router reports the tunnel once
 * it is there. A tunnel restored after system sleep comes without a new
 * report, so a missing one is not an error: the root complex's driver finds
 * out whether the tunnel is present. Called with @lock held; returns false if
 * the root complex is no longer wanted.
 */
static bool qcom_usb4_pcie_wait_tunnel(struct qcom_usb4_pcie *pcie)
{
	unsigned long timeout = jiffies + msecs_to_jiffies(QCOM_USB4_PCIE_TUNNEL_WAIT_MS);

	for (;;) {
		if (!qcom_usb4_pcie_wanted(pcie) || qcom_usb4_pcie_asleep(pcie))
			return false;
		if (readl(pcie->router + QCOM_USB4_PCIE_EVENT_STATUS) &
		    QCOM_USB4_PCIE_EVENT_TUNNEL_UP)
			break;
		if (time_after(jiffies, timeout)) {
			dev_dbg(pcie->dev, "no PCIe tunnel report from the router\n");
			break;
		}
		usleep_range(2000, 3000);
	}
	writel(QCOM_USB4_PCIE_EVENT_ALL, pcie->router + QCOM_USB4_PCIE_EVENT_CLEAR);
	return true;
}

/*
 * Bring the root complex into line with the tunnels: create it when the first
 * one exists, remove it when the last one is gone. The connection manager
 * only counts, under its own locks; the work is done here, where creating
 * (which trains the link and enumerates) and removing (which unbinds every
 * driver below) may take their time.
 */
static void qcom_usb4_pcie_work(struct work_struct *work)
{
	struct qcom_usb4_pcie *pcie = container_of(to_delayed_work(work),
						   struct qcom_usb4_pcie, work);

	mutex_lock(&pcie->lock);
	/*
	 * Devices are not added or removed while the system goes to sleep or
	 * wakes: qcom_usb4_pcie_wake() runs this again afterwards.
	 */
	if (qcom_usb4_pcie_asleep(pcie))
		goto out;
	if (!qcom_usb4_pcie_wanted(pcie)) {
		qcom_usb4_pcie_down(pcie);
		pcie->attempts = 0;
		pcie->lost = false;
		/* The router's registers are gone with a router that stopped. */
		if (READ_ONCE(pcie->running))
			writel(QCOM_USB4_PCIE_EVENT_ALL,
			       pcie->router + QCOM_USB4_PCIE_EVENT_CLEAR);
		goto out;
	}
	/*
	 * The link was lost and the root complex's driver let go. With the
	 * tunnel still there, start anew; an unplug is seen here before the
	 * connection manager has taken the tunnel down, and ends in the wait
	 * for the tunnel or with no tunnel at the root port.
	 */
	if (pcie->pdev && !device_is_bound(&pcie->pdev->dev)) {
		qcom_usb4_pcie_down(pcie);
		pcie->lost = true;
	}
	if (pcie->pdev || !qcom_usb4_pcie_wait_tunnel(pcie))
		goto out;

	/* Probes the root complex's driver, which trains the link. */
	WRITE_ONCE(pcie->pdev, of_platform_device_create(pcie->np, NULL, pcie->dev));
	if (pcie->pdev && device_is_bound(&pcie->pdev->dev)) {
		pcie->attempts = 0;
		if (pcie->lost)
			dev_info(pcie->dev, "tunnelled PCIe link was lost; root complex started again\n");
		else
			dev_dbg(pcie->dev, "tunnelled PCIe root complex started\n");
		pcie->lost = false;
		goto out;
	}

	/*
	 * Not started: the tunnel was not there yet, or a resource was not.
	 * Leave nothing behind and try again a few times; after that the
	 * next tunnel is the next attempt.
	 */
	qcom_usb4_pcie_down(pcie);
	if (++pcie->attempts < QCOM_USB4_PCIE_START_ATTEMPTS) {
		dev_dbg(pcie->dev, "tunnelled PCIe root complex did not start; retrying\n");
		queue_delayed_work(system_long_wq, &pcie->work,
				   msecs_to_jiffies(QCOM_USB4_PCIE_RETRY_MS));
	} else {
		dev_err(pcie->dev, "tunnelled PCIe root complex did not start\n");
	}
out:
	mutex_unlock(&pcie->lock);
}

/*
 * The root complex's driver unbound from the device by itself: its link was
 * lost. Let the work decide what follows.
 */
static int qcom_usb4_pcie_unbound(struct notifier_block *nb, unsigned long action,
				  void *data)
{
	struct qcom_usb4_pcie *pcie = container_of(nb, struct qcom_usb4_pcie, nb);
	struct platform_device *pdev = READ_ONCE(pcie->pdev);

	if (action == BUS_NOTIFY_UNBOUND_DRIVER && pdev && data == &pdev->dev)
		mod_delayed_work(system_long_wq, &pcie->work, 0);
	return NOTIFY_DONE;
}

/*
 * The connection manager made a PCIe tunnel in the router's domain. Called
 * under its locks: count only.
 */
void qcom_usb4_pcie_tunnel_get(struct qcom_usb4_pcie *pcie)
{
	bool first;

	if (!pcie->np)
		return;
	spin_lock(&pcie->state_lock);
	first = !pcie->tunnels++;
	spin_unlock(&pcie->state_lock);
	if (first)
		mod_delayed_work(system_long_wq, &pcie->work, 0);
}

/* A PCIe tunnel of the router's domain is gone. As above. */
void qcom_usb4_pcie_tunnel_put(struct qcom_usb4_pcie *pcie)
{
	bool last = false;

	if (!pcie->np)
		return;
	spin_lock(&pcie->state_lock);
	if (!WARN_ON(!pcie->tunnels))
		last = !--pcie->tunnels;
	spin_unlock(&pcie->state_lock);
	if (last)
		mod_delayed_work(system_long_wq, &pcie->work, 0);
}

/* The router runs: a new domain follows, with no tunnels yet. */
void qcom_usb4_pcie_router_started(struct qcom_usb4_pcie *pcie)
{
	if (!pcie->np)
		return;
	spin_lock(&pcie->state_lock);
	pcie->tunnels = 0;
	WRITE_ONCE(pcie->halted, false);
	WRITE_ONCE(pcie->running, true);
	spin_unlock(&pcie->state_lock);
}

/*
 * Before the router stops: nothing may use its registers afterwards, so the
 * root complex is removed here and now, not by the work.
 */
void qcom_usb4_pcie_router_stopping(struct qcom_usb4_pcie *pcie)
{
	if (!pcie->np)
		return;
	spin_lock(&pcie->state_lock);
	WRITE_ONCE(pcie->running, false);
	spin_unlock(&pcie->state_lock);
	cancel_delayed_work_sync(&pcie->work);
	mutex_lock(&pcie->lock);
	qcom_usb4_pcie_down(pcie);
	pcie->attempts = 0;
	mutex_unlock(&pcie->lock);
	/* The root complex unbinding by itself just before queued it again. */
	cancel_delayed_work_sync(&pcie->work);
}

/*
 * A system sleep transition starts: from here to qcom_usb4_pcie_wake() no
 * root complex is created or removed by the work. One that exists stays; if
 * the router is not kept across the sleep, its stop removes it.
 */
void qcom_usb4_pcie_sleep(struct qcom_usb4_pcie *pcie)
{
	if (!pcie->np)
		return;
	spin_lock(&pcie->state_lock);
	pcie->asleep = true;
	spin_unlock(&pcie->state_lock);
	/* A start under way finishes or gives up before the devices suspend. */
	cancel_delayed_work_sync(&pcie->work);
}

/* The transition is over: catch up with what happened to the tunnels. */
void qcom_usb4_pcie_wake(struct qcom_usb4_pcie *pcie)
{
	if (!pcie->np)
		return;
	spin_lock(&pcie->state_lock);
	pcie->asleep = false;
	spin_unlock(&pcie->state_lock);
	mod_delayed_work(system_long_wq, &pcie->work, 0);
}

/*
 * The router is halted for system sleep, or runs again. The root complex is
 * suspended before the first and resumed after the second; if the router did
 * not come back, the root complex's resets fail instead of reaching for it.
 */
void qcom_usb4_pcie_router_halted(struct qcom_usb4_pcie *pcie, bool halted)
{
	if (pcie->np)
		WRITE_ONCE(pcie->halted, halted);
}

/*
 * Whether what is plugged into the router's port is confined once PCIe is
 * tunnelled to it: the root complex is behind an IOMMU that is running, and
 * its root port is external facing, so the devices below are untrusted and
 * get translated, strict mappings. The root complex's driver refuses to start
 * otherwise, so a router without a root complex is confined as well: it
 * tunnels no PCIe.
 *
 * The PCI host interfaces also want IOMMU_CAP_PRE_BOOT_PROTECTION, which no
 * Arm SMMU reports. It covers devices the firmware tunnelled before the OS
 * set up the IOMMU. None is left here whatever the firmware did: the router
 * is reset when it is started, which ends every tunnel, and its root complex
 * is created and powered up only once this driver has a PCIe tunnel.
 */
bool qcom_usb4_pcie_dma_protected(struct qcom_usb4_pcie *pcie)
{
	struct device_node *port, *iommu;
	struct platform_device *smmu;
	bool external, bound = false;
	u32 map[4];

	if (!pcie->np)
		return true;
	port = of_get_next_available_child(pcie->np, NULL);
	external = port && of_property_read_bool(port, "external-facing");
	of_node_put(port);
	if (!external ||
	    of_property_read_u32_array(pcie->np, "iommu-map", map, ARRAY_SIZE(map)))
		return false;
	iommu = of_find_node_by_phandle(map[1]);
	smmu = iommu ? of_find_device_by_node(iommu) : NULL;
	of_node_put(iommu);
	if (smmu) {
		bound = device_is_bound(&smmu->dev);
		put_device(&smmu->dev);
	}
	return bound;
}

static void qcom_usb4_pcie_put_node(void *np)
{
	of_node_put(np);
}

static void qcom_usb4_pcie_unregister_nb(void *nb)
{
	bus_unregister_notifier(&platform_bus_type, nb);
}

/*
 * @domain_held: the router holds the root complex's power domain while it
 * runs, as the platform's firmware tables describe it. The router's PCIe
 * adapter registers used here need that domain, so without it PCIe is not
 * tunnelled.
 */
int qcom_usb4_pcie_init(struct qcom_usb4_pcie *pcie, struct device *dev,
			void __iomem *router, bool v2, bool domain_held)
{
	int ret;

	pcie->dev = dev;
	pcie->router = router;
	pcie->v2 = v2;
	mutex_init(&pcie->lock);
	spin_lock_init(&pcie->state_lock);
	INIT_DELAYED_WORK(&pcie->work, qcom_usb4_pcie_work);

	pcie->np = of_get_compatible_child(dev->of_node, "qcom,glymur-pcie-usb4");
	if (pcie->np && !of_device_is_available(pcie->np)) {
		of_node_put(pcie->np);
		pcie->np = NULL;
	}
	if (pcie->np && !domain_held) {
		dev_warn(dev, "no PCIe tunnel power domain: PCIe is not tunnelled\n");
		of_node_put(pcie->np);
		pcie->np = NULL;
	}
	if (!pcie->np)
		return 0;
	ret = devm_add_action_or_reset(dev, qcom_usb4_pcie_put_node, pcie->np);
	if (ret) {
		pcie->np = NULL;
		return ret;
	}

	pcie->nb.notifier_call = qcom_usb4_pcie_unbound;
	ret = bus_register_notifier(&platform_bus_type, &pcie->nb);
	if (ret)
		return ret;
	ret = devm_add_action_or_reset(dev, qcom_usb4_pcie_unregister_nb, &pcie->nb);
	if (ret)
		return ret;

	pcie->rcdev.owner = THIS_MODULE;
	pcie->rcdev.dev = dev;
	pcie->rcdev.of_node = dev->of_node;
	pcie->rcdev.ops = &qcom_usb4_pcie_reset_ops;
	pcie->rcdev.nr_resets = QCOM_GLYMUR_USB4_PCIE_PERST + 1;
	return devm_reset_controller_register(dev, &pcie->rcdev);
}
