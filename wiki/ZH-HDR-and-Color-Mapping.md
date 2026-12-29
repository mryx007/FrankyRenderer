[English](HDR-and-Color-Mapping.md) · [Deutsch](DE-HDR-and-Color-Mapping.md) · **中文** · [Русский](RU-HDR-and-Color-Mapping.md)

[首页](ZH-Home.md) · [使用菜单](ZH-Using-the-menu.md) · [来源](ZH-Sources.md)

**菜单路径** HDR。色调映射使亮度适应目标范围，色域映射使颜色适应目标范围。

**本页内容**

- [常见场景](#hdr-color-mapping-examples)
- [HDR 输出](#hdr-color-mapping-hdr-output)
  - [该选哪种色调映射函数？](#choosing-a-tone-mapping-function)
- [HDR 峰值检测](#hdr-color-mapping-hdr-peak-detection)
- [色调映射膝点](#hdr-color-mapping-tone-mapping-knee)
- [色调映射常量](#hdr-color-mapping-tone-mapping-constants)
- [对比度恢复](#hdr-color-mapping-contrast-recovery)
- [扩展与元数据](#hdr-color-mapping-expansion-metadata)
- [色域映射常量](#hdr-color-mapping-gamut-mapping-constants)
- [映射 LUT 质量](#hdr-color-mapping-mapping-lut-quality)
- [映射可视化](#hdr-color-mapping-mapping-visualization)
- [阴影](#hdr-color-mapping-shadows)
- [中间调](#hdr-color-mapping-midtones)
- [高光](#hdr-color-mapping-highlights)
- [色调控制](#hdr-color-mapping-tone-controls)

<a id="hdr-color-mapping-examples"></a>

## 常见场景

以下是日常观看中的例子。每次只更改一项设置，并对比同一场景。

| 情况 | 设置 | 检查要点 |
| --- | --- | --- |
| 在没有 HDR 的普通显示器上播放 HDR 电影。 | [HDR 模式](#hdr-color-mapping-hdr-output-hdr-mode)选择**HDR 色调映射为 SDR**。 | 人脸应当自然，明亮的窗户应保留细节。 |
| 转换为 SDR 时人脸太暗。 | 对比[色调映射函数](#hdr-color-mapping-hdr-output-tone-mapping-function)的**BT.2446A**与**自动 (元数据)**。 | 请对比同一个暂停的场景。 |
| 自带良好色调映射的 HDR 电视，例如 OLED 电视。 | [HDR 模式](#hdr-color-mapping-hdr-output-hdr-mode)选择**将 HDR 直通到显示器**。 | 电视会自行调整亮度。 |
| 自身没有色调映射的 HDR 显示器：明亮的云层和灯光过曝。 | 选择**HDR 色调映射至显示器峰值**，[HDR 目标峰值](#hdr-color-mapping-hdr-output-hdr-target-peak-0-auto)设为 0 或显示器的数值，例如 400。 | 云层应能看出层次。 |
| 只想在看电影时开启 Windows HDR。 | [切换 Windows HDR](#hdr-color-mapping-hdr-output-switch-windows-hdr)选择**开启**或**全屏时开启**。 | 播放结束后，Windows 恢复原来的状态。 |
| 希望普通视频在 HDR 显示器上更明亮生动 (NVIDIA RTX)。 | 将[RTX 视频 HDR](#hdr-color-mapping-hdr-output-rtx-video-hdr)设为**开启**。 | 必须开启 Windows HDR 以及 NVIDIA app 中的 RTX Video HDR。 |
| 开启 Windows HDR 时，普通视频显得太暗。 | 提高[SDR 目标亮度](#hdr-color-mapping-hdr-output-sdr-target-brightness-nits)，例如从 203 提高到 250。 | 白色应当明亮而不刺眼。 |
| 只有一盏亮灯的夜景整体太暗。 | 略微降低[百分位](#hdr-color-mapping-hdr-peak-detection-percentile)，例如 99.99。 | 仅在由 FrankyRenderer 进行色调映射时有效。 |
| 场景切换时亮度明显忽明忽暗。 | 提高[平滑周期](#hdr-color-mapping-hdr-peak-detection-smoothing-period)。 | 适应过程更平稳，但更慢。 |
| HDR 暗场景过于昏暗，其余部分正常。 | 在[阴影](#hdr-color-mapping-shadows)中将**曝光度**设为约 +0.3。 | 黑色不应发灰。 |
| 杜比视界电影（配置文件 7 或 8）的画面与预期不同。 | 将[使用杜比视界](#hdr-color-mapping-hdr-output-use-dolby-vision)设为**关闭**进行对比。 | 此时播放 HDR10 或 HLG 基础层。 |

![从 1 到 10000 尼特的亮度](images/nits-scale-719x140.webp)

从 1 到 10000 尼特的亮度。电视的数值仅为示例。

![各视频电平对应的尼特值：SDR 最高约 100 尼特，HDR 最高 10000 尼特](images/pq-curve-719x260.webp)

各视频电平对应的尼特值：SDR 最高约 100 尼特，HDR 最高 10000 尼特。

<a id="hdr-color-mapping-hdr-output"></a>

## HDR 输出

![未经转换的 HDR 显得苍白发灰（左）](images/hdr-washed-out-719x224.webp)

未经转换的 HDR 显得苍白发灰（左）。经过色调映射后画面正常（右）。

| 目的 | 模式 |
| --- | --- |
| 由显示器处理 HDR | 将 HDR 直通到显示器 |
| 使 HDR 高光适应显示器的峰值亮度 | HDR 色调映射至显示器峰值 |
| 在 SDR 屏幕上观看 HDR | HDR 色调映射为 SDR |

**Ctrl+J** 显示当前的 HDR 处理方式和所选的色调映射曲线。

| 设置 | 作用 |
| --- | --- |
| <a id="hdr-color-mapping-hdr-output-hdr-mode"></a>**HDR 模式** | 将 HDR 直通到显示器、使高光适应显示器的峰值亮度，或将 HDR 转换为 SDR。**直通**模式在 Windows HDR 开启时使用 Windows HDR。Windows HDR 关闭时，NVIDIA 显卡会直接将显示器切换到 HDR；此时只有全屏下颜色才正确。 |
| <a id="hdr-color-mapping-hdr-output-switch-windows-hdr"></a>**切换 Windows HDR** | **不更改**保持 Windows HDR 的现有状态。“开启”类选项可在播放 HDR 时启用它。“开启/关闭”类选项还可在播放 SDR 时将其关闭。带“全屏时”的选项仅在全屏下开启。播放结束后恢复原来的状态。**全屏时开启**适合大多数台式机用户。如果 Windows HDR 一直开启，请保持**不更改**。 |
| <a id="hdr-color-mapping-hdr-output-hdr-target-peak-0-auto"></a>**HDR 目标峰值 (0 = 自动)** | 设定 HDR 色调映射所用的峰值亮度。0 表示使用 Windows 报告的数值。显示器自身的亮度设置与此无关。 |
| <a id="hdr-color-mapping-hdr-output-clipping-protection"></a><a id="hdr-color-mapping-hdr-output-sdr-target-brightness-nits"></a>**SDR 目标亮度 (尼特)** | 设定 SDR 渲染以及 HDR 转 SDR 映射所用的参考亮度。1 尼特等于每平方米 1 坎德拉。 |
| <a id="hdr-color-mapping-hdr-output-tone-mapping-function"></a>**色调映射函数** | 控制明亮区域如何适应目标亮度范围。[下方的指南](#choosing-a-tone-mapping-function)说明何时选择哪种曲线。 |
| <a id="hdr-color-mapping-hdr-output-gamut-mapping-function"></a>**色域映射函数** | 使片源颜色适应显示器能够再现的范围。推荐**默认 (libplacebo)**。参见[该选哪种色域映射函数？](#choosing-a-gamut-mapping-function) |
| <a id="hdr-color-mapping-hdr-output-rtx-video-hdr"></a>**RTX 视频 HDR** | **开启**时请求 NVIDIA 驱动将 SDR 转换为 HDR。必须启用 Windows HDR 以及 NVIDIA app 中的 RTX Video HDR。**关闭**时跳过此转换。 |
| <a id="hdr-color-mapping-hdr-output-use-dolby-vision"></a>**使用杜比视界** | **开启**时处理杜比视界。**关闭**时播放配置文件 7 和 8 中兼容的 HDR10 或 HLG 基础层。配置文件 5 在两种状态下都使用杜比视界。使用 SVP 时，每个新生成的画面采用最接近的原始画面的数值；此时配置文件 7 播放时不使用增强层 (FEL/MEL)。 |
| <a id="hdr-color-mapping-hdr-output-use-hdr10plus"></a>**使用 HDR10+** | **开启**时使用文件中 HDR10+ 的动态场景数值。**关闭**时将 HDR10+ 作为普通 HDR10 播放，例如文件的 HDR10+ 数据有误时。峰值检测仍然有效。 |

<a id="choosing-a-tone-mapping-function"></a>

### 该选哪种色调映射函数？

**先使用“自动 (元数据)”。** 在 SDR 显示器上播放 HDR 时，可与**BT.2446A**对比。使用 HDR 直通时，由显示器进行色调映射。

![SDR 屏幕上的 HDR 日落](images/tone-mapping-719x224.webp)

SDR 屏幕上的 HDR 日落。 **Clip** 使云和太阳过曝。 **Spline** 保留细节，但画面较暗。

![同一场景： BT.2446A 最暗， Reinhard 最亮， Spline （样条曲线）居中](images/tone-mapping-curves-719x147.webp)

同一场景： **BT.2446A** 最暗， **Reinhard** 最亮， **Spline** （样条曲线）居中。

![各函数的压暗程度](images/curves-719x310.webp)

各函数的压暗程度。曲线越高，画面越亮。 **Clip** （削波）会切掉 203 尼特以上的所有内容。

| 函数 | 适用情况与效果 |
| --- | --- |
| **自动 (元数据)** | 首选。通常使用样条曲线，遇到合适的 HDR10+ 元数据时切换到 ST 2094-40。可在 **Ctrl+J → Tone mapping** 中查看所选曲线。 |
| **样条曲线** | 对所有片源（包括 HDR10+）使用同一条曲线。高光过渡平滑。**样条对比度**在更强的中间调与高光、暗部细节之间取舍。 |
| **BT.2390** | 适用于 HDR 屏幕上云层或反光过亮、其余部分已经合适的情况。它会柔和地压低亮部峰值。 |
| **BT.2446A** | 用于 HDR→SDR。如果人脸太暗或明亮表面丢失细节，请与自动模式对比。 |
| **Reinhard** | 压缩过程平缓。它会柔化峰值，也可能压低中间调。 |
| **Mobius** | 适用于 Reinhard 改变画面过多的情况。在可调膝点以下，较暗的数值基本保持不变。 |
| **Hable** | 具有胶片感的亮度曲线。人脸和暗部可能明显变暗。 |
| **ST 2094-40 (HDR10+)** | 使用文件提供的 HDR10+ 曲线，并使其适应目标峰值。缺少曲线时，libplacebo 会使用替代方案。 |
| **ST 2094-10** | 用于场景对比的另一种选择。它根据场景平均亮度来塑造曲线。 |
| **削波** | 用于查看没有平滑过渡时会丢失哪些细节。所有超过目标上限的部分都限制在同一亮度。 |
| **伽马** | 较旧的对比用曲线。过渡更突兀，画面可能显得更平。 |
| **线性** | 在感知 HDR 刻度 (PQ) 上缩放整个范围。中间调也可能明显改变。 |
| **线性光** | 适用于目标峰值变化较小的情况。它按比例缩放亮度，可能使 HDR 转 SDR 的画面非常暗。 |

**快速测试：** 在人脸旁有明亮窗户的画面处暂停。只更改曲线。肤色是否自然，窗户中是否仍有细节？[libplacebo 色调映射文档](https://github.com/haasn/libplacebo/blob/29a56f9290bacc3f7c6bd899ac7a64ec4e68c8e2/docs/options.md#tone_mappingfunction)

<a id="choosing-a-gamut-mapping-function"></a>

### 该选哪种色域映射函数？

**先使用“默认 (libplacebo)”**，它采用感知映射。只有当片源的颜色多于显示器时，色域映射才起作用，例如在普通显示器上播放 BT.2020 HDR。

![普通屏幕上非常鲜艳的 HDR 颜色](images/gamut-mapping-719x181.webp)

普通屏幕上非常鲜艳的 HDR 颜色。 **Clip** （削波）使明亮处的纹理变淡， **Perceptual** （感知）保留得更多。

![Darken （压暗）使整个画面变暗](images/gamut-mapping-more-719x156.webp)

**Darken** （压暗）使整个画面变暗。 **Highlight Out-of-Gamut** 用伪彩色标出屏幕无法显示的颜色。

| 函数 | 适用情况与效果 |
| --- | --- |
| **默认 (libplacebo)** | 首选。使用感知映射。 |
| **感知** | 将过饱和的颜色柔和地收回到范围内，并保持其观感。范围内的颜色几乎不变。 |
| **相对色度** | 准确保留范围内的所有颜色，其余部分在保持色相的同时截断。准确，但浓烈的颜色可能失去层次。 |
| **软削波** | 与感知类似，在范围边缘附近有柔和的膝点。可在“色域映射常量”中调整。 |
| **饱和度** | 将片源颜色拉伸到整个显示范围。看起来更鲜艳，但不准确。 |
| **降低饱和度** | 使过饱和的颜色向白色淡化。 |
| **压暗** | 略微压暗整个画面，使明亮的颜色能够容纳，然后截断。 |
| **削波** | 直接截去超出范围的部分。速度最快；浓烈的颜色可能偏色。 |
| **绝对色度** | 与相对色度类似，但不调整白点。白色可能带有色偏。仅用于对比。 |
| **高亮超出色域** | 诊断用：标出超出显示器范围的像素。 |
| **线性** | 均匀降低整个画面的饱和度，直到所有颜色都能容纳。 |

<a id="hdr-color-mapping-hdr-peak-detection"></a>

## HDR 峰值检测

峰值检测测量当前画面的实际亮度，并将该数值用于色调映射。许多 HDR10 文件整部影片只有一个固定的亮度值，而且常常偏高。通过测量，暗场景可以保持原有亮度，不会为了从未出现的峰值而被压暗。

**何时运行：** 仅在需要调整亮度时运行，即在 SDR 显示器上播放 HDR，或 HDR 显示器的峰值较低时（**HDR 色调映射为 SDR**或**HDR 色调映射至显示器峰值**）。

**何时不运行：**

- **将 HDR 直通到显示器**。由显示器进行色调映射。
- **带有逐场景亮度数值的杜比视界。** 码流中的数值优先。
- **SDR 视频。** 没有需要测量的内容。
- **启用峰值检测**为**关闭**。此时只使用文件的元数据。

**HDR10+：** 渲染器优先使用文件中的场景数值。[使用 HDR10+](ZH-HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-use-hdr10plus)关闭时，改用测量值。

**Ctrl+J** 的 **Peak** 一行显示当前使用的数值：来自杜比视界或 HDR10+ 元数据的场景亮度，否则为测量值。

平滑周期和场景阈值控制测得的峰值对亮度变化的反应速度。默认值适合大多数电影。

![启用峰值检测 ：文件标注为 4000 尼特的昏暗场景](images/peak-detection-719x210.webp)

**启用峰值检测** ：文件标注为 4000 尼特的昏暗场景。选择 **Off** （关闭）时，画面会不必要地变暗。

![使用 削波 函数时的 显示削波 ：选择 On （开启）时，蓝色和紫色标出丢失细节的区域](images/show-clipping-719x210.webp)

使用 **削波** 函数时的 **显示削波** ：选择 **On** （开启）时，蓝色和紫色标出丢失细节的区域。

![不使用场景检测时的 平滑周期 示例：为 0 时数值立即跳变，为 20 和 60 时跟随得越来越慢](images/peak-smoothing-719x250.webp)

不使用场景检测时的 **平滑周期** 示例：为 0 时数值立即跳变，为 20 和 60 时跟随得越来越慢。

![百分位 为 100、99 和 95：较低的值忽略最亮的点，因此其余部分更亮](images/peak-percentile-722x157.webp)

**百分位** 为 100、99 和 95：较低的值忽略最亮的点，因此其余部分更亮。

| 设置 | 作用 |
| --- | --- |
| <a id="hdr-color-mapping-hdr-peak-detection-enable-peak-detection"></a>**启用峰值检测** | **开启**时由渲染器测量场景亮度，用于色调映射。**关闭**时跳过测量，使用现有元数据。 |
| <a id="hdr-color-mapping-hdr-peak-detection-allow-delayed-peak-detection"></a>**启用延迟峰值检测** | **开启**时允许测量结果晚一帧到达。这可减少 GPU 等待，但在硬切换后会短暂沿用旧亮度。**关闭**时使用当前帧的测量值。 |
| <a id="hdr-color-mapping-hdr-peak-detection-show-clipping"></a><a id="hdr-color-mapping-hdr-output-show-clipping"></a>**显示削波** | **开启**时用诊断图层标出超出亮度或颜色范围的像素。**关闭**时显示正常画面。 |
| <a id="hdr-color-mapping-hdr-peak-detection-smoothing-period"></a>**平滑周期** | 平滑各帧之间测得亮度的变化，使微小波动不会不断改变色调映射。周期以帧为单位表示，不是秒，也不是固定的等待时间。 |
| <a id="hdr-color-mapping-hdr-peak-detection-scene-threshold-low"></a>**场景阈值下限** | 当前亮度与平均亮度之差达到此下限时，开始减弱峰值测量的平滑。单位是 PQ 编码中的百分点，不是普通 RGB 像素值的百分比。 |
| <a id="hdr-color-mapping-hdr-peak-detection-scene-threshold-high"></a>**场景阈值上限** | 设定平滑过渡到快速场景切换响应的上限。亮度差超过此值时，基本跳过常规平滑。 |
| <a id="hdr-color-mapping-hdr-peak-detection-percentile"></a>**百分位** | 选择用哪个高亮度百分位代表场景峰值。100 表示使用测得的最亮像素；0 同样按最大值处理，而不是“没有峰值”。 |
| <a id="hdr-color-mapping-hdr-peak-detection-black-cutoff"></a>**黑色截止** | 从峰值分析的统计中平滑地排除低于极低 PQ 阈值的数值。这有助于避免接近全黑的区域和已编码的黑边影响亮度适应。 |

<a id="hdr-color-mapping-tone-mapping-knee"></a>

## 色调映射膝点

膝点是曲线改变形状的位置。样条曲线和自适应的 ST 2094 曲线可以随场景移动膝点。如果丢失亮部细节，请先[对比各种曲线](#choosing-a-tone-mapping-function)。

![使用样条曲线时的 膝点自适应 ：在此例中，越高，中间调越暗](images/curve-knee-adaptation-719x310.webp)

使用样条曲线时的 **膝点自适应** ：在此例中，越高，中间调越暗。

![在非常暗的场景中使用样条曲线时的 膝点最小值 ：在此例中，越高，中间调越亮](images/curve-knee-minimum-719x310.webp)

在非常暗的场景中使用样条曲线时的 **膝点最小值** ：在此例中，越高，中间调越亮。

![使用样条曲线时的 膝点默认值 ：它会移动曲线弯折的位置](images/curve-knee-default-719x310.webp)

使用样条曲线时的 **膝点默认值** ：它会移动曲线弯折的位置。

![BT.2390 膝点偏移 ：越高，压缩开始得越早，画面越暗](images/curve-knee-offset-719x310.webp)

**BT.2390 膝点偏移** ：越高，压缩开始得越早，画面越暗。

| 设置 | 作用 |
| --- | --- |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-adaptation"></a>**膝点自适应** | 数值越高，过渡点附近的亮度越向目标范围靠拢。数值越低，越接近片源。 |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-minimum"></a>**膝点最小值** | 限制自适应膝点能向下移动多远。如果不希望过渡点在暗场景中深入暗部，请提高此值。 |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-maximum"></a>**膝点最大值** | 限制自适应膝点能向上移动多远。如果不希望过渡点在亮场景中深入高光，请降低此值。 |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-default"></a>**膝点默认值** | 没有场景平均亮度时膝点的位置。数值越高，该位置越靠近亮部。 |
| <a id="hdr-color-mapping-tone-mapping-knee-bt-2390-knee-offset"></a>**BT.2390 膝点偏移** | 与 BT.2390 配合使用。提高此值可从较低的亮度开始压缩。 |

<a id="hdr-color-mapping-tone-mapping-constants"></a>

## 色调映射常量

![Reinhard 对比度 设为 0.1、0.5 和 0.9：越高越亮](images/reinhard-contrast-719x147.webp)

**Reinhard 对比度** 设为 0.1、0.5 和 0.9：越高越亮。

![线性曝光 设为 0.5、1 和 2：越高越亮](images/linear-exposure-719x147.webp)

**线性曝光** 设为 0.5、1 和 2：越高越亮。

![样条对比度 ：越高，曲线中段越陡，高光越亮](images/curve-spline-contrast-719x310.webp)

**样条对比度** ：越高，曲线中段越陡，高光越亮。

| 设置 | 作用 |
| --- | --- |
| <a id="hdr-color-mapping-tone-mapping-constants-spline-slope-tuning"></a>**样条斜率调整** | 调整样条曲线根据场景特征改变斜率的强度。它改变曲线的形状和平衡，而不是简单地增减整体亮度。 |
| <a id="hdr-color-mapping-tone-mapping-constants-spline-slope-offset"></a>**Spline 斜率偏移** | 为样条斜率调整加上一个基础量。它与样条斜率调整和场景统计共同作用，因此效果取决于画面内容。 |
| <a id="hdr-color-mapping-tone-mapping-constants-spline-contrast"></a>**样条对比度** | 控制样条曲线在膝点附近的对比度。数值越高，曲线越陡、越接近削波，保留更多中间调对比度，但牺牲暗部和高光细节；数值越低，压缩越柔和。 |
| <a id="hdr-color-mapping-tone-mapping-constants-reinhard-contrast"></a>**Reinhard 对比度** | 控制 Reinhard 在显示器峰值附近的局部对比度系数。它改变这条曲线分配亮度的方式，而不是普通的对比度设置。 |
| <a id="hdr-color-mapping-tone-mapping-constants-mobius-gamma-knee"></a>**Mobius / 伽马膝点** | 设定 Mobius 和伽马色调映射的过渡点，即曲线从何处开始压缩较亮的范围。 |
| <a id="hdr-color-mapping-tone-mapping-constants-linear-exposure"></a>**线性曝光** | 设定线性和线性光色调映射的增益倍数。1 表示不变，2 表示加倍。 |

<a id="hdr-color-mapping-contrast-recovery"></a>

## 对比度恢复

| 设置 | 作用 |
| --- | --- |
| <a id="hdr-color-mapping-contrast-recovery-contrast-recovery"></a>**对比度恢复** | 恢复色调映射可能削弱的局部对比度。它尽量保留局部的明暗差异，而不是简单地让整个画面更陡。 |
| <a id="hdr-color-mapping-contrast-recovery-contrast-smoothness"></a>**对比度平滑度** | 设定对比度恢复所用的空间尺度，即多大的局部亮度结构参与恢复。 |

<a id="hdr-color-mapping-expansion-metadata"></a>

## 扩展与元数据

| 设置 | 作用 |
| --- | --- |
| <a id="hdr-color-mapping-expansion-metadata-inverse-tone-mapping"></a>**逆色调映射** | **开启**时允许兼容的曲线将亮度扩展到更大的输出范围。**关闭**时不进行扩展。 |
| <a id="hdr-color-mapping-expansion-metadata-gamut-expansion"></a>**色域扩展** | **开启**时允许兼容的方法将颜色拉伸到更宽的色域。**关闭**时不进行扩展。 |
| <a id="hdr-color-mapping-expansion-metadata-tone-mapping-metadata"></a>**色调映射元数据** | 控制色调映射使用哪些元数据或统计数据。“自动”由渲染器选择；“无”不使用此类元数据；HDR10 使用静态的母版和内容亮度信息；HDR10+ 使用可用的动态信息；CIE Y 使用适用的亮度统计。 |

<a id="hdr-color-mapping-gamut-mapping-constants"></a>

## 色域映射常量

![感知死区 为 0 和 1：为 1 时颜色更浓，但细小图案更难看清](images/perceptual-deadzone-719x224.webp)

**感知死区** 为 0 和 1：为 1 时颜色更浓，但细小图案更难看清。

![感知强度 为 0 和 1：为 1 时图案仍然可见，但颜色变淡](images/perceptual-strength-719x224.webp)

**感知强度** 为 0 和 1：为 1 时图案仍然可见，但颜色变淡。

![色度伽马 为 0.5 和 4：为 4 时颜色更亮，但图案消失](images/colorimetric-gamma-719x224.webp)

**色度伽马** 为 0.5 和 4：为 4 时颜色更亮，但图案消失。

| 设置 | 作用 |
| --- | --- |
| <a id="hdr-color-mapping-gamut-mapping-constants-perceptual-deadzone"></a>**感知死区** | 定义感知色域映射中的颜色保护区域。它有助于避免不需要大幅映射的颜色被改变，而更极端的颜色仍可被压缩。 |
| <a id="hdr-color-mapping-gamut-mapping-constants-perceptual-strength"></a>**感知强度** | 控制感知映射中饱和度部分的强度。它改变感知色域压缩的平衡，而不是直接缩放所有颜色的饱和度。 |
| <a id="hdr-color-mapping-gamut-mapping-constants-colorimetric-gamma"></a>**色度伽马** | 调整色度截断时亮度与色度之间的关系。这是用于塑造色域边界的专家参数，不是显示器的 EOTF，也不是色彩调整中的伽马。 |
| <a id="hdr-color-mapping-gamut-mapping-constants-softclip-knee"></a>**软削波膝点** | 定义软削波或感知色域压缩从何处开始。它控制色域边界附近的过渡，与亮度色调映射的膝点无关。 |
| <a id="hdr-color-mapping-gamut-mapping-constants-softclip-desaturation"></a>**软削波去饱和** | 控制软削波在色域边界附近降低多少饱和度。极端颜色会稍显平淡，但能更平滑地纳入输出范围。 |

<a id="hdr-color-mapping-mapping-lut-quality"></a>

## 映射 LUT 质量

| 设置 | 作用 |
| --- | --- |
| <a id="hdr-color-mapping-mapping-lut-quality-gamut-lut-intensity-size"></a>**色域 LUT 强度尺寸** | 设定内部色域映射查找表在亮度轴上的分辨率。采样越多，越能精细地近似复杂映射，但会增加表的大小、准备时间和内存。 |
| <a id="hdr-color-mapping-mapping-lut-quality-gamut-lut-chroma-size"></a>**色域 LUT 色度尺寸** | 设定内部色域映射查找表在色度轴上的分辨率。采样越多，越能精细地近似复杂映射，但会增加表的大小、准备时间和内存。 |
| <a id="hdr-color-mapping-mapping-lut-quality-gamut-lut-hue-size"></a>**色域 LUT 色相尺寸** | 设定内部色域映射查找表在色相轴上的分辨率。采样越多，越能精细地近似复杂映射，但会增加表的大小、准备时间和内存。 |
| <a id="hdr-color-mapping-mapping-lut-quality-tricubic-gamut-interpolation"></a>**三立方色域插值** | **开启**时在颜色 LUT 的条目之间使用更精细的计算。颜色过渡更平滑，但 GPU 开销更高。**关闭**时使用较简单的计算。 |
| <a id="hdr-color-mapping-mapping-lut-quality-tone-mapping-lut-size"></a>**色调映射 LUT 尺寸** | 设定内部一维色调曲线查找表的采样数。表越大，曲线越精细，但准备工作也可能增加。 |

<a id="hdr-color-mapping-mapping-visualization"></a>

## 映射可视化

用这些图层检查映射。正常播放时请关闭。

![可视化映射 LUT 会在视频上显示此图形](images/mapping-graphic-720x405.webp)

**可视化映射 LUT** 会在视频上显示此图形。弯曲的线表示亮度曲线，彩色形状表示色域。

| 设置 | 作用 |
| --- | --- |
| <a id="hdr-color-mapping-mapping-visualization-force-tone-mapping-lut"></a>**强制色调映射 LUT** | **开启**时，即使是简单的色调曲线也使用查找表 (LUT)。**关闭**时尽可能直接计算。可用于对比两种计算方式。 |
| <a id="hdr-color-mapping-mapping-visualization-visualize-mapping-lut"></a>**可视化映射 LUT** | **开启**时在画面上叠加亮度和颜色映射的图表。**关闭**时隐藏图表。 |
| <a id="hdr-color-mapping-mapping-visualization-visualization-left"></a>**可视化左边缘** | 设定可视化矩形的左边缘，使用归一化输出坐标。0 为屏幕该方向的起点，1 为终点。 |
| <a id="hdr-color-mapping-mapping-visualization-visualization-top"></a>**可视化上边缘** | 设定可视化矩形的上边缘，使用归一化输出坐标。0 为屏幕该方向的起点，1 为终点。 |
| <a id="hdr-color-mapping-mapping-visualization-visualization-right"></a>**可视化右边缘** | 设定可视化矩形的右边缘，使用归一化输出坐标。0 为屏幕该方向的起点，1 为终点。 |
| <a id="hdr-color-mapping-mapping-visualization-visualization-bottom"></a>**可视化下边缘** | 设定可视化矩形的下边缘，使用归一化输出坐标。0 为屏幕该方向的起点，1 为终点。 |
| <a id="hdr-color-mapping-mapping-visualization-visualization-hue-radians"></a>**可视化色相 (弧度)** | 选择色域可视化显示的色相切片。弧度是角度单位；π 弧度等于 180 度。 |
| <a id="hdr-color-mapping-mapping-visualization-visualization-rotation-radians"></a>**可视化旋转 (弧度)** | 在允许的角度范围内旋转诊断视图。它只改变查看图表的角度，不会旋转视频画面。 |

<a id="hdr-color-mapping-shadows"></a>

## 阴影

| 设置 | 作用 |
| --- | --- |
| <a id="hdr-color-mapping-shadows-exposure"></a>**曝光度** | 主要改变画面暗部的曝光，各亮度区域之间平滑重叠。数值以档为单位：+1 使该区域的光量加倍，−1 减半。 |
| <a id="hdr-color-mapping-shadows-contrast"></a>**对比度** | 主要改变画面暗部的对比度。0 为中性。 |
| <a id="hdr-color-mapping-shadows-saturation"></a>**饱和度** | 主要改变画面暗部的颜色强度。0 为中性；正值使颜色更浓，负值使颜色趋向灰色。 |

<a id="hdr-color-mapping-midtones"></a>

## 中间调

| 设置 | 作用 |
| --- | --- |
| <a id="hdr-color-mapping-midtones-exposure"></a>**曝光度** | 主要改变中等亮度区域（例如多数人脸）的曝光，各亮度区域之间平滑重叠。数值以档为单位：+1 使该区域的光量加倍，−1 减半。 |
| <a id="hdr-color-mapping-midtones-contrast"></a>**对比度** | 主要改变中等亮度区域（例如多数人脸）的对比度。0 为中性。 |
| <a id="hdr-color-mapping-midtones-saturation"></a>**饱和度** | 主要改变中等亮度区域（例如多数人脸）的颜色强度。0 为中性；正值使颜色更浓，负值使颜色趋向灰色。 |

<a id="hdr-color-mapping-highlights"></a>

## 高光

| 设置 | 作用 |
| --- | --- |
| <a id="hdr-color-mapping-highlights-exposure"></a>**曝光度** | 主要改变窗户和反光等明亮区域的曝光，各亮度区域之间平滑重叠。数值以档为单位：+1 使该区域的光量加倍，−1 减半。 |
| <a id="hdr-color-mapping-highlights-contrast"></a>**对比度** | 主要改变窗户和反光等明亮区域的对比度。0 为中性。 |
| <a id="hdr-color-mapping-highlights-saturation"></a>**饱和度** | 主要改变窗户和反光等明亮区域的颜色强度。0 为中性；正值使颜色更浓，负值使颜色趋向灰色。 |

<a id="hdr-color-mapping-tone-controls"></a>

## 色调控制

[阴影](#hdr-color-mapping-shadows)、[中间调](#hdr-color-mapping-midtones)和[高光](#hdr-color-mapping-highlights)控件分别影响亮度范围的不同部分。

![每次只改变一个范围的曝光度：阴影（Shadows）影响山丘和水面，中间调（Midtones）影响天空，高光（Highlights）影响云和太阳](images/tone-controls-719x427.webp)

每次只改变一个范围的曝光度：阴影（Shadows）影响山丘和水面，中间调（Midtones）影响天空，高光（Highlights）影响云和太阳。

![各亮度分别属于哪个调节项：阴影（Shadows）、中间调（Midtones）、高光（Highlights）](images/tone-ranges-719x250.webp)

各亮度分别属于哪个调节项：阴影（Shadows）、中间调（Midtones）、高光（Highlights）。各范围平滑过渡。

---

[← 色彩管理](ZH-Color-Management.md) · [着色器 →](ZH-Shaders.md)
