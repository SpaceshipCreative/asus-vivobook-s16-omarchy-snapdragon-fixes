# Open issues

Defects and risks that remain as of 2026-12-21, most urgent first.

## Kernel upgrades can silently drop fixes

Hook 35 requires the patched `thunderbolt_qcom` srcversion `FDA057BE…`, and hooks 32 and 33 pin device tree hashes. When `linux-omarchy` or `linux-omarchy-dtbs` changes, the hooks warn and fall back, and the next boot can lose dock Ethernet, long-cable USB4, or the camera and Iris. **After every kernel or DTB update, read the `WARNING:` lines from the boot image build** before rebooting. See [How the fixes persist](README.md#how-the-fixes-persist) and [kernel work](catalog/09-kernel-work.md#what-has-to-change-before-moving-to-edge).

## Sleep

- **Standby drain** when any app holds the microphone open: the audio DSP keeps the chip out of deep sleep (about 1.36 W). See [sleep and power](catalog/08-sleep-power.md#2-standby-drain-while-the-microphone-is-held-open).
- The Wi-Fi PCIe link times out entering L2 on every s2idle cycle. Root cause unknown.
- Docked wake has never passed: the USB3 and PCIe tunnels are not re-created.
- The laptop can wake by itself with a USB device plugged into the port served by `a800000.usb`. A kernel patch is drafted, not tested.
- Wi-Fi takes about 10 seconds to start reconnecting after wake.

## Wrong clock before disk unlock

The RTC workaround fixes the clock only after unlock, and its accuracy after a cold start with no network was never measured. A SoCCP driver prototype that would fix it earlier compiles and has never been loaded.

## Untested or partial features

- Headset microphone: never tested.
- Bluetooth pairing and Bluetooth audio: never tested.
- Camera in real apps and browser calls; exposure timing after a cold boot.
- Browser hardware video decoding (needs VA-API; see [kernel work](catalog/09-kernel-work.md)).
- WebGPU: waiting for a Turnip build with Mesa !47010/!47011.
- Fan speed reading (no EC driver).
- Wi-Fi country stays `00`, so 6 GHz cannot be used.
- The internal OLED is driven by the generic eDP fallback; two drafted fixes are untested.
- HDMI: occasional blackouts after start-up and after display sleep, not yet diagnosed.
- The dock's own headphone jack never appears as a sound card.

## Updates that would silently undo a fix

| Fix | Undone by |
|---|---|
| Dock Ethernet, long USB4 cables, camera, Iris | A `linux-omarchy` or `linux-omarchy-dtbs` update (hooks 32–35 fall back with a warning) |
| Camera exposure and patched libcamera | An Omarchy update that changes `/usr/bin/omarchy-camera-relay-daemon` (the wrappers pin its hash and quietly fall back to stock) |
| Camera units and tuning | `omarchy-camera-tuning on/set/reset/off` |
| FastRPC rules | Nothing undoes it, but the `/etc` copy hides fixes in future packaged rules. Diff after each `fastrpc` update. |
| CPU boost | Reinstalling `omarchy-power-profiles-daemon` from Stable (0.30-10) |
| NPU companions | An `asus-vivobook-s16-s3607na-firmware` update with different CDSP firmware |
| Iris firmware override | Nothing, but it shadows any future packaged Iris firmware. Remove it once a package ships one. |
