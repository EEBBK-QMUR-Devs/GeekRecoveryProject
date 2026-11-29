#!/usr/bin/env bash
# Build a boot-image-v2 recovery prototype with stock kernel/DTB and GRP userspace.
# The dtbo section is stripped of its inner AVB footer before the whole image is
# signed, otherwise avbtool mistakes that inner footer for the image footer.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

BIN="${GRP_BIN:-build/recovery/platform/android/grp-recovery}"
KEY="${GRP_AVB_KEY:-/tmp/grp-testkey.pem}"
OUT="${GRP_OUT:-out/grp-sm7150-recovery-p0-signed.img}"
PART_SIZE="${GRP_PART_SIZE:-100663296}"
WORK="${GRP_WORK:-/tmp/grp-p0}"

[ -f "$BIN" ] || { echo "missing $BIN" >&2; exit 1; }
[ -f "$KEY" ] || { echo "missing AVB key $KEY (generate: openssl genrsa -out $KEY 2048)" >&2; exit 1; }
mkdir -p "$WORK/ramdisk"

# 1. Refresh GRP binary in the TWRP ramdisk tree.
cp "$BIN" artifacts/recovery/ramdisk-p0/system/bin/recovery
chmod 755 artifacts/recovery/ramdisk-p0/system/bin/recovery

# 2. Pack ramdisk with root ownership and no '.' entry.
cd artifacts/recovery/ramdisk-p0
find . -mindepth 1 -print | cpio -o -H newc -R 0:0 --reproducible --quiet | gzip -1 > "$WORK/ramdisk.cpio.gz"
cd "$ROOT"

# 3. Strip dtbo inner AVB footer and pad back to 8 MiB.
cp artifacts/recovery/extracted/recovery_dtbo "$WORK/dtbo.raw"
avbtool erase_footer --image "$WORK/dtbo.raw" >/dev/null
python3 - "$WORK/dtbo.raw" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
data = p.read_bytes()
size = 8 * 1024 * 1024
if len(data) > size:
    raise SystemExit('dtbo raw larger than 8 MiB')
p.write_bytes(data + b'\0' * (size - len(data)))
PY

# 4. Pack boot image v2 with stock DTB.
python3 tools/mkbootimg_grp.py \
  --template artifacts/recovery/extracted/header.bin \
  --kernel artifacts/recovery/extracted/kernel \
  --ramdisk "$WORK/ramdisk.cpio.gz" \
  --recovery-dtbo "$WORK/dtbo.raw" \
  --dtb artifacts/recovery/extracted/dtb \
  --output out/grp-sm7150-recovery-p0.img

# 5. Sign the whole image with the test key.
cp out/grp-sm7150-recovery-p0.img "$OUT"
avbtool add_hash_footer --image "$OUT" \
  --partition_size "$PART_SIZE" --partition_name recovery \
  --key "$KEY" --algorithm SHA256_RSA2048 \
  --prop com.android.build.recovery.fingerprint:grp-sm7150-test

echo "== unsigned =="
ls -l out/grp-sm7150-recovery-p0.img
echo "== signed =="
ls -l "$OUT"
avbtool info_image --image "$OUT" | head -12
sha256sum out/grp-sm7150-recovery-p0.img "$OUT"
