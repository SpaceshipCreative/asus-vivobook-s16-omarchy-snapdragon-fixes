# USB4: both ports, docks and PCIe tunnelling

The S16 has two USB4 ports: the **hinge port** (router 15600000) and the **front port** (router 15800000). On stock Omarchy a USB4 dock gets a link, but no Thunderbolt domain and no DisplayPort picture. Testing used a CalDigit TS4 dock, which has DisplayPort, USB 2 and 3 hubs, 2.5 GbE Ethernet and SD card readers.

All three device tree changes are applied by boot hooks. See [How the fixes persist](../README.md#how-the-fixes-persist).

## 1. Both USB4 host routers

| | |
|---|---|
| **Status** | Live |
| **Symptom** | A USB4 dock links at 40 Gb/s on one port, but there is no Thunderbolt domain and no DP picture. |
| **Cause** | The stock S3607NA device tree has no USB4 host-router nodes, although the kernel already has the Qualcomm driver. Each port also needs its own ASUS router firmware: legacy for the hinge port, v2 for the front port. That firmware is extracted from the ASUS Windows driver package (`QcUsb4Filter8480.sys`). |
| **Change** | Hook [`32-vivobook-s3607na-usb4`](../files/etc/boot/hooks/pre.d/32-vivobook-s3607na-usb4) selects `/etc/kernel/vivobook-s3607na/usb4/…dtb`. The firmware goes in `/usr/lib/firmware/updates/qcom/glymur/ASUSTeK/S3607NA/usb4-router-{legacy,v2}.bin.xz`; `updates/` is used so the official package can install later without a file conflict. [`61-vivobook-usb4.conf`](../files/etc/mkinitcpio.conf.d/61-vivobook-usb4.conf) loads the modules and router firmware early. |
| **Persists** | Hook 32 runs on every `limine-mkinitcpio-install` and `omarchy-boot-rebuild`. It checks the tree hash and both firmware hashes before switching. |
| **Verified** | 2026-12-15: both ports at 40 Gb/s, with DP picture, keyboard and mouse through the dock; both routers bound after a cold start. Rechecked on 2026-12-21. |
| **Upstream** | [omarchy-pkgs#5756](https://github.com/omacom/omarchy-pkgs/pull/5756), [omarchy#23317](https://github.com/omacom/omarchy/pull/23317), [arewearmyet#48](https://github.com/birkskyum/arewearmyet/pull/48). All open. |

## 2. Redriver cables

| | |
|---|---|
| **Status** | Live workaround: an unsigned out-of-tree module, which taints the kernel (flags O and E) |
| **Symptom** | With a long active USB4 cable there is no domain and no DP. The driver rejects Enter_USB `0x20700000` with `-95`. |
| **Cause** | `thunderbolt_qcom` knew only passive and retimer cables, and rejected USB-PD cable type 2 (redriver). ASUS's own UCSI driver treats a redriver like a passive cable (router class 0). [`usb4-redriver.patch`](../files/etc/kernel/vivobook-s3607na/usb4/source/usb4-redriver.patch) adds `QCOM_USB4_PAN_REDRIVER=2` and maps it to class 0, in USB4 mode only. It still rejects TBT3, optical, active link training and unsupported speeds. |
| **Change** | Hook 32 rebuilds the driver from [`usb4/source/`](../files/etc/kernel/vivobook-s3607na/usb4/source/) plus the patch into `/usr/lib/modules/<release>/updates/vivobook-s3607na/thunderbolt_qcom.ko.zst`. The resulting srcversion is `FDA057BE604069C015DA7D6`. |
| **Persists** | On every new kernel, hook 32 first checks that the unpatched source compiles to the same code and symbol versions as the packaged driver. Only then does it patch and install. If the packaged driver changed, it keeps the stock driver and warns, and long-cable support is lost. |
| **Verified** | 2026-12-15: a long redriver cable on both ports, with DP at 2560×1440, hubs and input working. |
| **Upstream** | [omarchy-pkgs#5757](https://github.com/omacom/omarchy-pkgs/pull/5757) **merged 2026-12-16**. The Edge kernel 7.3.8-26 has native redriver support (srcversion `E4722DE754EB47A78192845`), confirmed in testing. Retire this module once the stable kernel ships it. |

A short Thunderbolt 5 cable works with the stock driver, but its USB 2 side needed one reconnect. A different long cable went through a connect/disconnect loop (10 cycles in 32 seconds); the cause is unknown.

## 3. USB4 PCIe tunnelling (dock Ethernet and card readers)

| | |
|---|---|
| **Status** | Live. This is the final device tree in the hook chain. |
| **Symptom** | No PCIe devices appear behind the dock, so its Ethernet port (Intel I225, 8086:5502) and SD card readers are invisible. |
| **Cause** | The USB4 tree has no PCIe child controllers, and the USB4 PCIe driver starts a root complex only when a compatible child exists for its router. The overlay adds both roots, 0000/1c28000 and 0001/1c20000, each with an SMMU mapping, MSI ranges and a 64 GiB window. |
| **Change** | Hook [`35-vivobook-s3607na-ethernet`](../files/etc/boot/hooks/pre.d/35-vivobook-s3607na-ethernet) selects `/etc/kernel/vivobook-s3607na/ethernet/…dtb`. Before switching, it requires the installer's `iommu.passthrough=0` boot policy, the patched USB4 driver's srcversion, and an `igc` driver that knows the I225. |
| **Persists** | If any check fails, the hook falls back to the Bluetooth tree, which means **no PCIe tunnelling**. |
| **Verified** | 2026-12-15 and 2026-12-21: 2.5 Gb/s full duplex on both ports, traffic with no errors, translated DMA. Both card slots work. |
| **Upstream** | Part of [omarchy-pkgs#5756](https://github.com/omacom/omarchy-pkgs/pull/5756) (open) |

## 4. Pointer invisible on a DisplayPort monitor over USB4

| | |
|---|---|
| **Status** | Live workaround (Hyprland setting) |
| **Symptom** | On a DisplayPort monitor connected through a USB4 dock, the mouse pointer is invisible. |
| **Cause** | Hyprland's hardware cursor does not show on that USB4 DP output. Root cause unconfirmed. |
| **Change** | Use software cursors while such a monitor is connected. The minimal form, in `~/.config/hypr/hyprland.lua`: `hl.config({ cursor = { no_hardware_cursors = 1 } })`. The version in use switches it on only while the affected monitor is attached, by matching its description on a `DP-` output in `monitor.added` and `monitor.removed` handlers. |
| **Verified** | 2026-12-15, on both ports |

## Drafted, not installed

- A patch that silences a deprecated-workqueue warning in the USB4 DP code. Hook 32 would reject it, because it changes the srcversion.
- Hooks 32–35 rewritten for newer device tree packages (7.3-189/190) and the Edge kernel. They were tested offline only. See [open issues](../OPEN-ISSUES.md#kernel-upgrades-can-silently-drop-fixes).

## Not working yet

- Waking from sleep while docked: the USB3 and PCIe tunnels are not re-created.
- The dock's control ring 0 logs an RX overflow on every attach.
- The dock's own headphone jack never appears as a sound card.
