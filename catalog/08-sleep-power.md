# Sleep, suspend and standby power

## 1. Use suspend-to-idle directly

| | |
|---|---|
| **Status** | Live |
| **Symptom** | On lid close, deep suspend fails with "operation not supported", and the kernel then falls back to s2idle. |
| **Cause** | BIOS 313 advertises deep suspend (`/sys/power/mem_sleep` shows `s2idle [deep]`) but returns EOPNOTSUPP. |
| **Change** | [`/etc/systemd/sleep.conf.d/60-vivobook-s3607na.conf`](../files/etc/systemd/sleep.conf.d/60-vivobook-s3607na.conf): `SuspendState=freeze`. |
| **Verified** | 12-15: a lid test went straight to s2idle, woke after 26 seconds, reconnected Wi-Fi and kept both audio devices. Every boot since logs `PM: suspend entry (s2idle)`. |
| **Upstream** | [omarchy#23317](https://github.com/omacom/omarchy/pull/23317) (open) |

**Not a bug: "the lid closed but it didn't sleep".** The power LED stays lit in s2idle, so the laptop can look awake when it is asleep. On the charger, closing the lid deliberately does nothing, because Omarchy ships `HandleLidSwitchExternalPower=ignore` in `/etc/systemd/logind.conf.d/30-lid-external-power.conf`.

## 2. Standby drain while the microphone is held open

| | |
|---|---|
| **Status** | Diagnosed |
| **Symptom** | A 21 h 41 min lid-closed sleep took the battery from 76% to 34% (about 1.36 W). |
| **Cause** | `/sys/kernel/debug/qcom_stats` showed the chip never reached its deep sleep states (`cxsd`, `aosd` and `ddr` counts all 0), and the audio DSP slept only about 307 seconds in 22 hours. An application kept the internal microphone stream running through a WirePlumber rule (a "keep microphone ready" option). The audio DSP driver treats suspend as a no-op, so the DSP keeps running through sleep and holds the whole chip out of deep sleep. |
| **Fix** | Don't keep a microphone stream open while suspended. After a lid-closed sleep, the `cxsd` and `aosd` counts in `qcom_stats` (root only) should be above zero. Other blockers may appear once the DSP sleeps. |

## 3. Unattended wake with some USB devices plugged in

| | |
|---|---|
| **Status** | Diagnosed; kernel patch drafted, not tested |
| **Symptom** | The laptop wakes by itself while asleep. |
| **Cause** | `pm_wakeup_irq` named the D+ line of `a800000.usb`. The controller arms that line for a plugged-in device even when the device cannot ask for a wake. |
| **Test** | With nothing plugged into that port, a 79-minute sleep had no unattended wake. |
| **Prepared fix** | A dwc3 patch that stops arming the line in that case. Not booted. |

## 4. Warnings during suspend: diagnosed, no change

- **`qcom-pcie 1bf0000.pcie: Timeout waiting for L2 entry! LTSSM: 0x11`** comes from the Wi-Fi card on every s2idle cycle. In kernel 7.3 this is only a warning, and the link is still powered down. Across 8 recorded sleep cycles the Wi-Fi link returned to L0 within about 10 ms while the NVMe reached L2. The root cause is unknown because the endpoint's power register was never captured.
- **`dwc3-qcom …: port-1 HS-PHY not in L2`** appears when a USB device or the dock is plugged in during suspend.
- **Docked wake has never passed.** The last recorded docked wake failed to re-create both the USB3 and the PCIe tunnels.
- **After wake**, Wi-Fi takes a median of about 10 seconds to start reconnecting.

## 5. CPU boost and power profiles

See [NPU, CPU and cooling](07-npu-cpu-cooling.md).
