# 07 · GPU 加速（SM7150 / Adreno 618，尽力而为）

> 结论先行：**v1 的渲染事实来源是 LVGL 软件绘制**；Adreno 618 只做“可选合成加速”。探测失败、初始化失败、首帧超时、GPU hang、内存不足，任一发生就回退 CPU，并给出明确原因。**启用、部分启用、明确回退，三种都算 v1 的合格交付。**
>
> 本文覆盖：事实基线、探测流程、无 SurfaceFlinger 的不确定性、合成方案、回退规则、内存/带宽预算、验收标准、测试用例。

---

## 1. 目标与非目标

### 1.1 目标

1. 在 SM7150 上给出 **可复现的探测报告**：kgsl 是否存在、固件是否加载、DRM 是否可用、vendor EGL 是否能初始化、首帧是否成功。
2. 若可用：用 Adreno 做**合成**（缩放、旋转、透明度、窗口叠加），把 1600×2176 @60 Hz 的帧时间压到 16 ms 以内。
3. 若不可用：5 秒内回退 CPU，功能与画面完全一致，用户只感知到帧率下降。
4. 结论写进 `STATUS.md` 与发布说明，不让用户猜。

### 1.2 非目标

- 不把 GPU 作为 v1 的交付前提；CPU 路径必须独立达标。
- 不做 LVGL 全 GPU 控件渲染（LVGL draw unit 直连 GLES），放到 1.x 评估。
- 不引入 SurfaceFlinger/HWC/gralloc 服务，也不把 Android 图形栈整体搬进 recovery。
- 不承诺所有 SM7150 机型都能启用；库存固件/厂商编译选项差异会造成设备间结论不同。

---

## 2. 事实基线（SM7150 / 实测设备）

| 项 | 值 | 来源 |
|---|---|---|
| SoC | SM7150，`soc_id = 366` | `/sys/devices/soc0/soc_id` |
| GPU | Adreno 618（`gpu_model = Adreno618v1`） | `/sys/class/kgsl/kgsl-3d0/gpu_model` |
| 内核 GPU 驱动 | kgsl（`/dev/kgsl-3d0`） | 设备节点、`dmesg` |
| 内核显示驱动 | msm DRM（`/dev/dri/card0`） | `/sys/class/drm` |
| 面板 | 1600×2176 @60 Hz，`density = 320` | 探测值（见 [04-device-porting.md](04-device-porting.md)） |
| GPU 固件 | a6xx 系列（ZAP/GMU 等，具体文件名以 vendor 分区为准） | `/vendor/firmware`、`/system/etc/firmware` |
| vendor 图形库 | `libGLESv2_adreno.so`、`libEGL_adreno.so`、`libgsl.so` 等 | `/vendor/lib64/egl/` |
| 合成环境 | **没有 SurfaceFlinger、没有 HWC、没有 gralloc 服务** | recovery 用户空间事实 |

> 注意：`ro.board.platform` 在本机返回 `sm6150`，这是 SM6150/SM7150 共用平台树的正常现象，**不用于 GPU 判定**（见 ADR-016）。

---

## 3. 探测流程

### 3.1 阶段 A · 内核侧（不加载任何图形库）

```bash
# 1. kgsl 设备与型号
ls -l /dev/kgsl-3d0
cat /sys/class/kgsl/kgsl-3d0/gpu_model
cat /sys/class/kgsl/kgsl-3d0/gpu_clock          # 当前频率（若存在）
cat /sys/class/kgsl/kgsl-3d0/gpu_busy           # 忙碌百分比（若存在）
cat /sys/class/kgsl/kgsl-3d0/gpu_fault          # 故障计数（用于 hang 检测）

# 2. 内核日志里的 GPU 初始化
dmesg | grep -iE 'kgsl|adreno|a6xx|zap|gmu|iommu' | tail -80

# 3. 固件是否加载成功
ls -l /vendor/firmware/ /system/etc/firmware/ 2>/dev/null | grep -iE 'a6[0-9]{2}|zap|gmu'

# 4. DRM/KMS
ls -l /dev/dri/
cat /sys/class/drm/card0-DSI-1/modes 2>/dev/null
cat /sys/class/drm/card0-DSI-1/status
```

