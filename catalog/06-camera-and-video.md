# Front camera and hardware video (Iris)

The built-in camera is an OmniVision **OV02C10** on CCI1 / CSIPHY4. Iris is the Qualcomm video decoder and encoder. Both need the media device tree, which hook 33 selects.

**Upgrade risk shared by this chapter:** hook [`33-vivobook-s3607na-media`](../files/etc/boot/hooks/pre.d/33-vivobook-s3607na-media) pins the SHA-256 of the USB4 tree, the media tree and the Iris firmware. If any of them changes, the hook prints a warning and skips, and the next boot image has no camera and no Iris.

## 1. Enable the camera, privacy LED and rotation

| | |
|---|---|
| **Status** | Live workaround |
| **Symptom** | The built-in camera does not appear at all. Once enabled, its picture is upside down. |
| **Cause** | The stock board tree disables CAMSS, CCI1 and CSIPHY4, has no link to the privacy LED, and has no mount `rotation`. |
| **Change** | The media tree `/etc/kernel/vivobook-s3607na/media/…dtb` adds the RGB sensor, the GPIO 111 privacy LED and `rotation = <180>`. Packages `linux-omarchy-v4l2loopback` and `gst-plugin-libcamera` are installed. [`modprobe.d`](../files/etc/modprobe.d/vivobook-s3607na-camera.conf) and [`modules-load.d`](../files/etc/modules-load.d/vivobook-s3607na-camera.conf) create a loopback device, `/dev/video50` "Vivobook Front Camera". The user units [`omarchy-camera-relay.service`](../files/home/.config/systemd/user/omarchy-camera-relay.service) and [`omarchy-camera-guard.service`](../files/home/.config/systemd/user/omarchy-camera-guard.service) are Omarchy's defaults plus three S3607NA conditions. They feed libcamera frames into the loopback device for apps. |
| **Persists** | `omarchy-camera-tuning on`, `set` or `off`, or a future Omarchy migration once [omarchy#23962](https://github.com/omacom/omarchy/pull/23962) lands, would re-render or delete the user units and drop the S3607NA conditions. |
| **Verified** | 12-15: upright at 30 fps with the LED on, and a 1080p NV12 relay. Calls in apps and browsers have not been tested. |
| **Upstream** | [omarchy-pkgs#5756](https://github.com/omacom/omarchy-pkgs/pull/5756) (tree, LED, rotation), [omarchy-pkgs#6253](https://github.com/omacom/omarchy-pkgs/pull/6253) (loopback package), [omarchy#23962](https://github.com/omacom/omarchy/pull/23962) (setup and relay). All open. |

## 2. Image quality: haze and green tint

| | |
|---|---|
| **Status** | Live workaround |
| **Symptom** | A hazy "opaque filter" over the picture, then a green tint once a colour matrix was added. |
| **Cause** | libcamera 0.7.2 has only a generic profile for this sensor, with no black level, which causes the haze. The ASUS Chromatix colour matrix adds the green. |
| **Change** | [`/etc/vivobook-s3607na/ipa/simple/ov02c10.yaml`](../files/etc/vivobook-s3607na/ipa/simple/ov02c10.yaml): black level 4108 (from the ASUS driver package), automatic white balance, identity colour matrix. [`~/.config/omarchy/camera-relay.env`](../files/home/.config/omarchy/camera-relay.env) points the relay at it. The look values in that file (contrast, saturation, tint, brightness) are set to neutral here; adjust them to taste with `omarchy-camera-tuning`. |
| **Persists** | `omarchy-camera-tuning on`, `set` or `reset` re-renders the env file, and `off` deletes it. The YAML in `/etc` has no package owner and stays. |
| **Verified** | 12-15: haze and green cast gone. |
| **Upstream** | A neutral profile is in [omarchy#23962](https://github.com/omacom/omarchy/pull/23962) (open). |

## 3. Slow exposure at start (8× starting gain)

| | |
|---|---|
| **Status** | Live workaround |
| **Symptom** | The picture starts very dark and takes several seconds to clear. |
| **Cause** | The driver cold-starts at analogue gain 16, and libcamera 0.7.2's exposure control takes small steps. It took 7.36 seconds to reach stable brightness. |
| **Change** | Drop-in [`40-s3607na-exposure.conf`](../files/home/.config/systemd/user/omarchy-camera-relay.service.d/40-s3607na-exposure.conf) sets `VIVOBOOK_START_GAIN=128` with a wrapper, [`exposure/relay`](../files/home/.local/lib/vivobook-s3607na/exposure/relay) plus [`sensor.py`](../files/home/.local/lib/vivobook-s3607na/exposure/sensor.py). The wrapper sets gain 128 only when the sensor is at its power-on defaults. Automatic exposure stays on. |
| **Persists** | The wrapper pins the SHA-256 of `/usr/bin/omarchy-camera-relay-daemon` (matches omarchy 4.6.1). **If an Omarchy update changes that daemon, the wrapper silently runs the stock daemon and the slow start returns.** |
| **Verified** | 12-15: 7.36 s → 1.49 s (−79.7%); 1.64 s after a restart. Timing after a cold boot and in bright light was not measured. |
| **Upstream** | Not submitted |

## 4. Patched libcamera 0.8.0 for the camera relay only

| | |
|---|---|
| **Status** | Live workaround |
| **Symptom** | After every camera close, libcamera 0.7.2 left its GPU context behind, and the guard had to restart the relay. It also logged warnings about a missing OV02C10 helper, control delays and crop. |
| **Cause** | 0.7.2 has no OV02C10 helper and no selection fallback, and its EGL teardown leaks render handles. |
| **Change** | Drop-in [`50-s3607na-camera.conf`](../files/home/.config/systemd/user/omarchy-camera-relay.service.d/50-s3607na-camera.conf) and the wrapper [`camera-080/launch`](../files/home/.local/lib/vivobook-s3607na/camera-080/launch). The wrapper points only the relay at a patched libcamera 0.8.0 build in `~/.local/lib/vivobook-s3607na/camera-080/` (gain helper, pixel pitch, crop fallback, private EGL). The binaries are not in this repository; their hashes are in [`files.json`](../files/home/.local/lib/vivobook-s3607na/camera-080/files.json). The system libcamera stays at 0.7.2. |
| **Persists** | Same daemon-hash pin as fix 3. If the pin fails, it silently falls back to stock. A system library soname bump could break it (unconfirmed). |
| **Verified** | 12-15: 174 frames in 6 seconds, first frame in 0.248 seconds, no GPU handles left, LED off and sensor suspended afterwards. |
| **Upstream** | Not submitted |

## 5. Hardware video decoding with Iris

| | |
|---|---|
| **Status** | Live workaround. Native V4L2 H.264, command line only, not in browsers. |
| **Symptom** | The decoder was absent, then failed to load its firmware, then returned no frames at 640×384. |
| **Cause** | The stock tree disables the codec. The firmware candidate was XZ-compressed with CRC64, which the kernel's XZ decoder rejects (`xz_ret=6`). FFmpeg asked for the output format before Iris sent its first source-change event, so the first buffer came back empty with ERROR\|LAST. |
| **Change** | The same media tree as fix 1. Firmware `/usr/lib/firmware/updates/qcom/glymur/ASUSTeK/S3607NA/qcvss8480.mbn.xz`, recompressed with CRC32. A separate FFmpeg 9.1 with [`iris-startup.patch`](../files/home/.local/lib/vivobook-s3607na/iris/iris-startup.patch), built by [`build.sh`](../files/home/.local/lib/vivobook-s3607na/iris/build.sh) into `~/.local/lib/vivobook-s3607na/iris/`, and called through [`decode.py`](../files/home/.local/lib/vivobook-s3607na/iris/decode.py). The system FFmpeg is untouched. |
| **Persists** | The Iris FFmpeg build needs only libc and libm. The firmware in `updates/` will shadow any future packaged Iris firmware, so remove it once a package ships one. |
| **Verified** | 12-15: 14 runs at 12 sizes from 320×240 to 4K, plus MP4 with B-frames at 640×384, 1080p and 4K. All outputs were hash-identical to software decoding. |
| **Upstream** | Firmware path and recipe in [omarchy-pkgs#5756](https://github.com/omacom/omarchy-pkgs/pull/5756), Iris firmware source in [arewearmyet#48](https://github.com/birkskyum/arewearmyet/pull/48). Both open. The FFmpeg patch has not been submitted. |

## Tested on a test kernel, not installed

- **Browser decoding (VA-API).** On the Edge 7.3.8-26 kernel with an Iris VA module and the Radxa VA driver, H.264, HEVC and VP9 decoded up to 4K, and Chrome 159 hardware-decoded a 640×384 clip. A seek in 4K H.264 triggered an Iris watchdog once. Related drafts by others: [omarchy-pkgs#2950](https://github.com/omacom/omarchy-pkgs/pull/2950) and [#2951](https://github.com/omacom/omarchy-pkgs/pull/2951).
- Kernel patches for Iris format handling, buffer counts, clocks and the encoder are prepared and have not been booted.
