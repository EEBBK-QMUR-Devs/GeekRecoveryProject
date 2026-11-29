#!/usr/bin/env bash
# Install the current GRP binary as a TWRP-side payload (no partition write).
# Safe for low battery: only pushes files to /data/local/tmp and prints launch steps.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SERIAL="${ANDROID_SERIAL:-56b28a8c}"
DEST="/data/local/tmp/grp"
BIN="${1:-$ROOT/build/recovery/platform/android/grp-recovery}"

[ -f "$BIN" ] || { echo "missing $BIN" >&2; exit 1; }
adb -s "$SERIAL" shell "mkdir -p '$DEST'"
adb -s "$SERIAL" push "$BIN" "$DEST/grp-recovery"
adb -s "$SERIAL" push "$ROOT/install/start-grp.sh" "$DEST/start-grp.sh"
adb -s "$SERIAL" push "$ROOT/install/restore-twrp.sh" "$DEST/restore-twrp.sh"
adb -s "$SERIAL" shell "chmod 755 '$DEST/grp-recovery' '$DEST/start-grp.sh' '$DEST/restore-twrp.sh'"
echo "Installed to $DEST"
echo "Launch:  adb shell sh $DEST/start-grp.sh"
echo "Restore: adb shell sh $DEST/restore-twrp.sh   (or reboot)"
