# 02 · 路线图（v1：SM7150 / S6）

> 假设：4–6 人核心团队（1 架构、2 系统 C++、1 UI/图形、1 构建/测试、1 设备适配）。  
> v1 只做 **Qualcomm SM7150**，参考设备 **EEBBK S6（SM7150P，vendor model S6）**；其他 SoC 放到 1.x/2.0。  
> 每个阶段都有可演示产物和量化退出标准；不把“功能列表”当“已完成”。

---

## 1. 阶段总览

| 阶段 | 周期 | 主题 | 关键产物 | 退出标准 |
|---|---|---|---|---|
| P0 | W0–W6 | S6 可行性 | 自定义 recovery、Android 式 Home 原型、MD3 token、GPU 探测、镜像流水线 | `fastboot boot`/recovery 启动；30 FPS；ramdisk ≤ 50 MB；GPU 结论 |
| P1 | W7–W16 | Android 式桌面骨架 | Home、状态栏、应用抽屉、最近任务、通知/快捷设置；Files/Terminal/Logs/Settings；手机+平板布局 | 2 套布局可用；S6 日常浏览/命令 |
| P2 | W17–W28 | 数据与磁盘 | 读写挂载、exFAT/NTFS、备份/还原 v1、GPT 备份、GPU 合成实验、解密预研 | S6 整机备份→擦除→还原；≥ 80 MB/s；GPU 路径有数据 |
| P3 | W29–W40 | 刷机与系统 | Flash Center、recovery 分区回滚、OTA/GSI、Rescue、自更新 | S6 安全刷 stock recovery/boot/OTA 并可回滚 |
| P4 | W41–W52 | 网络与扩展 | Wi-Fi/以太网/RNDIS、远程桌面、SSH/SFTP、插件 SDK、Lua、MD3 主题 | 远程完成备份+刷机；3 个示例插件 |
| P5 | W53–W66 | 硬化与 1.0 | 模糊测试、安全评审、MD3/响应式验收、S6 + 1–2 台 SM7150、发布流水线 | 1.0 稳定版；30 天 soak；无 P0/P1 缺陷 |

```mermaid
gantt
  title GRP v1 路线（SM7150，按周）
  dateFormat  YYYY-MM-DD
  axisFormat  %m/%d
  section 验证
  P0 S6 可行性      :p0, 2026-12-01, 42d
  section 平台
  P1 Android 桌面骨架    :p1, after p0, 70d
  P2 数据与磁盘          :p2, after p1, 84d
  section 系统
  P3 刷机与系统          :p3, after p2, 84d
  section 生态
  P4 网络与扩展          :p4, after p3, 84d
  section 发布
  P5 硬化与 1.0          :p5, after p4, 98d
```

> 起始日期只是示意；以实际立项时间为准。

---

## 2. P0 · S6 可行性（W0–W6）

### 目标

证明“在 SM7150 上换掉 TWRP 用户空间、保留内核/驱动/GPU 尝试”可行，并确定 Android 式 Home 与 MD3 的技术栈。

### 任务

1. **设备**：EEBBK S6（SM7150P，vendor model S6），解锁 bootloader；完整备份 stock recovery/boot/vbmeta/dtbo/persist 等关键分区。
2. **镜像**：搭最小 AOSP 构建树（Android 9–11 对应 tag），产出可启动的 `recovery.img`；`fastboot boot` 作为快速迭代通道。
3. **最小系统 + ADB**：基于 stock TWRP ramdisk 的 init/adbd 调试底座，替换 recovery 二进制为 GRP；启动后设置 `sys.usb.config=adb`，确保 `adb devices` 出现 `recovery`、`adb shell` 为 root；导出 `dmesg`。
4. **显示/输入**：DRM/KMS 或 fbdev；记录实际 connector/分辨率；evdev 触摸/按键；1600×2176 下可点击。
5. **Android 式 Home 原型**：状态栏 + 图标网格 + Dock + 应用抽屉占位；手机/平板两套布局可切换。
6. **MD3 token**：颜色角色、字体、圆角、状态层最小集；用 LVGL 实现 3 个组件（按钮/卡片/对话框）。
7. **GPU 探测**：`/dev/kgsl-3d0`、`/dev/dri/card0`、Adreno 固件、vendor EGL；`eglInitialize` + pbuffer/FBO 自检；记录可用/失败原因。
8. **设备适配器**：写 `device/qcom/sm7150/grpdev.toml` v0；记录 recovery 分区、fstab、触摸、USB、GPU 路径。
9. **备份格式 v0**：`.grpbak` 规范与威胁模型初稿。

### 交付物

