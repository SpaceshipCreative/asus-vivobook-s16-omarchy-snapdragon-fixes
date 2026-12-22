# Installation, clock and boot

## 1. Installer stops on a "time warp" key signature error

| | |
|---|---|
| **Status** | Fixed upstream; worked around by hand on this laptop |
| **Symptom** | The offline install fails at "Validating boot setup" with `gpg: key 8421F6BC798B6132 was created 1 day in the future (time warp or clock problem)`, then `…could not be locally signed`. The same failure was reported on another Snapdragon laptop ([omarchy-iso#729](https://github.com/omacom/omarchy-iso/issues/729)). |
| **Cause** | The S16's PMIC real-time clock reads January 1970. The live ISO therefore fell back to its built-in date, which was the package mirror's sync date. That date was older than the Omarchy signing key, so GPG treated the key as coming from the future. |
| **Change** | Nothing permanent. Setting UTC by hand on the live console and re-running the installer completes the install. |
| **Upstream** | [omarchy-iso#735](https://github.com/omacom/omarchy-iso/pull/735) was closed in favour of the maintainer's [omarchy-iso#737](https://github.com/omacom/omarchy-iso/pull/737), "Keep ISO clock epoch current with omarchy.db", which was merged on 2026-12-15. ISOs built after #737 should not need the workaround; this has not yet been tested on an S16. |

The console steps are in [INSTALL-NOTES.md](../INSTALL-NOTES.md).

## 2. Clock wrong after boot until network time

| | |
|---|---|
| **Status** | Live workaround |
| **Symptom** | The hardware clock reads 1970-01-01. After boot, the system clock stays wrong until network time syncs. |
| **Cause** | The device tree gives the PMK8850 RTC no calendar offset and marks it `qcom,no-alarm`. The firmware provides no EFI RTC information either. |
| **Change** | [`/usr/local/lib/vivobook-rtc.py`](../files/usr/local/lib/vivobook-rtc.py) and three units. [`vivobook-rtc-save.path` and `.service`](../files/etc/systemd/system/) save a pair of (network time, raw PMIC counter) after every time sync, in `/var/lib/vivobook-rtc/anchor.json`. [`vivobook-rtc-restore.service`](../files/etc/systemd/system/vivobook-rtc-restore.service) runs early in boot, before timesyncd, and moves the clock forward by the counter's elapsed time. It only ever moves the clock forward, by between 2 seconds and 14 days. |
| **Persists** | No package owns these files. |
| **Verified** | The journal shows, for example, "Advanced Linux UTC by 122.1 s using elapsed PMIC time", and a new saved pair after each sync. Accuracy after a cold start with no network has not been measured. It cannot correct the clock before disk unlock, and it cannot provide a timed wake. |
| **Upstream** | None |

A driver prototype that would fix the clock before unlock (through SoCCP) has been drafted. It compiles and has never been loaded.

## 3. How the boot image picks up the fixes

The laptop boots Limine, which loads an Omarchy unified kernel image built by `limine-mkinitcpio-install`. Before every image build, Limine runs the hooks in `/etc/boot/hooks/pre.d/`:

| Order | Hook | Origin | What it does |
|---|---|---|---|
| 20 | [`20-omarchy-qualcomm-device-trees`](../files/etc/boot/hooks/pre.d/20-omarchy-qualcomm-device-trees) | Omarchy installer | Lists every Snapdragon device tree in `/etc/kernel/uki.conf` and pins this machine's own tree as `DeviceTree=`. |
| 30 | `30-vivobook-s3607na-hdmi` | S3607NA fix | HDMI clock overlay. See [display](03-display-and-graphics.md). |
| 31 | `31-vivobook-s3607na-jack` | S3607NA fix | Headset and jack overlay. See [audio](02-audio.md). |
| 32 | `32-vivobook-s3607na-usb4` | S3607NA fix | Dual USB4 tree and rebuilt USB4 driver. See [USB4](04-usb4-dock.md). |
| 33 | `33-vivobook-s3607na-media` | S3607NA fix | Camera and Iris tree. See [camera](06-camera-and-video.md). |
| 34 | `34-vivobook-s3607na-bluetooth` | S3607NA fix | QCC2072 Bluetooth tree. See [radios](05-wifi-bluetooth.md). |
| 35 | `35-vivobook-s3607na-ethernet` | S3607NA fix | USB4 PCIe tree (dock Ethernet). See [USB4](04-usb4-dock.md). |

Each hook checks the SHA-256 of the tree it expects from the hook before it, then swaps in its own. A failed check prints a warning and leaves the previous tree, so a changed package still boots on Omarchy's tree. The final tree is `/etc/kernel/vivobook-s3607na/ethernet/glymur-asus-vivobook-s16-s3607na.dtb`.

Boot options set by the Omarchy installer for Snapdragon, which the hooks depend on: [`qualcomm-snapdragon.conf`](../files/etc/limine-entry-tool.d/qualcomm-snapdragon.conf) (`clk_ignore_unused pd_ignore_unused arm64.nopauth systemd.tpm2_wait=0 iommu.passthrough=0`) and [`00-omarchy-console.conf`](../files/etc/limine-entry-tool.d/00-omarchy-console.conf).
