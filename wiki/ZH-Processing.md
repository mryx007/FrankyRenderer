[English](Processing.md) · [Deutsch](DE-Processing.md) · **中文** · [Русский](RU-Processing.md)

[首页](ZH-Home.md) · [使用菜单](ZH-Using-the-menu.md) · [来源](ZH-Sources.md)

**菜单路径** 处理。如需调整裁剪，请参见[黑边与缩放](ZH-Black-Bars-and-Zoom.md)。

**本页内容**

- [常见场景](#processing-examples)
- [去色带](#processing-debanding)
- [自适应锐化](#processing-adaptive-sharpen)
- [去隔行扫描](#processing-deinterlacing)
- [抖动](#processing-dithering)

<a id="processing-examples"></a>

## 常见场景

以下是日常观看中的例子。每次只更改一项设置，并对比同一场景。

| 情况 | 设置 | 检查要点 |
| --- | --- | --- |
| 蓝天或日落中出现环状条纹，而不是平滑的渐变。 | 将[去色带](#processing-debanding-debanding)设为**开启**，保持默认数值。 | 皮肤、头发和胶片颗粒是否保持完好？ |
| 流媒体文件的暗场景有块状和阶梯状痕迹。 | 将去色带设为**开启**，并把[迭代次数](#processing-debanding-iterations)增加 1。 | 过强会让暗部像蜡一样。 |
| 旧 DVD 或电视录像：运动时边缘出现梳齿状锯齿。 | 去隔行扫描的[算法](#processing-deinterlacing-algorithm)选择**Bwdif (自适应补偿)**。 | 滚动文字和运动应当流畅。 |
| 去隔行后，运动来回抖动。 | 将[场序](#processing-deinterlacing-field-order)改为另一种顺序。 | 仅在自动模式明显错误时才更改。 |
| 在大电视上画面略显柔和。 | 将[增强边缘与细节](#processing-adaptive-sharpen-enhance-edges-and-details)设为**开启**，[强度](#processing-adaptive-sharpen-strength)约为 0.3。 | 文字周围出现亮边或噪点增多，说明过强。 |
| 颗粒较多的老电影在锐化后噪点更明显。 | 降低强度，或将锐化设为**关闭**。 | 胶片颗粒是有意保留的，不应过于突出。 |
| 想像 madVR 那样使用误差扩散。 | 抖动的[算法](#processing-dithering-algorithm)选择**误差扩散：Floyd-Steinberg**。 | 用 Ctrl+J 检查渲染时间。大多数人看不出与蓝噪声的区别。 |
| 暗部有细小图案闪烁。 | 将[逐帧变换抖动](#processing-dithering-change-dither-for-every-frame)设为**关闭**。 | 图案随后会保持静止。 |

<a id="processing-debanding"></a>

## 去色带

去色带用于处理天空等处可见的阶梯。输出时产生的阶梯由[抖动](#processing-dithering)处理。

**去色带**

![昏暗的夜空，此处已提亮以便看清色阶](images/debanding-719x224.webp)

昏暗的夜空，此处已提亮以便看清色阶。选择 **On** （开启）后色阶消失。

**迭代次数**

![为 1 时仍有色阶，为 2 时较淡，为 4 时消失](images/deband-iterations-719x144.webp)

为 1 时仍有色阶，为 2 时较淡，为 4 时消失。此处已增强对比度。

**阈值**

![为 1 时仍有色阶，为 6 时更柔和，为 12 时消失](images/deband-threshold-719x144.webp)

为 1 时仍有色阶，为 6 时更柔和，为 12 时消失。此处已增强对比度。

**半径**

![2 几乎没有变化，16 使这些宽色阶变柔和，32 将其消除](images/deband-radius-719x144.webp)

2 几乎没有变化，16 使这些宽色阶变柔和，32 将其消除。此处已增强对比度。

**颗粒**

![0 为平滑，16 加入细微噪点，40 加入明显噪点](images/deband-grain-719x144.webp)

0 为平滑，16 加入细微噪点，40 加入明显噪点。此处已放大并提亮。

| 设置 | 作用 |
| --- | --- |
| <a id="processing-debanding-debanding"></a>**去色带** | **开启**时平滑天空等渐变中可见的阶梯。设置过强会使纹理变软。**关闭**时跳过此处理。 |
| <a id="processing-debanding-iterations"></a>**迭代次数** | 去色带的处理次数。更多次数可以处理更强或更宽的色带，但会增加计算量，并可能使细节变软。 |
| <a id="processing-debanding-threshold"></a>**阈值** | 提高此值可平滑更明显的阶梯。过高会使真实的颜色边界或细纹理变模糊。 |
| <a id="processing-debanding-radius"></a>**半径** | 提高此值可纳入更远的像素。这能平滑更宽的色带，但会使细微结构变软。 |
| <a id="processing-debanding-grain"></a>**颗粒** | 平滑后添加噪点，以掩盖残留的阶梯。数值越高，颗粒越明显。 |

<a id="processing-adaptive-sharpen"></a>

## 自适应锐化

![略软画面的特写](images/sharpening-719x308.webp)

略软画面的特写。 **On** （开启）此处强度为 1。

| 设置 | 作用 |
| --- | --- |
| <a id="processing-adaptive-sharpen-enhance-edges-and-details"></a>**增强边缘与细节** | **开启**时使边缘和细节更清晰。强度过高会突出噪点和光晕。**关闭**时跳过锐化。 |
| <a id="processing-adaptive-sharpen-strength"></a>**强度** | 内置自适应锐化的强度。0 表示没有效果。 |

<a id="processing-deinterlacing"></a>

## 去隔行扫描

**算法**

![镜头平移时的文字和细树枝](images/deinterlacing-719x268.webp)

镜头平移时的文字和细树枝。选择 **Off** （关闭）时可见梳齿状边缘。 **Bwdif** 保持细树枝完整， **Yadif** 会使其出现断点。

**场序**

![示意图：小球向右移动](images/field-order-719x163.webp)

示意图：小球向右移动。 **场序** 错误时，它会不断跳回。

| 设置 | 作用 |
| --- | --- |
| <a id="processing-deinterlacing-algorithm"></a>**算法** | Bwdif 和 Yadif 将隔行场合成为完整的帧。旧电视录像在运动时出现梳齿状边缘，请试用 Bwdif。关闭时跳过此处理。 |
| <a id="processing-deinterlacing-field-order"></a>**场序** | 先显示哪一场。推荐**自动 (源标记)**：它读取片源的标记，并与画面核对。如果由画面决定，Ctrl+J 会显示 **(detected)**。**顶场优先**和**底场优先**强制指定顺序。只有在自动模式下运动仍来回抖动时才需要。 |

<a id="processing-dithering"></a>

## 抖动

抖动用细微的噪点掩盖输出时的舍入阶梯。它只改变最后一级输出（8 位时为 1/255），因此效果很小，主要在夜空等平滑的暗色渐变中可见。

![昏暗的夜空，此处已大幅提亮以便看清色阶](images/dithering-719x184.webp)

昏暗的夜空，此处已大幅提亮以便看清色阶。使用 **Blue Noise** （蓝噪声）后色阶消失。

| 设置 | 作用 |
| --- | --- |
| <a id="processing-dithering-algorithm"></a>**算法** | 选择掩盖舍入阶梯的方式。推荐**蓝噪声**。参见[该选哪种抖动？](#choosing-dithering) |
| <a id="processing-dithering-change-dither-for-every-frame"></a>**逐帧变换抖动** | **开启**时每帧更换图案。这能掩盖固定图案，但可能引起闪烁。**关闭**时图案保持固定。适用于蓝噪声、有序抖动和随机抖动。 |

<a id="choosing-dithering"></a>

### 该选哪种抖动？

**先使用蓝噪声。** 误差扩散属于个人喜好。如果想用，请选择 **Floyd-Steinberg**。

图片展示仅用 4 位显示并大幅放大的傍晚天空，左侧始终为 **Off** （关闭）。在 8 位或 10 位时差别要小得多。各种误差扩散算法看起来非常相似，因此无需逐一尝试。

| 算法 | 适用情况与效果 |
| --- | --- |
| **蓝噪声 (推荐)** | 首选。噪点非常细密均匀，肉眼几乎察觉不到。GPU 开销低。 |
| ![傍晚天空：Off 与 Blue Noise](images/dither-blue-noise-719x174.webp) | |
| **有序抖动** | 开销最低。规则的图案可能在渐变中显现为细网格。 |
| ![傍晚天空：Off 与 Ordered](images/dither-ordered-719x174.webp) | |
| **随机抖动** | 白噪声。比蓝噪声更粗、更明显。仅用于对比。 |
| ![傍晚天空：Off 与 Random](images/dither-random-719x174.webp) | |
| **关闭** | 不使用抖动。渐变可能出现阶梯，尤其在 8 位时。仅用于测试。 |
| ![傍晚天空：Off 与 Blue Noise](images/dither-off-719x174.webp) | |
| **误差扩散：Simple** | 开销最低的误差扩散，会出现细斜线。不推荐。 |
| ![傍晚天空：Off 与 Simple](images/dither-simple-719x174.webp) | |
| **误差扩散：False Floyd-Steinberg** | 简化版 Floyd-Steinberg，图案较粗、较明显。不推荐。 |
| ![傍晚天空：Off 与 False Floyd-Steinberg](images/dither-false-floyd-steinberg-719x174.webp) | |
| **误差扩散：Sierra Lite** | 几乎与 Floyd-Steinberg 相同，开销略低。适合性能较弱的 GPU。 |
| ![傍晚天空：Off 与 Sierra Lite](images/dither-sierra-lite-719x174.webp) | |
| **误差扩散：Floyd-Steinberg** | 最常用的误差扩散。每个舍入误差会传递给相邻像素。有些人觉得比蓝噪声略微清晰。开销稍高。 |
| ![傍晚天空：Off 与 Floyd-Steinberg](images/dither-floyd-steinberg-719x174.webp) | |
| **误差扩散：Atkinson** | 只传递 75 % 的误差，因此会略微改变暗部和高光的对比度。为图形而非视频设计。 |
| ![傍晚天空：Off 与 Atkinson](images/dither-atkinson-719x174.webp) | |
| **误差扩散：Jarvis-Judice-Ninke** | 使用较大的核。渐变略微更平滑，虫状纹理更少。开销约为 Floyd-Steinberg 的五倍。 |
| ![傍晚天空：Off 与 Jarvis-Judice-Ninke](images/dither-jarvis-judice-ninke-719x174.webp) | |
| **误差扩散：Stucki** | 使用较大的核。渐变略微更平滑，虫状纹理更少。开销约为 Floyd-Steinberg 的五倍。 |
| ![傍晚天空：Off 与 Stucki](images/dither-stucki-719x174.webp) | |
| **误差扩散：Burkes** | 介于 Floyd-Steinberg 与大核之间。没有明显优势。 |
| ![傍晚天空：Off 与 Burkes](images/dither-burkes-719x174.webp) | |
| **误差扩散：Sierra 2** | 介于 Floyd-Steinberg 与大核之间。没有明显优势。 |
| ![傍晚天空：Off 与 Sierra 2](images/dither-sierra-2-719x174.webp) | |
| **误差扩散：Sierra 3** | 使用较大的核。渐变略微更平滑，虫状纹理更少。开销约为 Floyd-Steinberg 的五倍。 |
| ![傍晚天空：Off 与 Sierra 3](images/dither-sierra-3-719x174.webp) | |

**快速测试：** 在暗色天空或淡出到黑的画面处暂停。靠近屏幕，在蓝噪声和 Floyd-Steinberg 之间切换。在正常观看距离下，大多数人看不出区别。

---

[← 常规](ZH-General.md) · [黑边与缩放 →](ZH-Black-Bars-and-Zoom.md)
