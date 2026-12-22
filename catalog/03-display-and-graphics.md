# Display, external monitors and GPU

The cursor issue on DisplayPort over USB4 is in [USB4](04-usb4-dock.md#4-pointer-invisible-on-a-displayport-monitor-over-usb4).

## 1. Built-in HDMI port

| | |
|---|---|
| **Status** | Live workaround |
| **Symptom** | An HDMI monitor stays dark, and the kernel logs `phy init failed --> -16` ten times for phy-88e1000. |
| **Cause** | The combo PHY `usb_2_qmpphy` drives the HDMI bridge over DisplayPort. The tree gives it a `com_aux` clock that cannot be enabled, because the USB controller behind it (usb_2) is disabled. |
| **Change** | Hook [`30-vivobook-s3607na-hdmi`](../files/etc/boot/hooks/pre.d/30-vivobook-s3607na-hdmi) overlays the PHY clocks down to aux, ref and usb3_pipe. It writes `/etc/kernel/glymur-asus-vivobook-s16-s3607na.dtb` and repoints `uki.conf` to it. |
| **Persists** | The hook checks that the overlay changes nothing else in the tree, and defers to the package once `com_aux` is gone. |
| **Verified** | 2026-12-15: 8 modes from 720p60 to 4K60, and a cable reconnect. |
| **Upstream** | Patch 0155 in [omarchy-pkgs#5756](https://github.com/omacom/omarchy-pkgs/pull/5756) (open). Are We ARM Yet note NOTE-ANWPM28XKZ. |

Not yet diagnosed: with one HDMI monitor, the picture sometimes blacked out after start-up, and once did not return after display sleep.

## 2. External monitor brightness and contrast (DDC/CI)

| | |
|---|---|
| **Status** | Live workaround |
| **Symptom** | ddcutil fails with EACCES, so the brightness keys do nothing on external monitors. Probing also floods the journal with hundreds of I²C lines and permission denials per boot. |
| **Cause** | Omarchy's udev rule covers only PCI graphics I²C buses. On Snapdragon the `dpu_dp_aux` buses are platform devices, and `/dev/i2c-*` is root:i2c. The stock helper also probes every bus with `ddcutil detect`. |
| **Change** | [`61-vivobook-s3607na-ddc.rules`](../files/etc/udev/rules.d/61-vivobook-s3607na-ddc.rules) gives the logged-in user access to the three external DP controllers only: USB4 port 1, USB4 port 2 and HDMI. The internal eDP bus stays restricted. The helper [`omarchy-brightness-display-ddc`](../files/home/.local/lib/vivobook-s3607na/ddc/omarchy-brightness-display-ddc) goes straight to each connector's `ddc` link and checks the monitor's EDID. A PATH entry puts it ahead of Omarchy's helper (see below). |
| **Verified** | Brightness and contrast reads on all three external outputs; no permission denials at boot. Rapid changes, sleep and reconnect have not been tested. |
| **Upstream** | [omarchy#23903](https://github.com/omacom/omarchy/pull/23903), by another contributor, covers Qualcomm DDC access (open). |

The PATH entry, added at the end of `~/.config/hypr/hyprland.lua`:

```lua
-- S3607NA external DDC helper first, then Omarchy's commands, then the rest.
do
  local override = os.getenv("HOME") .. "/.local/lib/vivobook-s3607na/ddc"
  local packaged = (os.getenv("OMARCHY_PATH") or "/usr/share/omarchy") .. "/bin"
  local entries = { override, packaged }
  for item in (os.getenv("PATH") or "/usr/local/bin:/usr/bin"):gmatch("[^:]+") do
    if item ~= override and item ~= packaged then table.insert(entries, item) end
  end
  hl.env("PATH", table.concat(entries, ":"))
end
```

## 3. WebGPU in Chrome and Chromium

| | |
|---|---|
| **Status** | Not enabled. Waiting for a newer Mesa. |
| **Symptom** | `navigator.gpu` exists, but `requestAdapter()` returns null on Wayland in Chrome and Omarchy Chromium 159. WebGL 2, GPU compositing and native Vulkan already work, so general GPU acceleration needs no fix. |
| **Cause** | On Wayland, Chrome withholds the adapter unless `ForceEnableWebGpuInterop` is enabled. That is unsafe for daily use with the packaged Turnip driver (vulkan-freedreno 1:26.3.1-3), which predates the needed Mesa fixes (!47010, !47011). |
| **Tested** | With the flag in `~/.config/chrome-flags.conf`, render and compute tests passed in throwaway profiles. The flag was then removed. |
| **Upstream** | The WebGPU proposal [omarchy#21438](https://github.com/omacom/omarchy/pull/21438) is closed. Are We ARM Yet: NOTE-X3NPG27FK4, RUN-XQK6NJPN72 (partial). Retest once a Turnip build with the fixes ships. |

## 4. Internal OLED "unknown panel" warning

| | |
|---|---|
| **Status** | Drafted, not installed |
| **Symptom** | A kernel warning at `panel-edp.c:829` for SDC 0x4211 (Samsung ATNA60KJ01-0), and conservative timings. No visible effect. |
| **Options** | Two alternatives: a board-scoped entry in the generic eDP driver's panel table (passed offline replay), or the Samsung ATNA33XC20 driver with an overlay (dry run only). Panel self-refresh stays off. |

## Open questions

- High-refresh 1440p over USB4 is probably 6 bits per colour. Link rate, colour depth and compression were never measured. 10-bit and HDR are unverified.
- Each boot logs 183 generic `msm_dp_display_probe` errors, although all four DP controllers bind.
