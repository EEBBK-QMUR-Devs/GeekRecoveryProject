# 03 · 技术决策（ADR）

> 状态说明：**Accepted** 表示当前按此执行；**Provisional** 表示方向确定但需 P0 数据验证；**Open** 表示仍需调研。
>
> v1 边界（与 [00-vision.md](00-vision.md)、[02-roadmap.md](02-roadmap.md) 一致）：
>
> - 平台只做 **Qualcomm SM7150**（Snapdragon 730/730G，Adreno 618），设备只做 **2–3 台同 SoC 机型**，不追 10+。
> - 启动形态只做 **A-only + 独立 recovery 分区**；GKI、`vendor_boot`、`init_boot`、A/B 槽位放到 1.x/2.0。
> - 许可证基线 **GPL-3.0-or-later**：社区项目，不按厂商采用或闭源集成做取舍。
>
> 所有决策在 P0 结束评审一次；涉及许可证的条目在每次发布前复核。

---

## ADR-001 · 原创代码采用 GPL-3.0-or-later，TWRP 保持独立实现

**状态：Accepted**

**背景**：GRP 是社区项目，目标是让改动回馈到公共代码库，而不是给闭源产品或厂商工具链做“可摘取的组件”。同时必须把 AOSP 组件、Linux 内核、vendor blob、GPU 固件和 TWRP 的许可证边界分清。

**决策**：

- **GRP 原创代码**（`core/`、`ui/`、`services/`、`gpu/`、`tools/`、插件 SDK 的宿主与示例）统一采用 **GPL-3.0-or-later**：
  - 仓库根 `LICENSE` 为 GPLv3 全文；每个源文件头写 `SPDX-License-Identifier: GPL-3.0-or-later`。
  - 不设 Apache-2.0 双许可，也不做把版权集中后转授权的 CLA；贡献者保留版权，DCO 签署即可。
- **AOSP recovery 库**（`libfs_mgr`、`liblp`、`libcutils`、`libbase`、`libsparse`、`adbd`、`fastbootd` 等）为 Apache-2.0。Apache-2.0 与 GPLv3 兼容（FSF 认可的单向兼容），链接进 GPLv3 作品后**整体按 GPLv3 分发**；保留 Apache-2.0 NOTICE 与修改标记。
- **Linux 内核**为 GPLv2，放在独立仓库/独立构建产物中；内核与 GRP 用户空间通过系统调用、`/dev`、`/sys`、`procfs` 交互，不互相链接。随镜像提供内核对应源码的获取方式与构建脚本。
- **vendor blob / HAL**（闭源 `.so`、`keymaster/keymint`、`gatekeeper`、`health` 等）与 **Adreno GPU 固件**按厂商条款单独分发，默认不提交到本仓库；它们不在 GPLv3 覆盖范围内，由设备适配器以“可替换的外部依赖”方式引用（详见 [05-security-licensing.md](05-security-licensing.md)）。
- **TWRP 同为 GPLv3，但 GRP 不是它的 fork**：不复制其 C/C++ 源码、资源、主题、脚本，也不把其二进制打进发布物；只使用公开的硬件事实（分区布局、fstab、内核路径）与设备树数据。两者许可证相同，但代码来源与实现路径独立。
- **插件**：宿主 API 与 SDK 头文件随 GRP 以 GPL-3.0-or-later 提供；独立进程插件按其自身许可证分发，进入官方索引前做许可证评审（见 ADR-018）。

**替代方案**：

- Apache-2.0（更容易被闭源产品集成，但与“社区优先、改动回馈”的目标冲突；还要为厂商采用做额外让步，v1 不做）。
- MIT（缺专利条款，且同样利于闭源摘取）。

**后果**：

- 任何分发 GRP 镜像的一方都要提供 Corresponding Source（含构建脚本、打包脚本、安装信息），这是硬性义务；CI 增加许可证扫描与“源码可获取性”检查。
- 镜像“关于”页与发布说明展示许可证、源码地址、构建哈希、内核源码获取方式。
- 商业闭源集成不做专门设计；有这类需求的团队按公开源码自行评估 GPLv3 义务。

