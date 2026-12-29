[English](Scaling.md) · [Deutsch](DE-Scaling.md) · **中文** · [Русский](RU-Scaling.md)

[首页](ZH-Home.md) · [使用菜单](ZH-Using-the-menu.md) · [来源](ZH-Sources.md)

用于画面尺寸、颜色边缘和运动的滤镜。

**本页内容**

- [如何选择滤镜：实用指南](#choosing-a-filter)
- [滤镜](#scaling-filters)
- [RTX 视频超分辨率](#scaling-rtx-video-super-resolution)
- [自定义：图像放大器](#scaling-custom-image-upscaler)
- [自定义：图像缩小器](#scaling-custom-image-downscaler)
- [自定义：平面放大器 (色度 / Alpha)](#scaling-custom-plane-upscaler-chroma-alpha)
- [自定义：平面缩小器 (色度 / Alpha)](#scaling-custom-plane-downscaler-chroma-alpha)
- [自定义：帧混合器](#scaling-custom-frame-mixer)

---

<a id="choosing-a-filter"></a>

## 如何选择滤镜：实用指南

**先使用 auto。** 如需更改，请根据视频的实际情况选择对应的选项。

<a id="filter-for-each-field"></a>

### 每个选项该用哪个滤镜？

| 选项 | 何时起作用 | 例子 | 推荐 | 显卡较弱时 |
| --- | --- | --- | --- | --- |
| **图像放大器** | 画面被放大 | 在 4K 电视上全屏播放 1080p 电影 | **ewa_lanczos**，更锐利：**ewa_lanczossharp** | **bicubic** 或 **bilinear** |
| **图像缩小器** | 画面被缩小 | 在 1080p 显示器上全屏播放 4K 电影 | **mitchell**（稳定）或 **lanczos**（更锐利） | **auto** |
| **平面放大器 (色度 / Alpha)** | 几乎每部电影，因为颜色以较低的分辨率存储 | 黑色背景上的红色文字 | **ewa_lanczos** | **bilinear** |
| **平面缩小器 (色度 / Alpha)** | 几乎从不 | 普通电影用不到 | **auto** | **auto** |
| **帧混合器** | 仅在使用平滑运动时 | 在 60 Hz 电视上播放 24 fps 电影 | **auto** 或 **oversample** | **auto** |

**auto** 也是不错的选择。放大时它使用 **lanczos**，缩小时使用 **hermite**，颜色使用与画面相同的滤镜。

### 查看当前是哪个选项在起作用

1. 以平时观看的尺寸播放视频，例如全屏。
2. 按 **Ctrl+J**，查看 **Processing** 部分。
3. **Image** 会显示 **Upscaler**（放大）、**Downscaler**（缩小）或 **native size**（原始尺寸）。**Chroma** 显示用于颜色的滤镜。

只有那里显示的选项会改变画面。显示 **native size** 时，图像放大器和图像缩小器都不起作用。显示 **skipped (done by shader)** 时，表示由着色器代为处理。

### 可以自己尝试的例子

在合适的位置暂停，切换滤镜，对比同一画面。

| 例子 | 选项 | 尝试 | 应该看到的效果 |
| --- | --- | --- | --- |
| 在 4K 电视上全屏播放 1080p 电影，在有头发的人脸处暂停。 | **图像放大器** | 先用 **bilinear**，再用 **ewa_lanczossharp** | bilinear 的头发和睫毛较软，ewa_lanczossharp 更清晰。 |
| 在 1080p 显示器上全屏播放 4K 电影，找一段缓慢扫过栅栏或屋瓦的镜头并保持播放。 | **图像缩小器** | 先用 **lanczos**，再用 **mitchell** | lanczos 更锐利，mitchell 更稳定。如果栅栏闪烁，就用 mitchell。 |
| 在 1080p 显示器上用小窗口播放 1080p 电影。 | **图像缩小器** | 缩小窗口并观察 Ctrl+J | 虽然文件“只有”1080p，仍会显示 Downscaler。关键是画面在屏幕上的大小。 |
| 在 4K 电视上全屏播放 4K 电影。 | **平面放大器 (色度 / Alpha)** | 先用 **bilinear**，再用 **ewa_lanczos** | 画面为原始尺寸，只有颜色被放大。请仔细看红色或蓝色文字的边缘，差别很小。 |

### 快速入门选择

| 情况 | 先对比 | 检查要点 |
| --- | --- | --- |
| 普通真人电影，1080p → 4K | 先用 **auto**（即 lanczos），再试 **ewa_lanczos** | 头发、衣物、人脸以及明亮物体周围的轮廓。 |
| GPU 仍有余力，希望放大后更清晰 | 对比 **ewa_lanczossharp** 与 **lanczos** | 是有用的细节变好了，还是仅仅增强了噪点和轮廓。 |
| GPU 性能较弱，或已启用高开销的处理 | **bilinear** 或 **bicubic** | 播放是否流畅，画面变软是否可以接受。 |
| 颗粒较多、压缩严重或已过度锐化的片源 | 对比 **bicubic** 与 **lanczos** | 更锐利的选择是否突出了颗粒、块状边缘或已有的光晕。缩放器不是降噪器。 |
| 4K → 1080p 缩小 | 对比 **mitchell** 与 **lanczos** | 观察运动中的屋瓦和栏杆。**跳过降采样抗锯齿**请保持**关闭**。 |
| 刻意像素化的作品或旧游戏录像 | **nearest** 或 **oversample** | 想要硬朗的像素块，还是边界略有混合的像素块。 |
| 对比普通 4:2:0 电影的色度质量 | 先用 **auto**，再试 **ewa_lanczos** | 彩色边缘以及细小的红蓝细节。**bilinear** 是有用的低开销对照。 |
| 在 NVIDIA RTX 显卡上播放旧 720p 文件 | 将[RTX 视频超分辨率](#scaling-rtx-video-super-resolution-rtx-video-super-resolution)设为**开启** | NVIDIA app 中也必须开启 Super Resolution。Ctrl+J 会显示 VSR 是否运行。 |
| 24 fps 电影在 60 Hz 显示器上平移时抖动 | 将[启用平滑运动](#scaling-filters-enable-smooth-motion)设为**开启** | 平移是否更均匀？重影是否让你在意？ |
| 平滑运动产生重影 | [帧混合器](#scaling-filters-frame-mixer)：对比 **oversample** 与 **auto** | 运动中的人脸和文字是否保持清晰？ |
| 白色字幕或片尾字幕周围有亮边 | 提高[全局抗振铃](#scaling-filters-global-anti-ringing) | 边缘是否变得太软？ |

<a id="approximate-gpu-cost"></a>

### 大致的 GPU 开销

| 滤镜 | 大致开销 | 说明 |
| --- | --- | --- |
| nearest、bilinear、box、oversample、hermite、bicubic、gaussian | 极低到低 | 播放吃力时，请对比这些滤镜。 |
| catmull_rom、mitchell、spline36、lanczos、spline64、lanczos4 | 中等 | 追求细节时，请对比这些滤镜。 |
| ewa_lanczos、ewa_lanczossharp | 高 | 请在较大的视频区域下检查渲染时间。 |
| ewa_lanczos4sharpest | 极高 | 此表中要求最高的滤镜。 |
| auto、none、custom | 取决于实际方法 | 开销由实际运行的滤镜决定。 |

窗口大小、帧率和着色器都会影响负载。请在相同场景和相同窗口大小下，用 **Ctrl+J** 对比渲染时间。[libplacebo 滤镜参考](https://libplacebo.org/options/#scaling)

### 各种空间滤镜的效果

展开某个滤镜即可查看其效果。

<details>
<summary>auto：由渲染器选择（所有选项）</summary>

不想调整滤镜时的良好起点。它不会分析每部影片，也不会判断你偏好哪种画面风格。

</details>

<details>
<summary>none：根据角色跳过或继承（所有选项）</summary>

这不是“最高保真”预设。对图像放大器，它只使用基础 GPU 采样；对图像缩小器，它继承放大器的滤镜；对平面角色，它继承对应的图像滤镜。

</details>

<details>
<summary>custom：构建自己的滤镜（所有选项）</summary>

custom 是一种编辑模式，并不意味着算法更好。请从熟悉的预设开始，每次更改一个受支持的参数。请通过[自定义滤镜](#scaling-custom-image-upscaler)中的**启用自定义设置**开启它，而不是在滤镜列表中选择。

</details>

<details>
<summary>nearest：保留硬朗的像素块（用于放大）</summary>

每个输出位置直接取附近的源像素，而不是平滑地重建照片般的表面。**适用于：** 刻意像素化的图形。

</details>

<details>
<summary>bilinear：开销低、平滑，细节较软（用于放大和缩小）</summary>

当处理开销比清晰重建更重要时的简单选择。**例如：** 在笔记本窗口中放大 720p 视频，并与 lanczos 对比小字。

</details>

<details>
<summary>oversample：面向像素的折中方案（用于放大）</summary>

用于空间缩放时，它基本保留 nearest 的像素网格特征，并在网格不对齐时混合边界。**例如：** 将像素画放大到并非整数倍的窗口大小。

</details>

<details>
<summary>bicubic：平滑且开销较低的对照（用于放大和缩小）</summary>

适用于更激进的重建显得太生硬的情况。具体的三次预设很重要；“bicubic”并不表示所有三次算法的观感都相同。

</details>

<details>
<summary>gaussian：刻意平滑（用于放大和缩小）</summary>

适合想尝试更柔和的重建、而不是追求边缘锐度的情况。**例如：** 在压缩较差的片源上对比 gaussian 与 lanczos。

</details>

<details>
<summary>catmull_rom：清晰的三次滤镜（用于放大和缩小）</summary>

当较平滑的三次滤镜显得沉闷时值得对比，但请检查高对比度的轮廓。**例如：** 查看白色招牌上的黑字。

</details>

<details>
<summary>lanczos：适合细节丰富画面的基准（用于放大和缩小）</summary>

对照片类内容，是手动对比的实用首选。**例如：** 将包含头发、砖墙和明亮窗户的 1080p 场景放大到 4K 视频区域。

</details>

<details>
<summary>spline36、spline64：lanczos 之外的锐利选择（用于放大和缩小）</summary>

两者都可用于放大和缩小。spline36 使用 3 抽头；spline64 使用 4 抽头，更锐利，也更慢。**例如：** 在头发和细线上对比 spline36 与 lanczos，并留意光晕。

</details>

<details>
<summary>lanczos4：4 抽头的 lanczos（用于放大和缩小）</summary>

比 lanczos（3 抽头）参考更多像素。细节可能更锐利，但边缘的光晕也可能更多，GPU 开销更高。**例如：** 在深色背景的白色文字上对比两者。

</details>

<details>
<summary>ewa_lanczos：开销更高的二维重建（用于放大和颜色）</summary>

GPU 有余力时，可用于放大或颜色平面重建。**例如：** 在缓慢移动的斜屋顶和彩色斜线上与 lanczos 对比。

</details>

<details>
<summary>ewa_lanczossharp：更清晰的 EWA（用于放大和颜色）</summary>

如果觉得普通 EWA 偏软，请试试它。**例如：** 将干净的 1080p 真人镜头放大到 4K，查看头发和细密的衣料。

</details>

<details>
<summary>ewa_lanczos4sharpest：需要仔细评估的激进选择（用于放大和颜色）</summary>

此预设在 libplacebo 中包含抗振铃，但名称并不保证画面最忠实。**例如：** 分别在干净细腻和颗粒较多的片源上与 ewa_lanczossharp 对比。

</details>

<details>
<summary>box：简单的缩小对照（用于缩小）</summary>

缩小画面时可作为低复杂度的对照。**例如：** 将带有细栏杆的 4K 场景缩小到 1080p，然后对比 box 与 mitchell。

</details>

<details>
<summary>hermite：快速的缩小基准（用于缩小）</summary>

缩小画面并希望保持低开销时很有用。**例如：** 在较小的窗口中播放 4K 视频，然后在细斜线上对比 hermite 与 mitchell。

</details>

<details>
<summary>mitchell：均衡的缩小滤镜（用于缩小）</summary>

如果希望 4K → 1080p 时在清晰度和可见的缩放瑕疵之间折中，它通常是不错的起点。**例如：** 在镜头平移时，用格子外套与 lanczos 对比。

</details>

### 帧混合器：单独的选择

平滑运动会混合相邻的帧。它可以使镜头平移更平滑，也可能产生重影。

| 选项 | 何时对比 | 例子 / 取舍 |
| --- | --- | --- |
| **auto** | 希望由渲染器选择时间滤镜。 | 尝试其他选项前先从这里开始。 |
| **none** | 刻意要显示最接近的源帧，而不是混合帧。 | 在 60 Hz 屏幕上对比 24 fps 的平移：节奏抖动可能更明显，但不会出现混合产生的轮廓。 |
| **custom** | 有意设计自己的时间滤镜。 | 仅用于高级对比；空间预设和时间范围不能互换。 |
| **oversample** | 手动对比平滑运动时的首选。 | 24 fps → 60 Hz 时，观察缓慢平移的过渡瞬间，看节奏是否更平滑、边缘是否有混合。 |
| **hermite** | 想对比另一种加权过渡。 | 观察移动的人脸或招牌；如果混合的轮廓令人分心，就不要使用。 |
| **linear** | 想对比简单直接的相邻帧混合。 | 观察移动的手：过渡更平滑，但重影也可能更明显。 |
| **cubic** | 想评估范围更广的时间混合。 | 在运动平滑度与柔化、轮廓重叠之间权衡；混合越多并不一定越好。 |

**钳制 Mitchell** 显示为 **mitchell_clamp**。[过采样阈值](#scaling-filters-oversample-threshold)控制何时优先显示完整的一帧。[预呈现帧数](#scaling-filters-present-in-advance)调整提前排队的帧数。

<a id="kernel-window-choices"></a>

### 核函数与窗函数的选择（自定义滤镜）

除非要构建自己的滤镜，否则请**保持自动**。自动会沿用起始滤镜的核函数和窗函数。

| 核函数 | 特点 |
| --- | --- |
| **box、triangle** | 简单平均。柔和，没有振铃。主要用于缩小。 |
| **hermite、bicubic、mitchell、robidoux** | 平滑的三次曲线。振铃很少，略微偏软。适合缩小。 |
| **catmull_rom、robidouxsharp、bcspline** | 较锐利的三次曲线。清晰度居中偏高。 |
| **spline16、spline36、spline64** | 锐利，振铃适中。数字越大，采样越多：更锐利，也更慢。spline36 是常用的放大选择。 |
| **sinc** | Lanczos 的基础。非常锐利，但没有窗函数时振铃很强。请配合窗函数使用。 |
| **jinc** | sinc 的圆形版本，也是 ewa_lanczos 的基础。请开启**极坐标 (EWA)** 并配合窗函数使用。 |
| **sphinx** | 另一种圆形核函数，与 jinc 类似。用于实验。 |
| **gaussian** | 非常柔和，没有振铃。 |
| **quadratic** | 柔和且开销低，介于 box 与 gaussian 之间。 |
| **cubic** | 通用三次曲线，其形状由核函数参数决定。 |
| **oversample** | 保留硬朗的像素，仅在边界处混合。适合像素画。 |
| **cosine、hann、hamming、welch、kaiser、blackman、bohman** | 经典的窗函数。作为核函数仅用于实验；通常在**窗函数**中选择。 |

| 窗函数 | 特点 |
| --- | --- |
| **none** | 不使用窗函数。核函数保持原样，sinc 和 jinc 会产生更多振铃。 |
| **sinc、jinc** | lanczos 和 ewa_lanczos 所用的窗函数。 |
| **hann、hamming** | 均衡的衰减。 |
| **blackman、kaiser、bohman** | 振铃更少，略微偏软。 |
| **welch、cosine** | 更锐利，振铃更多。 |

### 五分钟对比法

1. 使用同一个细节丰富且带有镜头平移的场景。对比时请关闭额外的锐化和 RTX VSR。
2. 在相同的窗口大小下，对比 **auto** 与合适的滤镜。
3. 检查闪烁、光晕和播放流畅度。用 **Ctrl+J** 查看渲染时间。

---

**custom** 可用来调整起始滤镜。**none** 可用于受支持的主要滤镜，也可作为窗函数选项。

<a id="scaling-filters"></a>

## 滤镜

| 设置 | 作用 |
| --- | --- |
| <a id="scaling-filters-image-upscaler"></a>**图像放大器** | 选择放大可见视频画面时使用的滤镜。它根据原始像素网格估算输出像素，不会改变文件本身的分辨率。 **推荐：** **ewa_lanczos**，显卡较弱时用 **bicubic**。 [例子](#filter-for-each-field) |
| <a id="scaling-filters-image-downscaler"></a>**图像缩小器** | 选择缩小可见画面时使用的滤镜。良好的缩小会去除较小输出网格无法表现的细节，避免其变成闪烁的图案。 **推荐：** **mitchell**，想要更锐利的画面则用 **lanczos**。 [例子](#filter-for-each-field) |
| <a id="scaling-filters-plane-upscaler-chroma-alpha"></a>**平面放大器 (色度 / Alpha)** | 选择如何重建分辨率较低的色度或 Alpha 平面。许多视频的亮度为全分辨率，颜色则为较低的分辨率，例如 4:2:0。 **推荐：** **ewa_lanczos**，显卡较弱时用 **bilinear**。 [例子](#filter-for-each-field) |
| <a id="scaling-filters-plane-downscaler-chroma-alpha"></a>**平面缩小器 (色度 / Alpha)** | 选择需要降低色度或 Alpha 平面分辨率时使用的滤镜。它与缩小整个画面不同，效果是否可见取决于片源、输出的平面布局和处理方式。 **推荐：** **auto**。普通电影几乎用不到此选项。 [例子](#filter-for-each-field) |
| <a id="scaling-filters-frame-mixer"></a>**帧混合器** | 选择平滑运动的时间滤镜。它在时间上混合已有的源画面，不会生成运动补偿帧或 AI 中间帧。 |
| <a id="scaling-filters-global-anti-ringing"></a>**全局抗振铃** | 减少重建滤镜引起的过冲。过冲可能表现为暗边旁的亮轮廓，或亮边旁的暗轮廓。 |
| <a id="scaling-filters-enable-smooth-motion"></a>**启用平滑运动** | **开启**时混合相邻的帧，以减少帧率不匹配引起的抖动。运动边缘可能出现重影。**关闭**时显示未混合的帧。 |
| <a id="scaling-filters-skip-downscale-anti-aliasing"></a>**跳过降采样抗锯齿** | **关闭（默认）** 时，缩小画面会保持抗锯齿。**开启**时跳过抗锯齿以节省 GPU 时间，细线和图案可能闪烁或出现锯齿。 |
| <a id="scaling-filters-preserve-frame-mixer-cache"></a>**保留帧混合器缓存** | **关闭（默认）** 时，改变大小或设置后会重新计算混合帧。**开启**时短暂沿用旧帧，调整窗口大小时可能更流畅，但清晰度会短暂下降。 |
| <a id="scaling-filters-present-in-advance"></a>**预呈现帧数** | 提前多少次显示器刷新将画面交给显示器。推荐**自动**：从较低的值开始，仅在画面迟到后增加。**1 次刷新**延迟最低，但每次渲染峰值都可能丢帧。**2–4 次刷新**能吸收更大的峰值，例如使用高开销着色器时，但会增加延迟。 |
| <a id="scaling-filters-oversample-threshold"></a>**过采样阈值** | 当第二个源画面在一次刷新中只占很小比例时，避免将其混入。0 表示保留所有部分；数值越大，重影越少，但混合的准确度也越低。 |

<a id="scaling-rtx-video-super-resolution"></a>

## RTX 视频超分辨率

| 设置 | 作用 |
| --- | --- |
| <a id="scaling-rtx-video-super-resolution-rtx-video-super-resolution"></a>**RTX 视频超分辨率** | **开启**时，放大视频会请求 NVIDIA 驱动进行 AI 放大。NVIDIA app 中也必须启用 Super Resolution。**关闭**时使用普通的缩放滤镜。 |

<a id="scaling-custom-image-upscaler"></a>

## 自定义：图像放大器

| 设置 | 作用 |
| --- | --- |
| <a id="scaling-custom-image-upscaler-enable-custom-settings"></a>**启用自定义设置** | **开启**时可以调整所选的起始滤镜。**关闭**时恢复使用起始滤镜本身。 |
| <a id="scaling-custom-image-upscaler-starting-filter"></a>**起始滤镜** | 选择一个预设，自定义滤镜会继承其属性，直到你更改它们。它是基础配置，不是在自定义滤镜之前额外添加的一次处理。 |
| <a id="scaling-custom-image-upscaler-kernel"></a>**核函数** | 选择为采样分配权重的重建函数。自动会继承起始预设。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-image-upscaler-window"></a>**窗函数** | 选择应用于重建核函数的加权包络。窗函数可使核函数外侧的采样逐渐衰减，从而改变锐度和振铃。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-image-upscaler-radius"></a>**半径** | 设定可调核函数的范围：离目标位置多远的采样仍参与计算。范围越大，可保留或重建的细节会不同，但采样开销更高，振铃也可能增加。 |
| <a id="scaling-custom-image-upscaler-clamp"></a>**钳制** | 减少负权重的作用。负权重有助于某些锐利的滤镜重建边缘，但也可能产生过冲。 |
| <a id="scaling-custom-image-upscaler-blur"></a>**模糊** | 缩放滤镜的宽度。小于 1 通常更窄、更清晰；大于 1 更宽、更柔和。 |
| <a id="scaling-custom-image-upscaler-taper"></a>**锥形衰减** | 调整核函数中心的平坦区域。它改变最内侧采样相对于外侧部分的权重。 |
| <a id="scaling-custom-image-upscaler-anti-ringing"></a>**抗振铃** | 单独设定此自定义滤镜的抗振铃强度。非零值使用该强度；0 表示沿用全局抗振铃。 |
| <a id="scaling-custom-image-upscaler-kernel-parameter-1"></a>**核函数参数 1** | 所选核函数的第一个可调参数。其含义取决于核函数，因此不是通用的锐度百分比。 |
| <a id="scaling-custom-image-upscaler-kernel-parameter-2"></a>**核函数参数 2** | 所选核函数的第二个可调参数（如果有）。它与参数 1 共同决定函数的形状。 |
| <a id="scaling-custom-image-upscaler-window-parameter-1"></a>**窗函数参数 1** | 所选窗函数的第一个可调参数。其含义取决于该函数，可能改变外侧权重衰减的快慢。 |
| <a id="scaling-custom-image-upscaler-window-parameter-2"></a>**窗函数参数 2** | 仅当所选窗函数确实提供第二个可调参数时才可用。它与两个核函数参数无关。 |
| <a id="scaling-custom-image-upscaler-polar-ewa"></a>**极坐标 (EWA)** | **开启**时，同时在两个方向上对附近像素加权 (EWA)。**关闭**时，水平和垂直方向分别滤波。**继承起始滤镜**使用预设的方式。 |

<a id="scaling-custom-image-downscaler"></a>

## 自定义：图像缩小器

| 设置 | 作用 |
| --- | --- |
| <a id="scaling-custom-image-downscaler-enable-custom-settings"></a>**启用自定义设置** | **开启**时可以调整所选的起始滤镜。**关闭**时恢复使用起始滤镜本身。 |
| <a id="scaling-custom-image-downscaler-starting-filter"></a>**起始滤镜** | 选择一个预设，自定义滤镜会继承其属性，直到你更改它们。它是基础配置，不是在自定义滤镜之前额外添加的一次处理。 |
| <a id="scaling-custom-image-downscaler-kernel"></a>**核函数** | 选择为采样分配权重的重建函数。自动会继承起始预设。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-image-downscaler-window"></a>**窗函数** | 选择应用于重建核函数的加权包络。窗函数可使核函数外侧的采样逐渐衰减，从而改变锐度和振铃。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-image-downscaler-radius"></a>**半径** | 设定可调核函数的范围：离目标位置多远的采样仍参与计算。范围越大，可保留或重建的细节会不同，但采样开销更高，振铃也可能增加。 |
| <a id="scaling-custom-image-downscaler-clamp"></a>**钳制** | 减少负权重的作用。负权重有助于某些锐利的滤镜重建边缘，但也可能产生过冲。 |
| <a id="scaling-custom-image-downscaler-blur"></a>**模糊** | 缩放滤镜的宽度。小于 1 通常更窄、更清晰；大于 1 更宽、更柔和。 |
| <a id="scaling-custom-image-downscaler-taper"></a>**锥形衰减** | 调整核函数中心的平坦区域。它改变最内侧采样相对于外侧部分的权重。 |
| <a id="scaling-custom-image-downscaler-anti-ringing"></a>**抗振铃** | 单独设定此自定义滤镜的抗振铃强度。非零值使用该强度；0 表示沿用全局抗振铃。 |
| <a id="scaling-custom-image-downscaler-kernel-parameter-1"></a>**核函数参数 1** | 所选核函数的第一个可调参数。其含义取决于核函数，因此不是通用的锐度百分比。 |
| <a id="scaling-custom-image-downscaler-kernel-parameter-2"></a>**核函数参数 2** | 所选核函数的第二个可调参数（如果有）。它与参数 1 共同决定函数的形状。 |
| <a id="scaling-custom-image-downscaler-window-parameter-1"></a>**窗函数参数 1** | 所选窗函数的第一个可调参数。其含义取决于该函数，可能改变外侧权重衰减的快慢。 |
| <a id="scaling-custom-image-downscaler-window-parameter-2"></a>**窗函数参数 2** | 仅当所选窗函数确实提供第二个可调参数时才可用。它与两个核函数参数无关。 |
| <a id="scaling-custom-image-downscaler-polar-ewa"></a>**极坐标 (EWA)** | **开启**时，同时在两个方向上对附近像素加权 (EWA)。**关闭**时，水平和垂直方向分别滤波。**继承起始滤镜**使用预设的方式。 |

<a id="scaling-custom-plane-upscaler-chroma-alpha"></a>

## 自定义：平面放大器 (色度 / Alpha)

| 设置 | 作用 |
| --- | --- |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-enable-custom-settings"></a>**启用自定义设置** | **开启**时可以调整所选的起始滤镜。**关闭**时恢复使用起始滤镜本身。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-starting-filter"></a>**起始滤镜** | 选择一个预设，自定义滤镜会继承其属性，直到你更改它们。它是基础配置，不是在自定义滤镜之前额外添加的一次处理。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-kernel"></a>**核函数** | 选择为采样分配权重的重建函数。自动会继承起始预设。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-window"></a>**窗函数** | 选择应用于重建核函数的加权包络。窗函数可使核函数外侧的采样逐渐衰减，从而改变锐度和振铃。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-radius"></a>**半径** | 设定可调核函数的范围：离目标位置多远的采样仍参与计算。范围越大，可保留或重建的细节会不同，但采样开销更高，振铃也可能增加。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-clamp"></a>**钳制** | 减少负权重的作用。负权重有助于某些锐利的滤镜重建边缘，但也可能产生过冲。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-blur"></a>**模糊** | 缩放滤镜的宽度。小于 1 通常更窄、更清晰；大于 1 更宽、更柔和。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-taper"></a>**锥形衰减** | 调整核函数中心的平坦区域。它改变最内侧采样相对于外侧部分的权重。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-anti-ringing"></a>**抗振铃** | 单独设定此自定义滤镜的抗振铃强度。非零值使用该强度；0 表示沿用全局抗振铃。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-kernel-parameter-1"></a>**核函数参数 1** | 所选核函数的第一个可调参数。其含义取决于核函数，因此不是通用的锐度百分比。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-kernel-parameter-2"></a>**核函数参数 2** | 所选核函数的第二个可调参数（如果有）。它与参数 1 共同决定函数的形状。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-window-parameter-1"></a>**窗函数参数 1** | 所选窗函数的第一个可调参数。其含义取决于该函数，可能改变外侧权重衰减的快慢。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-window-parameter-2"></a>**窗函数参数 2** | 仅当所选窗函数确实提供第二个可调参数时才可用。它与两个核函数参数无关。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-polar-ewa"></a>**极坐标 (EWA)** | **开启**时，同时在两个方向上对附近像素加权 (EWA)。**关闭**时，水平和垂直方向分别滤波。**继承起始滤镜**使用预设的方式。 |

<a id="scaling-custom-plane-downscaler-chroma-alpha"></a>

## 自定义：平面缩小器 (色度 / Alpha)

| 设置 | 作用 |
| --- | --- |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-enable-custom-settings"></a>**启用自定义设置** | **开启**时可以调整所选的起始滤镜。**关闭**时恢复使用起始滤镜本身。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-starting-filter"></a>**起始滤镜** | 选择一个预设，自定义滤镜会继承其属性，直到你更改它们。它是基础配置，不是在自定义滤镜之前额外添加的一次处理。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-kernel"></a>**核函数** | 选择为采样分配权重的重建函数。自动会继承起始预设。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-window"></a>**窗函数** | 选择应用于重建核函数的加权包络。窗函数可使核函数外侧的采样逐渐衰减，从而改变锐度和振铃。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-radius"></a>**半径** | 设定可调核函数的范围：离目标位置多远的采样仍参与计算。范围越大，可保留或重建的细节会不同，但采样开销更高，振铃也可能增加。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-clamp"></a>**钳制** | 减少负权重的作用。负权重有助于某些锐利的滤镜重建边缘，但也可能产生过冲。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-blur"></a>**模糊** | 缩放滤镜的宽度。小于 1 通常更窄、更清晰；大于 1 更宽、更柔和。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-taper"></a>**锥形衰减** | 调整核函数中心的平坦区域。它改变最内侧采样相对于外侧部分的权重。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-anti-ringing"></a>**抗振铃** | 单独设定此自定义滤镜的抗振铃强度。非零值使用该强度；0 表示沿用全局抗振铃。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-kernel-parameter-1"></a>**核函数参数 1** | 所选核函数的第一个可调参数。其含义取决于核函数，因此不是通用的锐度百分比。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-kernel-parameter-2"></a>**核函数参数 2** | 所选核函数的第二个可调参数（如果有）。它与参数 1 共同决定函数的形状。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-window-parameter-1"></a>**窗函数参数 1** | 所选窗函数的第一个可调参数。其含义取决于该函数，可能改变外侧权重衰减的快慢。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-window-parameter-2"></a>**窗函数参数 2** | 仅当所选窗函数确实提供第二个可调参数时才可用。它与两个核函数参数无关。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-polar-ewa"></a>**极坐标 (EWA)** | **开启**时，同时在两个方向上对附近像素加权 (EWA)。**关闭**时，水平和垂直方向分别滤波。**继承起始滤镜**使用预设的方式。 |

<a id="scaling-custom-frame-mixer"></a>

## 自定义：帧混合器

| 设置 | 作用 |
| --- | --- |
| <a id="scaling-custom-frame-mixer-enable-custom-settings"></a>**启用自定义设置** | **开启**时可以调整所选的起始滤镜。**关闭**时恢复使用起始滤镜本身。 |
| <a id="scaling-custom-frame-mixer-starting-filter"></a>**起始滤镜** | 选择自定义帧混合器设置所依据的时间预设。下方的参数会覆盖该预设中兼容的部分。 |
| <a id="scaling-custom-frame-mixer-kernel"></a>**核函数** | 选择为采样分配权重的重建函数。自动会继承起始预设。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-frame-mixer-window"></a>**窗函数** | 选择应用于重建核函数的加权包络。窗函数可使核函数外侧的采样逐渐衰减，从而改变锐度和振铃。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-frame-mixer-radius"></a>**半径** | 设定可调核函数的范围：离目标位置多远的采样仍参与计算。范围越大，可保留或重建的细节会不同，但采样开销更高，振铃也可能增加。 |
| <a id="scaling-custom-frame-mixer-clamp"></a>**钳制** | 减少负权重的作用。负权重有助于某些锐利的滤镜重建边缘，但也可能产生过冲。 |
| <a id="scaling-custom-frame-mixer-blur"></a>**模糊** | 缩放滤镜的宽度。小于 1 通常更窄、更清晰；大于 1 更宽、更柔和。 |
| <a id="scaling-custom-frame-mixer-taper"></a>**锥形衰减** | 调整核函数中心的平坦区域。它改变最内侧采样相对于外侧部分的权重。 |
| <a id="scaling-custom-frame-mixer-anti-ringing"></a>**抗振铃** | 单独设定此自定义滤镜的抗振铃强度。非零值使用该强度；0 表示沿用全局抗振铃。 |
| <a id="scaling-custom-frame-mixer-kernel-parameter-1"></a>**核函数参数 1** | 所选核函数的第一个可调参数。其含义取决于核函数，因此不是通用的锐度百分比。 |
| <a id="scaling-custom-frame-mixer-kernel-parameter-2"></a>**核函数参数 2** | 所选核函数的第二个可调参数（如果有）。它与参数 1 共同决定函数的形状。 |
| <a id="scaling-custom-frame-mixer-window-parameter-1"></a>**窗函数参数 1** | 所选窗函数的第一个可调参数。其含义取决于该函数，可能改变外侧权重衰减的快慢。 |
| <a id="scaling-custom-frame-mixer-window-parameter-2"></a>**窗函数参数 2** | 仅当所选窗函数确实提供第二个可调参数时才可用。它与两个核函数参数无关。 |
| <a id="scaling-custom-frame-mixer-polar-ewa"></a>**极坐标 (EWA)** | 此选项对帧混合器不可用。帧混合器始终是一维的，在时间上混合帧。 |

---

[← 处理](ZH-Processing.md) · [黑边与缩放 →](ZH-Black-Bars-and-Zoom.md)
