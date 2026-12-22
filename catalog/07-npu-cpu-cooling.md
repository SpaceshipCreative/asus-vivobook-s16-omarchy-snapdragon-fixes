# NPU (compute DSP), CPU boost and cooling

## 1. Hexagon NPU usable from apps

| | |
|---|---|
| **Status** | Live workaround |
| **Symptom** | Apps cannot use the compute DSP (NPU). |
| **Cause** | `/dev/fastrpc-cdsp` and the system DMA heap are root-only. There is no userspace runtime, no board mapping, and no DSP-side shell or C++ libraries. The CDSP firmware (CDSP.HT.3.3-00304) also needs the host to service its queues. |
| **Change** | Package `fastrpc` 1.0.10-2 (Omarchy's build with the dspqueue patches). [`70-qualcomm-hexagon-npu.rules`](../files/etc/udev/rules.d/70-qualcomm-hexagon-npu.rules) gives the logged-in user `fastrpc-cdsp` and the system heap; the secure nodes and CMA heaps stay root-only. Four ASUS DSP companion files go in `/usr/share/qcom/glymur/ASUSTeK/S3607NA/local-dsp/cdsp/` (hashes in [INVENTORY.md](../INVENTORY.md)), mapped by [`hexagon-dsp-binaries-s3607na-local.yaml`](../files/usr/share/qcom/conf.d/hexagon-dsp-binaries-s3607na-local.yaml). [`60-hexagon-npu-s3607na.conf`](../files/etc/environment.d/60-hexagon-npu-s3607na.conf) sets `DSPQUEUE_QUEUE_MONITOR=2`. |
| **Persists** | No package owns these files. The companion files match the CDSP firmware in `asus-vivobook-s16-s3607na-firmware 20261114-1`, so a firmware package update can break the match. Remove the local mapping when official packaging lands. |
| **Verified** | 12-15 and 12-21: scalar, HVX and shared-DMA tests passed, with all 4,096 scores matching the CPU. The queue client passed 128 round trips. |
| **Upstream** | [arewearmyet#46](https://github.com/birkskyum/arewearmyet/pull/46) (NPU data generator, open), [arewearmyet#47](https://github.com/birkskyum/arewearmyet/pull/47) (S3607NA results, open). |

## 2. FastRPC udev rules rejected at every boot

| | |
|---|---|
| **Status** | Live workaround |
| **Symptom** | systemd-udevd rejects lines 25, 26, 34 and 35 of `60-fastrpc.rules` at every boot ("invalid substitution"). |
| **Cause** | `${n%-secure}` needs `$$` and `%%` escaping in udev rules. |
| **Change** | An escaped copy in [`/etc/udev/rules.d/60-fastrpc.rules`](../files/etc/udev/rules.d/60-fastrpc.rules). |
| **Persists** | The `/etc` copy shadows the packaged rule permanently, so future fixes to the packaged rule are hidden. After each `fastrpc` update, diff it against `/usr/lib/udev/rules.d/60-fastrpc.rules`. |
| **Verified** | 12-15: `udevadm verify` passes, and parse errors went from 4 to 0 after a restart. |
| **Upstream** | Not submitted yet. The Omarchy recipe was still unfixed on 12-20. |

## 3. CPU boost off even in Performance mode

| | |
|---|---|
| **Status** | Live (Omarchy's signed Edge package, ahead of Stable) |
| **Symptom** | `cpufreq/boost` stays 0 even in Performance. Both fast clusters stop at 4.032 GHz instead of 4.7232 GHz. |
| **Cause** | `omarchy-power-profiles-daemon` 0.30-10 never enables cpufreq boost on Snapdragon X. 0.30-11 does. |
| **Change** | `omarchy-power-profiles-daemon 0.30-11` from Omarchy's Edge repository (signed, built 12-07). |
| **Persists** | `pacman -Syu` keeps the newer 0.30-11. Reinstalling from Stable would downgrade to 0.30-10 and lose boost silently. |
| **Verified** | 12-15: 4.7232 GHz on policies 6 and 12, single-core +13–14%, and Balanced turns boost off. It held after a restart and a cold start. On battery the shell chooses Balanced or Power Saver, so boost is off there, as designed. |
| **Upstream** | [omarchy-pkgs#5079](https://github.com/omacom/omarchy-pkgs/pull/5079) and [#4894](https://github.com/omacom/omarchy-pkgs/pull/4894), both merged. |

## 4. Fan and cooling

| | |
|---|---|
| **Status** | Works without changes. Tests only; nothing installed. |
| **Symptom** | Linux shows no fan speed. |
| **Cause** | The embedded controller runs the fan by itself. The stock tree disables I2C9, where the controller sits at 0x76, and no driver exists for it. The fan works and is very quiet. |
| **Tests** | A test boot with a tachometer overlay and a read-only fan module saw 0 → 1,920 → 2,040 → 1,560 RPM under light load, and up to 2,340 RPM under heavier load. Peak temperature was 57.6 °C, and 50.0 °C after cooldown. Published as Are We ARM Yet RUN-QGVT3GT44Y. |
| **Upstream** | [omarchy-pkgs#5705](https://github.com/omacom/omarchy-pkgs/pull/5705) (merged, kernel 7.3.8-22) fixes the ASUS Glymur EC after Modern Standby. It does not apply here yet, because no EC driver is bound. |
