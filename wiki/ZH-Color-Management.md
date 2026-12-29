[English](Color-Management.md) · [Deutsch](DE-Color-Management.md) · **中文** · [Русский](RU-Color-Management.md)

[首页](ZH-Home.md) · [使用菜单](ZH-Using-the-menu.md) · [来源](ZH-Sources.md)

**菜单路径** 色彩 > 校准。使颜色与你的显示器匹配。

**本页内容**

- [常见场景](#color-management-examples)
- [显示](#color-management-display)
- [ICC 色彩配置](#color-management-icc-profile)
- [3D LUT](#color-management-3d-lut)
- [HDR 3D LUT](#color-management-hdr-3d-lut)

<a id="color-management-examples"></a>

## 常见场景

以下是日常观看中的例子。每次只更改一项设置，并对比同一场景。

| 情况 | 设置 | 检查要点 |
| --- | --- | --- |
| 已用校色仪校准显示器，例如使用 DisplayCAL。 | 选择[ICC 色彩配置文件](#color-management-icc-profile-icc-profile-file)，并将[启用 ICC 色彩配置](#color-management-icc-profile-enable-icc-profile)设为**开启**。 | 不要再用 3D LUT 或显卡驱动重复应用同一校正。 |
| 广色域显示器：人脸发红，草地呈荧光绿。 | 设置相符的[显示器色域](#color-management-display-display-gamut)，例如 **P3-D65**。 | 仅适用于显示器的原生模式，不适用于 sRGB 模式。 |
| 电视在暗室中设为伽马 2.4。 | [显示器伽马](#color-management-display-display-gamma)设为 **2.40**。 | 此值必须与电视的设置一致。 |
| OLED 电视，显示器伽马为**BT.1886**。 | [显示器对比度](#color-management-display-display-contrast)设为 **0**。 | 0 表示无限对比度。 |
| 显示器使用伽马 2.2，但希望电影看起来像在 2.4 的显示器上。 | [显示器伽马](#color-management-display-display-gamma)设为 **2.20**，[SDR 伽马处理](#color-management-display-sdr-gamma-processing)设为 **2.40**。 | 暗场景会略微更浓郁。 |
| 在暗室中，希望 SDR 显示器上的 HDR 电影更浓郁。 | [HDR 转 SDR 伽马处理](#color-management-display-hdr-to-sdr-gamma-processing)设为 **2.40**，或选择**同 SDR**以使用 SDR 的数值。 | 与显示器伽马相同的数值不会带来变化。 |
| 想让某部电影使用自己的颜色 LUT。 | 将[使用视频文件夹中的 LUT](#color-management-3d-lut-lut-from-video-folder)设为**开启**，把 **Movie.cube** 放在 **Movie.mkv** 旁边。 | [启用 3D LUT](#color-management-3d-lut-enable-3d-lut)必须开启。 |

<a id="color-management-display"></a>

## 显示

**Ctrl+J** 显示片源的伽马；可用时还会显示输出伽马。

**显示器色域**

![在没有启用 sRGB 模式的 P3 屏幕上：选择 BT.709 时颜色过于浓艳，选择 P3-D65 时颜色正确](images/display-gamut-719x219.webp)

在没有启用 sRGB 模式的 P3 屏幕上：选择 **BT.709** 时颜色过于浓艳，选择 **P3-D65** 时颜色正确。

**色域比较**

![色域比较](images/gamut-triangles-629x415.webp)

色域比较。三角形越大，包含的颜色越多。

**显示器伽马**

![显示器伽马 曲线的暗部一半：数值越高，暗部越暗](images/gamma-curves-719x310.webp)

**显示器伽马** 曲线的暗部一半：数值越高，暗部越暗。

**占 BT.2020 的比例**

![较小的色域覆盖 BT.2020 的比例](images/gamut-coverage-719x79.webp)

较小的色域覆盖 BT.2020 的比例。

**BT.1886 与屏幕对比度**

![使用 BT.1886 在三种屏幕对比度下计算出的暗部：对比度越低，暗部提亮越多，以保持细节可见](images/display-contrast-719x260.webp)

使用 BT.1886 在三种屏幕对比度下计算出的暗部：对比度越低，暗部提亮越多，以保持细节可见。

| 设置 | 作用 |
| --- | --- |
| <a id="color-management-display-display-gamut"></a>**显示器色域** | 显示器能显示的颜色范围。使用 ICC 色彩配置时不可用。**BT.709**（默认）适合普通显示器和处于 sRGB 模式的电视。**P3-D65 (Display P3)** 适合处于原生模式的广色域显示器和电视，可避免颜色过饱和。**BT.2020**仅适用于真正覆盖该色域的显示器。**DCI-P3 (DCI 白点)** 用于影院投影机；其白色在显示器上偏绿。**SMPTE C**和**EBU / PAL**用于老式 NTSC 和 PAL 显像管显示器。 |
| <a id="color-management-display-display-gamma"></a>**显示器伽马** | 显示器如何解码 SDR 信号。可选自动、1.80 到 2.80 以及 BT.1886。 |
| <a id="color-management-display-display-contrast"></a>**显示器对比度** | BT.1886 曲线所用的显示器对比度。黑位会影响曲线的形状。 |
| <a id="color-management-display-sdr-gamma-processing"></a>**SDR 伽马处理** | 让 SDR 在已校准的显示器上呈现所选的伽马观感。关闭时使用普通的 SDR 处理。 |
| <a id="color-management-display-hdr-to-sdr-gamma-processing"></a>**HDR 转 SDR 伽马处理** | 对显示在 SDR 显示器上的 HDR 起同样作用：色调映射后的画面呈现所选伽马的观感。**关闭**保持色调映射的结果，**同 SDR**跟随 SDR 伽马处理。 |

<a id="color-management-icc-profile"></a>

## ICC 色彩配置

ICC 色彩配置描述显示器如何再现颜色。如果多个校正处理同一问题，效果可能过强。

| 设置 | 作用 |
| --- | --- |
| <a id="color-management-icc-profile-icc-profile-file"></a>**ICC 色彩配置文件** | 显示器或目标色彩空间的 ICC/ICM 文件。它描述颜色特性，不是画质增强预设。 |
| <a id="color-management-icc-profile-enable-icc-profile"></a>**启用 ICC 色彩配置** | **开启**时用有效的 ICC 色彩配置校正 SDR 输出的颜色。**关闭**时跳过。 |
| <a id="color-management-icc-profile-icc-rendering-intent"></a>**ICC 渲染方式** | 如何处理接近或超出显示器色域的颜色。“相对色度”保持色域内的颜色关系，并将色域外的颜色移到边界。“感知”对整体画面使用配置文件中的感知处理。 |

<a id="color-management-3d-lut"></a>

## 3D LUT

3D LUT 将输入颜色映射为新的颜色。使用**使用视频文件夹中的 LUT**时，**Film.cube** 这样的文件对应 **Film.mkv**。

![3D LUT 示例：使明亮区域偏暖](images/lut-719x219.webp)

3D LUT 示例：使明亮区域偏暖。

| 设置 | 作用 |
| --- | --- |
| <a id="color-management-3d-lut-lut-file"></a>**LUT 文件** | 外部 .cube 格式的 3D LUT。它将红、绿、蓝的组合映射为新的组合，用于校准或特定的画面风格。 |
| <a id="color-management-3d-lut-enable-3d-lut"></a>**启用 3D LUT** | **开启**时在“LUT 类型”指定的阶段应用 3D LUT。**关闭**时跳过。 |
| <a id="color-management-3d-lut-lut-from-video-folder"></a>**使用视频文件夹中的 LUT** | **开启**时先查找视频旁边同名的 .cube 文件，再查找文件夹中唯一的 .cube 文件。**关闭**或没有明确匹配时，使用所选的 LUT 文件。必须开启**启用 3D LUT**。 |
| <a id="color-management-3d-lut-lut-type"></a>**LUT 类型** | 决定 LUT 在哪个阶段、以哪种 RGB 表示方式应用。“默认 (SDR 校准)”使用 FrankyRenderer 常规的输出校准位置。 |

<a id="color-management-hdr-3d-lut"></a>

## HDR 3D LUT

FrankyRenderer 输出 HDR 时使用此 LUT，例如用于校准 HDR 显示器。

| 设置 | 作用 |
| --- | --- |
| <a id="color-management-hdr-3d-lut-hdr-lut-file"></a>**HDR LUT 文件** | 为 HDR 输出选择 .cube 格式的 3D LUT。该 LUT 必须针对 PQ BT.2020 信号制作；用于 SDR 的 LUT 在这里不适用。 |
| <a id="color-management-hdr-3d-lut-enable-hdr-3d-lut"></a>**启用 HDR 3D LUT** | 用于 Windows HDR 输出。**开启**时将 HDR LUT 应用于最终的 PQ BT.2020 信号。它不影响 SDR 输出，SDR 请使用上方的 [3D LUT](#color-management-3d-lut)。 |

---

[← 色彩调整](ZH-Color-Adjustment.md) · [HDR 与色彩映射 →](ZH-HDR-and-Color-Mapping.md)
