# 01 · 架构设计

本文描述 GRP 的技术骨架。目标是把“设备相关”和“设备无关”彻底分开：内核、驱动、vendor HAL 由设备适配器提供；GRP 核心、桌面、服务、插件保持同一套代码。v1 只面向 **SM7150 / S6**，其他平台在 1.x/2.0 再扩。

---

## 1. 总体分层

```mermaid
flowchart TB
  subgraph L4["L4 · 应用与插件"]
    A1["内置应用：Files / Disks / Backup / Flash / Terminal / Settings / Network / Logs"]
    A2["插件：.grppkg + Lua Recipe"]
  end

  subgraph L3["L3 · 桌面运行时"]
    U1["grp-shell：Home / 状态栏 / 应用抽屉 / 最近任务 / 通知 / 平板任务栏"]
    U2["grp-ui：LVGL 控件/布局 + grp-wm 窗口层 + MD3 主题"]
    U3["grp-comp：DRM/KMS 显示后端 + fbdev 回退"]
    U4["grp-render：LVGL 软件渲染 / Adreno GPU 合成（可选）"]
  end

  subgraph L2["L2 · 系统服务"]
    S1["grpd：生命周期 / IPC / 权限 / 配置"]
    S2["storaged / cryptd / backupd / flashd / netd / usbd / logd"]
  end

  subgraph L1["L1 · Android Recovery 平台"]
    P1["libfs_mgr / liblp / libcutils / libbase / libsparse"]
    P2["adbd / fastbootd / update_engine_sideload / boot_control"]
    P3["vendor HAL：keymaster/keymint / gatekeeper / health"]
  end

  subgraph L0["L0 · 设备"]
    D1["SM7150 Linux 4.14 + vendor modules + Adreno 618 firmware + DTB"]
    D2["grpdev.toml：分区 / 屏幕 / 输入 / USB / 加密 / Wi-Fi / GPU"]
  end

  L4 --> L3 --> L2 --> L1 --> L0
  L2 --> D2
  L1 --> D1
```

| 层 | 职责 | 是否设备相关 |
|---|---|---|
| L0 设备 | 内核、驱动、固件、DTB、设备描述 | 是 |
| L1 平台 | AOSP recovery 库、HAL 客户端、adb/fastbootd | 少量 |
| L2 服务 | 存储、加密、备份、刷机、网络、USB、日志 | 否 |
| L3 桌面 | Android 式 Home、控件、窗口/任务栏、内置应用 | 否（仅屏幕/断点参数） |
| L4 扩展 | 插件、脚本、主题、工具包 | 否 |

---

## 2. 启动链与镜像形态

### 2.1 v1 启动链（SM7150 / S6）

v1 只适配一种启动形态，减少变量：

| 项目 | 说明 |
|---|---|
| 设备 | EEBBK S6（SM7150P，vendor model S6） |
| 形态 | A-only，独立 `recovery` 分区 |
| 启动 | bootloader → `recovery` 分区；`fastboot boot` 仅用于开发验证 |
| 内核 | Linux 4.14 + vendor modules/DTB，来自 stock 镜像 |
| 分区 | 不依赖 dynamic partitions；`super`/逻辑分区作为 1.x 后续 |
| 屏幕 | 1600×2176 @60，320 dpi |
| GPU | Adreno 618，可选加速；失败回退 CPU |

设备适配器声明：

```toml
[boot]
method = "recovery_partition"   # v1 固定；1.x 再加 boot/vendor_boot/init_boot
kernel = "prebuilt/kernel"
dtb = "prebuilt/dtb.img"
modules = "prebuilt/modules/"
ramdisk_limit_mb = 64
header_version = 0
```

post-1.0 再支持 A/B、GKI + vendor_boot、Android 13+ init_boot；v1 不把这几类作为交付条件。

### 2.2 GRP ramdisk 组成

```text
/
├── init                         # AOSP init（PID 1）
├── init.rc
├── init.recovery.${ro.hardware}.rc
├── grp.rc                       # GRP 服务定义
├── default.prop
├── fstab.${ro.hardware}         # 由适配器提供/生成
├── system/
│   └── bin/
│       ├── grpd
│       ├── grp-shell
│       ├── adbd                    # recovery 调试通道（P0 保留）
│       ├── grp-storaged
│       ├── grp-cryptd
│       ├── grp-backupd
│       ├── grp-flashd
│       ├── grp-netd
│       ├── grp-usbd
│       ├── grp-logd
│       ├── grp-terminal
│       └── toybox
├── system/lib64/                # GRP 及第三方 .so（bionic）
├── grp/
│   ├── themes/
│   ├── fonts/                   # 按语言裁剪的 Noto 子集
│   ├── plugins/                 # 内置签名插件（可选）
│   └── recipes/                 # 出厂 Lua 脚本
└── vendor/                      # vendor HAL 库/固件（按设备）
```

