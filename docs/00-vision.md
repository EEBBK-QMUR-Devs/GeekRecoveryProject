# 00 · 愿景与范围

## 1. 项目定义

GRP（GeekRecoveryProject）是运行在 Android recovery 启动环境中的新一代用户空间。它复用设备已有的 Linux 内核、驱动、vendor HAL 与设备树，替换 recovery 侧的全部用户态组件。

一句话：**能力像 PE，桌面像 Android，设计用 MD3。**

- **能力像 PE**：文件管理、磁盘管理、备份还原、刷机中心、终端、网络、远程维护、插件与脚本。
- **桌面像 Android**：状态栏、桌面图标网格、Dock、应用抽屉、最近任务、通知/快捷设置；手机全屏、平板分栏/任务栏，接键盘鼠标时可进入窗口模式。
- **设计用 MD3**：Material Design 3 的色彩角色、字体阶梯、形状、状态层与动效；手机/平板响应式布局。
- **第一版锁定 SM7150**：Qualcomm Snapdragon 730/730G（Adreno 618），参考设备 EEBBK S6（SM7150P，vendor model S6）。

## 2. 第一版范围（v1）

| 项目 | 决定 |
|---|---|
| SoC | **只做 SM7150**，不并行适配其他平台 |
| GPU | Adreno 618，按“尽力加速”处理；CPU 回退始终可用 |
| 参考设备 | EEBBK S6（SM7150P，vendor model S6），A-only，独立 recovery 分区 |
| 启动 | v1 以 recovery 分区为主；`fastboot boot` 用于开发验证 |
| 屏幕 | 1600×2176 @60，320 dpi；响应式适配手机与平板布局 |
| 内核/底座 | Android 9–11 时代内核 4.14 + vendor HAL；v1 不覆盖 GKI/vendor_boot/init_boot |
| 桌面 | Android 风格 Home + 应用抽屉 + 最近任务 + 通知/快捷设置；平板任务栏/分栏 |
| 设计 | MD3；浅色/深色；种子色；字体缩放；减少动效 |
| 许可证 | GPL-3.0-or-later；社区项目，不按厂商采用或闭源集成做取舍 |
| 1.0 目标 | S6 + 1–2 台同 SoC 机型通过验收；核心功能完整；GPU 路径有明确结论 |

## 3. 目标

### 3.1 产品目标

1. **Android 式好用**：常用任务（备份、还原、刷 boot/OTA、传文件、看日志）在 3 次点击内完成；危险操作有预检与恢复路径。
2. **手机/平板都顺手**：手机单栏大按钮，平板双栏 + 任务栏；同一应用按断点重排，不做“手机界面硬拉伸”。
3. **MD3 一致**：颜色、字体、圆角、层级、状态反馈统一；浅色/深色/种子色可切换。
4. **可扩展**：签名插件 + Lua 自动化 + 声明式 UI；第三方可以发布磁盘工具、ROM 安装器、诊断工具。
5. **GPU 尽力**：在 S6 上尝试 Adreno 618 加速；失败自动回退，不影响功能。
6. **可维护**：设备差异集中在 `grpdev.toml`；核心不为单一机型写分支。

### 3.2 工程目标

- 冷启动到可交互 Home ≤ 8 秒（S6，UFS/eMMC 正常状态）。
- 1080p CPU 路径稳定 30 FPS；GPU 合成路径目标 60 FPS。
- 输入到反馈 ≤ 50 ms。
- 核心 ramdisk 压缩后 ≤ 40 MB，给字体、主题、GPU 库留出空间。
- 备份吞吐 ≥ 80 MB/s（USB 3.0 / 内置存储参考）。
- 手机/平板两套断点布局通过黄金图与真机/模拟器验收。
- 每台 v1 设备通过统一验收清单。
- 同一套 UI/服务在 Linux 主机模拟器与 S6 上行为一致。

## 4. 非目标

- v1 不适配 SM7150 以外的 SoC；GKI、vendor_boot、init_boot、A/B 机型放到 1.x/2.0。
- 不做完整 Android 系统启动；GRP 只运行 recovery 用户空间。
- 不替代 bootloader、fastboot、EDL/Download Mode。
- 不承诺所有 SM7150 设备的 GPU 都能启用。
- 不加入完整 Android 应用兼容层；不做 APK 运行器。
- 不做游戏、影音娱乐等与维护无关的重型应用。
- 不静默绕过 verified boot；影响完整性的操作必须显式提示并记录。

## 5. 用户与场景

| 用户 | 场景 | GRP 的价值 |
|---|---|---|
| 玩机用户 | 刷 ROM、备份、换分区、救砖 | Android 式桌面、图形化刷机、分区可视化、一键备份到 U 盘 |
| 维修人员 | 批量检测、导数据、清机、远程协助 | 远程桌面、网络备份、日志导出、设备信息面板 |
| ROM/内核开发者 | 快速迭代 boot/recovery、抓日志 | 终端、ADB/fastbootd、镜像解包/重打包、脚本自动化 |
| 设备维护者 | 给 SM7150 机型做适配 | `grp-port` 生成适配器、统一验收、社区共享 |
| 普通用户 | 系统起不来时抢救数据 | 只读挂载、文件级备份、导出到 SD/U 盘、远程指导 |

