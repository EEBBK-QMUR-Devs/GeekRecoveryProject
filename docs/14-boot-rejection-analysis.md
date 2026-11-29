# 14 · recovery 镜像被 bootloader 退回 fastboot 的原因排查

设备：SM7150P / SDMMAGPIEP，A-only，recovery 96 MiB。  
现象：dd 写入 P0 镜像后，`adb reboot recovery` 进入 fastboot；Android 正常，恢复 stock recovery 后正常。

## 结论摘要

已定位到 **3 个镜像构造问题**，并已修复：

1. **缺 DTB**：stock recovery 头里 `dtb_size=971132`、`dtb_addr=0x1f00000`；早期 P0 镜像 `dtb_size=0`，dtb 完全没有打包。
2. **boot image id 未重算**：P0 直接沿用 stock header 的 `id`，但 kernel/ramdisk/dtbo/dtb 已变化。Android boot v2 的 `id` 是各组件数据 + 长度的 SHA-1；已按 stock 相同算法重算。
3. **dtbo 内层 AVB footer 导致签名截断**：`recovery_dtbo` 自身是一个 AVB 镜像，末尾带 `AVBf`。直接对整个 P0 运行 `avbtool add_hash_footer` 时，它把 dtbo 的内层 footer 当成整镜像 footer，按 `original_image_size=1,445,220` 截断，签名后的镜像实际已损坏。

修复后签名镜像：

```text
Original image size: 41,521,152
VBMeta offset:       41,521,152
VBMeta size:         1,408
Algorithm:           SHA256_RSA2048
```

## 证据

### 1. 头部对比

```text
stock recovery:
  kernel_size    14898428
  ramdisk_size   15760274
  header_version 2
  dtb_size       971132
  dtb_addr       0x1f00000
  recovery_dtbo  8388608 @ 0x1d3f000

早期 P0:
  kernel_size    14898428
  ramdisk_size   17250836
  header_version 2
  dtb_size       0
  dtb_addr       0
  recovery_dtbo  8388608 @ 0x1eab000
```

`unpack_bootimg` 可直接看到 `dtb size: 0`。bootloader 需要 DTB，缺 DTB 时会回退 fastboot。

### 2. id 校验

Android boot image v2 的 `id`：

```text
sha1(kernel + u32(len(kernel)) +
     ramdisk + u32(len(ramdisk)) +
     second + u32(len(second)) +
     recovery_dtbo + u32(len(recovery_dtbo)) +
     dtb + u32(len(dtb)))
```

stock 命中；修复前 P0 不命中。`tools/mkbootimg_grp.py` 现在会重算并写入 `id`。

### 3. AVB footer 嵌套

```text
stock recovery:
  0x1e9f000  AVB0
  0x253f000  AVBf   (dtbo 内层)
  0x262d000  AVB0   (整镜像)
  0x6000000  AVBf   (整镜像 footer)

早期 P0:
  0x200c000  AVB0
  0x26ab000  AVBf   (dtbo 内层，被 avbtool 误认成整镜像 footer)
  没有整镜像 footer
```

修复：先 `avbtool erase_footer` 去掉 dtbo 内层 footer，补零到 8 MiB，再打包 boot image，最后对整个镜像签名。脚本见 `tools/build-p0.sh`。

## 仍需验证的部分

- **bootloader 是否接受 testkey 签名**：设备 `verifiedbootstate=orange`、`flash.locked=0`，通常允许自定义镜像；但 Qualcomm bootloader 仍可能要求 OEM key。签名镜像尚未写入验证。
- **dtbo 内层 AVB footer 被移除后，bootloader 是否仍校验 dtbo 分区**：目前先按“外层镜像签名覆盖全部内容”处理。
- **fastboot boot / flash 命令不可用**：只能 dd + bootloader 校验，验证成本高。
- **电量门禁**：当前 4%，暂停写入。

## 验证计划（电量 ≥30% 后）

1. 校验 stock 备份 SHA-256 与 live recovery 一致。
2. dd 写入 `out/grp-sm7150-recovery-p0-signed.img`。
3. 回读 SHA-256。
4. `adb reboot recovery`：
   - 进入 GRP/GRUB 画面：成功；
   - 进入 fastboot：失败，立即 `fastboot continue` 回 Android，dd 恢复 stock。
5. 连续通过 ≥5 次后再考虑正式写入。

## 结论

这次失败**不是 GRP 用户空间/DRM/输入的问题**，而是 recovery 镜像构造问题：缺 DTB、id 未重算、dtbo AVB footer 导致签名截断。三项修复后，签名镜像已实机启动成功。

## 2026-11-27 23:0x 实机结果

- 写入 `out/grp-sm7150-recovery-p0-signed.img`
- 回读 SHA-256：`5e78a73c1083625514783f9fafef051c4e3544a0416cce95430664b4fe455e9d`
- `adb reboot recovery` 后 `adb devices` 显示 `recovery`
- `id` 为 root
- `/tmp/grp.log`：`DRM ready 1600x2176`
- 屏幕显示 GRP Home，截图：`artifacts/screenshots/grp-standalone-recovery-en.png`

说明 bootloader 接受该 testkey 签名；之前的失败由镜像构造导致，不是 AVB 公钥被固定。
