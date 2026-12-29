[English](Scaling.md) · [Deutsch](DE-Scaling.md) · **中文** · [Русский](RU-Scaling.md)

[首页](ZH-Home.md) · [使用菜单](ZH-Using-the-menu.md) · [来源](ZH-Sources.md)

用于画面尺寸、颜色边缘和运动的滤镜。

**本页内容**

- [什么情况用什么？](#scaling-filters)
- [RTX 视频超分辨率](#scaling-rtx-video-super-resolution)
- [图像放大器（画面变大）](#scaling-filters-image-upscaler)
- [图像缩小器（画面变小）](#scaling-filters-image-downscaler)
- [在线性光中缩小](#scaling-filters-downscale-in-linear-light)
- [平面放大器（放大颜色）](#scaling-filters-plane-upscaler-chroma-alpha)
- [平面缩小器（缩小颜色）](#scaling-filters-plane-downscaler-chroma-alpha)
- [全局抗振铃](#scaling-filters-global-anti-ringing)
- [启用平滑运动](#scaling-filters-enable-smooth-motion)
- [帧混合器（运动）](#scaling-filters-frame-mixer)
- [预呈现帧数](#scaling-filters-present-in-advance)
- [过采样阈值](#scaling-filters-oversample-threshold)
- [跳过降采样抗锯齿](#scaling-filters-skip-downscale-anti-aliasing)
- [保留帧混合器缓存](#scaling-filters-preserve-frame-mixer-cache)
- [自定义滤镜（高级用户）](#custom-filters)

---

<a id="choosing-a-filter"></a>
<a id="filter-for-each-field"></a>
<a id="scaling-filters"></a>

## 什么情况用什么？

| 观看内容 | 发生了什么 | 使用 |
| --- | --- | --- |
| 在 4K 电视上看 1080p 电影 | 画面被放大：[图像放大器](#scaling-filters-image-upscaler) | **ewa_lanczos** |
| 在 1080p 显示器上看 4K 电影 | 画面被缩小：[图像缩小器](#scaling-filters-image-downscaler) | **mitchell** |
| 几乎所有电影 | 颜色被放大：[平面放大器](#scaling-filters-plane-upscaler-chroma-alpha) | **ewa_lanczos** |
| 镜头平移时抖动的电影 | 帧被混合：[帧混合器](#scaling-filters-frame-mixer) | 平滑运动 **开启**，**oversample** |

不确定？播放时按 **Ctrl+J**，**Image** 一行会显示 **Upscaler**（放大）或 **Downscaler**（缩小）。显示 **native size** 时，两者都不需要。

下面的设置与菜单中的顺序相同。

**视频尺寸比较**

![视频尺寸比较](images/resolutions-719x282.webp)

视频尺寸比较。4K 屏幕的像素是全高清视频的四倍。

**放大还是缩小？**

![由哪个滤镜工作](images/scale-factors-719x210.webp)

由哪个滤镜工作。向右的蓝色：画面放大。向左的橙色：画面缩小。

**锐度与边缘光晕**

![滤镜比较，在硬边缘上测量，未使用抗振铃](images/filter-map-719x325.webp)

滤镜比较，在硬边缘上测量，未使用抗振铃。越靠右越锐利，越靠上边缘光晕越强。

<a id="scaling-rtx-video-super-resolution-rtx-video-super-resolution"></a>
<a id="scaling-rtx-video-super-resolution"></a>

## RTX 视频超分辨率

**开启**时，放大视频会请求 NVIDIA 驱动进行 AI 放大，NVIDIA app 中也须启用 Super Resolution。**关闭**时使用普通缩放滤镜。

<a id="scaling-filters-image-upscaler"></a>

## 图像放大器（画面变大）

**设置：** 图像放大器。仅在画面**变大**时起作用，例如在 4K 电视上全屏播放 1080p 电影。

**使用 ewa_lanczos。** 显卡较弱时使用 **lanczos** ，很弱时使用 **bilinear** 。

图片展示放大两倍的树枝和文字，右侧为对应的滤镜。 **nearest** 和 **oversample** 使用像素画。

| 滤镜 | 看到的效果 | 例如适合 | GPU 负载 |
| --- | --- | --- | --- |
| **ewa_lanczos**（推荐） | 一根根头发和睫毛都很清晰，倾斜的屋檐或电线平滑，没有小台阶。 | 在 4K 电视上看 1080p 蓝光或 Netflix 剧集 | 高 |
| ![ewa_lanczos 对比](images/up-ewa-lanczos-719x174.webp) | | | |
| **ewa_lanczossharp** | 胡须、针织衫和毛孔比 ewa_lanczos 更突出，但胶片颗粒和压缩色块也更明显。 | 觉得画面略软的干净 1080p 蓝光 | 高 |
| ![ewa_lanczossharp 对比](images/up-ewa-lanczossharp-719x174.webp) | | | |
| **ewa_lanczos4sharpest** | 小字和细发达到最清晰。明亮天空前的深色树枝可能出现细细的亮边。 | 在大尺寸 4K 电视上近距离看高质量 1080p 视频，且显卡性能强 | 很高 |
| ![ewa_lanczos4sharpest 对比](images/up-ewa-lanczos4sharpest-719x174.webp) | | | |
| **lanczos**（即 **auto** ） | 与 ewa_lanczos 差不多清晰。斜线略显粗糙，白色文字周围可能有淡淡的阴影。 | 用 ewa_lanczos 会卡顿时，在笔记本或较旧显卡上看 1080p 电影 | 中 |
| ![lanczos 对比](images/up-lanczos-719x174.webp) | | | |
| **spline36** | 只有暂停并仔细看头发或草地等处，才能看出与 lanczos 的差别。 | 试试是否比 lanczos 更合意，否则可以跳过 | 中 |
| ![spline36 对比](images/up-spline36-719x174.webp) | | | |
| **spline64** | 只有暂停并仔细看头发或草地等处，才能看出与 lanczos 的差别。 | 试试是否比 lanczos 更合意，否则可以跳过 | 中 |
| ![spline64 对比](images/up-spline64-719x174.webp) | | | |
| **lanczos4** | 只有暂停并仔细看头发或草地等处，才能看出与 lanczos 的差别。 | 试试是否比 lanczos 更合意，否则可以跳过 | 中 |
| ![lanczos4 对比](images/up-lanczos4-719x174.webp) | | | |
| **catmull_rom** | 人脸和衣物自然，细发比 lanczos 稍欠锐利。 | 觉得 lanczos 太硬时的 720p 剧集 | 中 |
| ![catmull_rom 对比](images/up-catmull-rom-719x174.webp) | | | |
| **bicubic** | 所有滤镜中最软的。头发和文字比 **bilinear** 更模糊，颗粒和色块则明显减弱。 | 噪点或色块很多的老视频，且噪点比模糊更让人在意时 | 低 |
| ![bicubic 对比](images/up-bicubic-719x174.webp) | | | |
| **bilinear** | 头发和路牌等小字略显柔和。 | 其他滤镜都卡顿的旧办公笔记本 | 很低 |
| ![bilinear 对比](images/up-bilinear-719x174.webp) | | | |
| **gaussian** | 整个画面像隔着薄雾。色块几乎消失，但细节也消失了。 | 色块很多的老旧网络视频，且色块比模糊更让人在意时 | 低 |
| ![gaussian 对比](images/up-gaussian-719x174.webp) | | | |
| **nearest** | 每个像素都变成可见的方块，圆形边缘像楼梯一样。 | Game Boy 或超级任天堂游戏的录像。不适合电影 | 很低 |
| ![nearest 对比](images/up-nearest-715x183.webp) | | | |
| **oversample** | 与 nearest 类似，但即使画面与屏幕不成整数倍，所有方块看起来也一样大。 | 用 nearest 全屏播放复古游戏录像时，有些像素显得更宽的情况 | 很低 |
| ![oversample 对比](images/up-oversample-715x183.webp) | | | |

**none** 表示不使用滤镜，由显卡简单缩放。 **custom** 是您自己的滤镜，见[下文](#custom-filters)。

<a id="scaling-filters-image-downscaler"></a>

## 图像缩小器（画面变小）

**设置：** 图像缩小器。仅在画面**变小**时起作用，例如在 1080p 显示器上看 4K，或在小窗口中看电影。

**使用 mitchell。** 想要更锐利则使用 **lanczos** 。

图片展示从 4K 缩小的树枝和文字，右侧为对应的滤镜。

| 滤镜 | 看到的效果 | 例如适合 | GPU 负载 |
| --- | --- | --- | --- |
| **mitchell**（推荐） | 镜头移动时，栅栏、条纹衬衫或屋瓦保持稳定，人脸自然。 | 在 1080p 或 1440p 显示器上看 4K 电影 | 中 |
| ![mitchell 对比](images/down-mitchell-719x174.webp) | | | |
| **lanczos** | 文字和头发比 mitchell 更锐利，但镜头移动时栅栏或条纹衬衫可能闪烁。 | 人脸特写较多的 4K 电影或谈话节目 | 中 |
| ![lanczos 对比](images/down-lanczos-719x174.webp) | | | |
| **catmull_rom** | 头发比 mitchell 更锐利，栅栏比 lanczos 更稳定。 | 觉得 mitchell 太软、lanczos 太躁动时的 4K 电影 | 中 |
| ![catmull_rom 对比](images/down-catmull-rom-719x174.webp) | | | |
| **spline36** | 不暂停几乎看不出与 lanczos 的差别。 | 试试是否比 lanczos 更合意，否则可以跳过 | 中 |
| ![spline36 对比](images/down-spline36-719x174.webp) | | | |
| **spline64** | 不暂停几乎看不出与 lanczos 的差别。 | 试试是否比 lanczos 更合意，否则可以跳过 | 中 |
| ![spline64 对比](images/down-spline64-719x174.webp) | | | |
| **lanczos4** | 不暂停几乎看不出与 lanczos 的差别。 | 试试是否比 lanczos 更合意，否则可以跳过 | 中 |
| ![lanczos4 对比](images/down-lanczos4-719x174.webp) | | | |
| **hermite**（即 **auto** ） | 与 mitchell 非常相似：稳定，文字周围没有亮边。 | 在笔记本上看 4K 电影。无需设置，auto 已经使用它 | 低 |
| ![hermite 对比](images/down-hermite-719x174.webp) | | | |
| **bicubic** | 细发和小字变得模糊，但几乎没有闪烁。两者中 **bicubic** 更软。 | 工作时在小窗口中播放 4K 视频，或较弱的笔记本 | 低 |
| ![bicubic 对比](images/down-bicubic-719x174.webp) | | | |
| **bilinear** | 细发和小字变得模糊，但几乎没有闪烁。两者中 **bicubic** 更软。 | 工作时在小窗口中播放 4K 视频，或较弱的笔记本 | 低 |
| ![bilinear 对比](images/down-bilinear-719x174.webp) | | | |
| **box** | 细线可能粗细不一，例如栏杆。 | 画面正好缩小一半时，例如在 1080p 显示器上看 4K，且显卡很弱 | 很低 |
| ![box 对比](images/down-box-719x174.webp) | | | |
| **gaussian** | 整个画面略显模糊。 | 几乎用不到，mitchell 基本上总是更好 | 低 |
| ![gaussian 对比](images/down-gaussian-719x174.webp) | | | |
| **ewa_lanczos** 及其他 ewa 滤镜 | 像 lanczos 一样锐利，但画面上几乎看不出多花的开销。 | 在高性能显卡上尝试，否则使用 mitchell | 高 |
| ![ewa_lanczos 对比](images/down-ewa-lanczos-719x174.webp) | | | |

<a id="scaling-filters-downscale-in-linear-light"></a>

## 在线性光中缩小

**开启（默认）** 时，缩小画面会保留细小的亮部细节，例如星星或夜晚的小灯光。 **关闭** 时，硬边缘的光晕更少，但这些细节会变暗。

**关闭与开启**

![从 4K 缩小的夜空特写](images/linear-light-719x184.webp)

从 4K 缩小的夜空特写。选择 **Off** （关闭）时，星星几乎消失。

**为什么需要它**

![为什么需要在线性光中缩小：细小的黑白像素从远处看就像右侧色块](images/linear-average-719x117.webp)

为什么需要 **在线性光中缩小** ：细小的黑白像素从远处看就像右侧色块。不使用时会变得太暗。

<a id="scaling-filters-plane-upscaler-chroma-alpha"></a>

## 平面放大器（放大颜色）

**设置：** 平面放大器 (色度 / Alpha)。**色度**就是颜色。视频将亮度和颜色分开存储，即两个平面，颜色的分辨率通常较低。此滤镜负责放大颜色。红色或蓝色文字的边缘最容易看出，但差别也很小。

**使用 ewa_lanczos。** 显卡较弱时使用 **bilinear** 。

**滤镜与着色器比较**

![红色文字，与大多数视频一样以较低的颜色分辨率保存](images/chroma-methods-716x150.webp)

红色文字，与大多数视频一样以较低的颜色分辨率保存。着色器 **KrigBilateral** 和 **CfL Prediction** 使边缘比普通滤镜更干净。

**什么是 4:2:0？**

![大多数视频是 4:2:0 ：四个像素共用一种颜色](images/chroma-formats-719x165.webp)

大多数视频是 **4:2:0** ：四个像素共用一种颜色。平面放大器会计算缺失的颜色。

图片展示红色文字，右侧为对应的滤镜。普通滤镜之间差别很小。

| 滤镜 | 看到的效果 | 例如适合 | GPU 负载 |
| --- | --- | --- | --- |
| **ewa_lanczos**（推荐） | 红色霓虹灯招牌或红色球衣边缘干净，颜色不会渗入背景。 | 电影、剧集和动画 | 高 |
| ![ewa_lanczos 对比](images/plane-ewa-lanczos-719x200.webp) | | | |
| **lanczos** | 不暂停几乎看不出与 ewa_lanczos 的差别。 | 已经忙于其他滤镜或着色器的显卡 | 中 |
| ![lanczos 对比](images/plane-lanczos-719x200.webp) | | | |
| **bilinear** | 黑底红字的边缘略显褪色，人脸看起来没有区别。 | 笔记本，或播放卡顿时 | 很低 |
| ![bilinear 对比](images/plane-bilinear-719x200.webp) | | | |
| **auto** | “放大”中选择的滤镜也用于颜色 | 只想设置一个滤镜的人 |  |

如果 Ctrl+J 的 **Chroma** 一行显示 **skipped (done by shader)** ，说明由着色器完成，该滤镜不起作用。

<a id="scaling-filters-plane-downscaler-chroma-alpha"></a>

## 平面缩小器（缩小颜色）

**设置：** 平面缩小器 (色度 / Alpha)。仅在需要缩小颜色时起作用。

**保持 auto。** 普通电影几乎用不到。

<a id="scaling-filters-global-anti-ringing"></a>

## 全局抗振铃

减少缩放滤镜引起的过冲，即暗边旁的亮轮廓，或亮边旁的暗轮廓。

**关闭与开启**

![使用 lanczos 的文字特写](images/anti-ringing-721x204.webp)

使用 **lanczos** 的文字特写。为 0 时字母周围有暗边，为 1 时消失。

**边缘处发生了什么**

![放大后的硬边缘](images/edge-profile-719x310.webp)

放大后的硬边缘。 **lanczos** 会过冲，表现为边缘光晕。使用抗振铃（AR）后过冲消失，边缘仍然锐利。

<a id="scaling-filters-enable-smooth-motion"></a>

## 启用平滑运动

**开启**时混合相邻的帧，减少帧率不匹配引起的抖动，运动边缘可能出现重影。**关闭**时不混合。

![每秒 24 帧的电影中的一辆汽车，在 60 Hz 屏幕上播放](images/smooth-motion-719x239.webp)

每秒 24 帧的电影中的一辆汽车，在 60 Hz 屏幕上播放。每个方框是一次刷新，数字是电影帧。选择 **Off** （关闭）时，各帧交替停留三次和两次刷新，因此会抖动。选择 **On** （开启）时，切换处混合两帧，每帧停留时间相同。

<a id="scaling-filters-frame-mixer"></a>

## 帧混合器（运动）

**设置：** 帧混合器。仅在**启用平滑运动**设为**开启**时起作用。24 fps 的电影在 60 Hz 电视上抖动时有帮助。

**使用 oversample。**

**none, oversample, hermite, cubic**

![汽车向右行驶，每个方框是一次刷新](images/frame-mixer-719x377.webp)

汽车向右行驶，每个方框是一次刷新。 **none** 从不混合， **oversample** 仅在切换时混合， **hermite** 经常混合， **cubic** 始终混合。

| 滤镜 | 看到的效果 | 例如适合 |
| --- | --- | --- |
| **oversample**（推荐，即 **auto** ） | 缓慢平移更均匀，人脸保持清晰，偶尔运动边缘会短暂出现重影 | 在 60 Hz 电视上看 24 fps 电影 |
| **hermite**、**linear** | 平移更流畅，但快速挥动的手可能出现重影 | 有长镜头平移的安静自然纪录片 |
| **cubic**、**mitchell_clamp** | 运动非常柔和流畅，但移动的人脸会失去清晰度 | 缓慢的风景镜头。不适合动作片 |
| **none** | 每一帧都清晰，没有重影，但长时间平移会轻微抖动 | 介意重影时的动作片或体育节目 |

<a id="scaling-filters-present-in-advance"></a>

## 预呈现帧数

提前多少次刷新将画面交给显示器。推荐**自动**：从较低的值开始，仅在画面迟到后增加。**1 次刷新**延迟最低，但每次渲染峰值都可能丢帧。**2–4 次刷新**能吸收更大的峰值，例如使用高开销着色器时，但会增加延迟。

<a id="scaling-filters-oversample-threshold"></a>

## 过采样阈值

第二个画面在一次刷新中占比很小时，不将其混入。0 表示始终混合；数值越大，重影越少，但混合越不准确。

<a id="scaling-filters-skip-downscale-anti-aliasing"></a>

## 跳过降采样抗锯齿

**关闭（默认）** 时，缩小画面会保持抗锯齿。**开启**时跳过以节省 GPU 时间，细线和图案可能闪烁或出现锯齿。

![树枝和屋檐的特写](images/skip-anti-aliasing-719x364.webp)

树枝和屋檐的特写。选择 **On** （开启）时，细树枝会断裂，屋檐出现锯齿。

<a id="scaling-filters-preserve-frame-mixer-cache"></a>

## 保留帧混合器缓存

**关闭（默认）** 时，改变大小或设置后会重新计算混合帧。**开启**时短暂沿用旧帧，调整大小时更流畅，但清晰度会短暂下降。

<a id="custom-filters"></a>

## 自定义滤镜（高级用户）

正常观看不需要这些。

<a id="kernel-window-choices"></a>

### 核函数与窗函数的选择（自定义滤镜）

除非要构建自己的滤镜，否则请**保持自动**。自动会沿用起始滤镜的核函数和窗函数。

**核函数**

![部分核函数的曲线](images/filter-kernels-719x310.webp)

部分核函数的曲线。窄且低于 0 表示锐利但有边缘光晕；宽且不低于 0 表示柔和。

| 核函数 | 特点 |
| --- | --- |
| **box、triangle** | 简单平均。柔和，没有振铃。主要用于缩小。 |
| **hermite、mitchell、robidoux** | 平滑的三次曲线。振铃很少，略微偏软。适合缩小。 |
| **catmull_rom、robidouxsharp、bcspline** | 较锐利的三次曲线。清晰度居中偏高。 |
| **spline16、spline36、spline64** | 锐利，振铃适中。数字越大，采样越多：更锐利，也更慢。spline36 是常用的放大选择。 |
| **sinc** | Lanczos 的基础。非常锐利，但没有窗函数时振铃很强。请配合窗函数使用。 |
| **jinc** | sinc 的圆形版本，也是 ewa_lanczos 的基础。请开启**极坐标 (EWA)** 并配合窗函数使用。 |
| **sphinx** | 另一种圆形核函数，与 jinc 类似。用于实验。 |
| **gaussian、bicubic** | 非常柔和，没有振铃。bicubic 最软。 |
| **quadratic** | 柔和且开销低，介于 box 与 gaussian 之间。 |
| **cubic** | 通用三次曲线，其形状由核函数参数决定。 |
| **oversample** | 保留硬朗的像素，仅在边界处混合。适合像素画。 |
| **cosine、hann、hamming、welch、kaiser、blackman、bohman** | 经典的窗函数。作为核函数仅用于实验；通常在**窗函数**中选择。 |

**窗函数**

![部分窗函数的曲线](images/filter-windows-719x310.webp)

部分窗函数的曲线。曲线下降越快，边缘光晕越少，画面越柔和。

| 窗函数 | 特点 |
| --- | --- |
| **none** | 不使用窗函数。核函数保持原样，sinc 和 jinc 会产生更多振铃。 |
| **sinc、jinc** | lanczos 和 ewa_lanczos 所用的窗函数。 |
| **hann、hamming** | 均衡的衰减。 |
| **blackman、kaiser、bohman** | 振铃更少，略微偏软。 |
| **welch、cosine** | 更锐利，振铃更多。 |

<a id="scaling-custom-image-upscaler"></a>

### 自定义：图像放大器

**半径**

![使用 sinc 核函数时 半径 为 2、3 和 8：越大，边缘光晕越多](images/custom-radius-719x174.webp)

使用 sinc 核函数时 **半径** 为 2、3 和 8：越大，边缘光晕越多。

**模糊**

![模糊 为 0.8、1.0 和 1.4：越低越锐利，越高越柔和](images/custom-blur-719x174.webp)

**模糊** 为 0.8、1.0 和 1.4：越低越锐利，越高越柔和。

| 设置 | 作用 |
| --- | --- |
| <a id="scaling-custom-image-upscaler-enable-custom-settings"></a>**启用自定义设置** | **开启**时可以调整起始滤镜。**关闭**时直接使用起始滤镜。 |
| <a id="scaling-custom-image-upscaler-starting-filter"></a>**起始滤镜** | 自定义滤镜所依据的预设，其数值在你更改之前一直有效。它不是额外的一次处理。 |
| <a id="scaling-custom-image-upscaler-kernel"></a>**核函数** | 为采样分配权重的函数。自动会沿用起始滤镜的函数。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-image-upscaler-window"></a>**窗函数** | 使核函数外侧的采样逐渐衰减，从而改变锐度和振铃。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-image-upscaler-radius"></a>**半径** | 离目标位置多远的采样仍参与计算（仅限可调核函数）。范围越大，细节会不同，开销更高，振铃也可能增加。 |
| <a id="scaling-custom-image-upscaler-clamp"></a>**钳制** | 减少负权重。负权重有助于某些锐利的滤镜重建边缘，但可能产生过冲。 |
| <a id="scaling-custom-image-upscaler-blur"></a>**模糊** | 滤镜宽度的倍数。小于 1 通常更清晰，大于 1 更柔和。 |
| <a id="scaling-custom-image-upscaler-taper"></a>**锥形衰减** | 调整核函数中心的平坦程度，即内侧采样相对于外侧的权重。 |
| <a id="scaling-custom-image-upscaler-anti-ringing"></a>**抗振铃** | 仅用于此滤镜的抗振铃强度。0 表示沿用全局设置。 |
| <a id="scaling-custom-image-upscaler-kernel-parameter-1"></a>**核函数参数 1** | 核函数的第一个可调参数。含义取决于核函数，不是锐度百分比。 |
| <a id="scaling-custom-image-upscaler-kernel-parameter-2"></a>**核函数参数 2** | 核函数的第二个可调参数（如果有）。与参数 1 共同决定形状。 |
| <a id="scaling-custom-image-upscaler-window-parameter-1"></a>**窗函数参数 1** | 窗函数的第一个可调参数。含义取决于窗函数，例如外侧权重衰减的快慢。 |
| <a id="scaling-custom-image-upscaler-window-parameter-2"></a>**窗函数参数 2** | 窗函数的第二个可调参数（如果有）。与两个核函数参数无关。 |
| <a id="scaling-custom-image-upscaler-polar-ewa"></a>**极坐标 (EWA)** | **开启**时，同时在两个方向上对附近像素加权 (EWA)。**关闭**时，水平和垂直方向分别滤波。**继承起始滤镜**使用预设的方式。 |

<a id="scaling-custom-image-downscaler"></a>

### 自定义：图像缩小器

| 设置 | 作用 |
| --- | --- |
| <a id="scaling-custom-image-downscaler-enable-custom-settings"></a>**启用自定义设置** | **开启**时可以调整起始滤镜。**关闭**时直接使用起始滤镜。 |
| <a id="scaling-custom-image-downscaler-starting-filter"></a>**起始滤镜** | 自定义滤镜所依据的预设，其数值在你更改之前一直有效。它不是额外的一次处理。 |
| <a id="scaling-custom-image-downscaler-kernel"></a>**核函数** | 为采样分配权重的函数。自动会沿用起始滤镜的函数。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-image-downscaler-window"></a>**窗函数** | 使核函数外侧的采样逐渐衰减，从而改变锐度和振铃。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-image-downscaler-radius"></a>**半径** | 离目标位置多远的采样仍参与计算（仅限可调核函数）。范围越大，细节会不同，开销更高，振铃也可能增加。 |
| <a id="scaling-custom-image-downscaler-clamp"></a>**钳制** | 减少负权重。负权重有助于某些锐利的滤镜重建边缘，但可能产生过冲。 |
| <a id="scaling-custom-image-downscaler-blur"></a>**模糊** | 滤镜宽度的倍数。小于 1 通常更清晰，大于 1 更柔和。 |
| <a id="scaling-custom-image-downscaler-taper"></a>**锥形衰减** | 调整核函数中心的平坦程度，即内侧采样相对于外侧的权重。 |
| <a id="scaling-custom-image-downscaler-anti-ringing"></a>**抗振铃** | 仅用于此滤镜的抗振铃强度。0 表示沿用全局设置。 |
| <a id="scaling-custom-image-downscaler-kernel-parameter-1"></a>**核函数参数 1** | 核函数的第一个可调参数。含义取决于核函数，不是锐度百分比。 |
| <a id="scaling-custom-image-downscaler-kernel-parameter-2"></a>**核函数参数 2** | 核函数的第二个可调参数（如果有）。与参数 1 共同决定形状。 |
| <a id="scaling-custom-image-downscaler-window-parameter-1"></a>**窗函数参数 1** | 窗函数的第一个可调参数。含义取决于窗函数，例如外侧权重衰减的快慢。 |
| <a id="scaling-custom-image-downscaler-window-parameter-2"></a>**窗函数参数 2** | 窗函数的第二个可调参数（如果有）。与两个核函数参数无关。 |
| <a id="scaling-custom-image-downscaler-polar-ewa"></a>**极坐标 (EWA)** | **开启**时，同时在两个方向上对附近像素加权 (EWA)。**关闭**时，水平和垂直方向分别滤波。**继承起始滤镜**使用预设的方式。 |

<a id="scaling-custom-plane-upscaler-chroma-alpha"></a>

### 自定义：平面放大器 (色度 / Alpha)

| 设置 | 作用 |
| --- | --- |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-enable-custom-settings"></a>**启用自定义设置** | **开启**时可以调整起始滤镜。**关闭**时直接使用起始滤镜。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-starting-filter"></a>**起始滤镜** | 自定义滤镜所依据的预设，其数值在你更改之前一直有效。它不是额外的一次处理。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-kernel"></a>**核函数** | 为采样分配权重的函数。自动会沿用起始滤镜的函数。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-window"></a>**窗函数** | 使核函数外侧的采样逐渐衰减，从而改变锐度和振铃。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-radius"></a>**半径** | 离目标位置多远的采样仍参与计算（仅限可调核函数）。范围越大，细节会不同，开销更高，振铃也可能增加。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-clamp"></a>**钳制** | 减少负权重。负权重有助于某些锐利的滤镜重建边缘，但可能产生过冲。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-blur"></a>**模糊** | 滤镜宽度的倍数。小于 1 通常更清晰，大于 1 更柔和。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-taper"></a>**锥形衰减** | 调整核函数中心的平坦程度，即内侧采样相对于外侧的权重。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-anti-ringing"></a>**抗振铃** | 仅用于此滤镜的抗振铃强度。0 表示沿用全局设置。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-kernel-parameter-1"></a>**核函数参数 1** | 核函数的第一个可调参数。含义取决于核函数，不是锐度百分比。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-kernel-parameter-2"></a>**核函数参数 2** | 核函数的第二个可调参数（如果有）。与参数 1 共同决定形状。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-window-parameter-1"></a>**窗函数参数 1** | 窗函数的第一个可调参数。含义取决于窗函数，例如外侧权重衰减的快慢。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-window-parameter-2"></a>**窗函数参数 2** | 窗函数的第二个可调参数（如果有）。与两个核函数参数无关。 |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-polar-ewa"></a>**极坐标 (EWA)** | **开启**时，同时在两个方向上对附近像素加权 (EWA)。**关闭**时，水平和垂直方向分别滤波。**继承起始滤镜**使用预设的方式。 |

<a id="scaling-custom-plane-downscaler-chroma-alpha"></a>

### 自定义：平面缩小器 (色度 / Alpha)

| 设置 | 作用 |
| --- | --- |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-enable-custom-settings"></a>**启用自定义设置** | **开启**时可以调整起始滤镜。**关闭**时直接使用起始滤镜。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-starting-filter"></a>**起始滤镜** | 自定义滤镜所依据的预设，其数值在你更改之前一直有效。它不是额外的一次处理。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-kernel"></a>**核函数** | 为采样分配权重的函数。自动会沿用起始滤镜的函数。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-window"></a>**窗函数** | 使核函数外侧的采样逐渐衰减，从而改变锐度和振铃。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-radius"></a>**半径** | 离目标位置多远的采样仍参与计算（仅限可调核函数）。范围越大，细节会不同，开销更高，振铃也可能增加。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-clamp"></a>**钳制** | 减少负权重。负权重有助于某些锐利的滤镜重建边缘，但可能产生过冲。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-blur"></a>**模糊** | 滤镜宽度的倍数。小于 1 通常更清晰，大于 1 更柔和。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-taper"></a>**锥形衰减** | 调整核函数中心的平坦程度，即内侧采样相对于外侧的权重。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-anti-ringing"></a>**抗振铃** | 仅用于此滤镜的抗振铃强度。0 表示沿用全局设置。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-kernel-parameter-1"></a>**核函数参数 1** | 核函数的第一个可调参数。含义取决于核函数，不是锐度百分比。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-kernel-parameter-2"></a>**核函数参数 2** | 核函数的第二个可调参数（如果有）。与参数 1 共同决定形状。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-window-parameter-1"></a>**窗函数参数 1** | 窗函数的第一个可调参数。含义取决于窗函数，例如外侧权重衰减的快慢。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-window-parameter-2"></a>**窗函数参数 2** | 窗函数的第二个可调参数（如果有）。与两个核函数参数无关。 |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-polar-ewa"></a>**极坐标 (EWA)** | **开启**时，同时在两个方向上对附近像素加权 (EWA)。**关闭**时，水平和垂直方向分别滤波。**继承起始滤镜**使用预设的方式。 |

<a id="scaling-custom-frame-mixer"></a>

### 自定义：帧混合器

| 设置 | 作用 |
| --- | --- |
| <a id="scaling-custom-frame-mixer-enable-custom-settings"></a>**启用自定义设置** | **开启**时可以调整起始滤镜。**关闭**时直接使用起始滤镜。 |
| <a id="scaling-custom-frame-mixer-starting-filter"></a>**起始滤镜** | 选择自定义帧混合器设置所依据的时间预设。下方的参数会覆盖该预设中兼容的部分。 |
| <a id="scaling-custom-frame-mixer-kernel"></a>**核函数** | 为采样分配权重的函数。自动会沿用起始滤镜的函数。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-frame-mixer-window"></a>**窗函数** | 使核函数外侧的采样逐渐衰减，从而改变锐度和振铃。参见[核函数与窗函数的选择](#kernel-window-choices)。 |
| <a id="scaling-custom-frame-mixer-radius"></a>**半径** | 离目标位置多远的采样仍参与计算（仅限可调核函数）。范围越大，细节会不同，开销更高，振铃也可能增加。 |
| <a id="scaling-custom-frame-mixer-clamp"></a>**钳制** | 减少负权重。负权重有助于某些锐利的滤镜重建边缘，但可能产生过冲。 |
| <a id="scaling-custom-frame-mixer-blur"></a>**模糊** | 滤镜宽度的倍数。小于 1 通常更清晰，大于 1 更柔和。 |
| <a id="scaling-custom-frame-mixer-taper"></a>**锥形衰减** | 调整核函数中心的平坦程度，即内侧采样相对于外侧的权重。 |
| <a id="scaling-custom-frame-mixer-anti-ringing"></a>**抗振铃** | 仅用于此滤镜的抗振铃强度。0 表示沿用全局设置。 |
| <a id="scaling-custom-frame-mixer-kernel-parameter-1"></a>**核函数参数 1** | 核函数的第一个可调参数。含义取决于核函数，不是锐度百分比。 |
| <a id="scaling-custom-frame-mixer-kernel-parameter-2"></a>**核函数参数 2** | 核函数的第二个可调参数（如果有）。与参数 1 共同决定形状。 |
| <a id="scaling-custom-frame-mixer-window-parameter-1"></a>**窗函数参数 1** | 窗函数的第一个可调参数。含义取决于窗函数，例如外侧权重衰减的快慢。 |
| <a id="scaling-custom-frame-mixer-window-parameter-2"></a>**窗函数参数 2** | 窗函数的第二个可调参数（如果有）。与两个核函数参数无关。 |
| <a id="scaling-custom-frame-mixer-polar-ewa"></a>**极坐标 (EWA)** | 对帧混合器不可用。它始终是一维的，在时间上混合帧。 |

---

[← 黑边与缩放](ZH-Black-Bars-and-Zoom.md) · [色彩调整 →](ZH-Color-Adjustment.md)