## 6. 与 TWRP 的核心差异

| 维度 | TWRP | GRP |
|---|---|---|
| 定位 | recovery + 刷机工具 | recovery 上的 Android 式桌面维护平台 |
| 桌面 | 全屏页面、列表、滑动确认 | 状态栏、图标网格、Dock、应用抽屉、最近任务、通知/快捷设置；平板任务栏/分栏 |
| 设计 | 传统 recovery 风格 | MD3 色彩/字体/形状/状态层/动效；手机/平板响应式 |
| 架构 | 单体 recovery 进程 + 编译期开关 | 多进程服务 + 稳定 IPC + 设备适配器 |
| 扩展 | 编译进镜像、主题/少量脚本 | 签名插件包、Lua 自动化、声明式 UI |
| 网络 | 部分机型 Wi-Fi / MTP | Wi-Fi/以太网/RNDIS + 远程桌面 + SSH/SFTP + 网络备份 |
| 备份 | tar 风格、机型差异大 | 分块去重、压缩、加密、校验、断点续传、可挂载浏览 |
| 设备 | 多机型广覆盖 | v1 只做 SM7150，把 S6 做透 |
| GPU | 基本不用 | Adreno 618 尽力加速，CPU 回退 |
| 可测试性 | 主要靠真机 | 主机模拟器 + 黄金图 + S6 设备农场 + 模糊测试 |
| 许可证 | GPLv3 | GPLv3；独立实现，不 fork TWRP |

## 7. 关键约束

1. **SM7150 / S6 是唯一 v1 目标**：内核 4.14、A-only、独立 recovery 分区、Adreno 618、1600×2176 @60，320 dpi；先把这一台做透。
2. **没有完整 Android framework**：没有 SystemUI、Launcher、WebView、Java runtime；UI 与服务用 C/C++ 实现。
3. **图形能力有限**：recovery 内核可能没有完整 GPU 驱动/固件，vendor EGL 在没有 SurfaceFlinger 的环境下能否呈现仍是未知数；CPU 渲染是保底。
4. **ramdisk 空间有限**：recovery 分区大小固定；核心必须可裁剪，字体/主题/GPU 库按需加载。
5. **SELinux 与 vendor HAL**：keymaster/keymint、health、boot_control 接口按 Android 9–11 版本适配；解密逐设备验证。
6. **响应式不是缩放**：手机/平板布局要重排，不是把 1080p 界面拉大。
7. **物理访问即最高权限**：GRP 的重点是透明、可审计、可回滚，不假装能抵抗物理攻击者。
8. **许可证**：GRP 原创代码 GPLv3；AOSP 组件 Apache-2.0；内核 GPLv2；vendor blob/GPU 固件单独分发；TWRP 同为 GPLv3，但 GRP 不 fork、不复制其代码。

## 8. 成功标准

### 0.1（技术预览）

- S6 通过 `fastboot boot` 或 recovery 分区启动 GRP；
- Android 式 Home、应用抽屉、最近任务、通知/快捷设置、Files（只读）、Terminal、Logs 可用；
- 能识别块设备、分区表、文件系统；
- 手机/平板两套布局在主机模拟器可切换；
- GPU 探测报告明确：可用/不可用/回退原因。

### 1.0（首个稳定版）

- S6 + 1–2 台 SM7150 机型通过验收；
- 备份/还原、镜像刷写、recovery 分区回滚、OTA/GSI（按机型）可用；
- 至少 S6 的 FBE/FDE 解密有明确结论（可用或给出只读原始备份路径）；
- Wi-Fi/USB 网络备份 + 远程桌面可用；
- 插件 SDK 与 3 个示例插件发布；
- MD3 手机/平板布局通过黄金图与可访问性检查；
- GPU 路径在 S6 上有结论：启用、部分启用或明确回退；
- 刷入 recovery 前完成 ≥5 次 `fastboot boot` 验证；system/boot 不被主动写入；
- 通过安全评审、许可证审计、30 天稳定性 soak；
- 有可复现的发布流水线和回滚方案。

## 9. 术语

| 术语 | 含义 |
|---|---|
| SM7150 | Qualcomm Snapdragon 730/730G 平台，Adreno 618 |
| S6 | EEBBK S6（SM7150P） 的设备代号，v1 参考设备 |
| GRP Home | Android 式桌面：状态栏、图标网格、Dock、应用抽屉、最近任务 |
| GRP Shell | Home + 窗口/分栏/任务栏管理的运行时 |
| MD3 | Material Design 3 设计系统 |
| 响应式 | 手机/平板/大屏按断点重排布局 |
| Device Adapter | `device/qcom/sm7150/grpdev.toml` 等设备描述 |
| Plugin | 签名的 `.grppkg`，在受控进程中运行 |
| Recipe | Lua 自动化脚本 |
| GPU 合成 | LVGL 软件绘制后，用 Adreno 做缩放/旋转/透明度合成 |