---

## ADR-002 · 使用 C++20，关闭异常与 RTTI

**状态：Accepted**

**决策**：

- C++20；`-fno-exceptions -fno-rtti`；错误用 `Result<T, Error>`；RAII 管理资源。
- 格式化/日志用项目内轻量封装，不把大型日志库带进 ramdisk。
- 核心路径避免 `std::iostream` 与过度模板元编程，控制二进制体积。
- 第三方 C 库（FreeType、zstd、libsodium、BLAKE3 等）按原样使用。

**理由**：recovery 环境资源紧、崩溃后恢复要求高；异常/RTTI 增加体积与行为不确定性。C++20 提供 `std::span`、`concepts`、`std::format` 等便利。

**后果**：需要团队统一错误处理风格；与部分第三方 C++ 库集成时需要薄包装层。

---

## ADR-003 · UI 以 LVGL 9 + 自研 Shell/窗口层为主，Cairo 仅作备选

**状态：Provisional（P0 实测后定稿）**

**背景**：目标是“Android 式桌面 + MD3”，而不是把 TWRP 的列表页做美化。LVGL 9 是 MIT、体积小、控件齐全、支持 FreeType/Flex/Grid/动画，适合先跑起来；Cairo/Pango 排版更强但体积大，且在 GPLv3 项目里引入 LGPL 静态链接会额外复杂。

**决策（方向）**：

- 主线：`grp-comp`（DRM/KMS 显示后端 + fbdev 回退）+ `grp-ui`（LVGL 9 控件/布局/主题）+ `grp-shell`（Android 式 Home：状态栏、图标网格、Dock、应用抽屉、最近任务、通知/快捷设置）+ `grp-wm`（大屏/键鼠的窗口栈、焦点、拖动/缩放、分栏）。
- LVGL 只负责控件、布局、绘制与输入分发；**Home、多任务、文件管理器交互由 GRP 自研**，避免“嵌入式设置页”的观感。
- 文本：FreeType + LVGL 字体回退；首版拉丁 + 中文，复杂脚本后续；需要更强排版时再评估 HarfBuzz/Pango。
- 自研扩展控件：虚拟列表（千级文件）、文件网格、终端画布、磁盘分区图、日志流视图。
- 保留 `grp-render` 抽象，后续可接 Cairo/EGL 后端；1.0 不依赖 GPU，也不把 Cairo 作为前置条件。
- P0 做 LVGL vs Cairo 对照；默认 LVGL。只有帧率、内存、中文排版、窗口能力四项里出现两项严重不达标，才切换 Cairo 自研控件。

**P0 验证指标**：

| 指标 | LVGL 方案门槛 | Cairo 对照 |
|---|---|---|
| 1600×2176 典型界面帧时间（CPU） | ≤ 33 ms | 记录 |
| ramdisk 增量 | ≤ 8 MB | 记录 |
| UI 常驻内存 | ≤ 120 MB | 记录 |
| 中文排版/字体回退 | 可接受 | 记录 |
| Home + 应用抽屉 + 最近任务开发成本 | ≤ 5 人周（基于 LVGL 对象） | 评估 |

**后果**：交付速度与体积更稳，许可证更简单；风险是 LVGL 的窗口/排版能力需要自研层补齐。若 P0 不达标，切换 Cairo 只替换控件与渲染层，`grp-wm`/应用逻辑可以保留。

---

## ADR-004 · 服务间 IPC 用 Unix socket + FlatBuffers + fd passing，不用 binder

**状态：Accepted**

**决策**：

- `SOCK_SEQPACKET`，长度前缀 + FlatBuffers；请求/响应/事件；`SCM_RIGHTS` 传 fd。
- `grp-idlc` 生成 C++ 桩；schema 版本化；启动时握手协商。
- 需要 vendor HAL 时仍用官方 libbinder/HIDL/AIDL 客户端，不自己实现 binder 协议。

**理由**：主机模拟器可直接复用；bring-up 不依赖 servicemanager 与 binder SELinux 策略；调试简单；fd passing 适合大块数据。

