#!/usr/bin/env bash
# device-probe.sh — read-only fact collector for GRP device porting.
#
# Collects the facts grpdev.toml needs: SoC, GPU/KGSL, DRM/display, input,
# EGL/GLES/Vulkan libraries, firmware, partitions, fstab/mounts, and the
# Android boot/recovery image headers (including AVB footers).
#
# Safety contract:
#   * read-only adb: cat/ls/getprop/dumpsys/wm/getevent/dd-to-stdout only
#   * no setprop, no remount, no writes to /data or /system, no reboot,
#     no stop/start, no fastboot, no partition flashing
#   * the only host writes are short-lived mktemp files for header parsing
#
# Usage:
#   tools/device-probe.sh [--serial SERIAL]
#   ANDROID_SERIAL=56b28a8c tools/device-probe.sh
#
# Exit codes: 0 success, 2 adb missing, 3 no/ambiguous device.
set -u

PROBE_TIMEOUT="${PROBE_TIMEOUT:-30}"
SERIAL="${ANDROID_SERIAL:-}"
ADB_BIN="${ADB:-adb}"

usage() {
  cat <<'EOF'
Usage: device-probe.sh [--serial SERIAL]

Read-only collection of Android device facts for GRP porting.
Requires adb on PATH and a device in "device" state. Root is recommended
but not required; without root some sections will be empty.

Environment:
  ANDROID_SERIAL   device serial (same as --serial)
  ADB              adb binary to use (default: adb)
  PROBE_TIMEOUT    per-adb-command timeout in seconds (default: 30)
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --serial) [ $# -ge 2 ] || { echo "error: --serial needs a value" >&2; exit 2; }; SERIAL="$2"; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "error: unknown argument: $1" >&2; usage >&2; exit 2 ;;
  esac
done

command -v "$ADB_BIN" >/dev/null 2>&1 || { echo "error: adb not found: $ADB_BIN" >&2; exit 2; }

# Select a device. Never runs `adb root`; adbd state is left untouched.
if [ -z "$SERIAL" ]; then
  mapfile -t _devices < <("$ADB_BIN" devices 2>/dev/null | awk 'NR>1 && $2=="device"{print $1}')
  if [ "${#_devices[@]}" -eq 1 ]; then
    SERIAL="${_devices[0]}"
  elif [ "${#_devices[@]}" -eq 0 ]; then
    echo "error: no adb device in 'device' state" >&2
    "$ADB_BIN" devices >&2
    exit 3
  else
    echo "error: multiple devices; pass --serial or ANDROID_SERIAL" >&2
    "$ADB_BIN" devices >&2
    exit 3
  fi
fi

ADB=("$ADB_BIN" -s "$SERIAL")
TIMEOUT_BIN="$(command -v timeout 2>/dev/null || true)"

run_adb() {
  if [ -n "$TIMEOUT_BIN" ]; then
    "$TIMEOUT_BIN" "$PROBE_TIMEOUT" "${ADB[@]}" "$@"
  else
    "${ADB[@]}" "$@"
  fi
}

# Run a shell snippet on the device, read-only by convention. Never fail hard.
sh_ro() {
  run_adb shell "$1" 2>&1 || true
}

section() { printf '\n===== %s =====\n' "$*"; }
sub()     { printf '\n--- %s ---\n' "$*"; }
kv()      { printf '%-34s %s\n' "$1" "$2"; }

state="$(run_adb get-state 2>/dev/null || true)"
if [ "$state" != "device" ]; then
  echo "error: device $SERIAL is not ready (state=${state:-unknown})" >&2
  exit 3
fi

TMPFILES=()
cleanup() {
  if [ "${#TMPFILES[@]}" -gt 0 ]; then
    rm -f "${TMPFILES[@]}"
  fi
}
trap cleanup EXIT INT TERM

# Full getprop once; per-key lookup is then cheap and consistent.
PROPS="$(sh_ro 'getprop')"
prop() {
  printf '%s\n' "$PROPS" | grep -F "[$1]: [" | head -n 1 \
    | sed 's/^\[[^]]*\]: \[\(.*\)\]$/\1/'
}
prop_or_na() {
  local v
  v="$(prop "$1")"
  printf '%s' "${v:-NA}"
}

# Little-endian u32 from a host file at byte offset $2.
u32le() {
  od -An -tu4 -j "$2" -N 4 "$1" 2>/dev/null | tr -d ' \n'
}

u64le() {
  od -An -tu8 -j "$2" -N 8 "$1" 2>/dev/null | tr -d ' \n'
}

# Big-endian hex (16 hex chars) to decimal, for AVB footer fields.
be64() {
  printf '%d' "$((16#$1))"
}

printf 'GRP device probe\n'
printf 'host time (UTC): %s\n' "$(date -u '+%Y-%m-%dT%H:%M:%SZ')"
printf 'adb: %s\n' "$("$ADB_BIN" version 2>/dev/null | head -n 1)"
printf 'serial: %s\n' "$SERIAL"
printf 'mode: READ-ONLY (no setprop/remount/reboot/flash; no writes to device)\n'

uid="$(sh_ro 'id -u' | tr -d '\r\n')"
kv "adb shell uid" "${uid:-unknown}"
if [ "${uid:-}" != "0" ]; then
  printf 'WARNING: shell is not root; some /sys, /dev/block and dumpsys reads may be empty.\n'
fi

section "0. QUICK IDENTITY"
kv "ro.product.device"        "$(prop_or_na ro.product.device)"
kv "ro.product.model"         "$(prop_or_na ro.product.model)"
kv "ro.product.vendor.device" "$(prop_or_na ro.product.vendor.device)"
kv "ro.product.vendor.model"  "$(prop_or_na ro.product.vendor.model)"
kv "ro.board.platform (prop)" "$(prop_or_na ro.board.platform)"
kv "soc_id (sysfs)"           "$(sh_ro 'cat /sys/devices/soc0/soc_id 2>/dev/null' | tr -d '\r\n')"
kv "machine (sysfs)"          "$(sh_ro 'cat /sys/devices/soc0/machine 2>/dev/null' | tr -d '\r\n')"
kv "gpu_model (sysfs)"        "$(sh_ro 'cat /sys/class/kgsl/kgsl-3d0/gpu_model 2>/dev/null' | tr -d '\r\n')"
kv "ro.build.fingerprint"     "$(prop_or_na ro.build.fingerprint)"
kv "ro.vendor.build.fingerprint" "$(prop_or_na ro.vendor.build.fingerprint)"

section "1. PROPERTIES (selected; full getprop has $(printf '%s\n' "$PROPS" | grep -c '^\[' ) keys)"
for p in \
  ro.product.brand ro.product.device ro.product.model ro.product.name \
  ro.product.vendor.brand ro.product.vendor.device ro.product.vendor.model ro.product.vendor.name \
  ro.product.odm.device ro.product.odm.model ro.system.build.version.release \
  ro.board.platform ro.product.board ro.hardware ro.hardware.egl ro.hardware.vulkan \
  ro.opengles.version ro.sf.lcd_density ro.vndk.version ro.product.vndk.version ro.product.first_api_level \
  ro.build.version.release ro.build.version.sdk ro.build.type ro.build.tags \
  ro.vendor.build.version.release ro.vendor.build.version.sdk ro.vendor.build.fingerprint \
  ro.boot.hardware ro.boot.baseband ro.boot.bootdevice ro.boot.boot_devices \
  ro.boot.slot_suffix ro.boot.fstab_suffix ro.boot.dynamic_partitions ro.boot.dtbo_idx ro.boot.dtb_idx \
  ro.boot.verifiedbootstate ro.boot.flash.locked ro.boot.avb_version ro.boot.selinux \
  ro.boot.realme.lockstate ro.crypto.state ro.crypto.type \
  ro.vendor.gpu.available_frequencies vendor.wlan.driver.version vendor.wlan.firmware.version \
  wifi.interface; do
  kv "$p" "$(prop_or_na "$p")"
done

section "2. SOC / CPU"
sh_ro '
for f in soc_id machine family revision vendor chip_family chip_name raw_device_family \
         raw_device_number raw_id raw_version platform_version platform_subtype \
         hw_platform num_clusters num_defective_parts foundry_id; do
  printf "%-24s " "$f"
  cat "/sys/devices/soc0/$f" 2>/dev/null || echo NA
done
echo "--- cpu possible/present ---"
cat /sys/devices/system/cpu/possible 2>/dev/null
cat /sys/devices/system/cpu/present 2>/dev/null
echo "--- cpuinfo summary ---"
grep -E "^(processor|BogoMIPS|Features|CPU implementer|CPU architecture|CPU part|Hardware)" /proc/cpuinfo 2>/dev/null | head -n 24
echo "--- cpufreq ---"
for p in /sys/devices/system/cpu/cpu*/cpufreq/cpuinfo_max_freq; do
  [ -r "$p" ] && printf "%s=" "$p" && cat "$p"
done
'

section "3. GPU / KGSL"
sh_ro '
for f in gpu_model gpu_busy_percentage gpu_available_frequencies gpu_clock_stats \
         gpubusy clock_mhz max_clock_mhz min_clock_mhz freq_table_mhz \
         default_pwrlevel max_pwrlevel min_pwrlevel idle_timer; do
  printf "%-32s " "$f"
  cat "/sys/class/kgsl/kgsl-3d0/$f" 2>/dev/null | head -n 1 || echo NA
done
echo "--- devfreq ---"
for f in cur_freq target_freq min_freq max_freq governor available_frequencies available_governors; do
  printf "%-32s " "$f"
  cat "/sys/class/kgsl/kgsl-3d0/devfreq/$f" 2>/dev/null | head -n 1 || echo NA
done
echo "--- gpu firmware (a6xx/adreno) ---"
ls -l /vendor/firmware 2>/dev/null | grep -Ei "a6[0-9][0-9]|adreno|gpu" || true
echo "--- firmware hashes ---"
sha256sum /vendor/firmware/a618_gmu.bin /vendor/firmware/a615_zap.elf 2>/dev/null || true
'

section "4. DRM / DISPLAY"
sub "connectors"
sh_ro '
for d in /sys/class/drm/card*/; do
  n="$(basename "$d")"
  st="$(cat "$d/status" 2>/dev/null)"
  [ -n "$st" ] && printf "%-18s %s\n" "$n" "$st"
done
'
sub "DSI-1 modes / EDID"
sh_ro '
echo -n "modes: "; cat /sys/class/drm/card0-DSI-1/modes 2>/dev/null || echo NA
echo "edid(128B):"
od -An -tx1 -N128 /sys/class/drm/card0-DSI-1/edid 2>/dev/null || true
'
sub "wm size / density"
sh_ro 'wm size 2>/dev/null; wm density 2>/dev/null'
sub "display service (filtered)"
sh_ro 'dumpsys display 2>/dev/null | grep -m 8 -E "DisplayDeviceInfo\{|mBaseDisplayInfo=|supportedModes|density [0-9]|hdrCapabilities"' || true
sub "backlight"
sh_ro '
for b in /sys/class/backlight/*; do
  [ -d "$b" ] || continue
  printf "%s max=" "$b"; cat "$b/max_brightness" 2>/dev/null
  printf "%s cur=" "$b"; cat "$b/brightness" 2>/dev/null
done
'

section "5. INPUT"
sh_ro 'cat /proc/bus/input/devices'
sub "getevent -pl (capabilities)"
sh_ro 'getevent -pl 2>/dev/null' | head -n 220

section "6. EGL / GLES / VULKAN"
sub "vendor EGL/GLES libraries"
sh_ro 'ls -l /vendor/lib64/egl/ /vendor/lib/egl/ 2>/dev/null; ls -l /vendor/lib64/libEGL_adreno.so /vendor/lib64/libGLESv2_adreno.so /vendor/lib64/hw/vulkan.adreno.so /vendor/lib64/hw/gralloc*.so /vendor/lib64/libgralloc*.so 2>/dev/null'
sub "EGL/GLES props"
for p in ro.hardware.egl ro.hardware.vulkan ro.opengles.version ro.gfx.driver.1 vendor.gralloc.disable_ubwc; do
  kv "$p" "$(prop_or_na "$p")"
done
sub "live SurfaceFlinger EGL/GLES (read-only evidence)"
sh_ro 'dumpsys SurfaceFlinger 2>/dev/null | grep -m1 -E "^(GLES:|EGL implementation)"'
printf 'NOTE: see docs/device-sm7150.md for the standalone headless EGL pbuffer test result.\n'

section "7. FIRMWARE (GPU / WLAN)"
sh_ro 'ls -l /vendor/firmware/wlan/qca_cld 2>/dev/null | head -n 20; echo "---"; ls -l /vendor/etc/wifi/WCNSS_qcom_cfg.ini 2>/dev/null'

section "8. PARTITIONS / MOUNTS / FSTAB"
sub "/proc/partitions"
sh_ro 'cat /proc/partitions'
sub "by-name links"
sh_ro 'ls -l /dev/block/by-name/ 2>/dev/null'
sub "key partition sizes"
sh_ro '
for p in recovery boot bootbak dtbo dtbobak vbmeta vbmetabak super metadata userdata misc persist cache; do
  l="$(readlink -f "/dev/block/by-name/$p" 2>/dev/null)"
  [ -n "$l" ] || continue
  b="$(basename "$l")"
  s="$(cat "/sys/class/block/$b/size" 2>/dev/null)"
  [ -n "$s" ] || continue
  printf "%-10s %-22s %10s MiB (%s sectors)\n" "$p" "$l" "$((s/2048))" "$s"
done
'
sub "mounts (selected)"
sh_ro 'mount | grep -E " /(system|system_ext|vendor|product|odm|data|metadata|persist|cache|mnt)"'
sub "fstab files"
sh_ro 'for f in /vendor/etc/fstab.default /vendor/etc/fstab.emmc; do [ -r "$f" ] && { echo "--- $f"; grep -v "^#" "$f" | grep -v "^$"; }; done'
sub "super logical partitions"
sh_ro 'ls -l /dev/block/mapper/ 2>/dev/null; df -h /data /metadata /vendor 2>/dev/null'

section "9. BOOT / RECOVERY IMAGE HEADERS"
for part in recovery boot dtbo; do
  dev="/dev/block/by-name/$part"
  if [ "$(sh_ro "test -r $dev && echo yes" | tr -d '\r\n')" != "yes" ]; then
    printf '\n[%s] unreadable or missing (%s)\n' "$part" "$dev"
    continue
  fi
  printf '\n[%s] %s\n' "$part" "$dev"
  tmp="$(mktemp)"; TMPFILES+=("$tmp")
  if ! run_adb exec-out "dd if=$dev bs=4096 count=1 2>/dev/null" >"$tmp" 2>/dev/null; then
    printf '  header: read failed\n'
    continue
  fi
  magic="$(head -c 8 "$tmp" | tr -d '\0')"
  magic_hex="$(head -c 8 "$tmp" | od -An -tx1 | tr -d ' \n')"
  if [ "$magic" = "ANDROID!" ]; then
    printf '  magic=%s\n' "$magic"
    printf '  kernel_size=%s ramdisk_size=%s second_size=%s page_size=%s header_version=%s os_version_raw=0x%08x\n' \
      "$(u32le "$tmp" 8)" "$(u32le "$tmp" 16)" "$(u32le "$tmp" 24)" "$(u32le "$tmp" 36)" "$(u32le "$tmp" 40)" "$(u32le "$tmp" 44)"
    printf '  kernel_addr=0x%x ramdisk_addr=0x%x tags_addr=0x%x\n' \
      "$(u32le "$tmp" 12)" "$(u32le "$tmp" 20)" "$(u32le "$tmp" 32)"
    printf '  header_size=%s recovery_dtbo_size=%s recovery_dtbo_offset=%s dtb_size=%s dtb_addr=0x%x\n' \
      "$(u32le "$tmp" 1644)" "$(u32le "$tmp" 1632)" "$(u64le "$tmp" 1636)" "$(u32le "$tmp" 1664)" "$(u64le "$tmp" 1668)"
    cmd="$(dd if="$tmp" bs=1 skip=64 count=512 2>/dev/null | tr '\0' '\n' | head -n 1)"
    printf '  cmdline=%s\n' "${cmd:-<empty>}"
  elif [ "$part" = "dtbo" ]; then
    printf '  magic_hex=%s (not an Android boot image)\n' "$magic_hex"
    printf '  dtbo header (first 64 bytes):\n'
    od -An -tx1 -N64 "$tmp" 2>/dev/null | sed 's/^/    /'
  fi
  rm -f "$tmp"

  # AVB footer: last 64 bytes of the partition. AVB integers are big-endian.
  link="$(sh_ro "readlink -f $dev" | tr -d '\r\n')"
  blk="$(basename "${link:-none}")"
  sectors="$(sh_ro "cat /sys/class/block/$blk/size 2>/dev/null" | tr -d '\r\n')"
  if [ -n "$sectors" ] && [ "$sectors" -gt 128 ] 2>/dev/null; then
    foot="$(run_adb exec-out "dd if=$dev bs=512 skip=$((sectors-1)) count=1 2>/dev/null" 2>/dev/null | tail -c 64 | od -An -tx1 | tr -d ' \n')"
    if [ "${foot:0:8}" = "41564266" ]; then
      major=$((16#${foot:8:8}))
      minor=$((16#${foot:16:8}))
      orig=$(be64 "${foot:24:16}")
      voff=$(be64 "${foot:40:16}")
      vsize=$(be64 "${foot:56:16}")
      printf '  avb_footer=AVBf v%s.%s original_image=%s bytes (%.2f MiB) vbmeta_offset=%s vbmeta_size=%s bytes (%.0f KiB)\n' \
        "$major" "$minor" "$orig" "$(awk -v n="$orig" 'BEGIN{printf "%.2f", n/1048576}')" "$voff" "$vsize" "$(awk -v n="$vsize" 'BEGIN{printf "%.0f", n/1024}')"
    else
      printf '  avb_footer=none (last64=%s)\n' "${foot:0:16}"
    fi
  fi
done

section "10. KEY FACTS SUMMARY"
soc_id="$(sh_ro 'cat /sys/devices/soc0/soc_id 2>/dev/null' | tr -d '\r\n')"
machine="$(sh_ro 'cat /sys/devices/soc0/machine 2>/dev/null' | tr -d '\r\n')"
gpu="$(sh_ro 'cat /sys/class/kgsl/kgsl-3d0/gpu_model 2>/dev/null' | tr -d '\r\n')"
chip_name="$(sh_ro 'cat /sys/devices/soc0/chip_name 2>/dev/null' | tr -d '\r\n')"
hw_platform="$(sh_ro 'cat /sys/devices/soc0/hw_platform 2>/dev/null' | tr -d '\r\n')"
mode="$(sh_ro 'cat /sys/class/drm/card0-DSI-1/modes 2>/dev/null' | head -n1 | tr -d '\r\n')"
touch_name="$(sh_ro 'awk -F\" "/^N: Name=/{n=\$2} /^H: Handlers=/{if (\$0 ~ /(^| )event2( |$)/) print n}" /proc/bus/input/devices 2>/dev/null | head -n1' | tr -d '\r\n')"
gles="$(sh_ro 'dumpsys SurfaceFlinger 2>/dev/null | grep -m1 "^GLES:"' | tr -d '\r\n')"
kv "SOC_ID" "${soc_id:-NA}"
kv "SOC_MACHINE" "${machine:-NA}"
kv "SOC_CHIP_NAME" "${chip_name:-NA}"
kv "SOC_HW_PLATFORM" "${hw_platform:-NA}"
kv "GPU_MODEL" "${gpu:-NA}"
kv "DSI_MODE" "${mode:-NA}"
kv "TOUCH_EVENT2_NAME" "${touch_name:-NA}"
kv "SURFACEFLINGER_GLES" "${gles:-NA}"
printf '\nNo device writes were performed by this script.\n'
