# Device probe — EEBBK S6 / SM7150P (`tdgsi_arm64_ab`)

Read-only hardware probe of the connected Android device.

| Item | Value |
|---|---|
| Probe date | 2026-11-27 (Asia/Shanghai) |
| Serial | `56b28a8c` |
| adb shell | `uid=0(root)` (no `adb root`/adbd restart was performed) |
| Device state | `device`, booted Android; GSI system, vendor Android 11 |
| Probe script | `tools/device-probe.sh --serial 56b28a8c` |
| Script result | exit `0`, 762 lines, empty stderr |
| Hardware changes | none: no flash, no remount, no `setprop`, no reboot, no `stop/start`, SurfaceFlinger left running |
| EGL test | headless pbuffer context **OK**; full display/scanout test not attempted (see §6) |

> **Bottom line:** the hardware is **Qualcomm SM7150P / SDMMAGPIEP with Adreno 618**, not SM6150. The `sm6150` strings are vendor package/DTB naming and must not be used to select the SoC, GPU, or kernel configuration.

---

## 1. Identity and the `sm6150` trap

### 1.1 Exact observed identity

| Fact | Observed value | Source | Confidence |
|---|---|---|---|
| SoC ID | `366` | `/sys/devices/soc0/soc_id` | high |
| Machine | `SDMMAGPIEP` | `/sys/devices/soc0/machine` | high |
| Chip name | `SM7150P` | `/sys/devices/soc0/chip_name` | high |
| SoC family / vendor | `Snapdragon` / `Qualcomm` | `/sys/devices/soc0/family`, `vendor` | high |
| SoC revision | `1.0` | `/sys/devices/soc0/revision` | high |
| HW platform | `IDP` | `/sys/devices/soc0/hw_platform` | high |
| GPU | `Adreno618v1` | `/sys/class/kgsl/kgsl-3d0/gpu_model` | high |
| CPU | 8× ARMv8: 2× 2,208,000 kHz + 6× 1,804,800 kHz | `/proc/cpuinfo`, cpufreq | high |
| Vendor brand / model | `EEBBK` / `S6` | `ro.product.vendor.brand`, `ro.product.vendor.model` | medium (vendor strings) |
| Vendor build | Android 11, `EEBBK/sm6150/sm6150:11/RKQ1.201112.002/cp11111434:user/release-keys` | `ro.vendor.build.fingerprint` | high |
| System build | LineageOS 13 GSI, `google/lineage_arm64_bvN/tdgsi_arm64_ab:13/TQ3A.230901.001/...:userdebug/test-keys` | `ro.build.fingerprint` | high |
| Vendor VNDK | `30` | `ro.vndk.version` | high |
| Product VNDK | `33` | `ro.product.vndk.version` | high |
| First API level | `30` | `ro.product.first_api_level` | high |
| Verified boot | `orange`, flash locked `0` | `ro.boot.verifiedbootstate`, `ro.boot.flash.locked` | high |
| SELinux | `permissive` | boot cmdline / `ro.boot.selinux` | high |

`SM7150P` is the Snapdragon 730G-class part (2.2 GHz prime cores, Adreno 618). The `SM6150`/`SDMMAGPIE` platform is a different SoC (Snapdragon 675, Adreno 612). The evidence for SM7150P is independent and mutually consistent:

- `soc_id=366`, `machine=SDMMAGPIEP`, `chip_name=SM7150P`;
- `gpu_model=Adreno618v1`, with the Adreno 618 firmware `a618_gmu.bin`;
- 2× 2.208 GHz + 6× 1.8048 GHz CPU topology;
- GPU frequency table up to 700 MHz.

### 1.2 Misleading values

