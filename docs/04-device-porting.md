# 04 · 设备适配与移植（SM7150 / davinci）

> 核心假设：**设备差异是数据，不是代码分支。** 每台设备一份 `grpdev.toml`，加上内核/驱动/vendor blob，同一套 GRP 用户空间就能跑起来。
>
> v1 只有一个平台：**Qualcomm SM7150（Snapdragon 730/730G，Adreno 618）**；只有一个启动形态：**A-only + 独立 recovery 分区**。1.0 的设备目标是 **2–3 台同 SoC 机型**，不是十几台。

---

## 1. v1 支持范围

| 维度 | v1 决定 | 说明 |
|---|---|---|
| SoC | SM7150 | `soc_id = 366`，`gpu_model = Adreno618v1` |
| GPU | Adreno 618 | 尽力加速；探测失败走 CPU（见 [07-gpu-acceleration.md](07-gpu-acceleration.md)） |
| 启动形态 | A-only，独立 `recovery` 分区 | 无 `_a/_b` 槽位，`slot_suffix` 为空 |
| 注入方式 | `recovery_partition` | 开发期用 `fastboot boot` |
| GKI / vendor_boot / init_boot | v1 不覆盖 | 放到 1.x/2.0 |
| dynamic partitions | 只读查看 | 分区创建/修改放到后续 |
| 加密 | 逐设备结论 | 可用则接 `grp-cryptd`，否则保留只读原始备份 |
| 设备数量 | 2–3 台 | davinci 类参考机型 + 1–2 台同 SoC |

**不在 v1**：SM6150（SDM675）、SM8150、SM8250、MTK、Tensor；A/B 机型；动态分区写入；HDMI/多屏。

---

## 2. 参考设备实测基线

下表是**连接设备上报的实测值**，适配器、文档、测试基线都以它为准；与早期文档里的 davinci 标称值不一致时，以探测值为准（见 ADR-019）。

| 项目 | 实测值 | 说明 |
|---|---|---|
| `soc_id` | **366** | SM7150 的 Qualcomm SoC ID；SM6150 是 365 |
| `gpu_model` | **`Adreno618v1`** | `/sys/class/kgsl/kgsl-3d0/gpu_model` |
| `ro.board.platform` | **`sm6150`** | **误导项**，见 2.1 |
| 显示 | **1600×2176 @ 60 Hz** | 竖屏原生；`density = 320` → 800×1088 dp |
| recovery 分区 | **`/dev/block/sda8`，96 MB** | GPT 分区；`by-name/recovery` 应指向同一设备 |
| 槽位 | **A-only，无 slot** | `ro.boot.slot_suffix` 为空 |
| 启动方式 | recovery 分区 | `fastboot boot` 用于验证 |
| 内核 | Linux 4.14 + vendor modules/DTB | 来自 stock 镜像 |
| 加密 | 待逐台确认 | FBE metadata / FDE 以 `fstab` 与 HAL 探测为准 |

> 分辨率说明：[00-vision.md](00-vision.md)、[01-architecture.md](01-architecture.md) 写的 davinci 规格是 1080×2340（另一些批次/机型用这块面板）；本文记录的是连接设备的实测面板 1600×2176 @320。两种都可能出现，所以 UI 与测试按 **dp 断点**组织，而不是写死某一分辨率（ADR-019）。

### 2.1 为什么 `ro.board.platform=sm6150` 会误导

SM6150（SDM675）与 SM7150（SDM730/730G）在 Qualcomm 内部共用 **`sm6150` 平台树与内核分支**，因此设备属性、`ro.board.platform`、部分内核配置名都写成 `sm6150`。后果：

- 用 `ro.board.platform` 判平台，会把 SM7150 当成 SDM675（或反过来），进而选错 GPU 固件、时钟表、thermal 配置。
- 部分第三方脚本/教程也按 `sm6150` 归类，容易把两者混为一谈。

**正确做法**：

```bash
# 平台判定（唯一可信来源）
cat /sys/devices/soc0/soc_id            # 366 → SM7150
cat /sys/devices/soc0/machine           # 例如 "Qualcomm Technologies, Inc. SM7150"
cat /sys/devices/soc0/family
cat /sys/class/kgsl/kgsl-3d0/gpu_model  # Adreno618v1
grep -m1 partnum /proc/cpuinfo          # 辅助校验
```