- `grp-sm7150-recovery.img` / `grp-sm7150-boot.img`。
- Home 原型截图/录屏：状态栏、图标、Dock、应用抽屉、手机/平板切换。
- MD3 token JSON + 3 个组件。
- GPU 探测报告（可用/不可用/回退原因）。
- 镜像构建脚本与一键打包命令。
- S6 `grpdev.toml` v0。

### 退出标准

- `fastboot boot` 成功；冷启动到 Home ≤ 12 s（P0 放宽），UI ≥ 25 FPS。
- recovery 内 `adb devices` 出现 `recovery`，`adb shell id` 为 root，`/tmp/grp.log` 可导出。
- 连续 5 次 `fastboot boot` 均成功；未验证前不对 recovery 分区执行写入。
- ramdisk 压缩后 ≤ 50 MB。
- 连续启动 10 次无内核 panic；ADB 稳定。
- 手机/平板布局可切换，无严重错位。
- GPU 探测有明确结论；失败时 CPU 路径正常。
- UI 选型（LVGL 主线）定稿，不再摇摆。

### 主要风险

- recovery 分区/AVB/解锁流程差异 → 先 `fastboot boot`，再持久化。
- 显示黑屏/触摸错位 → 记录 panel/触摸节点，适配器加 transform。
- Adreno vendor EGL 在无 SurfaceFlinger 环境不可用 → 记录，CPU 交付；P1 再试零拷贝。
- MIUI 加密/分区布局差异 → 先只读，P2 再解密。

---

## 3. P1 · Android 式桌面骨架（W7–W16）

### 目标

把“能显示”变成“像 Android 一样能用”：Home、状态栏、应用抽屉、最近任务、通知/快捷设置、手机/平板布局、基础应用。

### 任务

1. `grpd`：服务注册/发现、依赖启动、健康检查、崩溃重启、Safe 模式。
2. IPC：Unix socket + FlatBuffers + fd passing；IDL 工具；版本协商；超时/取消。
3. `grp-shell`：
   - 状态栏（时间/电量/网络/通知）；
   - Home 图标网格、Dock、页面指示、搜索；
   - 应用抽屉、最近任务卡片、全部清除；
   - 通知/快捷设置下拉；
   - 手机手势/三键导航；平板任务栏/分栏骨架。
4. `grp-ui` + MD3：
   - 按钮、卡片、列表、输入框、对话框、进度、Snackbar、Chip、Switch、Slider；
   - 浅色/深色、种子色、字体缩放、减少动效；
   - 手机/平板断点与密度。
5. `grp-wm`：平板/键鼠窗口栈、焦点、拖动/缩放、边缘吸附；手机默认全屏。
6. 内置应用：Files（只读）、Terminal、Logs、Settings（基础）、About。
7. `grp-storaged`：枚举块设备、GPT、只读挂载、文件浏览 API。
8. `grp-usbd`：ADB、MTP（至少读）、UMS（实验）。
9. `grp-logd`：日志聚合、过滤、导出。
10. 主机模拟器：SDL 窗口跑同一套 UI；手机/平板尺寸切换；黄金图接入 CI。

### 交付物

- GRP Home Alpha：状态栏、图标、Dock、应用抽屉、最近任务、通知/快捷设置。
- Files/Terminal/Logs/Settings 基础版。
- MD3 组件库 v1 + 主题切换。
- 手机/平板两套黄金图基线。
- 主机模拟器 + `grpctl` CLI。

### 退出标准

- Home 连续操作 30 分钟无崩溃；`grp-shell` 被杀后 5 s 内恢复。
- 手机/平板布局切换无严重错位；1000 项目录滚动流畅；中文正确显示。
- MTP 可传文件；ADB 可 push/pull。
- 黄金图覆盖 2 种尺寸 × 2 语言 × 2 主题。
- MD3 对比度/触控目标自动检查通过。

---

## 4. P2 · 数据与磁盘（W17–W28）

### 目标

让 GRP 能真正“救数据”：读写挂载、备份/还原、磁盘信息、GPT 保护、GPU 合成实验、解密预研。

### 任务

1. `grp-storaged` 写路径：ext4/f2fs/exFAT/vfat/NTFS 读写；卸载/重挂；只读锁；S6 分区表适配。
2. 文件系统工具：`mkfs`/`fsck`/`resize` 裁剪版；按需加载。
3. `grp-backupd` v1：
   - `.grpbak`：manifest、FastCDC、zstd、BLAKE3；
   - 块级 + 文件级；整机/选择分区；
   - 目标：USB/SD/内部临时；
   - 断点续传、校验、日志；
   - 备份向导与进度中心。
4. 还原：整分区/选择性文件；还原前校验；失败回滚。
5. Disks 应用：磁盘/分区图、文件系统、挂载状态、GPT 备份/恢复、只读详情。
6. **GPU 合成（实验）**：S6 上把 LVGL 帧上传纹理，Adreno 做缩放/旋转/透明度合成；对比 CPU 的 FPS/CPU 占用/功耗；失败记录。
7. `grp-cryptd` 预研：
   - S6 的 FDE/FBE 形态确认；
   - metadata/FBE 解密打通或明确记录阻塞点；
   - “只读原始备份”可用。