| Observed string | Why it is misleading | What to use instead |
|---|---|---|
| `ro.board.platform=sm6150`, `ro.product.board=sm6150` | Vendor package/platform name inherited from the SM6150 family; wrong for this SoC | `soc_id`/`machine`/`chip_name` sysfs, `gpu_model` |
| `ro.product.vendor.device=sm6150`, `ro.product.vendor.name=sm6150` | Vendor partition naming, not the real SoC | `chip_name=SM7150P` |
| `ro.product.device=tdgsi_arm64_ab`, `ro.product.model=TrebleDroid vanilla` | GSI overlay identity | vendor strings + sysfs for hardware |
| `ro.vendor.build.fingerprint=EEBBK/sm6150/...` | Vendor image is built under the sm6150 package name | sysfs SoC/GPU facts |
| `msm_drm.dsi_display0=dsi_dual_sharp_wqhd_video_display` | Says “dual Sharp WQHD”, but the active panel is single-DSI 1600×2176@60; stale/generic board string | DRM `DSI-1` mode + SurfaceFlinger display info |
| EDID `PNP=QCM`, product `1`, week 27/2006, descriptor `Dual Sharp wq...` | Synthetic/placeholder EDID, not a real monitor identity | DRM mode and panel timings actually in use |
| `gralloc.sm6150.so`, `ro.gfx.driver.1=com.qualcomm.qti.gpudrivers.sm6150.api30` | Vendor blob package names | GPU model/firmware |
| TWRP `ro.product.vendor.name=twrp_sm6150` | Recovery build target named for the sm6150 family | partition/header facts |
| `ro.crypto.state=unsupported` | GSI/vendor fstab interaction result; not proof that `/data` is encrypted or unencrypted | fstab entries + metadata mount + keymaster service, with a future read-only decrypt test |
| `state ON` in `dumpsys display` vs `mWakefulness=Dozing` | Display power state was mid-transition/dozing during probe | re-check immediately before any display test; do not wake the device just to probe |

---

## 2. Display / DRM

### 2.1 Exact display facts

| Fact | Value |
|---|---|
| DRM card | `/dev/dri/card0`; render node `/dev/dri/renderD128` |
| Connectors | `card0-DP-1` disconnected; `card0-DSI-1` **connected**; `card0-Virtual-1` connected |
| DSI sysfs mode string | `1600x2176x60x245222` (`/sys/class/drm/card0-DSI-1/modes`) |
| SurfaceFlinger active mode | display 0, mode id 0: `1600x2176`, `60.00 Hz`, dpi `276.46 × 280.56` |
| Android display mode | `1600×2176`, `60.000004 fps`, only mode (`alternativeRefreshRates=[]`) |
| Density | `320` (2.0); `wm density` = 320 |
| Physical size | `1600×2176`; `wm size` reports the same (no override) |
| Rotation | `0`; `installOrientation=ROTATION_0` |
| Color modes | `0, 7, 9` |
| HDR capabilities | types `[2, 3, 4]` = HDR10 / HLG / HDR10+, max/avg 500 nits, min 0 |
| Display state at probe | `state ON, committedState ON`; power `mWakefulness=Dozing`; panel backlight `55/255`, legacy backlight `4095/4095` |
| Touch association | `touch INTERNAL`, `FLAG_SECURE`, `FLAG_SUPPORTS_PROTECTED_BUFFERS` |

The panel is a single `DSI-1` connector at 1600×2176 and 60 Hz. There is no alternate refresh mode and no rotation applied by the framework. The odd `...x245222` suffix in the sysfs mode string was not interpreted; the authoritative timing is the DRM/SurfaceFlinger mode above.

### 2.2 EDID

`/sys/class/drm/card0-DSI-1/edid` is 128 bytes:

```text
00 ff ff ff ff ff ff 00 44 6d 01 00 01 00 00 00
1b 10 01 03 80 50 2d 78 ...
...
00 44 75 61 6c 20 53 68 61 72 70 20 77 71 00 33
```

It reports PNP ID `QCM` (Qualcomm), product `1`, manufacture week 27/2006, and a descriptor containing `Dual Sharp wq`. This is a synthetic/placeholder EDID from the panel driver; **do not** derive panel identity, physical size, or supported modes from it. Use the DRM mode and the Android display info.

### 2.3 What was not tested

No modeset, no page-flip, no DRM master acquisition, and no SurfaceFlinger stop. The display was dozing and the battery was at 12%; the probe deliberately did not wake or stress it. GRP’s DRM/KMS scanout path remains to be tested in the GRP compositor.

---

## 3. Input

`/proc/bus/input/devices` and `getevent -pl`:

| Event node | Name | Handlers | Role / keys |
|---|---|---|---|
| `/dev/input/event0` | `qpnp_pon` | `kbd event0` | `KEY_POWER`, `KEY_VOLUMEDOWN` |
| `/dev/input/event1` | `h110-vib-input` | `event1` | vibration input; key codes `0x27b`–`0x286` |
| `/dev/input/event2` | `fts_ts` | `kgsl event2` | **touchscreen**, FocalTech; `INPUT_PROP_DIRECT` |
| `/dev/input/event3` | `m1120_up` | `event3` | virtual ABS device, `ABS_X` −32768..32767 |
| `/dev/input/event4` | `m1120_down` | `event4` | virtual ABS device, `ABS_X` −32768..32767 |
| `/dev/input/event5` | `gpio-keys` | `kbd event5` | `KEY_VOLUMEUP` |
| `/dev/input/event6` | `wakeup_input_device` | `kbd event6` | `KEY_WAKEUP` |
| `/dev/input/event7` | `sm6150-wcd9375-snd-card Headset Jack` | `event7` | headset/mic/lineout switches |
| `/dev/input/event8` | `sm6150-wcd9375-snd-card Button Jack` | `kbd event8` | volume/media/voice-command buttons |

