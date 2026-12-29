[English](Color-Adjustment.md) · [Deutsch](DE-Color-Adjustment.md) · **中文** · [Русский](RU-Color-Adjustment.md)

[首页](ZH-Home.md) · [使用菜单](ZH-Using-the-menu.md) · [来源](ZH-Sources.md)

**菜单路径** 色彩 > 画面控制。

**本页内容**

- [常见场景](#color-adjustment-examples)
- [画面控制](#color-adjustment-picture-controls)

<a id="color-adjustment-examples"></a>

## 常见场景

以下是日常观看中的例子。每次只更改一项设置，并对比同一场景。

| 情况 | 设置 | 检查要点 |
| --- | --- | --- |
| 白天客厅很亮，电影显得太暗。 | 略微提高[伽马](#color-adjustment-picture-controls-gamma)，例如 1.1。 | 提亮中间调，黑色仍保持为黑。效果优于调整亮度。 |
| 人脸太暗，但黑色和白色已经合适。 | [伽马](#color-adjustment-picture-controls-gamma)设在 1.05 到 1.15 之间。 | 较亮的场景不应发白。 |
| 晚上画面显得偏冷、偏蓝。 | [色温](#color-adjustment-picture-controls-temperature-k)约为 5500 K。 | 白色会变暖。6500 K 为中性。 |
| 老电影颜色褪色。 | [饱和度](#color-adjustment-picture-controls-saturation)约为 1.1。 | 肤色不应变成橙色。 |
| RGB 范围正确，但黑色仍略微发灰。 | 略微降低[亮度](#color-adjustment-picture-controls-brightness)，例如 -0.02。 | 深色衣物的细节应保留。 |
| 肤色偏绿或偏洋红。 | 小幅调整[色相](#color-adjustment-picture-controls-hue-degrees)，例如 ±2 度。 | 之后也请检查天空和草地。 |
| 想与原始画面快速对比。 | 将[启用色彩调整](#color-adjustment-picture-controls-enable-color-adjustment)**关闭**再**开启**。 | 可以用[快捷键](ZH-Shortcuts.md)在播放时切换。 |

<a id="color-adjustment-picture-controls"></a>

## 画面控制

调整亮度和对比度时，请注意黑色和白色中的细节是否丢失。按亮度区域调整 HDR 请参见[色调控制](ZH-HDR-and-Color-Mapping.md#hdr-color-mapping-tone-controls)，显示器校准请参见[色彩管理](ZH-Color-Management.md)。

![伽马 ：数值越低越暗，越高越亮](images/gamma-719x142.webp)

**伽马** ：数值越低越暗，越高越亮。黑色和白色保持不变。

![色温 (K) ：数值越低越暖，越高越冷](images/temperature-719x142.webp)

**色温 (K)** ：数值越低越暖，越高越冷。6500 不改变画面。

| 设置 | 作用 |
| --- | --- |
| <a id="color-adjustment-picture-controls-enable-color-adjustment"></a>**启用色彩调整** | **开启**时应用下方的画面控制。**关闭**时跳过这些亮度和颜色调整。 |
| <a id="color-adjustment-picture-controls-brightness"></a>**亮度** | 为画面信号值加上一个偏移量，暗部和亮部一起移动。它不控制显示器的背光，也不同于 HDR 的目标亮度。 |
| <a id="color-adjustment-picture-controls-contrast"></a>**对比度** | 改变画面明暗之间的差距。1 为中性；大于 1 增强对比度，小于 1 使画面变平。 |
| <a id="color-adjustment-picture-controls-saturation"></a>**饱和度** | 调整颜色强度。1 保留片源的饱和度，0 去除颜色，数值越大颜色越浓。 |
| <a id="color-adjustment-picture-controls-gamma"></a>**伽马** | 改变黑与白之间的色调响应，主要影响中间亮度的分布。1 为中性。 |
| <a id="color-adjustment-picture-controls-hue-degrees"></a>**色相 (度)** | 旋转颜色的色相。0 保留原始颜色。 |
| <a id="color-adjustment-picture-controls-temperature-k"></a>**色温 (K)** | 调整渲染器的白平衡。在此菜单中，6500 K 保留原始画面；数值越低，画面越暖。 |

---

[← 图像缩放](ZH-Scaling.md) · [色彩管理 →](ZH-Color-Management.md)