P0 调试底座：先使用 stock TWRP recovery 的 `init`、`adbd`、`ueventd` 与 vendor HAL，只替换 `/system/bin/recovery` 为 GRP 二进制；GRP 启动时设置 `sys.usb.config=adb`，保证黑屏/触摸异常时仍可 `adb shell`。1.0 前逐步替换为自己的 init/服务编排，但保留 adbd。

原则：

- 核心二进制静态链接优先，减少 ramdisk 内 `.so` 数量；必须动态链接的库集中放 `system/lib64`。
- 字体、主题、可选工具做成“资源包”，由 `grp-pack` 生成，空间紧张时只带拉丁/中文子集。
- 不把完整 e2fsprogs/f2fs-tools 全量塞入；按功能裁剪，或作为外置工具包。
- 镜像构建后执行体积预算检查，超限直接失败。

### 2.3 启动模式

| 模式 | 触发 | 行为 |
|---|---|---|
| Normal | 正常进入 | 完整 Home + 全部服务 |
| Safe | 连续启动失败 / 按键组合 | 只启动 `grpd`、Home Lite、显示、存储只读、日志；关闭插件、网络与 GPU |
| Rescue | 启动参数 `grp.rescue=1` | 最小文本/图形界面：挂载、备份、导出日志、ADB |
| Headless | `grp.headless=1` | 不启动本地 UI，只开远程/ADB，适合维修批量操作 |
| Engineering | 工程构建 | 允许 permissive、详细日志、额外调试工具；发布版不默认开启 |

### 2.4 构建产物

- `grp-sm7150-recovery.img`：v1 主交付镜像，刷入 recovery 分区。
- `grp-sm7150-boot.img`：`fastboot boot` 开发验证镜像。
- `grp-sm7150-ota.zip`：自更新包（recovery 分区回滚）。
- `grp-sm7150-gpu.zip`：可选的 Adreno 固件/vendor EGL 打包（按设备许可单独分发）。
- `grp-tools-<arch>.zip`：外置工具包（可选）。
- `grp-sdk-<version>.zip`：插件 SDK 与模拟器。

所有镜像带版本、设备 codename、构建哈希；启动画面与“关于”页可查。

---

## 3. 运行时进程模型

```text
init (PID 1)
├── ueventd
├── grpd                         # 服务注册、生命周期、权限、配置、看门狗
│   ├── grp-shell                # Home/Shell 进程（UI 主进程，含 GPU 合成初始化）
│   ├── grp-storaged
│   ├── grp-cryptd
│   ├── grp-backupd
│   ├── grp-flashd
│   ├── grp-netd
│   ├── grp-usbd
│   ├── grp-logd
│   └── grp-plugin-host (按需)   # 每个插件一个进程或共享沙箱
├── adbd
├── fastbootd (按需)
└── vendor HAL 服务 (按需)
    ├── android.hardware.keymaster@x.x-service
    ├── android.hardware.boot@x.x-service
    └── android.hardware.health@x.x-service
```

### 3.1 进程职责

| 进程 | 职责 | 崩溃影响 |
|---|---|---|
| `grpd` | 服务注册/发现、启动顺序、健康检查、权限裁决、配置、审计 | 全局；由 init 重启，进入 Safe 模式 |
| `grp-shell` | Home、状态栏、应用抽屉、最近任务、窗口/任务栏、内置应用宿主 | Home 消失；`grpd` 重启 UI，服务继续 |
| `grp-storaged` | 块设备、分区表、挂载、dm、文件系统 | 文件/磁盘功能不可用 |
| `grp-cryptd` | FDE/FBE 解密、密钥会话 | 加密分区不可挂载 |
| `grp-backupd` | 备份/还原任务、归档读写 | 任务失败，可恢复 |
| `grp-flashd` | 镜像解析、刷写、AVB、recovery 分区回滚 | 刷机功能不可用 |
| `grp-netd` | Wi-Fi/以太网/RNDIS、远程服务 | 网络功能不可用 |
| `grp-usbd` | USB gadget 组合、MTP/UMS | USB 功能不可用 |
| `grp-logd` | 日志、审计、导出 | 日志丢失，不影响核心 |
| `grp-plugin-host` | 插件隔离运行 | 单插件失败 |

