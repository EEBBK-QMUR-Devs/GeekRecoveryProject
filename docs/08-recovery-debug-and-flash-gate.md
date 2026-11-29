# 08 · Recovery 调试与刷入门禁

> 两条硬规则：  
> 1. GRP recovery 必须尽量保留 **ADB 调试通道**，任何 UI/驱动问题都能通过 `adb` 定位。  
> 2. **只有 `fastboot boot` 反复验证通过后，才允许写 recovery 分区**；system/boot 永不主动写入。

---

## 1. 为什么 ADB 是 P0 的硬指标

recovery 没有 SystemUI、没有 logcat 服务、没有完整的 Android runtime。屏幕黑、触摸错、GPU 初始化失败时，ADB 是唯一可靠的“第二双眼睛”。

P0 验收必须包含：

```bash
adb devices                 # 至少出现 <serial>  recovery
adb shell id                # uid=0(root)
adb shell dmesg | tail      # 内核日志
adb shell cat /tmp/grp.log  # GRP 服务日志
adb pull /tmp/grp.log .
adb shell getprop sys.usb.config
```

如果 `adb devices` 看不到设备，优先检查：

- USB configfs gadget 是否创建、UDC 是否绑定；
- `sys.usb.config` 是否为 `adb`；
- `adbd` 是否启动、functionfs 是否挂载；
- 数据线/端口是否支持数据（不是纯充电线）。

---

## 2. P0 的调试启动方案

第一版不急着从零写 init/adbd。**用 stock TWRP recovery 的 init/adbd 作为调试底座**，只替换 recovery UI 二进制：

```text
stock recovery ramdisk (TWRP 2023)
├── /init -> /system/bin/init        # 保留
├── /system/bin/adbd                 # 保留，提供 ADB
├── /system/bin/ueventd              # 保留
├── /system/bin/recovery             # 替换为 GRP 二进制
├── vendor HAL / firmware            # 保留
└── recovery_dtbo (8 MiB)            # 保留，panel/touch 初始化依赖
```

GRP 二进制启动后：

1. 设置 `sys.usb.config=adb`，触发 init 的 USB 配置；
2. 打开 DRM/KMS、输入设备，启动 Home；
3. 输出日志到 `/tmp/grp.log`；
4. 保留 `recovery` socket 不监听（TWRP 不再启动）。

这样即使 GRP UI 有问题，只要内核和 adbd 起来，就能 `adb shell` 进去修。

> 这是 P0 调试底座，不是最终发布形态。1.0 前逐步替换为 GRP 自己的 init/服务编排，并保留 adbd 作为标准调试服务。

---

## 3. 镜像构建与验证顺序

### 3.1 备份（已完成）

- stock recovery 已拉取：`artifacts/recovery/recovery-stock-96m.img`
- SHA-256：`c1ae3e681c1c6b0d42f2755c1dd170764bdd5236ef4f74765186f3b5510c9489`
- 分区：`/dev/block/sda8`，96 MiB
- 头部：boot v2，kernel 14,898,428 B，ramdisk 15,760,274 B，recovery_dtbo 8 MiB @ 30,666,752，AVB original 40,030,208 B

备份同时保留：`kernel`、`ramdisk.cpio.gz`、`recovery_dtbo`、`header.bin` 在 `artifacts/recovery/extracted/`。

### 3.2 首次验证：只 `fastboot boot`

```bash
# 设备进入 bootloader 后
fastboot devices
fastboot boot out/grp-sm7150-recovery-test.img
```

绝不在第一次就 `fastboot flash recovery`。

### 3.3 启动验收清单

- [ ] 屏幕点亮，GRP Home 可见（不是 TWRP）
- [ ] 触摸坐标正确，能点开 Files/Terminal
- [ ] `adb devices` 出现 `recovery`
- [ ] `adb shell id` 为 root
- [ ] `adb shell dmesg` 可读
- [ ] `/tmp/grp.log` 有启动阶段日志
- [ ] 按电源/音量键可重启
- [ ] 连续 `fastboot boot` 5 次，5 次都能进
- [ ] 断电/重启后再次 `fastboot boot` 仍正常

### 3.4 刷入门禁

只有以下条件全部满足，才执行 `fastboot flash recovery`：

1. 上述启动验收清单全部通过；
2. 至少 5 次连续 `fastboot boot` 成功；
3. 已确认回滚镜像可用（`fastboot flash recovery artifacts/recovery/recovery-stock-96m.img`）；
4. 设备电量 ≥ 30%，USB 连接稳定；
5. 用户在场并明确同意写入 recovery。

```bash
# 写入前再次确认当前槽位/分区
fastboot getvar current-slot
fastboot flash recovery out/grp-sm7150-recovery.img
fastboot reboot recovery
```

### 3.5 回滚

```bash
fastboot flash recovery artifacts/recovery/recovery-stock-96m.img
fastboot reboot recovery
```

任何时候 **不执行**：

```text
fastboot flash boot ...
fastboot flash system ...
fastboot flash vendor ...
fastboot erase ...
```

除非用户明确要求并单独确认。

---

## 4. ADB 调试接口规划

| 命令 | 用途 |
|---|---|
| `adb shell` | root shell，查看 `/proc`、`/sys`、`/dev` |
| `adb shell dmesg` | 内核/DRM/触摸/USB 日志 |
| `adb shell cat /tmp/grp.log` | GRP 启动与服务日志 |
| `adb shell grpctl info` | 设备/显示/GPU/分区摘要（后续） |
| `adb shell grpctl screenshot /tmp/s.ppm` | 无 UI 时抓帧 |
| `adb pull /tmp/grp.log` | 导出日志 |
| `adb reboot` | 重启（测试） |
| `adb reboot bootloader` | 回 bootloader（测试） |

后续增加：

- `grpctl ui dump`：UI 树/命中区域；
- `grpctl input tap x y`：无触摸时注入点击；
- `grpctl gpu report`：GPU/EGL 探测结果；
- `grpctl recovery verify`：启动自检。

---

## 5. 当前状态

- Host UI：已可运行，手机/平板布局 + 中英文 + MD3。
- ARM64 offscreen：已交叉编译并在设备 `/data/local/tmp` 运行，输出 800×1088 Home 截图。
- 设备探测：已完成（SoC/GPU/DRM/触摸/EGL/分区/启动头）。
- Recovery 镜像：已构建 P0；dd 写入后 bootloader 未接受并退回 fastboot，已恢复 stock。
- 无写入验证：在 stock TWRP 中停掉 recovery 服务后运行 GRP 二进制，DRM 1600×2176、ADB root、中英文 UI 均正常。
- 写入 recovery：失败一次并已恢复；下一步解决 AVB/签名后再写。
