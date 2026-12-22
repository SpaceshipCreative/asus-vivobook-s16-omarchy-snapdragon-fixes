# Audio: speakers, microphones and the headphone jack

The S16's audio hardware matches the ASUS Zenbook A14 UX3407NA closely enough that both fixes reuse the A14's audio profile and DSP topology.

## 1. Speakers and internal microphones

| | |
|---|---|
| **Status** | Live workaround |
| **Symptom** | The desktop shows only "Dummy Output": no speakers and no microphones. |
| **Cause** | The sound card's long name, `ASUSTeKCOMPUTERINC.-VivobookS16S3607NA-1.0-S3607NA`, has no match in the stock alsa-ucm-conf (still missing in 1.2.16.1.r45-11), so PipeWire has no profile for it. |
| **Change** | `~/.config/alsa/vivobook-s3607na/ucm2/` is a tree of links back to `/usr/share/alsa/ucm2`, plus one added entry that maps the S16's card name to the stock Zenbook A14 profile ([`ucm2-links.txt`](../files/home/.config/alsa/vivobook-s3607na/ucm2-links.txt)). WirePlumber uses that tree through [`wireplumber.service.d/60-vivobook-s3607na.conf`](../files/home/.config/systemd/user/wireplumber.service.d/60-vivobook-s3607na.conf) (`ALSA_CONFIG_UCM2=…`). |
| **Persists** | User config. It breaks if the A14 profile file is renamed. Directories that later package updates add under `conf.d` are not seen until the link tree is refreshed. |
| **Verified** | 2026-12-15: test tones on both speakers, with both internal mics picking them up without clipping. |
| **Upstream** | The alsa-ucm-conf match is patch 0156 in [omarchy-pkgs#5756](https://github.com/omacom/omarchy-pkgs/pull/5756) (open). Are We ARM Yet note NOTE-F4YEX6BNRT. |

## 2. Headphone and headset jack

| | |
|---|---|
| **Status** | Live workaround |
| **Symptom** | No headphone or headset-mic routes. Only two audio streams exist, both used by the speakers and internal mics. |
| **Cause** | The packaged device tree leaves the WCD9378 headset codec and its SoundWire buses (swr1, swr2) undescribed or disabled. The stock two-stream DSP topology also has no wired routes. |
| **Change** | Hook [`31-vivobook-s3607na-jack`](../files/etc/boot/hooks/pre.d/31-vivobook-s3607na-jack) applies [`headset.dtbo`](../files/etc/kernel/vivobook-s3607na/headset.dtbo) on top of the HDMI-fixed tree. Package `asus-zenbook-a14-ux3407na-audio` supplies the four-stream topology, and [`60-vivobook-jack.conf`](../files/etc/mkinitcpio.conf.d/60-vivobook-jack.conf) adds it to early boot. |
| **Persists** | The hook needs `linux-omarchy-headers`, for dtc and fdtoverlay. It steps aside once the packaged tree describes the codec, and prints `WARNING: skipped Vivobook headset overlay` on errors. |
| **Verified** | 2026-12-15: plug detection, automatic switching in both directions, and left then right channel in order. **The headset microphone has not been tested.** |
| **Upstream** | Patch 0156 in [omarchy-pkgs#5756](https://github.com/omacom/omarchy-pkgs/pull/5756), and [omarchy#23317](https://github.com/omacom/omarchy/pull/23317), where a reviewer asked for a retest on the hardware. Both open. |

## Known noise, no change made

`wsa884x-codec … Parity error detected` appears on both speaker amplifiers within 12 ms of power-up. The SoundWire core logs the bit and clears it, and it has nothing to do with sleep. `wsa884x.c` does not set `SDW_SLAVE_QUIRKS_INVALID_INITIAL_PARITY`; a one-line kernel quirk would hide the message. The same error was seen twice on `wcd9378`, the headset codec, which is unexplained.
