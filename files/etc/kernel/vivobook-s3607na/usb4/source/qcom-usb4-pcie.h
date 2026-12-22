/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Qualcomm Glymur USB4 host router: the PCIe root complex behind it
 */

#ifndef QCOM_USB4_PCIE_H
#define QCOM_USB4_PCIE_H

#include <linux/mutex.h>
#include <linux/notifier.h>
#include <linux/reset-controller.h>
#include <linux/spinlock_types.h>
#include <linux/types.h>
#include <linux/workqueue.h>

struct device;
struct device_node;
struct platform_device;

/**
 * struct qcom_usb4_pcie - the root complex a host router tunnels PCIe for
 * @dev: the host router
 * @router: the host router's registers
 * @v2: the router has the v2 register layout
 * @np: the root complex's node, a child of the router's; %NULL if the board
 *	does not describe one
 * @rcdev: the resets the router provides to the root complex
 * @lock: serialises creating and removing the root complex; protects @pdev,
 *	  @attempts and @lost
 * @work: brings the root complex into line with @tunnels
 * @pdev: the root complex while a tunnel runs through it; written under
 *	  @lock, compared without it by @nb
 * @nb: notices the root complex's driver unbinding by itself
 * @attempts: starts of the root complex that failed in a row
 * @lost: the root complex is being started again after its link was lost
 * @state_lock: protects @tunnels, @running and @asleep
 * @tunnels: PCIe tunnels of the router's domain
 * @running: the router runs, so its registers may be used
 * @halted: the router is halted for system sleep
 * @asleep: a system sleep transition is under way; the work does nothing
 */
struct qcom_usb4_pcie {
	struct device *dev;
	void __iomem *router;
	bool v2;
	struct device_node *np;
	struct reset_controller_dev rcdev;
	struct mutex lock;
	struct delayed_work work;
	struct platform_device *pdev;
	struct notifier_block nb;
	unsigned int attempts;
	bool lost;
	spinlock_t state_lock;
	unsigned int tunnels;
	bool running;
	bool halted;
	bool asleep;
};

int qcom_usb4_pcie_init(struct qcom_usb4_pcie *pcie, struct device *dev,
			void __iomem *router, bool v2, bool domain_held);
void qcom_usb4_pcie_router_started(struct qcom_usb4_pcie *pcie);
void qcom_usb4_pcie_router_stopping(struct qcom_usb4_pcie *pcie);
void qcom_usb4_pcie_tunnel_get(struct qcom_usb4_pcie *pcie);
void qcom_usb4_pcie_tunnel_put(struct qcom_usb4_pcie *pcie);
void qcom_usb4_pcie_sleep(struct qcom_usb4_pcie *pcie);
void qcom_usb4_pcie_wake(struct qcom_usb4_pcie *pcie);
void qcom_usb4_pcie_router_halted(struct qcom_usb4_pcie *pcie, bool halted);
bool qcom_usb4_pcie_dma_protected(struct qcom_usb4_pcie *pcie);

#endif
