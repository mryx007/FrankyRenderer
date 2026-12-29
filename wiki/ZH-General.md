[English](General.md) · [Deutsch](DE-General.md) · **中文** · [Русский](RU-General.md)

[首页](ZH-Home.md) · [使用菜单](ZH-Using-the-menu.md) · [来源](ZH-Sources.md)

输出、图像分析、背景、显示模式与菜单外观。

**本页内容**

- [常见场景](#general-examples)
- [输出](#general-output)
- [图像分析](#general-image-analysis)
- [显示模式](#general-display-mode)
- [诊断](#general-diagnostics)
- [背景与透明度](#general-background-transparency)
- [外观](#general-themes)

<a id="general-examples"></a>

## 常见场景

以下是日常观看中的例子。每次只更改一项设置，并对比同一场景。

| 情况 | 设置 | 检查要点 |
| --- | --- | --- |
| 电视上的黑色发灰，整个画面显得平淡。 | 将[RGB 输出级别](#general-output-rgb-output-levels)改为另一个值，例如用**TV 级别 (16–235)** 代替**PC 级别 (0–255)**。 | 夜空和深色衣物应当足够黑，同时仍能看到细节。 |
| 暗部完全消失，明亮的云层过曝。 | 同样检查[RGB 输出级别](#general-output-rgb-output-levels)。 | 显示器、显卡驱动和 FrankyRenderer 必须使用相同的范围。 |
| 在 60 Hz 电视上，镜头平移时电影抖动。 | 将[全屏切换显示模式](#general-display-mode-switch-display-mode-in-fullscreen)设为**开启**，[允许的显示模式](#general-display-mode-allowed-modes)设为 `23, 24, 50, 59, 60`。 | Ctrl+J 会显示新的刷新率。23.976 fps 的电影随后以 23.976 Hz 播放。 |
| 切换后电视仍处于黑屏，错过了开头几秒。 | 将[切换后暂停时长](#general-display-mode-pause-after-switching-seconds)设为 3 到 5 秒。 | 画面恢复后才应开始播放。 |
| 播放宽银幕电影时，Ctrl+J 统计信息的字很小。 | [统计信息覆盖底部黑边](#general-image-analysis-statistics-over-bottom-bar)设为**开启**（默认）。 | 统计信息可以覆盖画面下方的黑边，因此不必缩得那么小。 |
| 想查看高光或暗部是否被削波。 | 将[图像分析](#general-image-analysis-image-analysis)设为**开启**，例如使用直方图或伪彩色。 | 正常观看时请再次关闭。 |
| 出现问题并想报告。 | 将[诊断日志](#general-diagnostics-diagnostic-log)设为**开启**，重启播放器，重现问题，然后使用[保存报告](#general-diagnostics-save-report)。 | 报告会保存到桌面。 |

<a id="general-output"></a>

## 输出

RGB 输出级别应与显示器的输入设置一致。不一致会使黑色发灰，或丢失暗部和高光细节。

**RGB 输出级别**

![RGB 范围错误时，黑色发灰（左），或暗部和亮部细节消失（右）](images/rgb-range-719x153.webp)

RGB 范围错误时，黑色发灰（左），或暗部和亮部细节消失（右）。

| 设置 | 作用 |
| --- | --- |
| <a id="general-output-output-texture-format"></a>**输出纹理格式** | 送往显示器的最终画面的精度。推荐使用**自动 (显示器)**。参见[该选哪种输出格式？](#choosing-output-format) |
| <a id="general-output-rgb-output-levels"></a>**RGB 输出级别** | 设定黑、白与 RGB 信号范围的关系。PC 级别使用完整范围，TV 级别在两端保留一部分。 |
| <a id="general-output-dither-target-bit-depth"></a>**抖动目标位深** | 告诉[抖动](ZH-Processing.md#processing-dithering)显示器能显示多少级。**自动 (输出纹理)** 跟随输出格式，推荐使用。只有当显示器连接的位深不同时，才设为**8 位**或**10 位**。**4–6 位**会让抖动清晰可见，仅用于对比。在普通显示器上，**12 位**和**16 位**几乎等于关闭抖动。 |
| <a id="general-output-cpu-queue"></a><a id="general-output-max-frames-in-flight"></a>**CPU 队列** | 预先准备好的已解码画面数量（1–32，默认 16）。数量越多，越能缓解解码器的短暂停顿，例如 CPU 繁忙时播放 4K HEVC，但会占用更多内存。没有特别理由时请保持默认值。 |
| <a id="general-output-gpu-queue"></a>**GPU 队列** | 平滑运动预先上传到 GPU 的画面数量（2–16，默认 8）。数量越多，越能吸收上传峰值，但会占用更多显存。显存较小的 GPU（例如集成显卡）可以试试 4。 |

<a id="choosing-output-format"></a>

### 该选哪种输出格式？

**先使用“自动 (显示器)”。** 其他选项用于特殊情况。

**8 位与 10 位**

![渐变中的极小一段：8 位只有一个大台阶的地方，10 位有四个小台阶](images/bit-depth-719x240.webp)

渐变中的极小一段：8 位只有一个大台阶的地方，10 位有四个小台阶。因此 10 位的色带更少。

| 格式 | 适用情况与效果 |
| --- | --- |
| **自动 (显示器)** | 首选。显示器接收 8 位信号时使用 8 位，否则使用 10 位。 |
| **8 位整数 (SDR)** | 对 SDR 强制使用 8 位。适用于处理 10 位有问题的显示器、采集工具或驱动。 |
| **10 位整数优先** | 只要系统允许就使用 10 位。仅在显示器确实接收 10 位信号时才有用；请在显卡驱动中确认。 |
| **16 位浮点优先** | 精度最高。画面看起来与 10 位相同，但占用更多显存。主要用于测试。 |

<a id="general-image-analysis"></a>

## 图像分析

Ctrl+J 统计信息和图像分析直接显示在视频上方。

![HDR 日落画面的图像分析](images/image-analysis-720x624.webp)

HDR 日落画面的图像分析。蓝色为色调映射之前，黄色为之后。右下角用伪彩色显示各处的亮度。

| 设置 | 作用 |
| --- | --- |
| <a id="general-image-analysis-image-analysis"></a>**图像分析** | **开启**时在视频上显示波形、直方图或伪彩色等分析图层。**关闭**时隐藏这些图层。 |
| <a id="general-image-analysis-statistics-over-top-bar"></a>**统计信息覆盖顶部黑边** | Ctrl+J 可以从画面上方的黑边内、窗口顶部开始显示。默认关闭，此时统计信息从画面内开始。 |
| <a id="general-image-analysis-statistics-over-bottom-bar"></a><a id="general-image-analysis-statistics-text-size"></a><a id="general-image-analysis-statistics-in-video-area"></a>**统计信息覆盖底部黑边** | Ctrl+J 可以向下延伸到画面下方的黑边上。默认开启。关闭时统计信息保持在画面内；行数较多时，宽银幕电影上的文字会变小。文字大小自动调整。 |

<a id="general-display-mode"></a>

## 显示模式

只使用显示器在当前连接下支持的模式。退出全屏或停止播放后会恢复原来的模式。

**全屏切换显示模式**

![每秒 24 帧的电影中的一辆汽车](images/display-mode-719x239.webp)

每秒 24 帧的电影中的一辆汽车。方框越宽，该帧停留越久。60 Hz 时各帧停留时间不同，因此会抖动。24 Hz 时每帧停留时间相同。

**哪种刷新率合适？**

![哪种刷新率适合哪种视频](images/fps-hz-719x172.webp)

哪种刷新率适合哪种视频。绿色：每帧停留时间相同。红色（uneven）：部分帧停留更久，可能产生抖动。

| 设置 | 作用 |
| --- | --- |
| <a id="general-display-mode-switch-display-mode-in-fullscreen"></a>**全屏切换显示模式** | **开启**时，全屏播放会从“允许的显示模式”中选用合适的模式，之后恢复原来的模式。**关闭**时保持当前显示模式。 |
| <a id="general-display-mode-allowed-modes"></a>**允许的显示模式** | 全屏切换时可以使用的显示模式，例如 2160p23、2160p24、2160p50 和 2160p60。请使用你的显示器的分辨率。 |
| <a id="general-display-mode-pause-after-switching-seconds"></a>**切换后暂停时长 (秒)** | 切换模式后，给显示器留出重新同步的时间，再继续播放。 |

<a id="general-diagnostics"></a>

## 诊断

| 设置 | 作用 |
| --- | --- |
| <a id="general-diagnostics-diagnostic-log"></a>**诊断日志** | **开启**时记录下一次播放器启动以便排查问题，之后自动关闭。**关闭**时不记录。 |
| <a id="general-diagnostics-save-report"></a>**保存报告** | 将文本报告保存到桌面，内容包括渲染器设置、系统和播放器信息，以及可用的会话日志。 |

<a id="general-background-transparency"></a>

## 背景与透明度

**背景：红色 / 绿色 / 蓝色**

![背景的红、绿、蓝数值：未覆盖边缘的颜色](images/background-719x156.webp)

背景的红、绿、蓝数值：未覆盖边缘的颜色。

**圆角**

![圆角 设为 0、0.15 和 0.5](images/corner-rounding-719x156.webp)

**圆角** 设为 0、0.15 和 0.5。

**方格大小 (像素)**

![方格大小 为 16 和 96，显示在四角透明的画面后面](images/checkerboard-719x225.webp)

**方格大小** 为 16 和 96，显示在四角透明的画面后面。

| 设置 | 作用 |
| --- | --- |
| <a id="general-background-transparency-background-red"></a>**红色背景** | 背景的红色分量，范围为 0 到 1。背景用于未覆盖的区域和透明像素。 |
| <a id="general-background-transparency-background-green"></a>**绿色背景** | 背景的绿色分量，范围为 0 到 1。背景用于未覆盖的区域和透明像素。 |
| <a id="general-background-transparency-background-blue"></a>**蓝色背景** | 背景的蓝色分量，范围为 0 到 1。背景用于未覆盖的区域和透明像素。 |
| <a id="general-background-transparency-background-transparency"></a>**背景透明度** | 背景的透明度。0 为不透明，1 为完全透明。 |
| <a id="general-background-transparency-corner-rounding"></a>**圆角** | 将画面的四角变圆。数值越大，切去的部分越大，露出背景或透明区域。 |
| <a id="general-background-transparency-skip-target-clearing"></a>**跳过目标清除** | **关闭（默认）** 时会清除视频周围的背景。**开启**时跳过清除，边缘可能残留旧像素。 |
| <a id="general-background-transparency-blend-against-tiles"></a>**棋盘格混合** | **开启**时在画面的透明部分后面显示棋盘格。**关闭（默认）** 时使用普通背景。 |
| <a id="general-background-transparency-light-tile-red"></a>**浅色方格：红色** | 棋盘格中浅色方格的红色分量，范围为 0 到 1。 |
| <a id="general-background-transparency-light-tile-green"></a>**浅色方格：绿色** | 棋盘格中浅色方格的绿色分量，范围为 0 到 1。 |
| <a id="general-background-transparency-light-tile-blue"></a>**浅色方格：蓝色** | 棋盘格中浅色方格的蓝色分量，范围为 0 到 1。 |
| <a id="general-background-transparency-dark-tile-red"></a>**深色方格：红色** | 棋盘格中深色方格的红色分量，范围为 0 到 1。 |
| <a id="general-background-transparency-dark-tile-green"></a>**深色方格：绿色** | 棋盘格中深色方格的绿色分量，范围为 0 到 1。 |
| <a id="general-background-transparency-dark-tile-blue"></a>**深色方格：蓝色** | 棋盘格中深色方格的蓝色分量，范围为 0 到 1。 |
| <a id="general-background-transparency-tile-size-pixels"></a>**方格大小 (像素)** | 棋盘格的大小，以输出像素为单位。越小图案越细，越大方格越大。 |

<a id="general-themes"></a>

## 外观

- **主题**：可选夜玫瑰（默认）、靛蓝、石墨、暗黑、洋蓝或明亮。
- **强调色**：选择一种颜色、Windows 系统强调色或**主题强调色**。
- **窗口背景**、**菜单文字**、**高亮**：为菜单选择自己的颜色。**使用主题颜色**会恢复主题的颜色。
- **语言**：自动模式跟随 Windows。可用语言取决于所用版本。
- **记住上次的页面**：**开启**时，菜单会在上次的页面、标签页和滚动位置打开。**关闭**时显示起始页面。
- **显示侧边栏**：在左侧显示页面图标。**关闭**时，请通过标题中的页面菜单选择页面。

---

[← 首页](ZH-Home.md) · [处理 →](ZH-Processing.md)