Touch details from `getevent -pl`:

```text
ABS_MT_SLOT          : min 0, max 9          (10 slots)
ABS_MT_TOUCH_MAJOR   : min 0, max 255
ABS_MT_POSITION_X    : min 0, max 1599
ABS_MT_POSITION_Y    : min 0, max 2175
ABS_MT_TRACKING_ID   : min 0, max 65535
input props          : INPUT_PROP_DIRECT
```

The touch range exactly matches the 1600×2176 panel in portrait, so `touch_transform = "none"`, `touch_max_x = 1600`, `touch_max_y = 2176`.

**Key mapping caveat:** `qpnp_pon` (event0) owns power and volume-down; `gpio-keys` (event5) owns volume-up. A single `keyboard_device = "/dev/input/event0"` covers power/volume-down but **not** volume-up. GRP’s input layer must scan all `/dev/input/event*` nodes or explicitly add event5 for volume-up. No physical keyboard was found.

---

## 4. GPU, firmware, and EGL/GLES

### 4.1 KGSL

| Fact | Value |
|---|---|
| GPU model | `Adreno618v1` |
| Available frequencies | `180, 267, 355, 430, 565, 650, 700 MHz` |
| `clock_mhz` / `max_clock_mhz` / `min_clock_mhz` | `180` / `700` / `180` |
| `default_pwrlevel` / `max` / `min` | `6` / `0` / `6` |
| `idle_timer` | `80` |
| `gpu_busy_percentage` at probe | `0 %` |
| `gpubusy` | `0` |
| devfreq governor | `msm-adreno-tz` |
| devfreq `cur_freq` / `target_freq` / `min_freq` / `max_freq` | all `700000000` at sample time |
| devfreq available governors | includes `msm-adreno-tz`, `msm-adreno-tz`, `performance`, `powersave`, `simple_ondemand`, `userspace`, etc. |

There is an inconsistency in the sampled state: devfreq reports `min_freq = max_freq = 700 MHz` while `clock_mhz = 180`. This may be a vendor boost/`force_clk_on` quirk or a stale devfreq constraint. Record it, but do not assume the GPU is fixed at 700 MHz or that power management is sane; re-sample under idle/load before setting thermal policy.

### 4.2 Firmware

| File | Size | SHA-256 |
|---|---:|---|
| `/vendor/firmware/a618_gmu.bin` | 32,768 B | `9ef10b2b179054fb57af25008e29feb24300c2eaaeabf907bd741786bbacbf2e` |
| `/vendor/firmware/a615_zap.elf` | 14,272 B | `1aa2e5e8de182530be9a0b62cd2033fcb8b63515d04cb1f72259eb6fe5ab67ba` |

The firmware directory also contains `a612_*`, `a630_*`, and `a640_*` files, which are multi-platform leftovers and are not used by this GPU. The Adreno 618 pair is `a618_gmu.bin` + the shared `a615_zap.*` secure-boot shader.

### 4.3 Libraries and properties

| Path | Size |
|---|---:|
| `/vendor/lib64/egl/libEGL_adreno.so` | 39,864 B |
| `/vendor/lib64/egl/libGLESv1_CM_adreno.so` | 233,824 B |
| `/vendor/lib64/egl/libGLESv2_adreno.so` | 4,129,640 B |
| `/vendor/lib64/egl/eglSubDriverAndroid.so` | 71,744 B |
| `/vendor/lib64/egl/libq3dtools_adreno.so` | 239,856 B |
| `/vendor/lib64/egl/libq3dtools_esx.so` | 1,518,360 B |
| `/vendor/lib64/hw/vulkan.adreno.so` | 1,885,856 B |
| `/vendor/lib64/hw/gralloc.sm6150.so` | 42,424 B |
| `/vendor/lib64/libgralloc.qti.so` | 28,752 B |

`ro.hardware.egl=adreno`, `ro.hardware.vulkan=adreno`, `ro.opengles.version=196610` (`0x30002`, OpenGL ES 3.2). No `libgbm*` was found in `/vendor/lib64`; the Adreno EGL stack here is the Android META-EGL/gralloc stack, not a generic Mesa/GBM stack.