### 3.2 启动顺序

1. `init` 挂载 `/proc`、`/sys`、`/dev`，启动 `ueventd`。
2. `init` 读取 `grp.rc`，启动 `grpd`。
3. `grpd` 读取 `grpdev.toml` 与 `grp.conf`，探测显示/输入/存储。
4. `grpd` 启动 `grp-logd`、`grp-storaged`、`grp-usbd`（基础模式）。
5. `grpd` 探测 GPU（可选）；失败记录原因并继续。
6. `grpd` 启动 `grp-shell`；显示 Home 与状态栏。
7. 按需启动 `cryptd`、`netd`、`backupd`、`flashd`。
8. 插件宿主按用户操作或开机 Recipe 启动。

关键点：**显示与存储先于网络与插件**；即使网络服务失败，桌面和本地备份仍可用。

### 3.3 权限模型

- recovery 内所有服务默认 root，但通过 `capset` 收敛能力（如 `CAP_DAC_OVERRIDE`、`CAP_SYS_ADMIN` 按需）。
- SELinux 为每个服务定义 domain：`grp_storaged`、`grp_cryptd`、`grp_plugin` 等；发布构建尽量 enforcing，工程构建可 permissive 以便 bring-up。
- 插件只通过 IPC 获得能力，不直接拿到块设备 fd；需要原始设备访问时由 `grp-flashd` 代理并二次确认。
- 所有危险操作写入审计日志：谁（进程/插件）、对哪个设备/分区、什么参数、结果。

---

## 4. IPC 设计

### 4.1 选择

采用 **Unix domain socket（`SOCK_SEQPACKET`）+ FlatBuffers + fd passing**：

- 不依赖 binder 驱动与 servicemanager，主机模拟器可直接复用。
- 消息有边界，支持多线程请求/响应、事件推送、超时、取消。
- 大块数据（备份流、镜像）通过 `SCM_RIGHTS` 传 fd，不拷贝。
- schema 版本化，服务启动时握手协商版本。

```text
Client                          Service
  │  HELLO(version, caps)          │
  │ ─────────────────────────────► │
  │  OK(version, limits)           │
  │ ◄───────────────────────────── │
  │  REQUEST(id, method, args)     │
  │ ─────────────────────────────► │
  │  RESPONSE(id, status, data)    │
  │ ◄───────────────────────────── │
  │  EVENT(topic, data)            │
  │ ◄───────────────────────────── │
```

### 4.2 IDL 示例

```fbs
namespace grp.storage;

table MountRequest {
  block_device: string;
  mount_point: string;
  read_only: bool = true;
  options: string;
}

table MountResult {
  ok: bool;
  fs_type: string;
  error: string;
}

rpc Mount(MountRequest) -> MountResult;
```

`grp-idlc` 生成 C++ 客户端/服务端桩、类型检查与文档；不引入运行时反射。

### 4.3 为什么不用 binder

- recovery 的 binder 环境不完整，servicemanager、SELinux 策略、HAL 依赖会拖慢 bring-up。
- 主机模拟器没有 binder。
- 我们不需要跨应用权限模型；Unix socket + 自定义 capability 更直接。
- 需要 binder 的地方（vendor HAL）仍通过官方 libbinder 客户端访问，不自己实现。

---

## 5. Home、窗口与图形栈

### 5.1 目标

- **Android 式 Home**：状态栏、图标网格、Dock、应用抽屉、最近任务、通知/快捷设置；不是 Windows 任务栏的复刻。
- **响应式**：手机单栏全屏；平板导航栏/双栏/任务栏；接键盘鼠标可进入窗口模式。
- **MD3**：颜色角色、字体阶梯、形状、状态层、动效统一由 token 驱动；详见 `docs/06-ui-design.md`。
- 1080p、60 Hz 屏幕，CPU 软件渲染稳定 30 FPS；Adreno 合成路径目标 60 FPS。
- 触摸、鼠标、键盘、滚轮、快捷键、剪贴板、拖拽。
- 中文/英文完整显示；后续加日文/韩文/俄文等。

### 5.2 渲染路径

```text
Home / App / Widget 树
   │ 布局、绘制
   ▼
grp-ui + grp-wm (LVGL 对象树 + MD3 主题 + 窗口/分栏)
   │ 布局 / 绘制 / 脏区
   ▼
grp-render (LVGL 软件渲染)
   │ ARGB8888 像素
   ▼
grp-comp
   ├─ CPU 后端：DRM/KMS dumb buffer + page flip；fbdev 回退
   └─ GPU 后端（可选）：Adreno 618 + vendor EGL/GLES 合成
   │
   ▼
Display
```