8. 备份加密：Argon2id + XChaCha20-Poly1305；密码/密钥文件。
9. 性能：大文件流式、零拷贝、并行 chunk、USB 吞吐。

### 交付物

- Backup v1 + Restore v1。
- Disks v1（只读 + GPT 备份）。
- 加密备份。
- GPU 合成实验报告（是否启用、数据、回退原因）。
- 解密支持结论（S6）。
- S6 通过备份还原验收。

### 退出标准

- S6 整机备份/还原成功，校验通过；吞吐 ≥ 80 MB/s。
- 备份中拔盘/断电，重新插入可续传或安全失败，无“半还原”状态。
- 加密备份错误密码明确失败，正确密码完整还原。
- GPU 合成路径有量化结论；CPU 路径始终可用。
- 解密有明确结论或只读原始备份路径。

---

## 5. P3 · 刷机与系统（W29–W40）

### 目标

把 GRP 变成可信的 recovery 刷机平台：recovery/boot 刷写、OTA/GSI、回滚、救援。

### 任务

1. `grp-flashd`：
   - 镜像识别与目标匹配（recovery/boot/dtbo/vbmeta/system/vendor）；
   - sparse/raw 镜像；
   - 预检：机型、分区、大小、哈希、电量、空间；
   - 写入后回读校验；
   - 操作 journal 与回滚点。
2. recovery 回滚：
   - 刷写前备份 stock recovery/boot/vbmeta；
   - 失败/断电后恢复提示；
   - 一键回到 stock recovery。
3. OTA/GSI：
   - OTA zip 元数据校验；
   - GSI 刷写（按 S6 支持）；
   - `--wipe` 可选；
   - A/B/payload 作为 1.x 后续。
4. AVB：
   - `avbtool` 查询/校验；
   - 不默认关闭 verity；
   - 工程模式的显式选项与警告。
5. Flash Center UI：拖入镜像、自动识别、目标选择、预检报告、进度、回滚按钮。
6. Rescue 模式：最小界面完成“挂载/备份/导出日志/重启”。
7. 自更新：`grp-sm7150-ota.zip` 刷入与回滚。

### 交付物

- Flash Center v1。
- recovery 回滚/救援模式。
- OTA/GSI 刷写（按 S6）。
- S6 刷机验收报告。

### 退出标准

- S6 完成：stock recovery 刷写→回滚；stock boot 刷写→回滚；OTA/GSI 刷写→启动。
- 刷写中断电，重启后能识别未完成操作并回滚或继续。
- 错误机型镜像被拦截，且不对任何块执行写入。
- AVB 状态可见；关闭 verity 需要工程模式 + 二次确认。

---

## 6. P4 · 网络与扩展（W41–W52）

### 目标

让 GRP 具备“远程维护”和“生态扩展”能力，形成与 TWRP 的代差。

### 任务

1. `grp-netd`：
   - Wi-Fi 扫描/连接（S6 驱动/固件）；
   - USB RNDIS/以太网；
   - 静态 IP/DHCP/DNS/代理；
   - 网络状态 UI。
2. 远程：
   - `grp-remoted`：浏览器访问 Home，WebSocket + 脏矩形 WebP；
   - PIN、只读/控制模式、会话超时；
   - SSH/SFTP。
3. 网络备份：SMB2/WebDAV 客户端；备份直接写 NAS。
4. 插件：
   - `.grppkg` 打包/签名/安装；
   - `grp-plugin-host` 沙箱；
   - 声明式 UI schema；
   - C++ SDK + 示例（磁盘健康、日志分析、ROM 信息）。
5. Lua：
   - 沙箱、API、事件绑定；
   - 示例 Recipe（插入 U 盘自动备份、电量阈值提醒、批量导出日志）。
6. MD3 主题引擎：完整 token、动态种子色、浅色/深色、密度、字体缩放；主题包格式。
7. 插件商店静态索引与离线安装。

### 交付物

- 网络中心 + 远程桌面演示。
- 3 个示例插件 + SDK 文档。
- 3 个示例 Recipe。
- 2 套 MD3 主题（含深色/浅色）。

### 退出标准

- 通过浏览器在另一台电脑完成：查看 Home→解锁 PIN→启动备份→下载日志。
- 远程默认关闭；错误 PIN 限速；超时断开。
- 插件越权访问块设备被拦截；崩溃不影响 Home。
- 第三方按 SDK 文档可在 1 天内写出“Hello GRP”插件。
- MD3 主题切换 ≤ 300 ms，对比度检查通过。