### 4.4 Standalone EGL context test — **OK**

A throwaway ARM64 binary was built with the host NDK (`r27c`, `aarch64-linux-android30-clang`, 11,376 B), pushed to `/data/local/tmp/grp_egl_probe`, run as root, then deleted. It created a 64×64 pbuffer, a GLES 3 context, an RGBA8 renderbuffer FBO, cleared it to `(1.0, 0.5, 0.25, 1.0)`, and read the pixel back.

Key output (full run log kept outside the repo):

```text
EGL_VENDOR=Android
EGL_VERSION=1.5 Android META-EGL
EGL_CLIENT_APIS=OpenGL_ES
EGL_CONFIG_COUNT=1
GL_VENDOR=Qualcomm
GL_RENDERER=Adreno (TM) 618
GL_VERSION=OpenGL ES 3.2 V@0502.0 (GIT@bf62c0f, Icd6dafdcc2, 1607551606) (Date:12/09/20)
GL_SHADING_LANGUAGE_VERSION=OpenGL ES GLSL ES 3.20
GL_MAX_TEXTURE_SIZE=16384
GL_MAX_RENDERBUFFER_SIZE=16384
GL_MAX_VIEWPORT_DIM0=16384
GL_NUM_EXTENSIONS=98
FBO_STATUS=0x8cd5 (complete=0x8cd5)
READPIXEL=255,128,64,255
GL_ERROR=0x0
RESULT=OK
```

The EGL extension list includes `EGL_KHR_surfaceless_context`, `EGL_KHR_no_config_context`, `EGL_ANDROID_image_native_buffer`, `EGL_EXT_yuv_surface`, `EGL_KHR_gl_colorspace`, `EGL_EXT_protected_content`, `EGL_ANDROID_native_fence_sync`, `EGL_KHR_fence_sync`, and the usual Adreno/QCOM set.

Binary SHA-256: `b4dbce17bac8ab0692cedf2340e250c5cad53b697d97b96664b3c7e4ad5ba78c`.

**What this proves:** the vendor EGL/GLES loader, Adreno userspace driver, KGSL, and GPU firmware work for a headless pbuffer render on the running system, with SurfaceFlinger still alive.

**What it does not prove:** DRM/KMS scanout, GBM buffer allocation, native-window presentation, or composition without SurfaceFlinger. That test requires a GRP compositor that can become DRM master; stopping SurfaceFlinger is forbidden in this task, and no GRP binary exists yet. This is the exact blocker, not a driver failure.

---

## 5. Storage, partitions, boot and recovery

### 5.1 Partition layout

The device is **A-only**: `ro.boot.slot_suffix` is empty, there are no `_a`/`_b` partitions, and there is a single `recovery` partition. Dynamic partitions are enabled (`ro.boot.dynamic_partitions=true`) with a 6 GiB `super`.

| Partition | Device | Size | Notes |
|---|---|---:|---|
| `recovery` | `/dev/block/sda8` | **96 MiB** (196,608 sectors) | TWRP image; no `recoverybak` |
| `boot` | `/dev/block/sde11` | **64 MiB** (131,072 sectors) | Android boot image v2; `bootbak` exists at `sde30` |
| `bootbak` | `/dev/block/sde30` | 64 MiB | backup copy |
| `dtbo` | `/dev/block/sde17` | 24 MiB (49,152 sectors) | 9-entry DTBO table; `dtbobak` at `sde36` |
| `vbmeta` | `/dev/block/sde16` | 64 KiB (128 sectors) | `vbmetabak` at `sde35` |
| `vbmeta_system` | `/dev/block/sda9` | 64 KiB | backup at `sda10` |
| `super` | `/dev/block/sda6` | 6,144 MiB | logical `system`, `system_ext`, `vendor`, `product` |
| `metadata` | `/dev/block/sda11` | 16 MiB | ext4, mounted at `/metadata` |
| `userdata` | `/dev/block/sda12` | 111,109 MiB (~108.5 GiB) | f2fs, mounted at `/data`; 60 GiB used at probe |
| `misc` | `/dev/block/sda3` | 1 MiB | bootloader control block |
| `persist` | `/dev/block/sda2` | 32 MiB | ext4, mounted at `/persist` and `/mnt/vendor/persist` |
| `cache` | `/dev/block/sda7` | 256 MiB | ext4, mounted at `/cache` |
| `sde` LUN | `/dev/block/sde` | 4,096 MiB | firmware/boot/dtbo/vbmeta LUN |
| `sda` LUN | `/dev/block/sda` | 117,656 MiB | main userdata/system LUN |

