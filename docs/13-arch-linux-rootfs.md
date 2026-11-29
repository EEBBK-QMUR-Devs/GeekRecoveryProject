# 13 · 在 SM7150 上跑 Arch Linux + XFCE 的可行性

> 结论：**rootfs + XFCE 可以跑，但“直接启动”要分三种情况**。  
> 以当前设备（bootloader 不支持 `fastboot boot`、recovery 必须被接受签名）来看，最快路径是 **TWRP/GRP 内 chroot Arch rootfs**，而不是替换内核独立启动。

---

## 1. 三种“启动”方式

| 方式 | 可行性 | 说明 |
|---|---|---|
| A. 真正独立启动 Arch 内核 + initrd | 低 | 需要可启动的 SM7150 Arch 内核/DTB/panel 驱动、initramfs、bootloader 接受签名；当前 `fastboot boot` 不可用，recovery 只接受通过校验的镜像 |
| B. recovery/TWRP 内 chroot Arch rootfs | **高** | 复用 Android 4.14 内核与驱动；Arch 用户态跑在 chroot；XFCE 用 Xorg+DRM 或 Xvfb+VNC |
| C. Android 内 chroot/proot | 高（需 root） | 设备已 root；Termux/proot 或 chroot；但不在 recovery，和 GRP 独立 |
| D. GRP 内“Linux 子系统” | 推荐产品化 | GRP 服务挂载 rootfs、起 chroot、把 XFCE 画面通过 VNC/远程或 Xorg 呈现 |

当前设备适合先做 **B**，验证桌面、输入、GPU；再决定是否做 A。

---

## 2. 为什么 A 很难

- 设备 bootloader 对 `fastboot boot` 返回 `unknown command`；`fastboot flash recovery` 也不可用。
- recovery 分区只接受通过 bootloader 校验的镜像；自定义内核/initrd 需要先解决 AVB/签名。
- Arch 官方 aarch64 内核不含该机型 panel/touch/charger 的完整 DT/驱动；SM7150 的 DSI panel、触摸 `fts_ts`、USB、WiFi 固件都要逐项适配。
- `kexec` 需要内核 `CONFIG_KEXEC` 与权限；Android 4.14 内核常关闭，需先确认：

```bash
zcat /proc/config.gz | grep -E 'CONFIG_KEXEC|CONFIG_KEXEC_FILE'
```

---

## 3. 方案 B：TWRP/GRP 里 chroot Arch

### 3.1 准备 rootfs

- 下载 **Arch Linux ARM aarch64** rootfs（base 约 500 MB；XFCE 约 1 GB）。
- 放到 `/data/arch`（约 48 GB 空闲）或 ext4 镜像/U 盘。
- 设备未加密时 TWRP 可直接挂 `/data`；加密时用外置介质或先解密。

```bash
mkdir -p /data/arch
tar -xzf ArchLinuxARM-aarch64-latest.tar.gz -C /data/arch
```

### 3.2 挂载与 chroot

```bash
mount --bind /dev  /data/arch/dev
mount --bind /dev/pts /data/arch/dev/pts
mount -t proc proc /data/arch/proc
mount -t sysfs sys /data/arch/sys
cp /etc/resolv.conf /data/arch/etc/resolv.conf
chroot /data/arch /bin/bash
```

进入后：

```bash
pacman -Syu
pacman -S xfce4 xorg-server xorg-xinit xf86-video-modesetting \
          mesa xf86-input-libinput dbus x11vnc
```

### 3.3 桌面呈现

**路线 1：Xorg + DRM/KMS（本机屏幕）**

- 停掉 TWRP/GRP，释放 `/dev/dri/card0` 的 DRM master。
- Xorg 用 `modesetting` 驱动；Adreno 618 可尝试 Mesa freedreno 加速。
- 触摸 `fts_ts` 通过 libinput/evdev 映射为指针。
- 需要处理 VT/console、权限、udev；TWRP 内核可能没有完整 VT，先试 `-novtswitch`。

```bash
export DISPLAY=:0
Xorg :0 -seat seat0 -nolisten tcp -novtswitch &
startxfce4
```

**路线 2：Xvfb + VNC（最稳，先跑通）**

```bash
Xvfb :1 -screen 0 1600x2176x24 &
export DISPLAY=:1
startxfce4 &
x11vnc -display :1 -forever -shared -rfbport 5900 -nopw
```

主机：

```bash
adb forward tcp:5900 tcp:5900
# VNC 客户端连接 127.0.0.1:5900
```

这条路线不依赖 DRM/GPU/输入，能最快验证 XFCE、网络、pacman、浏览器。

### 3.4 输入

- 本机触摸：`/dev/input/event2`，Xorg libinput/evdev。
- 键盘鼠标：USB OTG / 蓝牙（内核驱动/固件允许时）。
- VNC 路线直接用主机键鼠，最省事。

### 3.5 网络

- TWRP 内 WiFi 驱动/固件不一定可用；优先 USB RNDIS/以太网。
- 也可在主机下载包，`adb push` 到 rootfs 的 pacman cache。
- VNC 走 `adb forward`，不需要设备联网。

---

## 4. 性能与限制

- CPU：8 核，XFCE + Firefox 可用；软件渲染时 1080p/1600p 桌面会吃 CPU。
- GPU：Xorg+modesetting+freedreno 有希望；VNC 路线无 GPU。
- 内存：6 GB 左右，XFCE + 浏览器够用；注意 recovery 环境无 zram/swap。
- 声音：TWRP 音频 HAL 不完整；先不指望。
- 休眠/亮度/电池：需要额外 sysfs 适配。
- 安全：chroot 内是 root；不要把它暴露到不可信网络。

---

## 5. 和 GRP 的关系

建议把 Arch 做成 GRP 的 **“Linux 子系统”应用/插件**：

1. GRP 负责挂载 rootfs、准备 `/dev`/`/proc`/`/sys`、启动 chroot；
2. 默认用 Xvfb + VNC，保证任何设备都能跑；
3. 检测到 DRM/GPU 可用时，再切换 Xorg + freedreno 本机桌面；
4. 入口放在 Home 的 “Linux” 图标，和 Files/Disks 同级。

这样既保留“PE 式维护平台”，又能在需要时获得完整 Linux 桌面。

---

## 6. 建议的第一步

先做 **VNC 版 PoC**：

- 4 GB ext4 镜像或 `/data/arch`；
- Arch base + XFCE + x11vnc；
- `adb forward` 看桌面；
- 成功后再试 Xorg/DRM 和 GPU。

这一步不需要改 boot/recovery，也不受当前 AVB 问题影响。