判定：

| 现象 | 含义 | 后续 |
|---|---|---|
| `/dev/kgsl-3d0` 缺失 | 内核无 kgsl 或固件/IOMMU 初始化失败 | 记录 `dmesg`，GPU 路径结束，CPU 交付 |
| kgsl 在、`/dev/dri` 缺失 | 无显示 DRM（只有 fbdev） | 可尝试 GPU 离屏渲染 + fbdev 呈现，优先级低 |
| 两者都在 | 具备合成前提 | 进入阶段 B |

### 3.2 阶段 B · EGL 探测

```bash
# 库与依赖
ls -l /vendor/lib64/egl/
ldd /vendor/lib64/egl/libEGL_adreno.so        # 缺依赖会直接失败

# 自检程序（grp-gpu-selftest）
grp-gpu-selftest --json                       # 输出结构化报告
```

`grp-gpu-selftest` 做四件事，每步失败都写原因码：

1. `dlopen` vendor EGL/GLES；
2. 取得 display：依次尝试
   - `eglGetPlatformDisplayEXT(EGL_PLATFORM_GBM_KHR, gbm_fd, …)`
   - `eglGetPlatformDisplayEXT(EGL_PLATFORM_SURFACELESS, …)`
   - `eglGetDisplay(EGL_DEFAULT_DISPLAY)`
3. `eglInitialize`，打印 `EGL_VENDOR`、`EGL_VERSION`、`EGL_EXTENSIONS`、`GL_RENDERER`、`GL_VERSION`；
4. 建 context（先试 `EGL_KHR_surfaceless_context` + FBO，再试 pbuffer），清屏 + 画三角形 + `glReadPixels` 校验像素。

判定：

| 结果 | 含义 | 结论 |
|---|---|---|
| surfaceless/FBO 成功 | 可离屏渲染 | 进入阶段 C |
| 只有 pbuffer 成功 | 可离屏渲染，但每帧多一次拷贝 | 可用，性能再评估 |
| 只有 Android platform 可用 | 需要 `ANativeWindow`/gralloc | 记录；v1 不实现自定义窗口，按回退处理 |
| `eglInitialize` 失败 | 依赖缺失/驱动要求服务端 | 回退，原因码写入报告 |

### 3.3 阶段 C · 首帧与稳定性

- 建 DRM framebuffer（XRGB8888），把自检结果合成上去，`drmModePageFlip` 呈现。
- 首帧预算 **2 s**；超过即判失败（不阻塞启动）。
- 连续 300 帧后读取 `gpu_fault`/`gpu_reset` 计数，增量非零则判不稳定。

### 3.4 探测报告格式

`grp-gpu-report.json` 固定字段，写进 `/tmp/grp/log/`、关于页、诊断包：

```json
{
  "schema": 1,
  "soc_id": 366,
  "gpu_model": "Adreno618v1",
  "kgsl_present": true,
  "drm_present": true,
  "firmware": {"dir": "/vendor/firmware", "loaded": true, "files": ["a615_zap.mdt"]},
  "egl": {
    "vendor": "Qualcomm",
    "version": "1.4",
    "platform": "surfaceless",
    "extensions": ["EGL_KHR_surfaceless_context", "..."],
    "gles_version": "OpenGL ES 3.2",
    "renderer": "Adreno (TM) 618"
  },
  "selftest": {"fbo": true, "pbuffer": false, "readback_ok": true},
  "verdict": "enabled",
  "reason": null,
  "timings_ms": {"probe": 210, "egl_init": 180, "first_frame": 420}
}
```

`verdict` 取值：`enabled` / `partial` / `fallback_cpu` / `skipped_cpu_only`。

---

## 4. 关键不确定性：没有 SurfaceFlinger 时 vendor EGL 能否工作

这是 v1 最大的技术未知，必须讲清楚，避免把“探测失败”误判成“GPU 坏了”。

### 4.1 Android 的正常图形链