- **Home/Shell**：状态栏、桌面图标、Dock、应用抽屉、最近任务、通知/快捷设置由 `grp-shell` 管理；应用以全屏页面或窗口形式承载。
- **响应式**：`grp-ui` 提供断点/密度/方向变化事件；手机、平板、窗口模式共用同一套页面，只重排布局。
- **MD3**：`grp-theme` 从 token 生成 LVGL 样式；浅色/深色/种子色/字体缩放运行时切换。
- **CPU 路径**：LVGL 绘制到双缓冲，DRM/KMS page flip；无 DRM 时用 `/dev/fb0` + `FBIOPAN_DISPLAY`。
- **GPU 路径（可选）**：`grp-gpu` 探测 `/dev/kgsl-3d0`、DRM、Adreno 固件与 vendor EGL；LVGL 仍软件绘制，GPU 负责缩放/旋转/透明度/阴影合成；初始化失败、超时或渲染异常时自动回退 CPU。详见 `docs/07-gpu-acceleration.md`。
- **窗口层**：`grp-wm` 在平板/桌面模式提供窗口栈、焦点、拖动、缩放、边缘吸附、分屏、任务栏；手机模式默认全屏。
- **字体**：FreeType + LVGL 字体回退；内置 Roboto/Noto Sans 拉丁 + 中文子集；复杂脚本后续评估 HarfBuzz/Pango。
- **输入**：直接 evdev（`epoll`），支持多点触控协议 B、鼠标、键盘、电源/音量键；软键盘自绘，首版拉丁 + 数字 + 符号，中文输入后续以插件/拼音引擎加入。
- **剪贴板**：`grpd` 内做内存剪贴板，支持文本与文件路径；跨应用共享。
- **远程镜像**：合成器增加“虚拟输出”，按脏矩形编码 WebP/JPEG，通过 WebSocket 发送；远端输入事件回传。带宽自适应（局域网 5–20 Mbps）。

### 5.3 Home、最近任务与窗口

**手机布局（compact，< 600dp）**

- 顶部状态栏：时间、电量、网络/USB、通知图标；下拉打开通知/快捷设置。
- Home：壁纸/tonal 背景、4×6 图标网格、底部 Dock（Files/Backup/Flash/Terminal/Settings）、搜索、页面指示。
- 应用抽屉：上滑或 Dock 中央按钮；搜索、分类、长按快捷操作。
- 最近任务：卡片堆栈、滑动关闭、全部清除；从卡片进入分屏（平板）。
- 导航：手势条或三键（返回/Home/最近任务）；音量/电源键可映射。
- 应用默认全屏，顶部 MD3 Top App Bar；危险操作使用独立确认页/对话框。

**平板布局（medium/expanded，≥ 600dp）**

- 应用内使用 Navigation rail + 双栏（列表/详情）；宽屏可三栏。
- 底部任务栏：运行中应用、固定应用、通知/时间/电量；支持拖拽固定。
- 最近任务支持分屏/应用对；窗口可拖动分隔条。
- 接键盘鼠标时进入窗口模式：浮动窗口、最大化、最小化、边缘吸附、Alt+Tab。
- 通知/快捷设置从顶部下拉，宽屏用右侧面板。

**MD3 适配**

- 状态栏/任务栏使用 surface 角色；Home 图标使用 on-surface/surface-variant。
- 通知卡、快捷开关、对话框、进度使用 MD3 组件；详见 `docs/06-ui-design.md`。
- 动效：Home 进入/退出、应用打开、最近任务切换使用标准/强调 easing；减少动效模式关闭位移。

### 5.4 内置应用

| 应用 | 首版能力 | 后续 |
|---|---|---|
| Files | 双栏浏览、挂载点、复制/移动/删除、属性、校验和、文本/图片预览 | 压缩包、搜索、标签 |
| Disks | 磁盘/分区图、文件系统、挂载状态、GPT 备份、只读详情 | 分区创建/删除/调整、super 逻辑分区编辑 |
| Backup | 选择分区/文件、目标（USB/SD/网络）、压缩/加密、进度、校验 | 增量、去重、计划任务 |
| Flash | 选择镜像/OTA/zip、recovery/boot 分区、预检、刷写、回滚 | A/B、payload、AVB 签名、Magisk 补丁插件（1.x） |
| Terminal | 多标签、PTY、复制粘贴、字体缩放、常用命令 | SSH 客户端、分屏 |
| Settings | 语言、主题、显示缩放、日志级别、网络、安全选项 | 每设备高级选项 |
| Network | Wi-Fi 扫描/连接、以太网、RNDIS、静态 IP、远程开关/PIN | SMB/WebDAV 浏览、代理 |
| Logs | logcat/dmesg/GRP 日志、过滤、导出 | 崩溃分析、远程上传 |
| About | 设备、内核、GRP 版本、AVB 状态、存储健康 | 硬件诊断 |