- 适配器写 `soc_id = 366`；`grp-port` 生成时以 `soc_id` 为准，`ro.board.platform` 只写进 `STATUS.md` 的“已知陷阱”。
- 启动时 `soc_id` 不匹配 → 醒目警告；继续启动需工程模式显式 `--force-unsupported`。
- issue 模板固定问一句：`soc_id` 和 `gpu_model` 是多少。

---

## 3. 适配器 schema（`grpdev.toml`）

```toml
schema = 1

[device]
vendor = "xiaomi"
codename = "davinci"
display_name = "Mi 9T / Redmi K20 (SM7150)"
soc = "sm7150"
soc_id = 366                    # 平台判定以此为准；不要用 ro.board.platform
gpu_model = "Adreno618v1"
arch = "arm64"
android_min = 9
android_max = 11
tier = 1
notes = "ro.board.platform 报告 sm6150；SM6150/SM7150 共用平台树，属正常现象"

[boot]
method = "recovery_partition"   # v1 唯一支持值
kernel = "prebuilt/kernel"
dtb = "prebuilt/dtb.img"
modules_dir = "prebuilt/modules"
ramdisk_limit_mb = 64           # 96 MB 分区扣除内核/DTB/头部后的上限
header_version = 0
cmdline_extra = ""

[display]
backend = "auto"                # drm | fbdev | auto
drm_card = "/dev/dri/card0"
connector = "DSI-1"             # 以 /sys/class/drm 实际为准
resolution = [1600, 2176]
density = 320
rotation = 0
refresh_hz = 60
double_buffering = true
rgb565_fallback = true

[input]
touch_device = "/dev/input/event2"   # 以 /proc/bus/input/devices 为准
touch_max_x = 1600                   # 从 ABS_MT_POSITION_X 上限读取，勿臆测
touch_max_y = 2176
touch_transform = "none"             # none | swap_xy | invert_x | invert_y
keyboard_device = "/dev/input/event0"
power_key = "KEY_POWER"
volume_up = "KEY_VOLUMEUP"
volume_down = "KEY_VOLUMEDOWN"

[storage]
fstab = "etc/recovery.fstab"
external_sd = "/dev/block/mmcblk1p1"
usb_otg = true
dynamic_partitions = true
super_partition = "/dev/block/by-name/super"
recovery_device = "/dev/block/by-name/recovery"   # 实测 /dev/block/sda8
recovery_size_mb = 96
default_read_only = true

[usb]
udc = "a600000.dwc3"            # 以 /sys/class/udc 为准
gadget = ["adb", "mtp", "rndis"] # 可叠加：ums / fastbootd / serial
mtp_name = "GRP Device"

[crypto]
mode = "none"                   # none | fde | fbe_metadata | fbe_credential
hal = "keymaster_4_1"           # keymaster_4_1 | keymint_aidl | vendor_custom
metadata_device = "/dev/block/by-name/metadata"
userdata_device = "/dev/block/by-name/userdata"

[network]
wifi = true
wifi_driver = "qcacld3"
wifi_firmware = "prebuilt/firmware"
ethernet = true

[gpu]
mode = "auto"                   # auto | cpu_only | force_gpu
egl_vendor_lib = "prebuilt/vendor/lib64/egl/libGLESv2_adreno.so"
egl_platform = "auto"           # auto | gbm | surfaceless | android
firmware_dir = "prebuilt/firmware"
allow_gbm = true
first_frame_timeout_ms = 2000
compose_max_fps = 60

[buttons]
recovery_combo = ["power", "volume_up"]
safe_mode_combo = ["power", "volume_down"]

[thermal]
battery_min_percent = 15
temp_limit_c = 45

[quirks]
needs_delay_ms = 300
fbdev_blank_fix = false
usb_reinit_on_boot = true
```

### 字段原则

