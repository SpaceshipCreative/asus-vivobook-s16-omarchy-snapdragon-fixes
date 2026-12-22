# Upstream contributions

States were checked on 2026-12-21. Once a PR here is merged and released, the matching local fix in this repository can be retired, but only after retesting with the released package.

## Pull requests and issues for these fixes

| Repository | # | What it fixes | State |
|---|---|---|---|
| omacom/omarchy-iso | [#735](https://github.com/omacom/omarchy-iso/pull/735) | Installer clock older than the signing key, so key import fails | **Closed**, superseded by [#737](https://github.com/omacom/omarchy-iso/pull/737) (**merged** 12-15) |
| omacom/omarchy-pkgs | [#5756](https://github.com/omacom/omarchy-pkgs/pull/5756) | Device tree patches 0155 HDMI, 0156 headset codec, 0157 both USB4 hosts, 0158 QCC2072 Bluetooth, 0159 USB4 PCIe (dock Ethernet), 0160 camera with privacy LED and rotation, 0161 Iris firmware path. Also the ALSA UCM match and an ASUS firmware recipe. | **Open.** Build passed; waiting for maintainer approval. |
| omacom/omarchy-pkgs | [#5757](https://github.com/omacom/omarchy-pkgs/pull/5757) | USB4 redriver cables on Qualcomm hosts | **Merged** 12-16, in Edge kernel 7.3.8-26 |
| omacom/omarchy-pkgs | [#6253](https://github.com/omacom/omarchy-pkgs/pull/6253) | Front camera loopback package | **Open** |
| omacom/omarchy | [#23317](https://github.com/omacom/omarchy/pull/23317) | Audio topology, early USB4 router and DSP firmware, suspend-to-idle, upgrade migration | **Open.** Held until someone retests on an S3607NA. |
| omacom/omarchy | [#23962](https://github.com/omacom/omarchy/pull/23962) | Front camera relay setup | **Open.** Held; depends on #5756 and #6253. |
| birkskyum/arewearmyet | [#47](https://github.com/birkskyum/arewearmyet/pull/47) | S3607NA test results | **Open** |
| birkskyum/arewearmyet | [#48](https://github.com/birkskyum/arewearmyet/pull/48) | Source both USB4 router images (and Iris) from the ASUS driver package. Must stay in step with #5756. | **Open** |
| fixitfoundry/zenbook-a16-linux | [#35](https://github.com/fixitfoundry/zenbook-a16-linux/pull/35) | Check for the exact QCC2072 board record | **Open** |
| fixitfoundry/zenbook-a16-linux | [#36](https://github.com/fixitfoundry/zenbook-a16-linux/pull/36) | Headphones and headset mic on the A16 | **Closed** 12-21; the same routes landed in pkg19 |
| fixitfoundry/zenbook-a16-linux | [#37](https://github.com/fixitfoundry/zenbook-a16-linux/pull/37) | Catch swapped Glymur PDC interrupt mappings | **Open, has conflicts** |
| fixitfoundry/zenbook-a16-linux | [#38](https://github.com/fixitfoundry/zenbook-a16-linux/pull/38) | Check the optional Glymur USB4 router images | **Open** |
| turbineBMW/omarchy-hardware-reports | [issue #84](https://github.com/turbineBMW/omarchy-hardware-reports/issues/84) | S3607NA hardware report | **Open** |

## Related work by others

| Item | Why it matters |
|---|---|
| [omarchy-pkgs#5079](https://github.com/omacom/omarchy-pkgs/pull/5079), [#4894](https://github.com/omacom/omarchy-pkgs/pull/4894) (merged) | CPU boost in `omarchy-power-profiles-daemon` 0.30-11 |
| [omarchy-pkgs#5705](https://github.com/omacom/omarchy-pkgs/pull/5705) (merged) | ASUS Glymur EC fix after Modern Standby, in kernel 7.3.8-22. Not yet relevant here. |
| [omarchy#23903](https://github.com/omacom/omarchy/pull/23903) (open) | Qualcomm DDC brightness access. Could replace the local udev rule. |
| [omarchy-pkgs#2950](https://github.com/omacom/omarchy-pkgs/pull/2950), [#2951](https://github.com/omacom/omarchy-pkgs/pull/2951) (open drafts) | Iris VA-API, needed for browser hardware decoding |
| [arewearmyet#46](https://github.com/birkskyum/arewearmyet/pull/46) (open) | NPU data generator |
| [omarchy#21438](https://github.com/omacom/omarchy/pull/21438) (closed) | The WebGPU proposal; its discussion explains why WebGPU is not forced on |

## Results published on arewearmyet.com

[Model page](https://arewearmyet.com/models/asus-vivobook-s16-s3607na/).

| Topic | IDs |
|---|---|
| Installer clock | NOTE-NPMYDJM3PR, RUN-R5BKHEMQ4W |
| HDMI | NOTE-ANWPM28XKZ, RUN-S53XBACERY |
| Internal audio | NOTE-F4YEX6BNRT |
| Wired headphones | RUN-V3CHT6322W |
| USB4 dock | NOTE-QE6GY57XXX, RUN-9567BGN4F3, RUN-XQD43W37VZ |
| USB4 PCIe and dock Ethernet | RUN-YT97SXJWSD |
| WebGPU (partial) | NOTE-X3NPG27FK4, correction NOTE-CFDHCHBMJT, RUN-XQK6NJPN72 |
| Vulkan, WebGL 2, disk unlock, DSPs | RUN-M3EQQY8GWT |
| Sleep (partial) | RUN-GCMYDPP3DK |
| Hexagon NPU | NOTE-N5HXB4HBGB, RUN-ERDG59WXRR |
| Fan response | RUN-QGVT3GT44Y |
| Camera preview | RUN-JRWBMVVGSG |
| H.264 hardware decoding | RUN-R8ZW58K6T6 |

## Not submitted yet

- The FastRPC udev rule escaping fix ([NPU chapter](catalog/07-npu-cpu-cooling.md#2-fastrpc-udev-rules-rejected-at-every-boot)).
- The camera starting-gain wrapper and the libcamera 0.8.0 OV02C10 changes.
- The FFmpeg Iris start-up patch.
- The `wsa884x` invalid-initial-parity quirk.