### 5.5 性能预算

| 指标 | 目标 | 说明 |
|---|---|---|
| 冷启动到 Home | ≤ 8 s | S6，UFS/eMMC 正常状态 |
| UI 帧时间（CPU） | ≤ 33 ms | 1080p，典型界面 |
| UI 帧时间（GPU 合成） | ≤ 16 ms | Adreno 618 可用时；不作为交付前提 |
| 输入延迟 | ≤ 50 ms | 触摸到视觉反馈 |
| UI 常驻内存 | ≤ 120 MB | 含字体缓存、双缓冲 |
| 合成器内存 | ≤ 2 × 屏幕分辨率 × 4B | 双缓冲；可按需降为 RGB565 |
| 主题切换 | ≤ 300 ms | 避免全屏重绘风暴 |

降级策略：GPU 不可用/初始化失败时自动回 CPU；低内存时降采样（如 720p 渲染后放大）、关闭阴影/动画、16bpp 输出、减少字体缓存。

### 5.6 GPU 合成路径（可选）

v1 在 S6 上尝试 Adreno 618，但不把 GPU 作为交付前提：

1. **探测**：`/dev/kgsl-3d0`、`/dev/dri/card0`、GPU 固件、vendor EGL/GLES 库；`eglInitialize` + pbuffer/FBO 自检。
2. **合成**：LVGL 仍软件绘制；脏区上传为纹理；GPU 做缩放、旋转、透明度、窗口合成；DRM plane page flip。
3. **回退**：探测失败、EGL 初始化失败、首帧超时、GPU hang/内存不足时，切回 CPU 路径并记录。
4. **增强**：MD3 阴影/模糊/过渡可在 GPU 路径增强；CPU 路径用轻量近似。
5. **边界**：1.0 只承诺“GPU 合成”可选；完整 GPU 控件渲染（LVGL draw unit）作为后续。

细节、EGL/DRM 方案与验收见 `docs/07-gpu-acceleration.md`。

---

## 6. 系统服务

### 6.1 grp-storaged

职责：

- 枚举 `/sys/class/block`，识别磁盘、分区、dm 设备、loop、UFS/eMMC/SD/USB。
- 解析 GPT/MBR，读取分区表；备份/恢复 GPT 头与表。
- 读取 Android `super` 分区 metadata（`liblp`），列出 dynamic partitions、槽位、组、剩余空间。
- 按 fstab 与适配器挂载 ext4/f2fs/exfat/vfat/ntfs/erofs/squashfs/iso9660。
- 管理 dm-linear/dm-crypt/dm-verity 设备；卸载、重新挂载、只读保护。
- 提供文件操作 API：stat/list/copy/move/delete/checksum；大文件流式处理。
- 磁盘健康：读 SMART（USB/UFS 视设备支持）、坏块、剩余空间、文件系统错误。

安全策略：

- 内部分区默认只读挂载；写操作需要显式“解锁写入”。
- 格式化/清空/改分区表需要输入设备 codename 或勾选多项确认。
- 所有写操作前记录原分区表/关键头到 `/tmp/grp/rollback/` 或外部介质。

### 6.2 grp-cryptd

这是难度最高的模块，按设备分层交付：

| 能力 | 说明 | 首版范围 |
|---|---|---|
| FDE（legacy） | dm-crypt + footer，密码解密 | 支持参考旧设备 |
| FBE（metadata encryption） | keymaster/keymint 解 wrapped key，dm-crypt 挂 metadata，fscrypt 安装 user key | 先做 1–2 台 Qualcomm 设备 |
| FBE（user credential） | gatekeeper 校验 + keymaster 派生 | 与上同期 |
| 只读原始备份 | 不解密，按块备份加密 userdata | 所有设备可用 |
| 多用户/工作资料 | 后续 | 1.x |

实现要点：

