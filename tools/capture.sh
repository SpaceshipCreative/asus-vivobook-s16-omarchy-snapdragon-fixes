#!/usr/bin/env bash
# Copy the S3607NA hardware fixes from a running laptop into files/ and
# regenerate INVENTORY.md.
#
# Read-only on the system: it only reads, and writes inside this repository.
# Run it as a normal user (no sudo), then review `git diff` before committing.
#
# Scope: only files that make the laptop's hardware work. Firmware and DSP
# binaries are not copied (vendor licence); INVENTORY.md records their name,
# size and hash. Private libcamera / FFmpeg builds are not copied; their build
# scripts and patches are.
set -euo pipefail

repo=$(cd "$(dirname "$0")/.." && pwd)
out=$repo/files
home_out=$out/home

if [[ $EUID -eq 0 ]]; then
  echo "Run as a normal user, not root." >&2
  exit 1
fi
if [[ $(tr -d '\0' </proc/device-tree/compatible 2>/dev/null) != asus,vivobook-s16-s3607na* ]]; then
  echo "This is not an ASUS Vivobook S16 S3607NA." >&2
  exit 1
fi

rm -rf "$out"
mkdir -p "$out"

copy() { # copy SRC DEST_ROOT: mirror one file under DEST_ROOT, keeping its path
  local src=$1 root=$2 rel
  [[ -e $src ]] || { echo "missing: $src" >&2; return 0; }
  if [[ $root == "$home_out" ]]; then rel=${src#"$HOME"/}; else rel=${src#/}; fi
  mkdir -p "$root/$(dirname "$rel")"
  cp -P --preserve=mode "$src" "$root/$rel"
}

# --- System files ----------------------------------------------------------
system_files=(
  /etc/boot/hooks/pre.d/30-vivobook-s3607na-hdmi
  /etc/boot/hooks/pre.d/31-vivobook-s3607na-jack
  /etc/boot/hooks/pre.d/32-vivobook-s3607na-usb4
  /etc/boot/hooks/pre.d/33-vivobook-s3607na-media
  /etc/boot/hooks/pre.d/34-vivobook-s3607na-bluetooth
  /etc/boot/hooks/pre.d/35-vivobook-s3607na-ethernet
  /etc/kernel/vivobook-s3607na/headset.dtbo
  /etc/kernel/vivobook-s3607na/glymur-asus-vivobook-s16-s3607na.dtb
  /etc/kernel/vivobook-s3607na/usb4/glymur-asus-vivobook-s16-s3607na.dtb
  /etc/kernel/vivobook-s3607na/media/glymur-asus-vivobook-s16-s3607na.dtb
  /etc/kernel/vivobook-s3607na/qcc2072/glymur-asus-vivobook-s16-s3607na.dtb
  /etc/kernel/vivobook-s3607na/ethernet/glymur-asus-vivobook-s16-s3607na.dtb
  /etc/kernel/glymur-asus-vivobook-s16-s3607na.dtb
  /etc/mkinitcpio.conf.d/60-vivobook-jack.conf
  /etc/mkinitcpio.conf.d/61-vivobook-usb4.conf
  /etc/modprobe.d/vivobook-s3607na-camera.conf
  /etc/modules-load.d/vivobook-s3607na-camera.conf
  /etc/vivobook-s3607na/ipa/simple/ov02c10.yaml
  /etc/environment.d/60-hexagon-npu-s3607na.conf
  /etc/udev/rules.d/60-fastrpc.rules
  /etc/udev/rules.d/61-vivobook-s3607na-ddc.rules
  /etc/udev/rules.d/70-qualcomm-hexagon-npu.rules
  /etc/systemd/sleep.conf.d/60-vivobook-s3607na.conf
  /etc/systemd/system/vivobook-rtc-restore.service
  /etc/systemd/system/vivobook-rtc-save.service
  /etc/systemd/system/vivobook-rtc-save.path
  /usr/local/lib/vivobook-rtc.py
  /usr/share/qcom/conf.d/hexagon-dsp-binaries-s3607na-local.yaml
  # Written by the Omarchy installer for Snapdragon; kept for reference because
  # the boot hooks above depend on them.
  /etc/limine-entry-tool.d/qualcomm-snapdragon.conf
  /etc/limine-entry-tool.d/00-omarchy-console.conf
  /etc/mkinitcpio.conf.d/qualcomm-platform.conf
  /etc/mkinitcpio.conf.d/qualcomm-glymur-display.conf
  /etc/boot/hooks/pre.d/20-omarchy-qualcomm-device-trees
  /etc/systemd/system.conf.d/60-omarchy-qualcomm-reboot-watchdog.conf
)
for f in "${system_files[@]}"; do copy "$f" "$out"; done
cp -r --preserve=mode /etc/kernel/vivobook-s3607na/usb4/source "$out/etc/kernel/vivobook-s3607na/usb4/"

# uki.conf: keep the [UKI] block, shorten the long DeviceTreeAuto list.
sed -E 's/^(DeviceTreeAuto=).*/\1<every Snapdragon tree shipped by linux-omarchy; refreshed by hook 20>/' \
  /etc/kernel/uki.conf >"$out/etc/kernel/uki.conf"

# --- Per-user files (audio profile, camera relay, external-monitor DDC) -----
user_files=(
  "$HOME/.config/systemd/user/wireplumber.service.d/60-vivobook-s3607na.conf"
  "$HOME/.config/systemd/user/omarchy-camera-relay.service"
  "$HOME/.config/systemd/user/omarchy-camera-guard.service"
  "$HOME/.config/systemd/user/omarchy-camera-relay.service.d/40-s3607na-exposure.conf"
  "$HOME/.config/systemd/user/omarchy-camera-relay.service.d/50-s3607na-camera.conf"
  "$HOME/.config/omarchy/camera-relay.env"
  "$HOME/.local/lib/vivobook-s3607na/ddc/omarchy-brightness-display-ddc"
  "$HOME/.local/lib/vivobook-s3607na/exposure/relay"
  "$HOME/.local/lib/vivobook-s3607na/exposure/sensor.py"
  "$HOME/.local/lib/vivobook-s3607na/camera-080/launch"
  "$HOME/.local/lib/vivobook-s3607na/camera-080/files.json"
  "$HOME/.local/lib/vivobook-s3607na/iris/build.sh"
  "$HOME/.local/lib/vivobook-s3607na/iris/decode.py"
  "$HOME/.local/lib/vivobook-s3607na/iris/iris-startup.patch"
)
for f in "${user_files[@]}"; do copy "$f" "$home_out"; done

# The camera env file mixes hardware settings with look adjustments chosen by
# eye. Keep the hardware settings and reset the look to neutral.
env=$home_out/.config/omarchy/camera-relay.env
if [[ -f $env ]]; then
  sed -i -E \
    -e '/^#/d' \
    -e 's/^CONTRAST=.*/CONTRAST=1.00/' -e 's/^SATURATION=.*/SATURATION=1.00/' \
    -e 's/^TINT=.*/TINT=0.00/' -e 's/^WARMTH=.*/WARMTH=0.00/' -e 's/^BRIGHTNESS=.*/BRIGHTNESS=0.00/' \
    "$env"
  sed -i '1i # S3607NA OV02C10 relay settings. Look values are neutral; adjust with omarchy-camera-tuning.' "$env"
fi

# The UCM tree is a mirror of /usr/share/alsa/ucm2 made of symlinks, with one
# extra board link. Record that link as text.
ucm=$HOME/.config/alsa/vivobook-s3607na/ucm2
mkdir -p "$home_out/.config/alsa/vivobook-s3607na"
{
  echo "# ~/.config/alsa/vivobook-s3607na/ucm2 is a mirror of /usr/share/alsa/ucm2 made of symlinks."
  echo "# The only entry that differs from the stock tree:"
  find "$ucm" -type l -printf '%P -> %l\n' 2>/dev/null | grep -F 'S3607NA' || true
} >"$home_out/.config/alsa/vivobook-s3607na/ucm2-links.txt"

# --- Inventory -------------------------------------------------------------
hardware_packages=(
  linux-omarchy linux-omarchy-dtbs linux-omarchy-headers linux-firmware-qcom alsa-ucm-conf
  asus-vivobook-s16-s3607na-firmware ath12k-board-fallback asus-zenbook-a14-ux3407na-audio
  fastrpc linux-omarchy-v4l2loopback gst-plugin-libcamera omarchy-power-profiles-daemon
)

inv=$repo/INVENTORY.md
{
  echo "# Inventory of local changes"
  echo
  echo "Generated by \`tools/capture.sh\` on $(date -u +%Y-%m-%d) from the running laptop. Do not edit by hand."
  echo
  echo "## Running system"
  echo
  echo '```'
  echo "kernel:        $(uname -r)"
  echo "board:         $(tr '\0' ' ' </proc/device-tree/compatible)"
  echo "omarchy:       $(pacman -Q omarchy 2>/dev/null | cut -d' ' -f2)"
  echo "selected DTB:  $(sed -n 's/^DeviceTree=//p' /etc/kernel/uki.conf)"
  echo '```'
  echo
  echo "## Hardware packages"
  echo
  echo "Versions in use. A version that no configured repository offers is marked. \`pacman -Syu\` keeps"
  echo "such a build until the repository's version is newer; reinstalling from the repository can downgrade it."
  echo
  echo '```'
  pacman -Sl 2>/dev/null | awk '
    NR == FNR { have[$2 " " $3] = 1; next }
    { print $1 " " $2 ((($1 " " $2) in have) ? "" : "   (not in any configured repository)") }
  ' - <(pacman -Q "${hardware_packages[@]}" 2>/dev/null)
  echo '```'
  echo
  echo "## Firmware and DSP binaries (not copied; vendor licence)"
  echo
  echo '| File | Bytes | sha256 |'
  echo '|---|---|---|'
  find /usr/lib/firmware/updates /usr/share/qcom/glymur/ASUSTeK/S3607NA/local-dsp -type f 2>/dev/null | sort | while read -r f; do
    if pacman -Qoq "$f" >/dev/null 2>&1; then continue; fi
    echo "| \`$f\` | $(stat -c %s "$f") | \`$(sha256sum "$f" | cut -c1-16)…\` |"
  done
  echo
  echo "## Out-of-tree kernel modules"
  echo
  echo '```'
  find /usr/lib/modules/*/updates -type f -name '*.ko*' -printf '%p\n' 2>/dev/null
  for m in /usr/lib/modules/*/updates/vivobook-s3607na/*.ko*; do
    if [[ -f $m ]]; then echo "  srcversion $(modinfo -F srcversion "$m")"; fi
  done
  echo '```'
  echo
  echo "## System files added for the S3607NA"
  echo
  echo "Files under /etc, /usr/local and /usr/share/qcom that no package owns and that belong to these fixes."
  echo
  echo '```'
  pacman -Qlq | sed 's#/$##' | sort -u >"${TMPDIR:-/tmp}/owned.$$"
  find /etc /usr/local /usr/share/qcom -xdev -type f 2>/dev/null |
    grep -E 'vivobook|s3607na|S3607NA|hexagon|fastrpc' | grep -vE '^/etc/vivobook-(jack|usb4)-test/' | sort |
    comm -23 - "${TMPDIR:-/tmp}/owned.$$" || true
  rm -f "${TMPDIR:-/tmp}/owned.$$"
  echo '```'
} >"$inv"

echo "Captured into $out and $inv"
