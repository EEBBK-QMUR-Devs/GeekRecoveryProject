# 15 · 性能与 GPU 合成现状

## 实测帧时间（当前 1× UI + CPU bilinear）

设备：SM7150P，recovery；`GRP_TIMING=1`。

```text
frame render=3ms   present=180ms
```

- Canvas 1×（800×1088）渲染本身约 3–160ms（首帧/缓存后差异）
- `DrmDisplay::present` 的 CPU bilinear 放大到 1600×2176 约 **180ms**
- 结果：约 5 FPS，交互明显卡

之前 2× 原生 Canvas：

```text
frame render ≈ 640ms
```

更慢。

## 已做的优化

- 默认改为 1× Canvas（800×1088），bilinear 放大到 1600×2176
- Home 背景缓存（drawer/shade/recents 不再每帧重绘 Home）
- 应用切换改成即时，不再做淡入
- 默认关闭连续动画（`GRP_ANIM=1` 可开启）
- 圆角/圆形 4×4 边缘覆盖 AA；字体 8-bit alpha
- 30 FPS 上限（动画开启时）

## 硬件缩放尝试

尝试让 DPU 直接缩放 800×1088 framebuffer：

- `SETCRTC` 使用 800×1088 fb + 1600×2176 mode
- 返回 `ENOSPC`
- 结论：legacy CRTC 路径不接受小 fb，需要 **overlay plane**（两个 fb：1600 基底 + 800 UI）或 DRM plane 属性

## GPU / EGL 现状

已在 recovery 内打包：

- `/vendor/lib64/egl/libEGL_adreno.so`
- `libGLESv2_adreno.so`、`libgsl.so`、`libadreno_utils.so`
- gralloc `gralloc.default.so`、`gralloc.sm6150.so`
- `libion.so`、`libsync.so`、HIDL 依赖

EGL probe：

```text
eglInitialize failed 0x3003 (EGL_NOT_INITIALIZED)
```

同一 probe 在 Android 下正常：

```text
EGL 1.5 / Adreno 618 / GLES 3.2
```

判断：

- 驱动已加载（`/dev/kgsl-3d0`、`/dev/dri/renderD128` 存在）
- 缺的是 Android HAL/gralloc 服务层；recovery 没有 binder 设备，也没有 `hwservicemanager`/allocator 服务
- 因此 vendor EGL 的默认 display 初始化失败，不是 Adreno 驱动问题

## 下一步

1. 优先做 **overlay plane 硬件缩放**：CRTC 用 1600 基底，overlay 用 800 UI，验证 DPU 是否支持缩放。
2. 若 overlay 可用：去掉 CPU bilinear，present 只做 800 行拷贝，帧时间目标 <30ms。
3. GPU 路线：
   - 方案 A：GRP 内启动最小 `hwservicemanager` + gralloc/allocator HAL；
   - 方案 B：Mesa/freedreno + DRM/GBM，绕开 Android HAL。
4. 描边/线条 AA 继续补。