The logical partitions currently map to `/dev/block/dm-0` (`system`), `dm-1` (`system_ext`), `dm-2` (`product`), `dm-3` (`vendor`). `/vendor` is mounted read-only ext4; `/data` is read-write f2fs; `/metadata` is read-write ext4.

### 5.2 Recovery image — stock is TWRP

The recovery partition is **not** an AOSP recovery. Its ramdisk `prop.default` identifies:

```text
ro.product.system.name=twrp_sm6150
ro.build.display.id=twrp_sm6150-eng 16.1.0 RQ1A.210205.004 eng.runner.20230829.122839 test-keys
ro.vendor.build.fingerprint=EEBBK/twrp_sm6150/sm6150:16.1.0/RQ1A.210205.004/runner08291223:eng/test-keys
ro.vendor.build.date=Tue Aug 29 12:23:21 UTC 2023
```

The ramdisk is a gzip cpio with 3,496 entries. Its `system/etc/recovery.fstab` is the non-A/B variant and declares:

```text
system      /system      ext4  ... logical,first_stage_mount
system_ext  /system_ext  ext4  ... logical,first_stage_mount
vendor      /vendor      ext4  ... logical,first_stage_mount
product     /product     ext4  ... logical,first_stage_mount
/dev/block/bootdevice/by-name/cache     /cache     ext4  ...
/dev/block/bootdevice/by-name/userdata  /data      f2fs  ...
#/dev/block/mmcblk1p1                   /sdcard    vfat  ...
/dev/block/bootdevice/by-name/boot      /boot      emmc  defaults
/dev/block/bootdevice/by-name/recovery  /recovery  emmc  defaults
/dev/block/bootdevice/by-name/misc      /misc      emmc  defaults
```

This is a working TWRP installation. Replacing it with GRP loses the TWRP UI unless the stock image is backed up first. The image is ~40 MiB in a 96 MiB partition, so there is room, but there is **no recovery backup partition**.

### 5.3 Boot/recovery image headers

Both are Android boot image **header v2** (not `vendor_boot`, not `init_boot`, not GKI). Both use 4 KiB pages, kernel load address `0x8000`, ramdisk load address `0x01000000`, tags address `0x100`, `header_size=1660`.

| Field | `recovery` (`sda8`) | `boot` (`sde11`) |
|---|---:|---:|
| Magic | `ANDROID!` | `ANDROID!` |
| Header version | 2 | 2 |
| Page size | 4,096 | 4,096 |
| Kernel size | 14,898,428 B (14.21 MiB) | 14,898,375 B (14.20 MiB) |
| Ramdisk size | 15,760,274 B (15.03 MiB) | 883,450 B (0.84 MiB) |
| Second size | 0 | 0 |
| Recovery DTBO size | **8,388,608 B (8 MiB)** | 0 |
| Recovery DTBO offset | 30,666,752 | 0 |
| DTB size / address | 0 / 0 | 0 / 0 |
| `os_version` raw | `0x1600063c` | `0x1600014a` |
| AVB footer | `AVBf` v1.0 | `AVBf` v1.0 |
| AVB original image size | **40,030,208 B (38.18 MiB)** | **16,764,928 B (15.99 MiB)** |
| AVB vbmeta size | 1,664 B | 896 B |
| AVB vbmeta offset | 40,030,208 | 16,764,928 |

The kernel sizes differ by 53 bytes; **do not assume the two kernels are byte-identical** without hashing. The recovery image additionally carries an 8 MiB `recovery_dtbo` blob at offset 30,666,752; this is essential for TWRP’s panel/touch behavior and must be preserved when repacking recovery.

Recovery cmdline (exact):

```text
console=ttyMSM0,921600n8 androidboot.hardware=qcom androidboot.console=ttyMSM0
androidboot.memcg=1 lpm_levels.sleep_disabled=1 video=vfb:640x400,bpp=32,memsize=3072000
msm_rtb.filter=0x237 service_locator.enable=1 swiotlb=1
androidboot.usbcontroller=a600000.dwc3 earlycon=msm_geni_serial,0x880000
loop.max_part=7 buildvariant=eng
```

Boot cmdline (exact):

```text
console=ttyMSM0,921600n8 androidboot.hardware=qcom androidboot.console=ttyMSM0
androidboot.memcg=1 lpm_levels.sleep_disabled=1 video=vfb:640x400,bpp=32,memsize=3072000
msm_rtb.filter=0x237 service_locator.enable=1 swiotlb=1
androidboot.usbcontroller=a600000.dwc3 earlycon=msm_geni_serial,0x880000
loop.max_part=7 buildvariant=user androidboot.selinux=permissive
```

