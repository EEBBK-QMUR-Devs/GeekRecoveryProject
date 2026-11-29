#!/usr/bin/env python3
"""Pack an Android boot image v2 using a stock header as template.
Usage: mkbootimg_grp.py --template header.bin --kernel K --ramdisk R \
  --recovery-dtbo D --output out.img
"""
import argparse, pathlib, struct, math, hashlib

def page_align(n, page):
    return (n + page - 1) // page * page

ap = argparse.ArgumentParser()
ap.add_argument('--template', required=True)
ap.add_argument('--kernel', required=True)
ap.add_argument('--ramdisk', required=True)
ap.add_argument('--recovery-dtbo', required=True)
ap.add_argument('--dtb', required=True)
ap.add_argument('--output', required=True)
args = ap.parse_args()

hdr = bytearray(pathlib.Path(args.template).read_bytes())
if len(hdr) < 1660 or hdr[:8] != b'ANDROID!':
    raise SystemExit('template is not an Android boot image header')
page = struct.unpack_from('<I', hdr, 36)[0]
kernel = pathlib.Path(args.kernel).read_bytes()
ramdisk = pathlib.Path(args.ramdisk).read_bytes()
dtbo = pathlib.Path(args.recovery_dtbo).read_bytes()
dtb = pathlib.Path(args.dtb).read_bytes()

struct.pack_into('<I', hdr, 8, len(kernel))
struct.pack_into('<I', hdr, 16, len(ramdisk))
struct.pack_into('<I', hdr, 24, 0)  # second_size
struct.pack_into('<I', hdr, 1632, len(dtbo))  # recovery_dtbo_size
# recovery_dtbo_offset is filled after layout below
struct.pack_into('<I', hdr, 1644, 1660)  # header_size
struct.pack_into('<I', hdr, 1648, len(dtb))  # dtb_size
# preserve stock dtb_addr at 1652

header_padded = page_align(len(hdr), page)
kernel_padded = page_align(len(kernel), page)
ramdisk_padded = page_align(len(ramdisk), page)
dtbo_offset = header_padded + kernel_padded + ramdisk_padded
struct.pack_into('<Q', hdr, 1636, dtbo_offset)

# Android boot image v2 id: SHA1(kernel, ramdisk, second, recovery_dtbo, dtb)
# each component followed by its 32-bit size, padded to 32 bytes.
sha = hashlib.sha1()
for part in (kernel, ramdisk, b'', dtbo, dtb):
    sha.update(part)
    sha.update(struct.pack('<I', len(part)))
hdr[576:608] = sha.digest() + b'\0' * (32 - len(sha.digest()))

out = bytearray()
out += hdr
out += b'\0' * (header_padded - len(hdr))
out += kernel
out += b'\0' * (kernel_padded - len(kernel))
out += ramdisk
out += b'\0' * (ramdisk_padded - len(ramdisk))
out += dtbo
out += b'\0' * (page_align(len(out), page) - len(out))
out += dtb
out += b'\0' * (page_align(len(out), page) - len(out))
pathlib.Path(args.output).write_bytes(out)
print(f'wrote {args.output}: kernel={len(kernel)} ramdisk={len(ramdisk)} dtbo={len(dtbo)} dtb={len(dtb)} offset={dtbo_offset} total={len(out)}')
