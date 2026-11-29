# GeekRecoveryProject (GRP)

<p align="center"><img src="assets/branding/grp-icon-192.png" width="128" alt="GRP icon"></p>

<p align="center"><img src="artifacts/screenshots/grp-device-recovery-zh.png" width="360" alt="GRP Home running on the SM7150 device"></p>

<p align="center"><img src="artifacts/screenshots/grp-standalone-recovery-en.png" width="360" alt="Standalone GRP recovery on SM7150"></p>

> Android recovery 上的“迷你 PE”：保留设备内核与驱动，重建用户空间。  
> 第一版锁定 **Qualcomm SM7150（Snapdragon 730/730G，Adreno 618）**，以 **EEBBK S6（SM7150P，vendor model S6）** 为参考设备。

## 1. 定位

GRP 是一套运行在 Android recovery 环境中的轻量桌面系统：

- **能力像 PE**：文件管理、磁盘管理、备份还原、刷机、终端、网络、远程维护、插件与脚本。
- **桌面像 Android**：状态栏、应用图标、桌面 Dock、应用抽屉、最近任务、通知/快捷设置；手机全屏、平板分栏/任务栏，键盘鼠标下可进入窗口模式。
- **设计用 MD3**：Material Design 3 的色彩角色、字体阶梯、圆角/层级、状态层与动效；手机/平板响应式布局。
- **GPU 尽力加速**：优先尝试 SM7150 的 Adreno 618（kgsl/msm + vendor EGL），失败自动回退 CPU 渲染。

## 2. 第一版范围（v1）

| 项目 | 决定 |
|---|---|
| SoC | **只做 SM7150**；不并行适配其他平台 |
| GPU | Adreno 618；可选加速路径，CPU 回退始终可用 |
| 参考设备 | EEBBK S6（SM7150P，vendor model S6），A-only，独立 recovery 分区 |
| 启动方式 | v1 以 recovery 分区为主，`fastboot boot` 用于验证 |
| 屏幕 | 1600×2176 @60，320 dpi，响应式适配手机/平板布局 |
| 系统底座 | Android 9–11 时代内核 4.14 + vendor HAL；v1 不覆盖 GKI/vendor_boot/init_boot |
| 桌面 | Android 风格 Home + 应用抽屉 + 最近任务 + 通知/快捷设置；平板任务栏/分栏 |
| 设计 | MD3；浅色/深色；种子色；字体缩放；减少动效 |
| 1.0 目标 | S6 + 1–2 台同 SoC 机型通过验收；核心功能完整；GPU 路径有明确结论 |

## 3. 不是什么

- 不做 TWRP 的 fork，也不复制 TWRP 代码；架构与交互独立实现。
- 不把完整 Android framework、SystemUI、Launcher 塞进 recovery。
- 不在 v1 追多 SoC、多机型；SM7150 做透之后再扩。
- 不承诺所有 SM7150 设备的 GPU 都能启用；探测失败按 CPU 路径交付。
- 不做“一键 Root/破解”单点工具；GRP 是维护平台。

## 4. 设计原则

1. **内核/驱动复用，用户空间全新**：设备差异集中在 `grpdev.toml`。
2. **Android 式桌面**：状态栏、图标网格、Dock、应用抽屉、最近任务、通知/快捷设置；平板加任务栏与分栏。
3. **响应式**：手机单栏、平板双栏、大屏任务栏/窗口；同一套应用按断点重排。
4. **MD3**：颜色角色、字体阶梯、形状、状态层、动效统一由 token 驱动。
5. **服务化**：存储、加密、备份、刷机、网络、USB 独立进程；单服务崩溃不拖垮桌面。
6. **默认可恢复**：预检、二次确认、校验、回滚点、审计日志。
7. **GPU 可选**：有 Adreno 加速更好，没有也能用；UI 正确性不依赖 GPU。
8. **可测试**：主机模拟器 + S6 真机 + 黄金图 + 模糊测试。

## 5. 架构速览

```mermaid
flowchart TB
  subgraph SHELL["GRP Home / Shell"]
    HOME["Home · Dock · 应用抽屉 · 最近任务 · 通知/快捷设置"]
    APPS["Files · Disks · Backup · Flash · Terminal · Settings · Network · Logs"]
  end

  subgraph SERVICES["GRP Services"]
    GRPD["grpd：生命周期 · IPC · 权限 · 配置"]
    STORAGED["grp-storaged：块设备/挂载/分区"]
    CRYPTD["grp-cryptd：FDE/FBE 解密"]
    BACKUPD["grp-backupd：备份/还原"]
    FLASHD["grp-flashd：镜像/OTA/AVB"]
    NETD["grp-netd：Wi-Fi/以太网/远程"]
    USBD["grp-usbd：ADB/MTP/UMS/RNDIS"]
    LOGD["grp-logd：日志/审计"]
  end

  subgraph PLATFORM["Android Recovery Platform"]
    AOSP["libfs_mgr · liblp · libcutils · adbd · fastbootd"]
    HAL["Vendor HAL：keymaster/keymint · health · boot_control"]
    GPU["grp-gpu：kgsl/msm · vendor EGL（可选）"]
  end

  KERNEL["Linux 4.14 + SM7150 vendor modules + firmware"]

  SHELL --> GRPD
  GRPD --> SERVICES
  SERVICES --> AOSP
  SERVICES --> HAL
  SERVICES --> GPU
  AOSP --> KERNEL
  GPU --> KERNEL
```