- 只描述“设备事实”，不放 UI 文案或业务逻辑。
- 路径一律优先 `by-name`，缺失时回退到实测的 `sdX`/`mmcblkX`；构建时做存在性/可读性检查。
- `resolution`/`density` 是**预期值**；运行时以探测值为准并写入日志（实测 1600×2176 @320 与标称 1080×2340 都跑同一套断点）。
- `recovery_size_mb` 用于构建期体积门禁：`ramdisk + kernel + dtb + 头部 ≤ 分区大小`。
- 未知字段只警告、不崩溃，便于跨版本兼容。
- 适配器由 `grp-port` 生成初稿，人工核对；不记录密钥、序列号等敏感信息。

---

## 4. 移植流程（SM7150 专用）

### 步骤 0 · 准备与备份

- 解锁 bootloader；确认 `fastboot`/`adb` 可用。
- **先备份** stock `recovery`、`boot`、`dtbo`、`vbmeta`、`persist` 到主机；记录 SHA-256。
- 记录设备事实：`soc_id`、`gpu_model`、分区表、`fstab`、内核版本、Android 版本。
- 确认 recovery 分区设备节点与大小（实测：`/dev/block/sda8`，96 MB）。

```bash
fastboot getvar all 2>&1 | tee device-getvar.txt
adb shell 'cat /sys/devices/soc0/soc_id; cat /sys/class/kgsl/kgsl-3d0/gpu_model'
adb shell 'ls -l /dev/block/by-name/recovery; cat /proc/partitions'
```

### 步骤 1 · 提取内核、DTB、模块

- 从 stock `recovery` 或 `boot` 镜像里拆出 kernel、dtb、vendor modules。
- 校验 kernel 版本与设备匹配；保留原镜像作为回滚点。
- v1 不做 GKI，所以模块随 ramdisk/vendor 一起带，不需要 `vendor_boot` 布局。

### 步骤 2 · 读取分区与 fstab

- 从 stock recovery 的 `fstab.<hardware>`/`recovery.fstab` 提取分区与文件系统。
- 核对 GPT：`by-name` 链接、分区序号（如 recovery → `sda8`）、分区大小。
- 用 `lpdump` 只读查看 super 布局；v1 只展示，不修改。
- 确认无槽位：`ro.boot.slot_suffix` 为空，fstab 里没有 `_a/_b`。

### 步骤 3 · 显示与输入 bring-up

- 枚举 `/dev/dri`、`/sys/class/drm`、`/sys/class/graphics`、`/dev/input`。
- 记录实际 connector、模式、刷新率；实测面板 **1600×2176 @60**，density 320。
- 触摸：读 `ABS_MT_POSITION_X/Y` 的上限，**不要拿面板分辨率当触摸范围**；不一致时配 `touch_transform` + 四点校准。
- 若黑屏：查 panel 初始化、背光节点（`/sys/class/leds/*/brightness`）、`CONFIG_DRM_MSM`、fbdev 回退。

### 步骤 4 · 存储与 USB

- 确认 UFS/eMMC、SD、USB 主机/设备模式。
- 只读挂载 ext4/f2fs/exFAT/NTFS；记录内核缺哪些文件系统，必要时走 FUSE。
- 配置 gadget：UDC 名称、组合、MTP 名称；验证 ADB/MTP/UMS。

### 步骤 5 · 加密与网络（按等级）

- 读 `fstab` 判断 FDE / FBE metadata / FBE credential；确认 keymaster/keymint HAL 版本。
- 工程模式先验证 HAL 能连上，再接 `grp-cryptd`；结论不清楚时保留“只读原始备份”路径。
- Wi-Fi：确认驱动/固件/nvram 路径；用 `wpa_supplicant` 扫描/连接；记录不支持的信道/频段。

### 步骤 6 · 生成适配器与构建

```bash
# 以实测值生成初稿（soc_id 必须命中 366）
grp-port --device davinci --soc sm7150 --out device/xiaomi/davinci
grp build --device davinci --variant eng
grp image --device davinci --boot recovery_partition
```

`grp-port` 做三件事：

1. 读取设备树/`recovery.fstab`（以及公开的 TWRP device tree 里的**硬件事实**），提取分区、文件系统、内核路径、USB 配置；
2. 扫描 stock 镜像与 `/sys`，生成显示、输入、UDC、GPU 初稿；
3. 生成带 `TODO` 的 `grpdev.toml` 与 `STATUS.md`，并在注释里标注 `ro.board.platform=sm6150` 的陷阱。

### 步骤 7 · 启动验证