**后果**：需要自己做服务发现、超时、取消、背压；没有 binder 的现成权限模型，由 capability 层补齐。

---

## ADR-005 · 插件必须签名、独立进程、能力声明

**状态：Accepted**

**决策**：

- `.grppkg` 使用 Ed25519 签名；安装时校验；索引也签名。
- 每个插件在 `grp-plugin-host` 子进程运行，SELinux domain `grp_plugin`，seccomp 限制。
- 能力：`storage.read`、`storage.write`、`flash`、`network`、`ui.window`、`log.write` 等；首次使用需用户确认。
- 插件不直接获得块设备 fd；刷机/分区等由 `grp-flashd` 代理并二次确认。
- 插件崩溃只影响自身；内存/CPU/打开文件数由宿主限制。

**替代方案**：动态库直接加载（快，但无隔离、崩溃拖垮桌面、许可证边界模糊）；纯 Lua 插件（安全但能力有限）。

**后果**：需要 IPC/宿主/打包工具的工作量；换取安全边界与生态可控。

---

## ADR-006 · 备份采用分块归档 `.grpbak`，不沿用 tar

**状态：Accepted**

**决策**：

- 目录式归档：`manifest.cbor` + `chunks/` + `index/` + `checksums.blake3` + 可选签名。
- FastCDC 内容分块；zstd 压缩；BLAKE3 校验；Argon2id + XChaCha20-Poly1305 加密。
- 支持块级/文件级、去重、断点续传、只读挂载浏览。
- TWRP 备份导入作为可选插件，不进入核心（许可证义务由插件自行承担）。

**理由**：tar 不适合随机访问、去重、断点续传与加密；分块存储更适合大分区和网络传输。

**后果**：需要自行实现归档读写、恢复、校验；格式需要长期兼容与版本迁移。

---

## ADR-007 · 双构建：AOSP 集成出镜像，CMake host 出模拟器

**状态：Accepted**

**决策**：

- 生产镜像：小型 AOSP manifest + Soong，复用 `libfs_mgr`、`liblp`、`libcutils`、`adbd`、`fastbootd` 等。
- 日常开发/CI：CMake + Ninja + SDL2，stub HAL，同一套 `core/ui/services` 代码。
- 镜像打包：`mkbootimg`、`avbtool`、`lz4`、`cpio` 的封装脚本。
- 依赖锁定 commit/hash；构建可复现（`SOURCE_DATE_EPOCH`、稳定排序）；发布带 SBOM。

**理由**：不背完整 AOSP 的构建时间；UI/服务可以快速迭代；设备镜像仍用 Android 官方库保证兼容。

**后果**：两套构建配置与抽象层要维护；host 与设备差异需 CI 覆盖。

---

## ADR-008 · 设备适配器 + 功能分级；v1 只做 SM7150

**状态：Accepted**

**决策**：

- 每机型一份 `device/<vendor>/<codename>/grpdev.toml`，描述启动方式、分区、屏幕、输入、USB、加密、Wi-Fi、按键、GPU。
- 内核/驱动/vendor blob 复用设备树或 stock 镜像；GRP 不重复实现驱动。
- **分级只描述“同一 SoC 内的功能完整度”**，不是“支持多少 SoC”：
  - Tier 1：完整功能（刷机回滚、备份还原、网络、GPU 结论）；
  - Tier 2：核心功能（桌面、存储读写、备份、基础刷机、USB）；
  - Tier 3：可启动（桌面、ADB、只读浏览）。
- 1.0 设备数目标 **2–3 台 SM7150**；`device/` 下只有 SM7150 目录。

**理由**：Android 设备碎片化严重，但 v1 的变量已经够多（recovery 注入、A-only、加密、GPU）；先在一个平台上把全链路打通，比铺机型更有价值。

**后果**：需要 `grp-port` 工具与移植文档；社区维护者在 SM7150 内部扩展机型，跨平台扩展留到 1.x。

---

## ADR-009 · 启动注入：v1 只做独立 recovery 分区

**状态：Accepted**

**决策**：