```text
App → SurfaceFlinger（BufferQueue + HWC）→ gralloc 分配 → HWC/DRM 呈现
                     ↑
                vendor EGL 通常只被要求支持 EGL_PLATFORM_ANDROID_KHR
                （窗口表面来自 Surface，buffer 来自 gralloc）
```

Adreno 的 vendor EGL 在 Android 上主要走 **`EGL_PLATFORM_ANDROID_KHR`**：`eglCreateWindowSurface` 需要一个 `ANativeWindow`，其 buffer 由 gralloc 分配、由 BufferQueue 传递。recovery 里没有 SurfaceFlinger、没有 BufferQueue 服务、通常也没有 gralloc allocator 服务，于是这条路径直接断掉。

### 4.2 三条可能的替代路径

| 路径 | 依赖 | 可行性判断 |
|---|---|---|
| **GBM**（`EGL_PLATFORM_GBM_KHR`） | vendor EGL 编译时开启 GBM 支持 + `libgbm` + DRM fd | 最理想；能否用取决于厂商是否保留 GBM 后端，需实测 |
| **Surfaceless + FBO**（`EGL_KHR_surfaceless_context`） | 仅需 EGL/GLES，不需要窗口系统 | 常见于移动驱动；能 `glReadPixels`/`glBlitFramebuffer` 回读到 CPU 或导入 DRM buffer |
| **自定义 ANativeWindow + gralloc** | 自己实现 `ANativeWindow` 并直接向 gralloc 分配 | 工作量大、需要 gralloc HAL；v1 不做 |

补充路径：**EGLImage + DRM dumb buffer**。若驱动支持 `EGL_EXT_image_dma_buf_import` 或 `EGL_KHR_image_base` + `EGL_ANDROID_image_native_buffer`，可以把 DRM 分配的 buffer 导入为纹理/渲染目标，实现零拷贝合成。是否可用同样取决于厂商编译选项。

### 4.3 结论与策略

- **不假设** vendor EGL 一定可用，也不假设它一定不可用；用 3.2 的自检给出事实。
- 优先尝试 **GBM → surfaceless/FBO → pbuffer → Android platform**，命中即停。
- 命中 surfaceless 时：渲染到 FBO → `glReadPixels`/blit 到 DRM dumb buffer → page flip；多一次内存拷贝，但仍比纯 CPU 合成省。
- 命中 GBM 或 dmabuf import 时：直接渲染到 DRM buffer，零拷贝，作为 1.x 优化目标。
- 阶段 B 失败时，报告里必须写清“失败在 EGL 初始化/平台选择/表面创建”的哪一步，便于社区按机型补数据。

---

## 5. 合成方案

### 5.1 数据流

```text
LVGL 软件渲染（脏区）
   │  ARGB8888 像素（脏矩形）
   ▼
grp-comp：脏区上传为纹理（glTexSubImage2D）
   │
   ▼
Adreno 618：缩放 / 旋转 / 透明度 / 窗口叠加 / 圆角遮罩
   │
   ├─ 路径 A（GBM/dmabuf）：直接渲染到 DRM framebuffer → page flip
   └─ 路径 B（surfaceless）：FBO → glReadPixels → DRM dumb buffer → page flip
   │
   ▼
Display（1600×2176 @60）
```

- **LVGL 仍是唯一的“绘制真相”**：GPU 路径与 CPU 路径的画面必须逐像素接近（允许 ±2/255 的采样误差），否则视为合成 bug。
- 合成器只处理“整层/脏区”的变换，不做文字与矢量栅格化。
- 双缓冲 + vblank 同步；GPU 路径优先用 `drmModeAtomicCommit` 的 `TEST_ONLY` 预检。
- 明暗/圆角/阴影：CPU 用轻量近似，GPU 可用遮罩与模糊增强，但**默认关闭**，避免两条路径观感差异过大。

### 5.2 分辨率与变换

| 场景 | 处理 |
|---|---|
| 横竖屏旋转 | GPU 做 90°/180° 变换 + DRM plane rotation（若支持）；否则 CPU 旋转一次 |
| 低分辨率降级（720p 渲染） | GPU 放大到 1600×2176，线性/双线性采样 |
| 平板/窗口模式 | 每个窗口一层纹理，GPU 合成；窗口阴影用预渲染九宫格 |
| 截图 | 从当前合成目标回读，不重新渲染 |

