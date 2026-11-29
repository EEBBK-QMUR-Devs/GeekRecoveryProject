# GRP 品牌图标

## 概念

- **G**：GeekRecoveryProject 的首字母，用一条开口的圆环构成，开口在右侧。
- **恢复箭头**：从 G 的开口进入中心，指向左侧，象征“恢复/回滚/救砖”；暖橙色是唯一强调色，用于在深色背景上快速识别。
- **圆角方形**：接近 Android 自适应图标的 squircle，但保留完整图形，便于桌面图标、启动页、文档统一使用。
- **深色底 + 蓝青渐变**：延续 recovery 的深色环境，同时用蓝青表示工具与系统感。

## 文件

| 文件 | 用途 |
|---|---|
| `grp-icon.svg` | 主图标矢量源 |
| `grp-icon-1024.png` | 主图标 1024px |
| `grp-icon-512.png` | 桌面/商店/文档 |
| `grp-icon-192.png` | Android 桌面图标 |
| `grp-icon-48.png` | 小尺寸/列表 |
| `grp-adaptive-background.svg` | Android 自适应图标背景层 |
| `grp-adaptive-foreground.svg` | Android 自适应图标前景层 |
| `grp-monochrome.svg` | Android 13+ 主题图标单色层 |

## 颜色

| 角色 | 色值 |
|---|---|
| 背景深色 | `#0B1220` → `#16233A` |
| 主渐变 | `#7DE9FF` → `#4C8DFF` → `#8B7CFF` |
| 箭头白 | `#FFFFFF` → `#D6E3FF` |
| 强调橙 | `#FFB86B` |

## 使用

- 最小尺寸：24px；低于 48px 时建议只用圆环 + 箭头，不添加文字。
- 清空区：图标外留出至少 12.5% 的空白。
- 不要把图标放在高饱和照片或复杂纹理上；需要时加 24px 圆角深色底板。
- 单色版本只使用 `#FFFFFF`，用于 Android 主题图标与单色印刷。

## 生成

```bash
rsvg-convert -w 1024 -h 1024 assets/branding/grp-icon.svg -o assets/branding/grp-icon-1024.png
rsvg-convert -w 512  -h 512  assets/branding/grp-icon.svg -o assets/branding/grp-icon-512.png
rsvg-convert -w 192  -h 192  assets/branding/grp-icon.svg -o assets/branding/grp-icon-192.png
rsvg-convert -w 48   -h 48   assets/branding/grp-icon.svg -o assets/branding/grp-icon-48.png
```
