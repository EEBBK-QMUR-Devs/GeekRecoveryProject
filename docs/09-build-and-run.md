# 09 · 构建、运行与 P0 刷机手册

> 当前阶段：Host UI + ARM64 offscreen + 设备探测 + P0 recovery 镜像已构建；**已做过一次 dd 写入，bootloader 未接受并退回 fastboot，已用 stock 备份恢复**。  
> 随后在 stock TWRP 内停掉 recovery 服务、直接运行 GRP 二进制，DRM/输入/ADB/中英文 UI 均正常。剩余问题是 bootloader 对自定义 recovery 的 AVB/签名接受度。

---

## 1. 目录与产物

| 产物 | 路径 | 说明 |
|---|---|---|
| Host 模拟器 | `build/host/platform/host/grp-host` | SDL2，800×1088 DP |
| Android offscreen | `build/android/platform/android/grp-shot` | 设备上生成 PPM 截图 |
| Recovery P0 | `out/grp-sm7150-recovery-p0.img` | 39 MB，TWRP init/adbd + GRP UI 二进制；bootloader 尚未接受 |
| Recovery 调试版 | `out/grp-sm7150-recovery-debug.img` | 仅 ADB 调试载荷，备用 |
| Stock recovery 备份 | `artifacts/recovery/recovery-stock-96m.img` | SHA-256 `c1ae3e...c9489`，96 MiB |
| 设备内备份 | `/data/local/tmp/recovery-stock.img` | 同 SHA-256 |

---

## 2. Host 构建

```bash
cmake -S . -B build/host -DGRP_BUILD_HOST=ON -DGRP_BUILD_ANDROID=OFF
cmake --build build/host -j2

# 英文
build/host/platform/host/grp-host --headless
# 中文
GRP_LANG=zh build/host/platform/host/grp-host --headless
# 交互式窗口
build/host/platform/host/grp-host
```

截图输出 `grp-headless.ppm`；转 PNG：

```bash
magick grp-headless.ppm grp-headless.png
```

UI 状态巡览：

```bash
build/host/platform/host/grp-host --headless --tour
# grp-01-home.ppm / 02-drawer / 03-files / 04-recents / 05-shade
```

---

## 3. Android / Recovery 构建

```bash
export NDK="$HOME/Android/Sdk/ndk/r27c"

# offscreen（API 33）
cmake -S . -B build/android -DGRP_BUILD_HOST=OFF -DGRP_BUILD_ANDROID=ON \
  -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-33 \
  -DANDROID_STL=c++_static
cmake --build build/android -j2

# recovery（API 30，匹配 TWRP vendor）
cmake -S . -B build/recovery -DGRP_BUILD_HOST=OFF -DGRP_BUILD_ANDROID=ON \
  -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-30 \
  -DANDROID_STL=c++_static
cmake --build build/recovery -j2
```

设备上运行 offscreen（不碰屏幕/系统）：

```bash
adb push build/android/platform/android/grp-shot /data/local/tmp/grp-shot
adb shell 'chmod 755 /data/local/tmp/grp-shot && GRP_LANG=zh /data/local/tmp/grp-shot /data/local/tmp/home.ppm'
adb pull /data/local/tmp/home.ppm .
```

---

## 4. P0 recovery 镜像组成

```text
stock TWRP recovery ramdisk
├── init / adbd / ueventd / vendor HAL / firmware   # 保留，ADB 调试
├── recovery_dtbo 8 MiB                             # 保留，panel/touch
└── system/bin/recovery -> grp-recovery              # 替换
```

`grp-recovery` 启动后：

1. 设置 `sys.usb.config=adb`；
2. 打开 `/dev/dri/card0`，1600×2176 DRM/KMS；
3. 打开 `event2` 触摸、`event0/event5` 按键；
4. 渲染 800×1088 DP 的 GRP Home，2× 放大到面板；
5. 日志写 `/tmp/grp.log`。

---

## 5. 写入 recovery（当前未执行）

### 5.1 门禁

- [x] stock recovery 已备份并校验 SHA-256
- [x] 设备内备份 `/data/local/tmp/recovery-stock.img`
- [x] 镜像结构校验（boot v2 / kernel / ramdisk / dtbo）
- [ ] 电量 ≥ 30%（当前 14%）
- [ ] 连续启动验证（本设备 `fastboot boot` 不可用，只能写入后验证）
- [ ] 用户确认写入

### 5.2 写入命令（电量达标后）

```bash
# 1. 重新取 root
adb root

# 2. 推送 P0 镜像
adb push out/grp-sm7150-recovery-p0.img /data/local/tmp/grp-p0.img

# 3. 校验
adb shell 'sha256sum /data/local/tmp/grp-p0.img'
# 7d4fc4b93c36c9a8036524f3abfa8284bf46ee3c8e1d8a34687aad81169004da

# 4. 写入 recovery（只写 sda8）
adb shell 'dd if=/data/local/tmp/grp-p0.img of=/dev/block/sda8 bs=4096 conv=fsync'

# 5. 回读校验前 40,300,544 字节
adb shell 'dd if=/dev/block/sda8 bs=4096 count=9839 2>/dev/null | sha256sum'
```

### 5.3 进入 recovery

```bash
adb reboot recovery
# 或关机后按电源+音量上/下（以设备实际组合为准）
```

### 5.4 验收

```bash
adb devices                  # 应出现 <serial> recovery
adb shell id                 # uid=0(root)
adb shell cat /tmp/grp.log   # GRP 启动日志
adb shell dmesg | tail
```

屏幕应显示 GRP Home；触摸可点开 Files/Terminal。

### 5.5 回滚（任何异常）

```bash
adb root
adb shell 'dd if=/data/local/tmp/recovery-stock.img of=/dev/block/sda8 bs=4096 conv=fsync'
adb reboot recovery
```

若 adb 不可用：进入 bootloader 后

```bash
fastboot flash recovery artifacts/recovery/recovery-stock-96m.img
fastboot reboot
```

**boot/system/vendor 始终只读。**

---

## 6. 当前测试结果

| 项目 | 结果 |
|---|---|
| Host 构建 | 通过 |
| Host 中/英渲染 | 通过 |
| 800×1088 平板布局 | 通过 |
| 400×800 手机布局 | 通过（设备端 offscreen） |
| ARM64 设备端 offscreen | 通过（`/data/local/tmp`） |
| 设备探测/EGL pbuffer | 通过 |
| Recovery P0 镜像 | 已构建，未写入 |
| Recovery ADB | 已在 TWRP 环境验证（GRP 运行时 adb root 可用） |

---

## 7. 已知风险

- 本设备 bootloader 不支持 `fastboot boot`，只能写 recovery 验证；已准备 stock 备份与回滚。
- P0 使用 TWRP init/adbd 作为调试底座，不是最终 GRP init；1.0 前替换。
- DRM 路径尚未在真实 recovery 中验证；若 `SETCRTDC`/DRM master 失败，日志会留在 `/tmp/grp.log`，ADB 仍可用。
- 电量低时写入/启动有风险；门禁未满足前不执行。