- 通过 `hwservicemanager`/AIDL 启动并连接 vendor keymaster/keymint、gatekeeper HAL；不同 Android 版本接口不同，适配器声明 `crypto.hal = "keymaster_4_1"` 等。
- 复用 AOSP `libkeymaster`/`libgatekeeper` 客户端与 `fscrypt` 控制接口；不复制 TWRP 代码。
- 密钥只在内存中保留会话；退出/超时清零；日志不打印密钥材料。
- 解密失败时给出明确原因：密码错误、HAL 不可用、metadata 损坏、设备不支持；提供“只读原始备份”出口。

### 6.3 grp-backupd

#### 归档格式 `.grpbak`

```text
backup.grbak/
├── manifest.cbor          # 设备、分区、文件系统、时间、工具版本
├── chunks/                # 内容分块存储（FastCDC）
│   ├── ab/abcdef...       # 压缩/加密后的块
├── index/                 # 分区/文件 → chunk 列表
├── checksums.blake3
└── signature.ed25519      # 可选，备份完整性
```

特性：

- 块级备份：读取分区（支持 sparse），按内容分块，zstd 压缩，BLAKE3 校验。
- 文件级备份：遍历挂载点，保留权限/时间/xattr/SELinux label（尽力）。
- 去重：同一备份内与跨备份（可选）按 chunk 哈希去重。
- 加密：Argon2id 派生密钥 + XChaCha20-Poly1305；密码/密钥文件两种模式。
- 断点续传：manifest 记录已完成 chunk；拔出介质后可继续。
- 校验：备份后抽检/全检；还原前校验目标 chunk。
- 浏览：桌面可挂载 `.grpbak` 为只读虚拟文件系统，按文件恢复。
- 兼容：TWRP 备份导入作为可选插件，不进入核心。

#### 还原

- 整分区还原、文件级还原、选择性还原。
- 还原前自动备份目标分区表/关键 boot 分区（可关闭）。
- 校验镜像/归档与设备 codename，防止刷错机型。
- 失败可回滚到操作前状态；断电后下次启动提示“未完成的操作”。

### 6.4 grp-flashd

能力：

- 镜像识别（v1）：recovery/boot/dtbo/vbmeta/system/vendor、sparse、OTA zip、raw；1.x 再加 vendor_boot/init_boot/super/payload.bin。
- 目标选择：按分区名自动匹配；v1 以 A-only recovery/boot 为主；A/B 槽位在 1.x 加入。
- 刷写流程：预检（大小、哈希、目标、电量、空间）→ 备份 → 写入 → 回读校验 → 更新 AVB/槽位 → 记录。
- A/B（1.x）：`boot_control` HAL 切换槽位、标记启动成功、回滚。
- OTA：`update_engine_sideload` / `update_engine` 客户端处理 payload；支持 `--wipe` 可选。
- 动态分区：`fastbootd` 管理逻辑分区；`liblp` 读取/修改 metadata；`lpmake`/`lpflash` 工具。
- AVB：`avbtool` 查询/校验/签名；默认不关闭 verity；关闭需工程模式 + 明确警告。
- 刷机包：`.grppkg` 安装器与“Legacy ZIP 兼容插件”（AOSP updater/edify 沙箱）分开发布。
- 回滚：保留 boot/dtbo/vbmeta 原镜像到外部介质或 `/tmp`；提供“一键回到刷机前”。

### 6.5 grp-netd

- Wi-Fi：`wpa_supplicant` + 控制接口；扫描、连接、隐藏 SSID、WPA2/WPA3（视驱动）、静态 IP、代理。
- 以太网：USB-C 网卡/RNDIS；DHCP 或静态。
- 远程：
  - `grp-remoted`：HTTP + WebSocket，浏览器访问设备桌面；PIN + 只读/控制两种模式；默认只绑定 USB/RNDIS 或局域网，需手动开启。
  - SSH/SFTP：dropbear，密钥/密码登录；用于批量脚本与文件传输。
  - VNC 可选（后续）。
- 网络备份：SMB2/WebDAV/NFS 客户端；先做 SMB 与 WebDAV，NFS 后续。
- 防火墙：仅允许显式开启的服务端口；会话超时自动关闭。

### 6.6 grp-usbd

- ConfigFS gadget 组合：ADB、fastbootd、MTP、UMS、RNDIS/ECM、串口。不同设备 UDC 名称与控制器能力不同，由适配器描述。
- UMS：把 SD/USB/分区以块设备暴露给主机，适合镜像级备份。
- MTP：浏览挂载点，传输文件；复用 AOSP MTP 库或自实现轻量 MTP responder。
- ADB：保留 `adbd`，GRP 增加 `grp` 命令行工具（`grp backup`、`grp flash`、`grp info`）。
- USB 串口：调试与无屏设备维护。