---

## 7. P5 · 硬化与 1.0（W53–W66）

### 目标

从“能用”到“敢用”：稳定、安全、可维护、可发布。

### 任务

1. 模糊测试：镜像解析、`.grpbak`、`.grppkg`、UI JSON、GPT/LP 元数据；持续 2 周以上。
2. 安全评审：插件沙箱、网络服务、备份加密、日志脱敏、供应链。
3. 设备扩展：S6 + 1–2 台同 SM7150 机型；统一验收清单；设备矩阵。
4. 响应式验收：手机/平板/窗口模式；S6 真机 + 主机模拟器；横竖屏/DPI。
5. 稳定性：30 天 soak；随机操作/断电/拔插；崩溃率统计。
6. 性能：启动、帧时间、备份/刷机吞吐达标；GPU/CPU 两条路径都有基线。
7. 国际化：中/英完整；字体/排版/日期/数字格式。
8. 文档：用户手册、S6 移植指南、插件开发指南、故障排查。
9. 发布：签名、SBOM、可复现构建、回滚方案、发布说明。
10. 社区：issue 模板、RFC 流程、设备维护者制度、行为准则。

### 交付物

- GRP 1.0 稳定版（S6 + 1–2 台 SM7150）。
- 完整文档站。
- 安全评审报告与修复记录。
- 设备兼容矩阵（SM7150）。
- 发布/回滚流水线。
- MD3/响应式验收报告。

### 退出标准

- S6 + 1–2 台 SM7150 通过验收；无 P0/P1 缺陷。
- 30 天 soak 无数据损坏、无不可恢复的启动失败。
- 安全评审高危项清零；中危项有明确计划。
- MD3 手机/平板/窗口三套布局验收通过。
- GPU 路径有明确结论（启用/部分/回退），CPU 路径达标。

---

## 8. 1.0 之后再考虑

- A/B、GKI、vendor_boot、init_boot、dynamic partitions/super。
- 其他 SoC：SM8150、SM8250、MTK、Tensor。
- 分区创建/删除/在线调整。
- 多屏/HDMI、触控笔、手柄。
- 中文/日文/韩文输入法。
- SMB/NFS/WebDAV 双向、云盘。
- 插件商店中心化、评分、自动更新。
- 远程批量管理（维修店场景）。
- 32 位老设备。

---

## 9. 团队与分工

| 角色 | 人数 | 职责 |
|---|---|---|
| 技术负责人/架构 | 1 | 架构、IPC、关键取舍、代码评审、SM7150 技术路线 |
| 系统 C++ | 2 | grpd、存储、备份、刷机、解密、HAL 集成 |
| UI/图形 | 1 | Android 式 Home、MD3、LVGL、窗口/分栏、GPU 合成 |
| 构建/测试 | 1 | AOSP/host 构建、CI、镜像、设备农场、模糊测试 |
| 设备适配 | 1 | S6 bring-up、GPU/显示/触摸/分区问题 |
| 社区维护者 | N | 同 SoC 机型适配、issue 支持、文档 |

小团队策略：P0–P1 全员参与 bring-up；P2 起系统与 UI 并行；P3 起测试/设备适配独立；P4 起引入社区。

---

## 10. 指标与门禁

| 指标 | P1 | P2 | P3 | 1.0 |
|---|---|---|---|---|
| 冷启动到 Home | ≤ 12 s | ≤ 10 s | ≤ 9 s | ≤ 8 s |
| UI 帧时间（CPU） | ≤ 40 ms | ≤ 35 ms | ≤ 33 ms | ≤ 33 ms |
| UI 帧时间（GPU 合成） | 探测 | 实验 | 可选 | ≤ 16 ms（可用时） |
| ramdisk 压缩后 | ≤ 50 MB | ≤ 46 MB | ≤ 44 MB | ≤ 40 MB |
| 备份吞吐 | — | ≥ 60 MB/s | ≥ 80 MB/s | ≥ 80 MB/s |
| 设备数（SM7150） | 1 | 1 | 2 | 2–3 |
| 崩溃率（会话） | < 1/10 | < 1/20 | < 1/50 | < 1/100 |
| 黄金图覆盖 | 12 组 | 24 组 | 36 组 | 48 组 |

发布门禁：任一指标不达标，不进入下一阶段；例外需技术负责人书面记录并给出补救计划。

---

## 11. 发布通道

| 通道 | 频率 | 用途 |
|---|---|---|
| nightly | 每日 | 开发者自用；不保证稳定 |
| beta | 每 2 周 | 设备维护者/早期用户；带诊断包 |
| stable | 每 2–3 月 | 普通用户；签名、回归、回滚方案齐全 |

每个版本附带：SM7150 设备矩阵、已知问题、回滚步骤、校验和、SBOM。
