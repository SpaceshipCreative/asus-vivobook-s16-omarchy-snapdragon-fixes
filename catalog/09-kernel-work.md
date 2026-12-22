# Kernel work: Edge kernel and Qualcomm backports

**None of this is installed.** The fixes in the other chapters run on the stable kernel 7.3.6-47-omarchy. This chapter records what was tested on separate test boots, and what is prepared but blocked.

## What the Edge 7.3.8-26 kernel does on this laptop

Omarchy's Edge channel kernel 7.3.8-26 includes the merged redriver fix ([omarchy-pkgs#5757](https://github.com/omacom/omarchy-pkgs/pull/5757)). Unsigned test images were built from it with the S16 device tree and booted once each.

| Test image | Result |
|---|---|
| Edge 7.3.8-26 + S16 tree | The native redriver support brought a CalDigit TS4 dock up at 40 Gb/s, and dock Ethernet linked at 2.5 Gb/s with translated DMA and no errors. Three displays, Wi-Fi and Bluetooth worked. No out-of-tree USB4 module needed. |
| The same + an Iris VA module | VA-API hardware decoding of H.264, HEVC and VP9 up to 4K, and Chrome 159 hardware-decoded a small clip. Both USB4 ports passed at 40 Gb/s. **Open:** a 4K H.264 seek triggered the Iris watchdog once. |

Undocked sleeps on the second image found the [USB wake](08-sleep-power.md#3-unattended-wake-with-some-usb-devices-plugged-in) and a `regcache_sync_region` audio warning caused by the VA macro's resume order. Fixes for both are prepared and untested.

## What has to change before moving to Edge

- **Hook 35 pins the stable kernel's USB4 driver.** On a kernel with a different `thunderbolt_qcom`, it falls back to a tree without PCIe tunnelling, so dock Ethernet is lost. Hooks 32–35 need rewriting for the Edge kernel and newer `linux-omarchy-dtbs` (7.3-189/190); a version that passes offline tests exists but is not installed.
- **The stock Edge S16 tree** lacks the router firmware paths, PCIe tunnelling, camera, Bluetooth and Iris until [omarchy-pkgs#5756](https://github.com/omacom/omarchy-pkgs/pull/5756) merges.
- **The PDC interrupt base** (4104 or 4136) must match the kernel driver, or lid and hotkey wake break silently.
- **Hand-installed test kernels lose their modules.** `kernel-modules-hook`'s `linux-modules-cleanup.service` deletes any `/usr/lib/modules/<release>` that no package owns at the next boot of another kernel. A test kernel installed by hand then boots without modules. Install test kernels as packages, or restore the module tree before booting one.

## Qualcomm kernel backports (qualcomm-linux/kernel, qcom-next)

Qualcomm's trees are not written for this laptop, so their patches have to be adapted.

- 52 candidate commits have been classified. A kernel integrating all of them builds and passes offline checks only.
- **Patches that change structure layouts are dangerous.** The SMMU-500 workaround `f95a223294` adds a structure member, which changes the kernel's BTF. In a virtual-machine boot, 226 packaged modules then refused to load, including nvme, dm-crypt and i2c-hid-of, so the disk could not be unlocked. `6f4a5d2fc3` changes the BTF too. Either one needs a complete matching module set under its own release name.
- qcom-next keeps an installer-mode USB4 restriction, so it must not replace the working dock stack.

## Single-change test patches (prepared, none booted)

NVMe power limit, USB wake, VA-macro sleep order, PCIe offset, compute and audio DSP, video clock, three GPU scheduling and power patches, display interrupts, NVMe host memory buffer status, and four Iris patches (format, buffer count, clock, encoder).
