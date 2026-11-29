# 12 · 当前版本的安全安装方式（TWRP 载荷，分区保持原样，不做写入）

> 当前情况：standalone recovery 镜像尚未通过 bootloader 的 AVB/签名校验；直接 dd 写入 recovery 会进 fastboot。  
> 设备电量 4%，先分区保持原样，不做写入。此方式只把 GRP 二进制放到 `/data/local/tmp/grp`，从 TWRP 启动，system/boot/recovery 保持原样。

## 1. 安装

设备在 TWRP、adb root 可用时：

```bash
adb root
tools/install-grp-twrp.sh
```

脚本内容：

- push `grp-recovery`、`start-grp.sh`、`restore-twrp.sh` 到 `/data/local/tmp/grp`
- 保持分区原样、不重启

## 2. 启动 GRP

```bash
adb shell sh /data/local/tmp/grp/start-grp.sh
```

脚本会：

1. `killall grp-recovery`
2. `setprop ctl.stop recovery` 停掉 TWRP UI
3. 保留 `adbd`，启动 GRP（默认中文）
4. 日志在 `/tmp/grp.log`，输出在 `/data/local/tmp/grp/grp.out`

验收：

```bash
adb devices                    # recovery
adb shell id                   # root
adb shell cat /tmp/grp.log     # DRM ready 1600x2176
```

## 3. 回到 TWRP / Android

```bash
# 回 TWRP（会重启）
adb shell sh /data/local/tmp/grp/restore-twrp.sh

# 或直接重启到 Android
adb reboot
```

## 4. 为什么不直接刷 recovery

已实测：

- stock recovery 带 AVB footer；当前 P0 镜像没有可被 bootloader 接受的签名。
- dd 写入 P0 后，`adb reboot recovery` 进入 fastboot；已用 stock 备份恢复，SHA-256 校验一致。
- 本设备 `fastboot boot` / `fastboot flash recovery` 返回 `unknown command`，只能 dd + bootloader 校验。

所以当前版本先以 TWRP 载荷方式交付；standalone recovery 需要先完成 AVB/签名。

## 5. 电量门禁

- 写入/重启类测试要求电量 ≥30%。
- 当前仅做离线构建和主机渲染；设备保持在 TWRP 充电。