DTBO: 24 MiB partition, header magic/prefix `d7 b7 ab 1e 00 16 0d 64`, table header reports 9 entries, page size 4096. Current boot used `ro.boot.dtbo_idx=2` and `ro.boot.dtb_idx=8`. No AVB footer was found on the `dtbo` partition (last 64 bytes zero).

### 5.4 fstab and mounts

`ro.boot.fstab_suffix=default`, so the running system uses `/vendor/etc/fstab.default`, not `fstab.emmc`. Key entries:

| Mount | Source | Type | Notes |
|---|---|---|---|
| `/system` | logical `system` | ext4 | read-only, AVB `vbmeta_system` |
| `/system_ext` | logical `system_ext` | ext4 | read-only, logical |
| `/vendor` | logical `vendor` | ext4 | read-only, AVB |
| `/product` | logical `product` | ext4 | read-only, logical |
| `/data` | `/dev/block/sda12` | f2fs | rw; `reserve_root=32768,resgid=1065,fsync_mode=nobarrier` |
| `/metadata` | `/dev/block/sda11` | ext4 | rw, `check,formattable,first_stage_mount` |
| `/cache` | `/dev/block/sda7` | ext4 | rw |
| `/mnt/vendor/persist` | `/dev/block/sda2` | ext4 | rw |
| `/vendor/firmware_mnt` | `/dev/block/sde4` (`modem`) | vfat | ro |
| `/vendor/dsp` | `/dev/block/sde9` | ext4 | ro |
| `/vendor/bt_firmware` | `/dev/block/sde5` | vfat | ro |

`fstab.default` does **not** declare `fileencryption` or `metadata_encryption` on `userdata`. `fstab.emmc` does (`fileencryption=aes-256-xts:aes-256-cts:v2+emmc_optimized+wrappedkey_v0`, `metadata_encryption=aes-256-xts:wrappedkey_v0`). Because the boot suffix is `default`, the running system likely skipped FBE setup; see §6.

---

## 6. Crypto, keymaster, Wi-Fi

### 6.1 Crypto

| Fact | Value |
|---|---|
| `ro.crypto.state` | `unsupported` |
| `ro.crypto.type` | empty |
| `ro.crypto.volume.filenames_mode` | `aes-256-cts` |
| `ro.crypto.metadata_init_delete_all_keys.enabled` | `false` |
| `/metadata` | 16 MiB ext4, mounted rw |
| `/data` | f2fs, mounted rw, 60 GiB used |
| `ro.boot.keymaster` | `1` |
| Keymaster service | `vendor.keymaster-4-1` running (`init.svc.vendor.keymaster-4-1`) |
| Vendor manifest | `android.hardware.keymaster` HIDL `4.0` |
| `keystore2` | running |
| `ro.keymaster.xxx.vbmeta_state` | `unlocked` |
| `ro.keymaster.xxx.verifiedbootstate` | `orange` |

`ro.crypto.state=unsupported` plus the `fstab.default` choice is consistent with the current GSI boot not enabling FBE, even though the vendor `fstab.emmc` and the 16 MiB `metadata` partition are FBE-metadata-capable. Do **not** enable decryption in GRP based on the partition layout alone; a read-only decrypt test is still required. Also note that Android 13 GSI `keystore2` is talking to a vendor Android 11 keymaster 4.1 service, so the HAL version in the vendor manifest (4.0) and the running service name (4.1) disagree.

### 6.2 Wi-Fi

| Fact | Value |
|---|---|
| Interface | `wlan0` |
| Driver module | `wlan` (loaded, 6,856,704 B) |
| Driver version | `5.2.022.4Z` |
| Firmware version | `FW:3.2.2.0.739.0 HW:HW_VERSION=40090000.` |
| Firmware/config dir | `/vendor/firmware/wlan/qca_cld` |
| Config symlink | `WCNSS_qcom_cfg.ini -> /vendor/etc/wifi/WCNSS_qcom_cfg.ini` |
| MAC file | `wlan_mac.bin -> /mnt/vendor/persist/wlan_mac.bin` |
| Status property | `wlan.driver.status=ok` |

Wi-Fi is present and loaded but **not functionally tested** (no scan/connect performed). For GRP, vendor firmware/config paths are known; the driver is Qualcomm qcacld-class, not `bcmdhd`.

