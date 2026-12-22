# Asus Vivobook S16 Omarchy Snapdragon Fixes

The software changes that make the hardware of the **ASUS Vivobook S16 S3607NA** (Snapdragon X2 Elite, Qualcomm "glymur", BIOS 313) work on **Omarchy Linux**. For each fix: what is installed, why, how it survives updates, what was tested, what went upstream, and what is still broken.

Catalogued on 2026-12-21 from a working laptop running Omarchy 4.6.1 with kernel 7.3.6-47-omarchy (`linux-omarchy-dtbs` 7.3-141).

## Status at a glance

| Hardware | Status | Local change | Upstream | Details |
|---|---|---|---|---|
| Installer (clock / keyring error) | ✅ worked around | none | merged (iso#737) | [01](catalog/01-install-and-boot.md) |
| System clock (RTC reads 1970) | ⚠️ workaround | RTC save/restore service | — | [01](catalog/01-install-and-boot.md#2-clock-wrong-after-boot-until-network-time) |
| Speakers and internal mics | ✅ | UCM link to the Zenbook A14 profile | open (#5756) | [02](catalog/02-audio.md) |
| Headphone and headset jack | ✅ headphones / ❔ headset mic untested | DT overlay (hook 31) + A14 topology | open | [02](catalog/02-audio.md#2-headphone-and-headset-jack) |
| HDMI | ✅ | DT overlay (hook 30) | open (#5756) | [03](catalog/03-display-and-graphics.md) |
| External monitor brightness (DDC/CI) | ✅ | udev rule + helper | — | [03](catalog/03-display-and-graphics.md#2-external-monitor-brightness-and-contrast-ddcci) |
| WebGPU | ❌ needs a newer Mesa | none | — | [03](catalog/03-display-and-graphics.md#3-webgpu-in-chrome-and-chromium) |
| USB4, both ports (dock, DisplayPort) | ✅ | DT (hook 32) + router firmware | open (#5756) | [04](catalog/04-usb4-dock.md) |
| Long (redriver) USB4 cables | ✅ | rebuilt `thunderbolt_qcom` | merged (#5757), in Edge | [04](catalog/04-usb4-dock.md#2-redriver-cables) |
| USB4 PCIe (dock Ethernet, card readers) | ✅ | DT (hook 35) | open (#5756) | [04](catalog/04-usb4-dock.md#3-usb4-pcie-tunnelling-dock-ethernet-and-card-readers) |
| Wi-Fi | ✅ (country `00`, no 6 GHz) | exact board data | in linux-firmware | [05](catalog/05-wifi-bluetooth.md) |
| Bluetooth | ✅ / ❔ pairing untested | DT (hook 34) | open (#5756) | [05](catalog/05-wifi-bluetooth.md) |
| Front camera | ✅ | DT (hook 33), loopback relay, tuning, private libcamera 0.8 | open (#5756, #6253, #23962) | [06](catalog/06-camera-and-video.md) |
| Hardware video decoding (Iris) | ⚠️ command line only | Iris firmware + patched FFmpeg | open | [06](catalog/06-camera-and-video.md#5-hardware-video-decoding-with-iris) |
| NPU (Hexagon compute DSP) | ✅ | fastrpc, udev, DSP companions | open (third-party) | [07](catalog/07-npu-cpu-cooling.md) |
| CPU boost | ✅ | power-profiles-daemon 0.30-11 | merged | [07](catalog/07-npu-cpu-cooling.md#3-cpu-boost-off-even-in-performance-mode) |
| Fan | ✅ runs by itself / no RPM reading | none | — | [07](catalog/07-npu-cpu-cooling.md#4-fan-and-cooling) |
| Suspend | ⚠️ works, with warnings | s2idle | open (#23317) | [08](catalog/08-sleep-power.md) |
| Edge and Qualcomm kernels | 🧪 trials only | none | — | [09](catalog/09-kernel-work.md) |

Known problems are in **[OPEN-ISSUES.md](OPEN-ISSUES.md)**.

## Repository layout

| Path | What it is |
|---|---|
| [`catalog/`](catalog/) | One chapter per area: symptom, cause, change, persistence, verification, upstream. |
| [`files/`](files/) | The fix files, at their installed paths (`files/etc/…`, `files/usr/…`, and `files/home/…` for `~`). |
| [`INVENTORY.md`](INVENTORY.md) | Generated list of the hardware packages, firmware, modules and files that differ from a stock install. |
| [`UPSTREAM.md`](UPSTREAM.md) | Pull requests and published test results, with their state. |
| [`OPEN-ISSUES.md`](OPEN-ISSUES.md) | What is still broken, risky or untested. |
| [`INSTALL-NOTES.md`](INSTALL-NOTES.md) | Getting the installer past the clock bug. |
| [`tools/capture.sh`](tools/capture.sh) | Refreshes `files/` and `INVENTORY.md` from a running S3607NA. |

Not included: Qualcomm and ASUS firmware and DSP binaries (their names, sizes and hashes are in `INVENTORY.md`; see [arewearmyet#48](https://github.com/birkskyum/arewearmyet/pull/48) for how the router firmware is extracted from the ASUS driver package), and the private libcamera and FFmpeg builds (their build scripts and patches are included).

## How the fixes persist

Most fixes are **device tree** changes. Omarchy boots a unified kernel image whose device tree is chosen in `/etc/kernel/uki.conf`. Before every image build, `limine-mkinitcpio-install` runs `/etc/boot/hooks/pre.d/*`:

```
20 Omarchy: list Snapdragon trees, pin this board's tree
30 HDMI clock overlay           → /etc/kernel/glymur-…s3607na.dtb
31 headset overlay              → /etc/kernel/vivobook-s3607na/…dtb
32 both USB4 routers + rebuild thunderbolt_qcom → …/usb4/…dtb
33 camera + Iris                → …/media/…dtb
34 QCC2072 Bluetooth            → …/qcc2072/…dtb
35 USB4 PCIe (dock Ethernet)    → …/ethernet/…dtb   ← final tree
```

Each hook checks the hash of the previous step's tree before swapping in its own. On any surprise it prints `WARNING: …` and leaves the previous tree, so the laptop still boots without that feature. A kernel or `linux-omarchy-dtbs` update is therefore the moment a fix can silently drop out.

**After every update that touches the kernel, look for `WARNING:` lines from these hooks before rebooting.**

Everything else is ordinary configuration: udev rules, modprobe and modules-load files, systemd units, and user units with drop-ins. pacman owns none of it, so updates leave it alone, except for the cases listed in [OPEN-ISSUES.md](OPEN-ISSUES.md#updates-that-would-silently-undo-a-fix).

## Reproducing on another S3607NA

The files here are a faithful copy of one working laptop, not an installer. The boot hooks check exact SHA-256 hashes of device trees built from `linux-omarchy-dtbs` 7.3-141 and kernel 7.3.6-47. On any other version they refuse, which is the safe outcome.

The better path is to wait for, or help test, [omarchy-pkgs#5756](https://github.com/omacom/omarchy-pkgs/pull/5756) and [omarchy#23317](https://github.com/omacom/omarchy/pull/23317), which package the same fixes properly. To reproduce by hand, read each chapter's **Change** row, copy the files from `files/` to the same paths, and supply the firmware from the ASUS driver package.

## Keeping this catalog current

```
./tools/capture.sh   # read-only on the system; rewrites files/ and INVENTORY.md
git diff             # review what changed
```

Then update the matching chapter in `catalog/`.

## License

[GPL-2.0-only](LICENSE), the same licence as the Linux kernel USB4 driver source in `files/etc/kernel/vivobook-s3607na/usb4/source/`.

Files copied from Omarchy keep Omarchy's MIT licence. These are the installer's Snapdragon files (`files/etc/boot/hooks/pre.d/20-omarchy-qualcomm-device-trees`, `files/etc/limine-entry-tool.d/`, `files/etc/mkinitcpio.conf.d/qualcomm-*.conf` and `files/etc/systemd/system.conf.d/`), plus the camera relay and guard units, which are Omarchy's defaults with S3607NA conditions added. Firmware and DSP binaries are not in this repository, and remain under their vendors' terms.