### 6.7 grp-logd

- 环形缓冲 + 文件落盘（`/tmp/grp/log`，可导出）。
- 来源：内核 `dmesg`、init、各服务、UI、插件。
- 审计日志单独文件，记录危险操作与结果。
- 崩溃转储：服务崩溃时保存 backtrace（symbolized 需带符号包）。
- 一键导出到 USB/SD/网络，生成诊断包（脱敏）。

---

## 7. 插件与脚本

### 7.1 插件包 `.grppkg`

```text
plugin.grppkg (zip)
├── manifest.toml
├── bin/<arch>/plugin.so | plugin
├── ui/main.json              # 声明式界面（可选）
├── scripts/*.lua             # 自动化（可选）
├── assets/
└── signature.ed25519
```

`manifest.toml`：

```toml
id = "org.example.diskhealth"
name = "Disk Health"
version = "1.0.0"
api = 1
arch = ["arm64-v8a"]
entry = "bin/arm64-v8a/plugin"
capabilities = ["storage.read", "ui.window", "log.write"]
min_grp = "0.1.0"
```

### 7.2 运行模型

- 每个插件在 `grp-plugin-host` 子进程中运行；SELinux domain `grp_plugin`；seccomp 限制系统调用。
- 插件通过 IPC 调用 `storage.read`、`ui.window` 等能力；能力在安装/首次运行时展示，用户确认。
- 插件 UI 两种方式：
  1. 声明式 JSON（表单、列表、进度、日志），由 GRP UI 渲染，安全且风格统一；
  2. 原生绘制表面（共享内存 + 提交绘制命令），适合复杂工具，需要额外审核。
- 插件崩溃只影响自身；`grpd` 记录并提示。

### 7.3 Lua Recipe

- Lua 5.4，沙箱化；默认无 `os.execute`、无任意文件系统访问。
- API：`grp.fs`、`grp.partition`、`grp.backup`、`grp.flash`、`grp.net`、`grp.ui`、`grp.log`、`grp.util`。
- 示例：

```lua
-- 插入 U 盘后自动备份 boot 与 persist
local target = grp.fs.wait_for_external()
if target then
  grp.backup.create{
    name = "auto-" .. grp.time.stamp(),
    partitions = {"boot", "persist"},
    target = target .. "/GRP/backups",
    compress = "zstd",
  }
end
```

- Recipe 可绑定事件：启动完成、插入介质、网络就绪、电池高于阈值、按键组合。
- 所有 Recipe 执行写入审计日志；危险 API 需要能力声明。

### 7.4 插件商店

- 静态索引（签名 JSON）+ 离线包；首版不做中心化账号体系。
- 索引包含：ID、版本、架构、能力、哈希、签名、兼容的 GRP 版本。
- 安装前展示能力与风险；卸载即删除。

---

## 8. 配置与数据模型

| 文件/目录 | 位置 | 生命周期 |
|---|---|---|
| `grpdev.toml` | 镜像内 `/grp/grpdev.toml` | 随镜像 |
| `grp.conf` | 镜像内 `/grp/grp.conf`，可被外部覆盖 | 随镜像 |
| 用户设置 | `/tmp/grp/settings.json` | 本次启动 |
| 日志 | `/tmp/grp/log/` | 本次启动，可导出 |
| 插件 | 外置介质 `/GRP/plugins/` 或镜像内 | 持久（外置） |
| 备份 | 用户选择（USB/SD/网络） | 持久 |
| 回滚镜像 | 外置介质 `/GRP/rollback/` 或 `/tmp` | 本次/持久 |

说明：recovery 的 `/data` 通常加密或不可用，GRP 不依赖它保存配置；需要持久化时使用外置介质或设备已有的未加密分区（由适配器声明，默认关闭）。

---

## 9. 构建系统

### 9.1 双构建模式

| 模式 | 用途 | 技术 |
|---|---|---|
| Host Build | UI/服务日常开发、CI 单测、黄金图 | CMake + Ninja，Linux，SDL2 窗口，stub HAL |
| AOSP Build | 生成设备镜像 | 小型 `repo` manifest + Soong，复用 AOSP recovery 库 |
| Image Assembly | 打包 recovery/boot（v1）；1.x 加 vendor_boot/init_boot | `mkbootimg`、`avbtool`、`lz4`、`cpio` |

### 9.2 构建流程

```text
源码
 ├─ host build ──► grp-shell (SDL) ──► 黄金图/单测
 └─ aosp build ──► grpd/services/UI ──► ramdisk ──► boot.img ──► fastboot boot
                                                   └─► ota.zip
```