## 6. 规划文档

| 文档 | 内容 |
|---|---|
| [docs/00-vision.md](docs/00-vision.md) | 项目定义、v1 范围、目标/非目标、用户场景、成功标准 |
| [docs/01-architecture.md](docs/01-architecture.md) | 启动链、进程模型、Android 式 Shell、存储/备份/刷机/网络/插件、构建与测试 |
| [docs/02-roadmap.md](docs/02-roadmap.md) | P0–P5 里程碑、SM7150 交付物、退出标准、团队与指标 |
| [docs/03-decisions.md](docs/03-decisions.md) | 许可证、UI 栈、Android 式 Shell、IPC、备份格式、GPU、插件模型等 ADR |
| [docs/04-device-porting.md](docs/04-device-porting.md) | SM7150/S6 适配、schema、移植流程、验收清单 |
| [docs/05-security-licensing.md](docs/05-security-licensing.md) | 威胁模型、插件沙箱、备份加密、AVB 透明性、许可证边界 |
| [docs/06-ui-design.md](docs/06-ui-design.md) | MD3 设计系统、Android 式桌面、手机/平板响应式规范 |
| [docs/07-gpu-acceleration.md](docs/07-gpu-acceleration.md) | SM7150/Adreno 618 GPU 探测、EGL/DRM 合成、回退与验收 |
| [docs/08-recovery-debug-and-flash-gate.md](docs/08-recovery-debug-and-flash-gate.md) | recovery ADB 调试、`fastboot boot` 验证、刷入门禁与回滚 |
| [docs/09-build-and-run.md](docs/09-build-and-run.md) | 构建命令、设备端 offscreen、P0 recovery 镜像、dd 写入与回滚 |
| [docs/10-device-test-log.md](docs/10-device-test-log.md) | 2026-11-27 实测：P0 失败/恢复、TWRP 内 GRP 运行成功、截图与结论 |
| [docs/11-gap-audit.md](docs/11-gap-audit.md) | 当前缺口审理：启动、AA、动画、GPU、服务与下一步顺序 |
| [docs/12-install-twrp-payload.md](docs/12-install-twrp-payload.md) | 当前版本的安全安装：TWRP 载荷、启动/恢复、分区保持原样 |
| [docs/13-arch-linux-rootfs.md](docs/13-arch-linux-rootfs.md) | 在 SM7150 上跑 Arch Linux + XFCE 的三种路径与 chroot PoC |
| [docs/14-boot-rejection-analysis.md](docs/14-boot-rejection-analysis.md) | recovery 被 bootloader 退回 fastboot 的根因：缺 DTB、id、dtbo AVB footer |
| [docs/15-performance-and-gpu.md](docs/15-performance-and-gpu.md) | 实测帧时间、CPU bilinear 瓶颈、GPU/EGL 0x3003 与硬件缩放尝试 |
| [docs/16-arch-gnome-native.md](docs/16-arch-gnome-native.md) | 用 GRP/recovery 启动原生 Arch + GNOME 的三条路线与难点 |
| [docs/17-userdata-repartition-64g.md](docs/17-userdata-repartition-64g.md) | 从 userdata 划出 64 GiB：文件镜像、缩分区、外置介质与风险 |

## 7. 仓库规划

```text
GeekRecoveryProject/
├── build/            # AOSP 集成、CMake、镜像打包、CI 脚本
├── core/             # grpd、IPC、配置、日志、init 集成
├── ui/               # LVGL、grp-wm、MD3 主题、Home/应用
├── gpu/              # GPU 探测、EGL/GLES 合成、回退
├── services/         # storage / crypt / backup / flash / net / usb
├── plugins/          # 插件 SDK、宿主、示例、打包工具
├── device/           # 通用框架 + qcom/sm7150（v1 唯一目标）
├── external/         # 固定版本第三方依赖
├── tools/            # grp-port、grp-pack、grp-flash、镜像工具
├── tests/            # 单元、集成、黄金图、模糊测试
└── docs/
```

当前状态：**standalone recovery 已启动成功**。修正 DTB、boot image id、dtbo 内层 AVB footer 后，签名的 P0 镜像被 bootloader 接受，GRP 直接作为 recovery 用户空间启动；1600×2176 原生渲染、ADB root、中英文/MD3/响应式 Home 正常。下一步是触摸/动画真机验收、GPU、以及连续启动验证。详见 [docs/10-device-test-log.md](docs/10-device-test-log.md)。

## 8. 许可证

GRP 原创代码采用 **GPL-3.0-or-later（GPLv3）**。这是社区产品，不按厂商采用或闭源集成做取舍；AOSP 组件、内核、vendor blob、GPU 固件/驱动与第三方库分别遵循其原许可证。TWRP 代码不进入本仓库；详细边界见 [docs/05-security-licensing.md](docs/05-security-licensing.md)。
