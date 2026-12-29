[English](Black-Bars-and-Zoom.md) · [Deutsch](DE-Black-Bars-and-Zoom.md) · **中文** · [Русский](RU-Black-Bars-and-Zoom.md)

[首页](ZH-Home.md) · [使用菜单](ZH-Using-the-menu.md) · [来源](ZH-Sources.md)

**菜单路径** 处理 > 黑边与缩放。

调整裁剪，并保持内嵌字幕可见。

**本页内容**

- [常见场景](#black-bars-zoom-examples)
- [检测与缩放](#black-bars-zoom-detection-zoom)
- [检测与变化的画面比例](#black-bars-zoom-detection-and-changing-aspect-ratios)

<a id="black-bars-zoom-examples"></a>

## 常见场景

以下是日常观看中的例子。每次只更改一项设置，并对比同一场景。

| 情况 | 设置 | 检查要点 |
| --- | --- | --- |
| 在 16:9 电视上播放宽银幕电影 (2.39:1)。 | [缩放模式](#black-bars-zoom-detection-zoom-zoom-mode)选择**适应**。 | 上下保留黑边，但不会裁掉任何内容。 |
| 想让画面铺满整个屏幕，不留黑边。 | [缩放模式](#black-bars-zoom-detection-zoom-zoom-mode)选择**填充**。 | 左右边缘会丢失，例如站在边上的人物。 |
| 电影比例与屏幕接近，边缘仍留有细窄的黑边。 | [缩放模式](#black-bars-zoom-detection-zoom-zoom-mode)选择**仅填充小黑边**，并将[裁剪黑边](#black-bars-zoom-detection-zoom-crop-black-bars)设为**开启**。 | 细黑边消失，最多损失约 5% 的画面。 |
| 21:9 显示器或宽幅投影幕：视频内部带有黑边，电影缩在中间显得很小。 | 将[检测硬编码黑边](#black-bars-zoom-detection-zoom-detect-hardcoded-black-bars)和[裁剪黑边](#black-bars-zoom-detection-zoom-crop-black-bars)设为**开启**。 | 电影随后会占满整个宽度。 |
| 字幕位于下方黑边中，裁剪后消失。 | 将[保护内嵌字幕](#black-bars-zoom-detection-zoom-protect-burned-in-subtitles)设为**开启**。 | 独立的字幕轨由播放器绘制。 |
| 希望下方有一条较大的黑边放字幕，而不是上下两条小黑边。 | [垂直画面位置](#black-bars-zoom-detection-zoom-vertical-image-position)选择**顶部**。 | 画面会移到顶部边缘。 |
| 黑暗的夜景被误裁剪。 | 降低[黑色阈值](#black-bars-zoom-detection-zoom-black-threshold)，例如从 2 降到 1。 | 很暗的画面区域应保持可见。 |
| 深灰色的黑边没有被检测到。 | 提高[黑色阈值](#black-bars-zoom-detection-zoom-black-threshold)，例如提高到 4。 | 过高会把暗部画面当作黑边。 |
| IMAX 电影：全画幅场景之后黑边再次出现，并一直可见。 | 将[跟随黑边变化](#black-bars-zoom-detection-zoom-follow-changing-black-bars)设为**开启**。 | 新的画幅会在几秒后裁剪，而不是立即裁剪。 |
| 投影机配有变形镜头和宽银幕。 | 将[变形镜头](#black-bars-zoom-detection-zoom-anamorphic-lens)设为**开启**，并填入镜头的[镜头系数](#black-bars-zoom-detection-zoom-lens-factor)。 | 全屏时，银幕上的圆形应当是正圆。 |

**黑边有多大？**

![显示完整画面时，屏幕上黑色部分所占的比例](images/aspect-ratios-719x280.webp)

显示完整画面时，屏幕上黑色部分所占的比例。

**会裁掉多少？**

![画面填满 16:9 屏幕时被裁掉的比例](images/crop-loss-719x148.webp)

画面填满 16:9 屏幕时被裁掉的比例。1.85:1 几乎察觉不到，2.39:1 会少四分之一。

<a id="black-bars-zoom-detection-zoom"></a>

## 检测与缩放

**裁剪黑边**

![在 21:9 宽屏上裁剪黑边，影片画面中自带黑边](images/crop-black-bars-719x224.webp)

在 21:9 宽屏上裁剪黑边，影片画面中自带黑边。左：关闭。右：开启。

**缩放模式**

![在 16:9 屏幕上播放宽银幕电影的缩放模式](images/zoom-mode-719x224.webp)

在 16:9 屏幕上播放宽银幕电影的缩放模式。 **Fit** （适应）显示全部， **Fill** （填满）裁掉两侧。

**保护内嵌字幕**

![保护内嵌字幕 ：字幕位于视频的黑边中](images/protect-subtitles-719x156.webp)

字幕位于视频的黑边中。选择 **Off** （关闭）时，字幕随黑边一起被裁掉；选择 **On** （开启）时，字幕显示在画面中。

**垂直画面位置**

![在 16:9 屏幕上播放宽银幕电影时的 垂直画面位置 ：上、中、下](images/image-position-719x156.webp)

在 16:9 屏幕上播放宽银幕电影时的 **垂直画面位置** ：上、中、下。

**仅填充小黑边**

![仅填充小黑边：1.85:1 电影的小黑边消失，2.39:1 电影的大黑边保留](images/small-bars-719x156.webp)

1.85:1 电影的小黑边消失，2.39:1 电影的大黑边保留。

**变形镜头**

![变形镜头 ：投影机显示横向压缩的画面（左），镜头将其拉回正常宽度（右）](images/lens-719x224.webp)

投影机显示横向压缩的画面（左），镜头将其拉回正常宽度（右）。

| 设置 | 作用 |
| --- | --- |
| <a id="black-bars-zoom-detection-zoom-vertical-image-position"></a>**垂直画面位置** | 将画面对齐到顶部或底部。启用**保护内嵌字幕**后，黑边中检测到的字幕可以保持可见。 |
| <a id="black-bars-zoom-detection-zoom-detect-hardcoded-black-bars"></a>**检测硬编码黑边** | **开启**时查找视频画面中的黑边。**关闭**时不查找。 |
| <a id="black-bars-zoom-detection-zoom-crop-black-bars"></a>**裁剪黑边** | **开启**时裁剪检测到的黑边，需要先启用黑边检测。**关闭**时只识别画面区域。 |
| <a id="black-bars-zoom-detection-zoom-follow-changing-black-bars"></a><a id="black-bars-zoom-detection-zoom-detection-stability-seconds"></a>**跟随黑边变化** | **开启**时，如果播放过程中黑边再次出现，会重新裁剪，例如 IMAX 电影或过场动画。**关闭（默认）** 时，开头之后不会再把裁剪收紧。 |
| <a id="black-bars-zoom-detection-zoom-protect-burned-in-subtitles"></a>**保护内嵌字幕** | **开启**时可从隐藏的黑边中恢复检测到的内嵌字幕。**关闭**时，这些字幕保持隐藏。 |
| <a id="black-bars-zoom-detection-zoom-keep-a-stable-zoom"></a><a id="black-bars-zoom-detection-zoom-zoom-mode"></a>**缩放模式** | **适应**保留全部有效画面。**填充**会覆盖整个输出区域，可能裁掉部分画面。**仅填充小黑边**仅在裁剪不超过约 5% 时填满屏幕，否则与**适应**相同。画面不会被拉伸变形。 |
| <a id="black-bars-zoom-detection-zoom-black-threshold"></a>**黑色阈值** | 提高此值可检测深灰色的黑边。过高可能把暗部画面误认为黑边。 |
| <a id="black-bars-zoom-detection-zoom-anamorphic-lens"></a>**变形镜头** | **开启**时，全屏画面会被横向压缩，经过镜头后恢复正常比例。即使裁剪黑边的选项已关闭，黑边也会被裁剪。窗口中的画面保持正常。没有这种镜头时，请保持**关闭（默认）**。 |
| <a id="black-bars-zoom-detection-zoom-lens-factor"></a>**镜头系数** | 镜头将画面横向拉宽的倍数。该数值通常可以在镜头的规格中找到，常见值为 1.33。如果银幕上的圆形偏宽，请略微调高；如果偏窄，请调低。 |

<a id="black-bars-zoom-detection-and-changing-aspect-ratios"></a>

## 检测与变化的画面比例

检测功能在开头测量视频中的黑边，并可在前 30 秒内修正裁剪。此后只有在出现更多画面时才会放开裁剪，因此暗场景不会引起跳动。启用**跟随黑边变化**后，黑边再次出现时也会重新裁剪。

在 16:9 屏幕上播放宽银幕电影时，**适应**保留完整画面，**填充**可能裁掉两侧。字幕保护可在屏幕边缘恢复检测到的文字。独立的字幕轨由播放器处理。

**跟随黑边变化**

![在 21:9 屏幕上 跟随黑边变化 ：选择 Off （关闭）时，IMAX 场景之后画面仍然偏小](images/changing-bars-719x275.webp)

在 21:9 屏幕上 **跟随黑边变化** ：选择 **Off** （关闭）时，IMAX 场景之后画面仍然偏小。选择 **On** （开启）时，画面重新填满屏幕。

---

[← 处理](ZH-Processing.md) · [图像缩放 →](ZH-Scaling.md)