- v1 唯一交付形态：**A-only、独立 `recovery` 分区、无槽位后缀**。`fastboot boot` 仅用于开发与验证。
- 打包脚本按 `grpdev.toml` 的 `[boot] method = "recovery_partition"` 生成镜像；`header_version = 0`。
- ramdisk 预算按实际分区推导：实测设备 `recovery` 为 **96 MB**，扣掉内核/DTB/头部后给 ramdisk 的上限设 **64 MB**，1.0 目标 ≤ 40 MB（压缩后）。
- v1 不处理 `vendor_boot`、`init_boot`、`boot` 注入、A/B 槽位；这些能力在 1.x 由新的 `method` 值扩展，schema 预留字段。
- 不修改 bootloader/AVB 链；解锁是前提。

**后果**：打包工具在 v1 只需理解一种布局，验证面收窄；跨形态支持需要逐机型重新验证启动与回滚。

---

## ADR-010 · 网络服务默认关闭，远程访问需要 PIN

**状态：Accepted**

**决策**：

- Wi-Fi/以太网默认不自动连接；远程桌面/SSH 默认关闭。
- 开启远程时生成一次性 6 位 PIN，仅显示在本地屏幕；只允许局域网/RNDIS 接口；会话超时；错误尝试限速。
- 无默认遥测；诊断包由用户手动导出。
- 插件默认无网络能力，需显式授予。

**理由**：recovery 是 root 环境，网络服务扩大攻击面；维修场景又确实需要远程能力，因此“默认关闭 + 显式开启 + 短会话”是平衡点。

**后果**：远程使用多一步操作；UI 需要把开关、PIN、会话状态做清楚。

---

## ADR-011 · 自动化脚本用沙箱化 Lua 5.4

**状态：Accepted**

**决策**：

- Lua 5.4 静态编入；默认禁用 `os.execute`、`io` 全量能力、`package` 加载。
- 提供 `grp.*` API；危险 API 需要能力声明与用户确认。
- Recipe 可绑定事件（启动完成、插入介质、网络就绪、电量阈值）；执行记录审计日志。

**替代方案**：Shell 脚本（依赖 toybox/bash，能力过大）；Python（体积/依赖不可接受）；自研 DSL（生态弱）。

**后果**：需要维护 Lua API 与沙箱；复杂逻辑仍建议写插件。

---

## ADR-012 · 持久化数据放外置介质，不依赖 `/data`

**状态：Accepted**

**决策**：

- 设置、日志、插件、备份默认放本次启动的 `/tmp` 或外置 USB/SD。
- 跨启动持久化用外置介质 `/GRP/`；设备内部未加密分区只由适配器显式声明，默认关闭。
- 不把配置写入 `misc`/`persist` 等关键分区。

**理由**：recovery 中 `/data` 常加密或未挂载；写关键分区会干扰 bootloader/OTA。

**后果**：用户需要带 U 盘/SD 才能保存设置；UI 要明确提示“本次会话有效”。

---

## ADR-013 · 不静默关闭 verity/AVB

**状态：Accepted**

**决策**：

- 启动时读取并展示 bootloader 锁定状态、vbmeta 校验结果、dm-verity 状态、槽位（v1 无槽位则显示 `A-only`）。
- 刷写 vbmeta、关闭 verity 需要工程模式 + 明确影响说明 + 二次确认。
- 所有修改记录审计日志；提供恢复原 vbmeta 的回滚点。
- 不把“解锁/关闭校验”包装成一键优化。

**理由**：设备完整性是用户资产的一部分；透明比“方便”更重要。

**后果**：部分刷机流程多几步；减少“刷完变砖/OTA 失败”的售后问题。

---

## ADR-014 · 第三方 UI 库的许可证策略（GPLv3 语境）

**状态：Open（P0 构建/合规评审）**

**背景**：Cairo（LGPL-2.1 / MPL-1.1）、Pango（LGPL-2.1）、FreeType（FTL / GPLv2）、HarfBuzz（MIT）、fontconfig（MIT 风格）。项目本身是 GPLv3，所以 LGPL 与 MIT 都能与主许可证共存；真正的问题是“静态链接进 ramdisk 后，LGPL 的重新链接义务怎么满足”。