---

## 7. Recommended `grpdev.toml`

This is a conservative v0 based only on observed values. `codename` and button combos are provisional; comments mark what is unverified.

```toml
schema = 1

[device]
vendor = "eebbk"                 # ro.product.vendor.brand = EEBBK
codename = "s6"                  # provisional: vendor model S6; real marketing codename unknown
display_name = "EEBBK S6 (SM7150P)"
soc = "sm7150p"                  # /sys/devices/soc0/chip_name; NOT sm6150
arch = "arm64"
android_min = 13                 # running GSI: Android 13 / SDK 33
android_max = 13
tier = 3                         # experimental: no GRP image has booted yet

[boot]
method = "recovery_partition"    # A-only; dedicated 96 MiB recovery, no vendor_boot/init_boot
kernel = "prebuilt/kernel"       # extract from stock boot/recovery; 4.14.190-perf, header v2
dtb = ""                         # no dtb in boot header; device uses dtbo partition
modules_dir = "prebuilt/modules"
ramdisk_limit_mb = 64            # 96 MiB partition - 14.2 MiB kernel - 8 MiB recovery_dtbo - AVB margin
header_version = 2
cmdline_extra = ""               # stock boot adds androidboot.selinux=permissive; add only if required
bootconfig_extra = ""

[display]
backend = "drm"
drm_card = "/dev/dri/card0"
connector = "DSI-1"
resolution = [1600, 2176]
density = 320
rotation = 0
refresh_hz = 60
double_buffering = true
rgb565_fallback = true

[input]
touch_device = "/dev/input/event2"   # fts_ts, INPUT_PROP_DIRECT
touch_max_x = 1600
touch_max_y = 2176
touch_transform = "none"
keyboard_device = "/dev/input/event0" # qpnp_pon: power + volume-down
power_key = "KEY_POWER"
volume_up = "KEY_VOLUMEUP"           # NOTE: volume-up is on /dev/input/event5 (gpio-keys)
volume_down = "KEY_VOLUMEDOWN"

[storage]
fstab = "etc/recovery.fstab"
external_sd = "/dev/block/mmcblk1p1" # TODO: unverified; stock recovery.fstab has this commented out
usb_otg = true
dynamic_partitions = true
super_partition = "/dev/block/by-name/super"
default_read_only = true

[usb]
udc = "a600000.dwc3"
gadget = ["adb", "mtp", "rndis"]
mtp_name = "GRP S6"

[crypto]
mode = "none"                    # conservative: ro.crypto.state=unsupported on current GSI boot
hal = "keymaster_4_1"            # vendor.keymaster-4-1 is the running service
metadata_device = "/dev/block/by-name/metadata"
userdata_device = "/dev/block/by-name/userdata"

[network]
wifi = true
wifi_driver = "wlan"             # Qualcomm qcacld-class module
wifi_firmware = "/vendor/firmware/wlan/qca_cld"
wifi_nvram = "/vendor/etc/wifi/WCNSS_qcom_cfg.ini"
ethernet = false

[buttons]
recovery_combo = ["power", "volume_down"]  # TODO: verify without rebooting; not tested
safe_mode_combo = ["power", "volume_up"]

[thermal]
battery_min_percent = 15
temp_limit_c = 45

[quirks]
needs_delay_ms = 300
fbdev_blank_fix = false
usb_reinit_on_boot = true
```

Additional comments that do not fit the schema:

- **`recovery_dtbo` is mandatory.** Stock recovery contains an 8 MiB recovery DTBO at offset 30,666,752. If GRP repacks recovery, preserve that blob and its header fields; dropping it may break panel/touch in recovery.
- **AVB.** Stock recovery/boot carry `AVBf` v1.0 footers (`vbmeta` 1,664 B / 896 B). A repacked recovery must either be signed with a key the bootloader accepts or run with verification disabled; the bootloader is already `orange`/unlocked, but do not assume any signature will work.
- **Do not use `sm6150` to select the kernel/GPU.** Use `sm7150p`/`SM7150P` and Adreno 618 paths. The vendor blobs happen to be packaged under `sm6150`.
- **`ramdisk_limit_mb=64` is a planning limit**, not a measured maximum. The actual free space depends on the final kernel, recovery DTBO size, AVB, and padding; verify with the packer before flashing.
- **Volume-up is not on event0.** If GRP’s input layer only opens `keyboard_device`, volume-up will not work in recovery.

---

## 8. Risks and unknowns

