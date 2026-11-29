# 10 · 设备实测记录（2026-11-27）

设备：`56b28a8c`，EEBBK S6 / SM7150P / Adreno 618，1600×2176@60，A-only，recovery `/dev/block/sda8` 96 MiB。  
现场约束：system/boot 不动；recovery 可动；先备份；只有验证通过才写 recovery。

---

## 1. 已确认的硬件事实

| 项 | 值 |
|---|---|
| SoC | `soc_id=366`，`machine=SDMMAGPIEP`，`chip_name=SM7150P` |
| GPU | `Adreno618v1`，kgsl 节点存在，频率 180–700 MHz |
| 显示 | `card0-DSI-1` connected，1600×2176@60，density 320 → 800×1088 dp |
| 触摸 | `fts_ts` / `event2`，10 slots，X 0–1599，Y 0–2175 |
| 按键 | `event0` power/vol-down；`event5` vol-up |
| recovery | `/dev/block/sda8`，96 MiB，stock TWRP 2023，boot v2，dtbo 8 MiB |
| EGL | headless pbuffer OK：Adreno 618 / GLES 3.2 / FBO complete |

---

## 2. Host / ARM64 渲染

| 项目 | 结果 |
|---|---|
| Host SDL 构建 | 通过 |
| Host 800×1088 英文/中文 | 通过 |
| Host 400×800 手机布局 | 通过 |
| 设备端 offscreen（`/data/local/tmp/grp-shot`） | 通过，PPM 800×1088/400×800 |
| 中文字形 | 通过（Noto CJK 子集，基线对齐） |

---

## 3. recovery 写入尝试（失败并已恢复）

### 3.1 备份

- stock recovery 拉取：`artifacts/recovery/recovery-stock-96m.img`
- SHA-256：`c1ae3e681c1c6b0d42f2755c1dd170764bdd5236ef4f74765186f3b5510c9489`
- 设备内副本：`/data/local/tmp/recovery-stock.img`
- **写入前**对 live `/dev/block/by-name/recovery` 取 SHA-256，与备份一致。

### 3.2 P0 镜像

- `out/grp-sm7150-recovery-p0.img`，40,300,544 B
- SHA-256：`7d4fc4b93c36c9a8036524f3abfa8284bf46ee3c8e1d8a34687aad81169004da`
- 组成：stock kernel + stock TWRP init/adbd + GRP `recovery` 二进制 + stock recovery_dtbo
- dd 写入 `/dev/block/by-name/recovery`，回读 9,839 个 4 KiB 块，SHA-256 与镜像一致。

### 3.3 失败现象

`adb reboot recovery` 后设备进入 **fastboot**，`adb devices` 无设备。  
立即 `fastboot reboot` 回 Android，`adb root` 后用设备内 stock 备份 dd 回 recovery；回读 SHA-256 与 stock 一致，TWRP 可正常启动。

### 3.4 原因判断

- stock recovery 镜像带 AVB footer（`Original image size=40,030,208`，`SHA256_RSA2048`）；P0 镜像没有 AVB footer。
- 设备 bootloader 不支持 `fastboot boot`，`fastboot flash recovery` 也返回 `unknown command`；只能 dd 写入后由 bootloader 校验。
- 因而最可能的原因是 **bootloader 对 recovery 的 AVB/镜像签名校验**，而不是 GRP 二进制本身（见第 4 节，二进制在 TWRP 环境运行正常）。
- 下一步：用 bootloader 可接受的签名补齐 AVB footer，或使用设备允许的签名流程；在验证前不再写 recovery。

---

## 4. 无写入的 GRP 运行验证（成功）

由于 `fastboot boot` 不可用，采用 **stock TWRP 作为调试底座**：

```bash
# 1. 启动 stock TWRP（recovery 分区已恢复）
adb reboot recovery

# 2. 推送 GRP recovery 二进制
adb push build/recovery/platform/android/grp-recovery /data/local/tmp/grp-recovery
adb shell chmod 755 /data/local/tmp/grp-recovery

# 3. 停掉 TWRP 的 recovery 服务，释放 DRM master；adbd 保持
adb shell setprop ctl.stop recovery

# 4. 启动 GRP
adb shell 'GRP_LANG=zh /data/local/tmp/grp-recovery >/data/local/tmp/grp.out 2>&1 &'
```

结果：

```text
[grp-recovery] start
[grp-recovery] sys.usb.config=adb rc=0
[grp-recovery] /sys/class/backlight/panel0-backlight/brightness
[grp-recovery] DRM ready 1600x2176
[grp-recovery] frame dumped
```

- 屏幕显示 GRP Home（中英文/MD3/响应式），设备截图：`artifacts/screenshots/grp-device-recovery-zh.png`
- `adb devices` 显示 `recovery`
- `adb shell id` 为 root
- `/tmp/grp.log` 可读
- 触摸事件、DRM scanout、2× 缩放、状态栏、应用网格、Dock、At a glance 卡片均工作

这证明：**GRP 用户空间、DRM/KMS、输入、ADB 在真实 recovery 环境可运行**。剩余问题是 bootloader 接受自定义 recovery 镜像。

---

## 5. 当前设备状态

- recovery 分区：stock TWRP（已恢复，SHA 校验一致）
- Android：可正常启动
- GRP 进程：临时从 `/data/local/tmp` 运行，TWRP recovery 服务已停止
- 电量：约 14%（测试期间）
- system/boot：未写入

---

## 6. 下一步

1. 给 P0 镜像补 AVB footer / 使用设备接受的签名，先离线验证。
2. 在 TWRP 环境继续迭代 GRP UI/输入/服务，不需要写 recovery。
3. 签名方案验证后，再 dd 写入；写入前再次备份+校验，失败立即恢复 stock。
4. 电量 ≥ 30% 才做写入/重启验证。