### 5.3 同步

- 每帧一个 fences：`EGL_ANDROID_native_fence_sync` 或 `sync_file`；无 fence 扩展时退化为 `glFinish` + page flip 回调。
- 超时 16 ms 未完成 → 跳过该帧并计数；连续丢帧进入降级（先降帧率 30，再回退 CPU）。

---

## 6. 回退规则

| 触发 | 检测方式 | 动作 |
|---|---|---|
| kgsl 缺失 | `/dev/kgsl-3d0` 不存在 | 直接 CPU，报告 `fallback_cpu` |
| DRM 缺失 | `/dev/dri/card0` 不存在 | CPU + fbdev，报告 `fallback_cpu` |
| EGL 初始化失败 | 自检返回错误码 | CPU，记录 `reason` |
| 首帧超时 | > 2000 ms | CPU，记录耗时 |
| GPU hang | `gpu_fault`/`gpu_reset` 增量 > 0，或 300 帧内 3 次 fence 超时 | CPU，本次启动禁用 GPU |
| 内存不足 | 分配纹理/缓冲失败 | 降级到 RGB565，仍失败则 CPU |
| 用户关闭 | 设置里 `mode = cpu_only` | 跳过探测，节省启动时间 |

回退要求：

- **5 s 内完成**，UI 不冻结（探测在子进程/线程，超时即放弃）。
- 回退后画面与 GPU 路径一致；正在播放的动画不中断（直接续帧）。
- 报告写入日志与关于页；用户可见“GPU：已回退（原因码）”。

---

## 7. 内存与带宽预算

| 项 | 计算 | 结果 |
|---|---|---|
| 单帧 RGBX8888 | 1600 × 2176 × 4 B | ≈ 13.9 MB（13.3 MiB） |
| 双缓冲 | ×2 | ≈ 27.9 MB |
| LVGL 内部缓冲 | 脏区双缓冲（典型 1/8 屏） | ≈ 3.5 MB |
| 纹理/中间 FBO | 2–3 个 | ≈ 14–28 MB |
| GPU 路径总增量目标 | — | **≤ 64 MB** |
| 60 fps 带宽（全屏刷新） | 13.9 MB × 60 | ≈ 835 MB/s |
| 30 fps 带宽（全屏刷新） | 13.9 MB × 30 | ≈ 418 MB/s |

- LPDDR4x 的带宽足够；瓶颈在 CPU 侧的 `glTexSubImage2D` 上传与 `glReadPixels` 回读。
- 因此脏区上传是硬要求：整屏上传会让 GPU 路径反而更慢。
- 若走 `glReadPixels` 路径，回读 ≈ 13.9 MB/帧；30 fps 时约 418 MB/s，需实测是否可接受，否则改为 GBM/dmabuf 或直接回退。

---

## 8. 验收标准

### 8.1 门槛

| 编号 | 项目 | 通过条件 |
|---|---|---|
| G1 | 探测报告 | 字段齐全（kgsl/drm/firmware/egl/renderer/extensions/timings），JSON 可解析 |
| G2 | 离屏自检 | FBO 或 pbuffer 至少一条路径成功，`glReadPixels` 像素正确 |
| G3 | 合成正确性 | 与 CPU 路径截图逐像素比较，平均误差 ≤ 2/255，结构一致 |
| G4 | 帧时间 | 1600×2176 典型界面（Home + 抽屉动画）≤ 16 ms（P95） |
| G5 | 稳定性 | 30 分钟 / 10 万帧无 hang、无 `gpu_fault` 增量、无帧缓冲泄漏 |
| G6 | 回退 | 注入失败（重命名 vendor EGL）后 ≤ 5 s 回到 CPU，功能完整 |
| G7 | 内存 | GPU 路径相对 CPU 路径增量 ≤ 64 MB |
| G8 | 温度/功耗 | 30 分钟负载后温度不高于 CPU 路径 +5 °C，整机功耗增幅 ≤ 15% |