- 固定工具链与依赖版本；所有第三方库锁定 commit + 哈希。
- 构建可复现：`SOURCE_DATE_EPOCH`、稳定排序、去随机化；发布产物带 SBOM。
- CI：
  - PR：格式、静态分析、单测、host 构建、黄金图、许可证扫描。
  - Nightly：参考设备镜像、QEMU 冒烟、体积预算、模糊测试 10 分钟。
  - Release：签名、设备矩阵、回归、发布说明。

### 9.3 仓库结构

```text
build/
  aosp/            # manifest、BoardConfig 片段、soong
  cmake/           # host build
  image/           # mkbootimg/avbtool 封装
  ci/
core/
  grpd/ ipc/ config/ log/ init/
ui/
  comp/ render/ toolkit/ wm/ shell/ apps/ theme/ fonts/
gpu/
  probe/ egl/ compose/ fallback/
services/
  storaged/ cryptd/ backupd/ flashd/ netd/ usbd/
plugins/
  sdk/ host/ samples/ pack/
device/
  qcom/sm7150/  # v1 唯一目标；通用框架在 device/common
tools/
  grp-port/ grp-pack/ grp-flash/ grpctl/
tests/
  unit/ golden/ integration/ fuzz/ farm/
```

---

## 10. 测试与质量

| 层级 | 内容 | 工具 |
|---|---|---|
| 单元 | IPC、布局、解析器、归档、分区表 | GoogleTest |
| 黄金图 | 主题/语言/分辨率矩阵渲染对比 | 自研 headless + 像素 diff |
| 集成 | 服务协作、挂载 loop 设备、备份/还原 | host + QEMU |
| 设备 | 启动、显示、触摸、USB、刷机 | 设备农场 + 串口/继电器 |
| 模糊 | 镜像解析、归档、插件包、UI JSON | libFuzzer/AFL++ |
| 故障注入 | 断电、拔盘、坏块、低电量 | 测试夹具 + 真机 |
| 性能 | 启动、帧时间、吞吐、内存 | 基准脚本 + 阈值门禁 |

设备农场建议（v1 以 S6 为主）：

- 设备：USB 集线器 + 可控电源 + 串口（如可用）+ 摄像头（看屏幕）或 `grp-screenshot`。
- 任务：`fastboot boot`、`fastboot flash recovery`、自动点击、抓日志、截图、断电重启。
- 破坏性测试只在“牺牲设备”上跑；日常回归用只读/备份类用例。
- 响应式测试：主机模拟器切换手机/平板尺寸与 DPI；S6 真机跑手机布局。

---

## 11. 故障与恢复

- **看门狗**：`grpd` 监控服务；UI 无响应 10 s 重启 UI；关键服务连续失败进入 Safe 模式。
- **Safe 模式**：只读挂载、关闭插件/网络、保留 ADB 与日志导出。
- **Rescue 模式**：最小界面提供“挂载/备份/导出日志/重启”。
- **操作日志**：刷机/分区/格式化前写 journal；异常断电后提示“检测到未完成操作”，给出回滚或继续。
- **回滚点**：boot/dtbo/vbmeta/分区表在操作前备份；默认保留最近一次。
- **降级**：新版本启动失败连续 2 次，自动回退到上一版 GRP（若镜像支持 A/B 或保留副本）。

---

## 12. 关键取舍

1. **不做完整 Android framework**：换取启动速度、体积可控、无 Java/SystemUI 依赖。
2. **CPU 渲染保底，GPU 尽力加速**：Adreno 618 路径可选项；软件渲染保证所有功能可用、可测试，GPU 失败自动回退。
3. **Android 式 Home 而非 Windows 桌面**：换取手机/平板自然交互；平板/键鼠再叠加任务栏与窗口。
4. **多进程而非单体**：换取故障隔离与可测试性，代价是 IPC 设计和启动编排复杂度。
5. **Unix socket 而非 binder**：换取主机可模拟与 bring-up 速度；HAL 仍用官方 binder 客户端。
6. **LVGL 作为控件/渲染基础，自研窗口管理层**：换取 MIT 许可证、体积与交付速度；桌面感来自 `grp-wm`/Shell/应用，而不是重写栅格化。Cairo 自研控件作为备选，仅在 P0 数据表明 LVGL 不足时启用。
7. **单 SoC 起步**：v1 只做 SM7150/S6，把启动、显示、GPU、存储、刷机全打通，再扩平台。
