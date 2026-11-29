# 17 · 从 userdata 后面划出 64 GB 的可行性

设备实测（read-only）：

```text
sda total       120,479,744 KiB  ≈ 114.9 GiB
sda12 userdata  113,776,460 KiB  ≈ 108.5 GiB
sda6  super       6,291,456 KiB  = 6 GiB
sda7  cache         262,144 KiB  = 256 MiB
sda8  recovery       98,304 KiB  = 96 MiB
```

`userdata` 是 **sda12，最后一个分区**，几乎占满整块盘。盘尾只有约 6.4 GiB 的零碎空间，直接再划 64 GiB 不够。

## 结论

- **不备份、直接改分区**：没有可保证数据完整的方案。任何 GPT/文件系统操作都可能丢数据。
- **有完整备份，且 userdata 实际占用 ≤ 44.5 GiB**：可以把 userdata 缩到 44.5 GiB，盘尾新建 64 GiB 分区。
- **userdata 实际占用 > 44.5 GiB**：64 GiB 放不下；只能减到 32/48 GiB，或先清理数据。
- 最稳的替代：**在 /data 里建 64 GiB 的 ext4 镜像文件**，不碰 GPT；数据不丢，但会占用 data 的剩余空间。

## 方案 A：文件镜像（推荐先做）

不修改分区表，Android 数据完全不动：

```bash
# 设备上执行，确认 /data 有足够空闲
dd if=/dev/zero of=/data/linux.img bs=1M count=65536
mkfs.ext4 -F /data/linux.img
mkdir -p /data/linux-mnt
mount -o loop /data/linux.img /data/linux-mnt
```

优点：

- 不动 GPT、不动 userdata 文件系统
- 失败只需删文件
- GRP 可直接 loop mount，当作 Linux 根分区

缺点：

- 不是独立物理分区
- 占用 `/data` 的 64 GiB 空闲空间
- Android 的 `df` 会看到 data 变小

## 方案 B：真正缩小 userdata + 新建分区

前提：

1. 完整备份 userdata（至少 108 GiB 外部空间）
2. 确认当前 userdata 实际占用 < 44.5 GiB（64 GiB 额外空间）
3. 设备电量 ≥50%，USB 稳定
4. 确认 userdata 文件系统类型：F2FS 或 ext4
5. 有可用的 `resize.f2fs` 或 `resize2fs`；当前 recovery 只有 `resize2fs`，没有 `resize.f2fs`

大致流程（占位，不要直接照抄执行）：

```bash
# 1. 备份 userdata（外部介质）
# 2. 卸载 data
umount /data

# 3. 缩小文件系统（以 f2fs 为例，需要 resize.f2fs）
#    目标大小 = 44.5 GiB，按 512B sectors 计算
resize.f2fs -s <target_sectors> /dev/block/by-name/userdata

# 4. 修改 GPT：缩小 sda12，新增 sda13
#    必须同时更新主 GPT 和备份 GPT
sgdisk --delete=12 /dev/block/sda
sgdisk --new=12:<start>:<new_end> --typecode=12:<android-userdata-type> /dev/block/sda
sgdisk --new=13:<new_start>:<disk_end> --typecode=13:8300 /dev/block/sda

# 5. 新分区格式化
mkfs.ext4 -L linux /dev/block/by-name/linux

# 6. 重启 Android，验证 data 可挂载、应用数据正常
```

风险点：

- GPT 改错会直接导致 data 不可挂载
- F2FS 缩小支持取决于工具版本，失败可能损坏文件系统
- Android 的 metadata encryption/FBE 对分区大小变化敏感
- 首次启动可能触发 fsck/resize，耗时较长
- 中途断电可能让 data 无法恢复

## 方案 C：外置介质

- SD 卡/U 盘做 adoptable storage 或 ext4
- 不碰内部 GPT，最安全
- 速度取决于 USB/SD 控制器

## 关于“保证不丢”

严格意义上的“保证不丢”只有在**先完整备份并验证可恢复**之后才成立。  
分区缩小、GPT 修改、F2FS resize 都是破坏性操作；没有备份时不存在零风险方案。

## 建议

1. 先做方案 A，验证 GRP 能否 loop mount 并正常使用 64 GiB。
2. 如果必须要独立分区，再备份、确认占用、做方案 B。
3. 64 GiB 是 **GiB** 还是 **GB** 要统一：64 GiB 需要 userdata 缩到 44.5 GiB；64 GB 则约 48.9 GiB。

## 2026-11-27 实际占用（Android `df`）

```text
userdata 1K blocks : 113,774,412  ≈ 108.5 GiB
used               :  63,728,060  ≈  60.8 GiB
available          :  49,915,280  ≈  47.6 GiB
filesystem         : f2fs
```

### 给 Android 留 10 GiB 空闲

```text
target = used + 10 GiB
       = 63,728,060 + 10,485,760
       = 74,213,820 KiB ≈ 70.8 GiB

max shrink = 113,774,412 - 74,213,820
           = 39,560,592 KiB ≈ 37.7 GiB
```

所以：

- **留 10 GiB 空闲**：最多可划出约 **37.7 GiB**
- 建议留 15–20 GiB 给 Android 更新/缓存：可划出约 **30–33 GiB**
- 要划 64 GiB：当前 used 60.8 GiB，除非先清掉约 16.5 GiB 数据，否则放不下
- f2fs 缩小需要 `resize.f2fs`；当前 recovery 只有 `resize2fs`，需要额外补工具

## 2026-11-27 已执行：无损 32 GiB 空间

没有改 GPT，也没有缩 userdata，先创建了 32 GiB ext4 镜像：

```bash
truncate -s 32G /data/grp-linux.img
mkfs.ext4 -F /data/grp-linux.img
mkdir -p /data/grp-linux
mount -o loop /data/grp-linux.img /data/grp-linux
```

验证：

```text
/dev/block/loop0  31G  20K  31G  1%  /data/grp-linux
```

- Android 数据完整，未做任何分区表修改
- 镜像文件：`/data/grp-linux.img`
- 挂载点：`/data/grp-linux`
- 空文件是稀疏文件；实际写入后最多占 32 GiB，Android 仍保留约 15.6 GiB 空闲

这是“无损方案”，不是物理分区。  
真正缩 userdata 需要完整备份 60.8 GiB 数据，再做 f2fs resize + GPT 修改。

## 2026-11-28 实际执行结果（32 GiB）

用户确认只保留猿辅导系列数据后，执行了重建分区 + 格式化：

```text
sda12 userdata  80,222,028 KiB  ≈ 76.5 GiB（f2fs，已格式化）
sda13 linux     33,554,432 KiB  = 32 GiB（ext4，已格式化）
```

Android 当前：

```text
/data 77G，已用 2.8G，剩余约 73G
```

已恢复：

- com.yuantiku.tutor  8.37.0
- com.yuantiku.husky  1.97.0
- com.yuantiku.collie 3.38.3

APK + 内部 data/user_de 备份在：

```text
/run/media/huang1057/新加卷/yuanfudao-backup
```

`com.yuantiku.tutor` 已实际启动到 `PadHomeActivity`，MMKV/prefs 正常加载。  
外部 `Android/data` 只备份了部分（tutor 837 MB、husky 152 MB，collie 未完成），这部分下载内容需要应用重新拉取。

system/boot 未写入；recovery 当前为 stock TWRP。