### 8.2 判定矩阵

| G1 | G2 | G3 | G4–G8 | 结论 | 发布说明写法 |
|---|---|---|---|---|---|
| ✅ | ✅ | ✅ | ✅ | **启用**（enabled） | “davinci：Adreno 618 合成已启用，60 FPS” |
| ✅ | ✅ | ✅ | 部分不达标（G4 或 G5） | **部分启用**（partial） | “合成可用，长时负载下回退 CPU；默认 30 FPS” |
| ✅ | ❌ | — | — | **回退**（fallback_cpu） | “vendor EGL 在无 SurfaceFlinger 环境下初始化失败，CPU 交付” |
| ❌ | — | — | — | **回退**（fallback_cpu） | “kgsl/DRM 缺失，CPU 交付” |

- 任何结论都必须附 `grp-gpu-report.json` 与 `dmesg` 片段。
- 1.0 的退出标准是“有明确结论”，不是“必须启用”。

---

## 9. 测试用例

| 用例 | 方法 | 通过条件 |
|---|---|---|
| T1 冷启动探测 | 10 次重启，记录探测耗时与结论 | 结论一致；耗时 ≤ 1.5 s（不阻塞 Home） |
| T2 无 GPU 回退 | `mode = cpu_only` 或重命名 vendor 库 | 5 s 内 CPU 路径可用 |
| T3 长时稳定 | 30 分钟循环动画 + 窗口切换 | 无 hang；RSS 增长 ≤ 10 MB |
| T4 旋转 | 0°/90°/180°/270° 切换 | 画面方向正确，无拉伸 |
| T5 降采样 | 720p 渲染 → 1600×2176 输出 | 文字可读，帧率 ≥ 45 |
| T6 内存压力 | 限制可用内存至 60% | 触发降级而非崩溃 |
| T7 功耗/温度 | 30 分钟满负载 | 满足 G8 |
| T8 截图一致性 | GPU/CPU 同场景截图对比 | 满足 G3 |
| T9 故障注入 | 人为让 EGL 初始化超时 | 回退，日志有原因码 |

---

## 10. 风险与开放问题

| 风险 | 影响 | 缓解 |
|---|---|---|
| vendor EGL 只支持 Android platform | GPU 路径在 recovery 内不成立 | 记录为明确结论；CPU 交付；1.x 评估自定义 ANativeWindow |
| 厂商 EGL 依赖 `libgsl`/`libllvm-glnext` 等私有库 | 依赖缺失导致 `dlopen` 失败 | 适配器声明库清单；缺失即回退，不打补丁 |
| 固件版本与内核不匹配 | kgsl 初始化失败 | 用 stock 固件；记录 `dmesg` |
| `glReadPixels` 回读太慢 | GPU 路径反而更慢 | 优先 GBM/dmabuf；否则回退 |
| 长时间运行 GPU hang | 画面冻结 | 看门狗 + fence 超时 + 自动回退 |
| 两条路径观感差异 | 用户困惑 | 默认关闭 GPU 专属特效；截图对比纳入 CI |

**开放问题**：

1. SM7150 的 vendor EGL 是否导出 `EGL_PLATFORM_GBM_KHR`？（P0 实测，逐机型记录）
2. `EGL_EXT_image_dma_buf_import` 是否可用，能否做到零拷贝？
3. 90 Hz 面板机型（若有）在 60 Hz 限制下的表现。
4. GPU 路径是否值得做“窗口阴影/模糊”增强，还是保持两路径一致更重要。

---

## 11. 与其它文档的关系

- 渲染分层与进程模型：[01-architecture.md](01-architecture.md) 第 5 节。
- 适配器 `[gpu]` 字段：[04-device-porting.md](04-device-porting.md) 第 3 节。
- GPU 资源包与厂商固件边界：[05-security-licensing.md](05-security-licensing.md) 第 13 节。
- UI 在 GPU/CPU 两条路径下的表现：[06-ui-design.md](06-ui-design.md) 第 5、8 节。
- 里程碑与退出标准：[02-roadmap.md](02-roadmap.md) P0/P2/P5。