**候选**：

1. 默认路线：只用 LVGL（MIT）+ FreeType（FTL）+ HarfBuzz（MIT），不引入 Cairo/Pango，义务最少；
2. 若 P0 证明需要 Cairo/Pango：动态链接并随镜像提供 `.so`、目标文件与构建脚本，满足 LGPL 重新链接要求；
3. 自研栅格化 + FreeType + HarfBuzz（工作量最大，但许可证最干净）。

**当前执行**：按候选 1；一旦引入 LGPL 库，按候选 2 的材料清单执行。

**待办**：P0 结束后由构建/合规评审定稿，并写入发布检查清单。

---

## ADR-015 · GPU 走“尽力加速”，CPU 渲染是唯一交付前提

**状态：Provisional（P0 探测后有结论）**

**背景**：SM7150 的 Adreno 618 在 stock 系统里由 SurfaceFlinger + HWC + gralloc 驱动；recovery 没有这些组件，vendor EGL 能否在没有 SurfaceFlinger 的环境里初始化，取决于厂商编译时是否保留 GBM/surfaceless 平台与 pbuffer/FBO 支持。这是 v1 最大的技术未知。

**决策**：

- 渲染事实来源固定为 **LVGL 软件绘制**：不论 GPU 是否可用，画面内容一致、可测试、可回归。
- GPU 只承担**合成层**：LVGL 输出 ARGB8888 帧 → 纹理上传 → Adreno 做缩放/旋转/透明度/窗口合成 → 经 DRM/KMS plane 呈现。
- 探测顺序：`/dev/kgsl-3d0` → `gpu_model` → `/dev/dri/card0` → vendor EGL/GLES → `eglInitialize` + surfaceless/pbuffer 自检 → 首帧。
- 任一环节失败、超时（首帧 2 s）、GPU hang 或内存不足：自动回退 CPU，记录原因，本次启动不再重试。
- **验收以“结论”为准**：启用 / 部分启用 / 明确回退，三种都算 v1 合格交付；不承诺所有 SM7150 设备都能开 GPU。

**替代方案**：全 GPU 控件渲染（LVGL draw unit 直连 GLES）——收益有限、风险高，放到 1.x 评估。

**后果**：UI 正确性不依赖 GPU；`grp-gpu` 的复杂度集中在探测与回退，而不是渲染特性。详见 [07-gpu-acceleration.md](07-gpu-acceleration.md)。

---

## ADR-016 · SoC 识别用 `soc_id`/`gpu_model`，不信 `ro.board.platform`

**状态：Accepted**

**背景**：实测连接设备（SM7150）的 `ro.board.platform` 返回 **`sm6150`**。SM6150 与 SM7150 共用 Qualcomm 的 `sm6150` 平台/内核树，属性值相同，所以用 `ro.board.platform` 判平台会把 SM7150 误判成 SDM675，或反过来把 SDM675 当成 SM7150。

**决策**：

- 平台判定以 `/sys/devices/soc0/soc_id` 为准（实测 **366** = SM7150；SM6150 为 365），辅以 `gpu_model`（实测 **`Adreno618v1`**）、`/proc/cpuinfo` 的 partnum、`/sys/devices/soc0/machine`。
- `ro.board.platform`、`ro.soc.model` 只写日志，不参与分支判断。
- 适配器写 `soc_id` 与 `gpu_model`；启动时不匹配则给出醒目警告，并要求显式 `--force-unsupported` 才继续（工程模式）。
- 文档、`grp-port` 生成器、issue 模板统一提示这个坑。

**后果**：灰度阶段会暴露少量“属性像 SM6150、实际是 SM7150”的设备，判定逻辑按 `soc_id` 收敛后不再误伤。

---

## ADR-017 · 1.0 的目标是 2–3 台 SM7150，不是机型矩阵

**状态：Accepted**

**决策**：