```bash
fastboot boot out/grp-davinci-boot.img          # 只读验证，先不动分区
# 验证通过后：
fastboot flash recovery out/grp-davinci-recovery.img
fastboot reboot recovery
```

首轮只验证：显示、触摸、ADB、日志。**不要一开始就刷分区。**

### 步骤 8 · 功能验收

按第 6 节清单逐项打勾；失败的项记录日志与复现步骤。达到 Tier 2 后再申请 Tier 1 审核。

### 步骤 9 · 持久化安装与回滚

- 提供 `grp install` / `grp uninstall`（写回 stock recovery）。
- 安装前备份 `recovery`/`boot`/`vbmeta`/`dtbo`；安装后验证可启动。
- 文档写清回滚命令、stock 镜像来源、SHA-256 校验方式。

---

## 5. 支持等级（同一 SoC 内）

| 等级 | 定义 | 能力 | 维护者 |
|---|---|---|---|
| Tier 1 | 官方完整支持 | 桌面、存储读写、备份/还原、刷机与回滚、OTA/GSI（按机型）、解密结论、Wi-Fi（按机型）、MTP/UMS、远程 | 核心团队 |
| Tier 2 | 社区核心支持 | 桌面、存储读写、备份/还原、基础刷机、ADB/MTP；解密/网络按机型 | 社区维护者 + 核心审核 |
| Tier 3 | 可启动/实验 | 桌面、ADB、只读浏览、基础镜像刷写 | 社区，标注实验 |
| 未覆盖 | 启动失败或关键硬件缺失 | — | 记录原因，避免重复踩坑 |

等级不是永久标签：适配器完善、测试通过后可逐级提升。每台设备一份 `STATUS.md`，记录等级、已知问题、最后验证版本。

---

## 6. 验收清单（SM7150 / A-only 版）

### 启动与基础（10）

- [ ] `fastboot boot` 进入 GRP，冷启动到 Home ≤ 12 s（P0）/ ≤ 8 s（1.0）
- [ ] 刷入 recovery 分区后可正常启动，`fastboot reboot recovery` 进入 GRP
- [ ] 连续启动 10 次无 panic/黑屏
- [ ] 安全模式可进入，插件/网络被禁用
- [ ] Rescue 模式可进入，能挂载/导出日志
- [ ] 电量低于阈值时阻止刷机/格式化
- [ ] 温度过高时降频/提示
- [ ] 关机/重启/重启到 bootloader 正常
- [ ] 启动日志完整，可导出
- [ ] `soc_id=366`、`gpu_model`、GRP 版本显示正确；`ro.board.platform` 仅作参考

### 显示与输入（10）

- [ ] 原生 1600×2176 / 60 Hz 下画面无拉伸、无偏移
- [ ] 断点判定正确：800×1088 dp → medium（导航栏 + 双栏）
- [ ] 触摸坐标与显示对齐（四角测试）
- [ ] 多点触控、拖拽、长按正常
- [ ] 鼠标/键盘可用（USB；蓝牙后续）
- [ ] 软键盘输入正确
- [ ] 中文/英文显示无乱码/截断
- [ ] 亮度调节可用（若支持）
- [ ] 低分辨率降级模式可用（如 720p 渲染 + 放大）
- [ ] 截图功能正常

### 存储（12）

- [ ] 识别内部存储、SD、USB
- [ ] GPT 分区表读取正确，`by-name` 与 `sdaX` 映射一致
- [ ] recovery 分区识别为 96 MB，构建期体积门禁生效
- [ ] 只读挂载 ext4/f2fs/exFAT/NTFS
- [ ] 读写挂载与卸载正常
- [ ] 文件复制/移动/删除/校验和正确
- [ ] 大文件（>4 GB）处理正常
- [ ] 中文/特殊字符路径正常
- [ ] super/逻辑分区列表正确（只读）
- [ ] GPT 备份/恢复可用
- [ ] 只读锁生效；拔盘/断电后无残留挂载
- [ ] 文件系统错误检测与提示

### 备份/还原（10）

- [ ] 整机备份到 USB/SD
- [ ] 选择分区备份
- [ ] 文件级备份/选择性还原
- [ ] 压缩/加密/校验
- [ ] 断点续传
- [ ] 错误密码明确失败
- [ ] 还原前校验机型/分区（codename + 分区大小）
- [ ] 还原失败可回滚
- [ ] 吞吐 ≥ 80 MB/s（1.0）
- [ ] 日志/审计完整