1. **Hard constraint respected, but recovery remains risky.** No system/boot/recovery write or flash was performed. Recovery is a single 96 MiB partition with no `recoverybak`; a bad repack can lose TWRP/recovery, although the untouched `boot` partition still boots Android. Back up the full recovery image externally before any future flash.
2. **Recovery is TWRP, not AOSP recovery.** The stock recovery is a TWRP build; GRP will replace its UI/init. Any recovery bring-up must account for TWRP’s 8 MiB recovery DTBO and its non-A/B `recovery.fstab`.
3. **No DRM scanout proof.** EGL pbuffer rendering works, but DRM/KMS page-flip, GBM allocation, and composition without SurfaceFlinger are untested. The blocker is architectural: no GRP compositor/DRM master yet, and stopping SurfaceFlinger was forbidden.
4. **Panel identity is uncertain.** The cmdline says “dual Sharp WQHD”, the EDID is synthetic, and the active mode is 1600×2176@60. Only one mode is exposed. HDR10/HLG/HDR10+ and 500 nits are Android-reported, not independently verified.
5. **Display was dozing, battery 12%.** Probe values were sampled with `mWakefulness=Dozing` and panel backlight 55/255. Re-check display state before any future display test; do not assume the panel is awake.
6. **GPU power state looks inconsistent.** devfreq reported min=max=700 MHz while `clock_mhz=180`; verify with a controlled load/idle test before tuning thermal or power policy.
7. **Crypto/decryption is unresolved.** `ro.crypto.state=unsupported`, boot uses `fstab.default` (no FBE flags), but `metadata` + `fstab.emmc` show FBE-metadata capability. Do not promise `/data` decryption in GRP until a read-only test succeeds.
8. **Volume-up/input mapping.** event0 has power/volume-down; volume-up is event5. The `m1120_up/down` virtual devices are not understood and were not tested.
9. **SD card path is unverified.** `fstab.default` declares `sdcard1` via `sdhci`/`ufshc_card`, but no card was inserted/tested; stock `recovery.fstab` comments out `/dev/block/mmcblk1p1`.
10. **Wi-Fi is loaded but untested.** Driver/firmware versions are recorded; no scan/connect was attempted.
11. **GSI/vendor mismatch.** Android 13 system + Android 11 vendor, vendor VNDK 30 vs product VNDK 33, vendor fingerprint says `sm6150`. This is expected for a GSI but complicates HAL compatibility.
12. **SELinux is permissive** in the boot cmdline. Do not treat that as a security feature; GRP should not depend on permissive mode long-term.

---

## 9. Reproduction

Run the probe (read-only, safe to repeat):

```bash
tools/device-probe.sh --serial 56b28a8c
```

The EGL test was a throwaway binary built outside the repo with NDK r27c:

```bash
# conceptual build; source was intentionally not added to the repository
$ANDROID_NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android30-clang \
  -O2 -o /tmp/grp_egl_probe /tmp/grp_egl_probe.c -lEGL -lGLESv2
adb -s 56b28a8c push /tmp/grp_egl_probe /data/local/tmp/grp_egl_probe
adb -s 56b28a8c shell 'chmod 755 /data/local/tmp/grp_egl_probe; /data/local/tmp/grp_egl_probe'
adb -s 56b28a8c shell 'rm -f /data/local/tmp/grp_egl_probe'
```

`/data/local/tmp` was the only device path touched, and the binary was removed after the run. No persistent device state was changed.

---

## 10. Next probes (all read-only unless explicitly approved)

1. **DRM/KMS scanout**: in the GRP bring-up environment, open `/dev/dri/card0`, become DRM master only when SurfaceFlinger is not the owner (i.e. in recovery/GRP, not now), and test a dumb-buffer/atomic modeset at 1600×2176@60.
2. **EGL + GBM**: check whether the Adreno EGL stack can import a DRM/GBM buffer; the absence of `libgbm*` in `/vendor/lib64` suggests GRP needs the Android gralloc path or a custom GBM shim.
3. **Touch**: verify 10-slot multitouch, coordinate transform, and gesture handling with event2; confirm event5 volume-up mapping.
4. **Crypto**: read-only test of `/metadata` and keymaster 4.1; determine whether `/data` is actually encrypted before enabling `fbe_metadata` in `grpdev.toml`.
5. **Recovery backup**: dump the full 96 MiB recovery and 64 MiB boot to host storage and verify SHA-256 before any future repack. Do not flash until a signed/verified image and rollback plan exist.
6. **Wi-Fi/SD**: insert a card and test wlan0 scan/connect; record firmware/NVRAM behavior for GRP.
