# 16 · 能不能用 GRP/recovery 启动原生 Arch Linux + GNOME？

> 结论：**能，但“原生”要分两层看。**
>
> - 原生 Arch **用户空间** + 设备内核 + systemd + GNOME：可行，而且 GRP 已经证明了关键前提——签名 recovery 镜像能被 bootloader 接受。
> - 原生 Arch **内核** + Arch DTB/panel 驱动：难度高，不建议作为第一步。
> - chroot/容器 + GNOME：最快，但不是真正 switch_root 的原生启动。

---

## 1. 三条路线

| 路线 | 内核 | 用户空间 | GNOME | 难度 | 评价 |
|---|---|---|---|---|---|
| A. Arch 内核 + Arch initramfs | Arch/SM7150 自建 | Arch | Wayland/DRM | 很高 | 需要 panel/touch/charger/GPU 驱动 |
| B. 设备内核 + Arch initramfs + switch_root | 设备 4.14 内核 | Arch + systemd | Wayland/DRM | 高 | **最接近“原生 Arch”的可行路线** |
| C. GRP 内 chroot/容器 | 设备内核 | Arch | Xvfb/VNC 或嵌套 | 中 | 最快 PoC，不是真正启动 Arch |

GRP 已经验证：

- 自定义 recovery 镜像可以用 testkey 签名
- bootloader 接受该镜像
- recovery 内 ADB root、DRM 1600×2176 正常

所以 B 的启动链路是通的，剩下是 Arch 用户空间和 GNOME 的适配。

---

## 2. 路线 B：设备内核 + Arch initramfs + switch_root

### 2.1 结构

```text
recovery 分区（96 MiB，签名 boot image）
  ├── stock kernel（SM7150P，4.14）
  ├── stock DTB
  └── Arch initramfs（busybox/systemd + 挂载脚本）
        └── switch_root 到 /data/arch 或 ext4 镜像
              └── systemd
                    ├── udev
                    ├── dbus
                    ├── NetworkManager
                    ├── gdm / gnome-shell
                    └── Wayland + Mesa/freedreno + libinput
```

### 2.2 为什么可行

- 设备内核已经带 DRM/KMS、evdev、f2fs、USB、WiFi 等驱动；Arch 用户空间可以直接使用。
- systemd 可以在 Android 内核上作为 PID1 运行；需要 `/proc`、`/sys`、`/dev`、cgroup。
- GNOME 的 Wayland 后端需要 DRM/GBM；Adreno 618 可尝试 Mesa freedreno。
- 触摸 `fts_ts` 通过 libinput/udev 作为指针。
- recovery 分区只放 initramfs；Arch rootfs 放在 `/data`（约 48 GB 空闲）或 ext4 镜像。

### 2.3 关键难点

1. **GNOME 的图形栈**
   - Mutter 需要 EGL/GBM；Android vendor EGL 依赖 HAL，recovery 里没有 binder/allocator。
   - 需要 Mesa/freedreno（走 `/dev/dri/renderD128` + msm DRM），而不是 vendor EGL。
   - 如果 freedreno 不工作，GNOME 会退回 llvmpipe，CPU 渲染很慢。

2. **systemd 与 Android 内核**
   - 需要 cgroup v1/v2、namespaces、`/sys/fs/cgroup`。
   - SELinux 需要 permissive 或正确策略。
   - 没有 Android `init`，需要自己挂载 vendor/firmware。

3. **输入**
   - 触摸、按键走 evdev；udev 规则要能识别 `fts_ts`。
   - GNOME 需要 logind/seat；systemd 原生启动时自带。

4. **显示**
   - GRP 停掉后释放 DRM master；GNOME/Mutter 接管 card0。
   - 面板 1600×2176，需要设置缩放/分数缩放，否则 GNOME UI 很小。

5. **音频/电池/亮度**
   - 需要额外的 UCM/ALSA/sysfs 适配；第一版可以先不管。

### 2.4 最小验证顺序

1. 先做 **Arch rootfs + systemd + 串口/ADB 控制台**，不启 GNOME。
2. 验证 DRM/KMS：`modetest`/`kmscube` 能出画面。
3. 验证 Mesa/freedreno：`eglinfo`/`kmscube` 走 GPU。
4. 启 `gnome-shell --wayland` 或 `gdm`。
5. 最后再接触摸、网络、声音。

---

## 3. 路线 C：GRP 内 chroot/容器（最快 PoC）

- Arch rootfs 放在 `/data/arch` 或 ext4 镜像。
- GRP 挂 `/dev`、`/proc`、`/sys`，chroot 或 `systemd-nspawn`。
- GNOME 通过 **Xvfb + VNC** 或嵌套 Wayland 呈现。
- 适合先验证 pacman、GNOME 应用、浏览器，不是真正的本机原生桌面。

```bash
# 概念命令
mkdir -p /data/arch
tar -xzf ArchLinuxARM-aarch64-latest.tar.gz -C /data/arch
mount --bind /dev /data/arch/dev
mount -t proc proc /data/arch/proc
mount -t sysfs sys /data/arch/sys
chroot /data/arch /bin/bash
pacman -Syu gnome gnome-extra mesa xorg-xwayland
```

---

## 4. 现实建议

- **先做 B 的控制台版**：设备内核 + Arch initramfs + systemd，能启动、能联网、能 pacman。
- 再攻 **DRM + Mesa/freedreno + GNOME**；这是决定“原生 GNOME”能否成立的关键。
- 如果 freedreno 在 4.14 内核上不工作，GNOME 只能走 llvmpipe 或 VNC，体验会明显下降。
- 路线 A（Arch 内核）作为长期目标；需要自建 SM7150 内核、panel/touch 驱动和 DTB。

## 5. 结论

**用 GRP/recovery 启动“原生 Arch 用户空间 + GNOME”是可行的，且启动链路已经被 GRP 验证。**  
真正困难的是 GNOME 的 GPU/DRM 栈和 systemd 在 Android 内核上的适配，不是 bootloader。  
第一步应该做“Arch + systemd 控制台”，而不是直接上 GNOME。