### 刷机（10）

- [ ] 镜像类型识别正确（recovery/boot/dtbo/vbmeta/OTA zip/sparse）
- [ ] 错误机型镜像被拦截，且对任何块都不执行写入
- [ ] recovery/boot/dtbo/vbmeta 刷写
- [ ] 写入后回读校验
- [ ] 断电后识别未完成操作并可回滚
- [ ] 回滚点可用（一键回到 stock recovery）
- [ ] OTA zip 元数据校验；GSI 刷写按机型
- [ ] AVB 状态可见；关闭 verity 需工程模式 + 二次确认
- [ ] 动态分区查看正常（v1 只读）
- [ ] 刷机操作全程审计日志

### GPU（4）

- [ ] 探测报告字段齐全（kgsl / DRM / 固件 / EGL vendor / renderer / extensions）
- [ ] CPU 路径基线：1600×2176 下 ≥ 30 FPS
- [ ] GPU 合成路径有明确结论：启用 / 部分启用 / 回退（含原因）
- [ ] 回退可在 5 s 内完成，UI 无明显卡顿

### 网络/USB/加密（8）

- [ ] ADB push/pull
- [ ] MTP 读写
- [ ] UMS 识别
- [ ] Wi-Fi 扫描/连接（若支持）
- [ ] 远程桌面 PIN/超时
- [ ] SSH/SFTP（若启用）
- [ ] 解密挂载（若支持）或“只读原始备份”路径
- [ ] 加密设备上的原始备份可用

---

## 7. 已知难点与对策（SM7150）

| 难点 | 表现 | 对策 |
|---|---|---|
| `ro.board.platform=sm6150` | 平台误判、选错固件/配置 | 用 `soc_id=366` + `gpu_model`；属性只写日志（ADR-016） |
| A-only 无槽位 | 照搬 A/B 逻辑导致分区名错 | 适配器显式 `has_slot = false`；fstab 与刷机流程按无后缀处理 |
| recovery 分区仅 96 MB | 打包失败/启动失败 | 构建期门禁：ramdisk ≤ 64 MB，1.0 目标 ≤ 40 MB；字体/主题/GPU 库外置 |
| 面板 1600×2176 | 按 1080p 写死的布局错位 | 断点按 dp；黄金图覆盖 compact/medium/expanded |
| 触摸范围与面板不一致 | 点击偏移 | 读 evdev ABS 上限；`touch_transform` + 四点校准 |
| 无 DRM 驱动 | 只有 fbdev 或黑屏 | `backend=fbdev`；检查 `CONFIG_DRM_MSM`；必要时 simple-framebuffer |
| vendor EGL 依赖 SurfaceFlinger | EGL 初始化失败 | 见 [07-gpu-acceleration.md](07-gpu-acceleration.md)；CPU 路径交付 |
| FBE HAL 不通 | 解密失败 | 工程模式抓 HAL 日志；按 HAL 版本适配；保留只读原始备份 |
| Wi-Fi 固件缺失 | 扫描不到网络 | 从 stock vendor 提取固件/nvram；确认 regulatory domain |
| UDC 名称不一致 | ADB/MTP 不工作 | 适配器写实测 UDC；检查 configfs 挂载与 gadget 组合 |

---

## 8. 维护者提交清单

新增/更新设备时，PR 必须包含：

1. `device/<vendor>/<codename>/grpdev.toml`（`soc_id = 366`）
2. 内核/DTB/模块来源与许可证说明（不直接提交 vendor blob，除非许可证允许）
3. `STATUS.md`：支持等级、已验证功能、已知问题、最后测试版本、`ro.board.platform` 实测值
4. 验收清单结果（至少覆盖该等级要求）
5. 启动/显示/存储/刷机日志（脱敏）
6. 回滚步骤与 stock 镜像 SHA-256
7. 设备照片/截图（可选，便于 UI 适配）

审核通过后进入 nightly；连续两个 beta 周期无回归才进入 stable 设备列表。1.0 的 stable 列表上限是 **2–3 台 SM7150**。