- 1.0 验收设备：davinci 类参考机型 + 1–2 台同 SoC（SM7150）机型，合计 **2–3 台**。
- 不以“支持机型数量”作为进度指标；指标是“单机型全链路通过 + 回滚可靠 + 30 天 soak”。
- 跨 SoC（SM8150/SM8250/MTK/Tensor）与跨启动形态（GKI/`vendor_boot`/`init_boot`/A/B）不进入 v1，列在 1.x 及以后。
- 每台设备的 `STATUS.md` 记录等级、已验证项、已知问题、最后验证版本。

**理由**：单平台做透的边际收益远高于铺机型；机型数量会稀释测试与文档质量。

**后果**：社区想加机型时，先按 [04-device-porting.md](04-device-porting.md) 自测，再申请进入 nightly。

---

## ADR-018 · 插件许可证边界：SDK 与主程序同许可，独立进程插件单独评审

**状态：Provisional（首个插件发布前定稿）**

**决策**：

- 插件 SDK（头文件、IDL、声明式 UI schema、示例、`grp-pack`）随 GRP 以 **GPL-3.0-or-later** 提供；示例代码可作为插件起点，但插件作者需自行决定其插件的许可证。
- **独立进程插件**（`.grppkg` 里的可执行文件/`.so`，通过 IPC 与宿主通信）按“独立程序”处理：可以自带 MIT/Apache-2.0/专有许可，但进入官方索引前必须通过许可证评审，确认：
  1. 插件没有静态链接 GRP 的 GPLv3 代码（SDK 只提供协议定义与薄客户端，可用宽松许可重写）；
  2. 插件没有把 GRP 源码复制进自己的仓库；
  3. 插件对 GRP 的调用只经过公开 IPC 接口。
- `grp-plugin-host` 本身是 GPLv3 的一部分；插件作者分发“宿主 + 插件”整体时，GPLv3 义务落在宿主部分。
- **Lua Recipe** 是数据/脚本，随用户或插件分发；不作为 GRP 的衍生作品处理，但 Recipe 若内嵌 GPLv3 代码片段，仍按 GPLv3 处理。
- 官方索引对每个插件展示 `license` 字段；不允许“许可证不明”的插件进入索引。

**后果**：插件生态保持开放，同时把 GPLv3 的传染边界说清楚；评审成本落在索引审核环节。

---

## ADR-019 · 显示按 dp 断点适配，探测值优先于文档值

**状态：Accepted**

**背景**：文档早期按 davinci 的 1080×2340 写；实测连接设备上报 **1600×2176 @ 60 Hz、density 320**。两者像素不同，但都可以用同一套断点规则覆盖。

**决策**：

- 布局断点按 **dp** 计算，不按像素：`dp = px × 160 / density`。
  - 实测设备：1600×2176 @320 → **800×1088 dp**，落在 medium（600–839 dp），默认导航栏 + 双栏。
  - davinci 文档值：1080×2340 @440 → 约 **393×851 dp**，落在 compact，默认单栏 + 底部导航。
- 运行时以探测到的 `width/height/density/refresh` 为准，`grpdev.toml` 的值只作预期值与回退值。
- 帧缓冲按实际像素分配（1600×2176×4B ≈ 13.9 MB/缓冲），双缓冲约 27.8 MB，纳入 UI 内存预算。
- 文档、黄金图、模拟器统一覆盖 compact / medium / expanded 三档，而不是绑定某一台机器的分辨率。

**后果**：同一套 UI 在 1080×2340 与 1600×2176 上都能用；测试矩阵按断点组织，新增机型只需确认探测值。

---

## 决策评审节奏

- **P0 结束**：ADR-003（UI 栈）、ADR-014（第三方库）、ADR-015（GPU 结论）、ADR-019（断点）定稿。
- **P1 结束**：ADR-004（IPC）性能与稳定性复盘；ADR-016（SoC 识别）在 2–3 台设备上复核。
- **P2 结束**：ADR-006（备份格式）兼容性复盘；ADR-008（设备分级）扩展性复盘。
- **P3 结束**：ADR-009（启动注入）覆盖情况复盘。
- **1.0 前**：ADR-001（许可证）、ADR-018（插件边界）做一次完整合规审计；全部 ADR 复审并归档。
