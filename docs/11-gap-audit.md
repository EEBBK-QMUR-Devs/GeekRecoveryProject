# 11 · 当前缺口审理（按优先级）

> 依据：2026-11-27 设备实测 + 当前源码。设备电量低，已暂停写入/重启类测试；以下工作分为“离线可补”和“需设备恢复后验证”。

## P0 · 阻断 standalone recovery

| 缺口 | 现象 | 影响 | 下一步 |
|---|---|---|---|
| standalone recovery 启动 | **已通过**：补 DTB、重算 boot id、去掉 dtbo 内层 AVB footer 后，签名镜像启动成功 | GRP 已作为 recovery 用户空间运行 | 继续做 5 次启动/触摸/服务验证 |
| fastboot boot/flash 不工作 | `unknown command` | 未提供临时启动、未提供 fastboot 回滚 | 以 dd + stock 备份为回滚通道；每次写前校验 |
| 电量门禁 | 写入时约 6%，已成功启动一次；仍偏低 | 重复启动/写入风险 | 充电后再做连续验证 |

## P1 · 显示质量与流畅度

| 缺口 | 现状 | 下一步 |
|---|---|---|
| 字体锯齿 | 已改 8-bit alpha 字体 + 原生 1600×2176 渲染 | 设备恢复后对比新旧截图 |
| 图形锯齿 | 圆角矩形/圆已做 4×4 边缘覆盖 AA；描边/弧线仍为像素级 | 给 `stroke_round_rect`、`draw_line` 补 AA |
| 动画卡顿 | 已加 drawer/shade/recents/app 过渡，recovery 30 FPS 上限；尚未真机验证 | 设备充电后测帧时间；必要时缓存 Home 背景/脏区 |
| 过渡动画 | 抽屉滑入、通知下拉、最近任务上移、应用淡入 | 补页面切换、主题切换、列表滚动惯性 |
| GPU 合成 | Android 侧 EGL probe 已通过（Adreno 618/GLES 3.2，无 dma_buf_import）；recovery 侧 vendor 未挂载 | 在 GRP 内挂 vendor + 补 libion，再评估 FBO/回读或 native buffer |

## P2 · 功能深度

| 缺口 | 现状 | 下一步 |
|---|---|---|
| storaged | UI mock | 枚举块设备/GPT/挂载/文件操作 |
| backupd | UI mock | `.grpbak` v0 读写、校验、断点续传 |
| flashd | UI mock | recovery/boot 刷写、回滚、AVB 查询 |
| cryptd | 未开始 | davinci/S6 的 FDE/FBE 形态确认 |
| netd | UI mock | Wi-Fi/USB RNDIS/远程 |
| ADB 独立镜像 | 仅在 TWRP 环境验证 | standalone 镜像中保留 adbd + `grpctl` |
| 插件/Lua | 规划 | SDK、宿主、示例 |

## P3 · 工程与文档

| 缺口 | 现状 | 下一步 |
|---|---|---|
| 单元测试 | 仅 UI 语法/截图 | 增加 Canvas/布局/动画/归档测试 |
| 黄金图 | 手工截图 | 自动化多分辨率/语言/主题对比 |
| 性能基准 | 无 | 冷启动、帧时间、CPU、内存 |
| 构建 | host/android/recovery 三套 | 统一脚本 + CI |
| 文档 | 00–10 已更新 | 补 11 缺口清单、更新实测记录 |

## 本轮已补

- [x] 中文/英文切换（快捷磁贴 + L 键）
- [x] 8-bit alpha 字体，修复“字符贴顶”和字体锯齿
- [x] 原生 1600×2176 渲染（2× Canvas），不再直接放大 800×1088
- [x] 圆角矩形/圆形 4×4 边缘覆盖抗锯齿
- [x] drawer/shade/recents/app 过渡动画 + 30 FPS 上限
- [x] recovery 内 ADB root、DRM 1600×2176、触摸运行验证（TWRP 底座）
- [x] GRP 品牌图标接入 Home 标题区（矢量 G + 恢复箭头）
- [x] 当前版本已作为 TWRP 载荷安装到 `/data/local/tmp/grp`（分区保持原样）
- [x] standalone recovery 启动成功（签名 P0）
- [x] Files/Disks 已接真实 `/proc`/目录数据（只读浏览）
- [x] stock recovery 备份、dd 写入/回读校验、失败恢复验证

## 下一轮顺序

1. 等设备充电恢复；先确认 TWRP/Android 可启动。
2. 挂 vendor + libion，跑 EGL probe，确认 GPU 路径可行性。
3. 若 EGL 可用：实现 GPU 合成（先 FBO/回读，再评估 dmabuf 零拷贝）。
4. 补描边/线条 AA，真机测动画帧时间。
5. 解决 AVB/签名，做 standalone recovery 验证。
