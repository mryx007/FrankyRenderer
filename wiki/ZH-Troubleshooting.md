[English](Troubleshooting.md) · [Deutsch](DE-Troubleshooting.md) · **中文** · [Русский](RU-Troubleshooting.md)

[首页](ZH-Home.md) · [使用菜单](ZH-Using-the-menu.md) · [故障排除](ZH-Troubleshooting.md)

**本页内容**

- [常见场景](#troubleshooting-examples)
- [请先检查](#troubleshooting-first-checks)
- [NVIDIA：添加播放器并设为最高性能](#troubleshooting-nvidia-player)
- [双显卡笔记本电脑](#troubleshooting-hybrid-laptop)
- [卡顿与丢帧](#troubleshooting-stutter)
- [黑屏](#troubleshooting-black-picture)
- [播放器控制栏或播放列表出现时短暂黑屏](#troubleshooting-mpo)
- [跳转时出错，或其他滤镜引起的问题](#troubleshooting-filters)
- [画面撕裂](#troubleshooting-tearing)
- [画面显示不正常](#troubleshooting-picture)
- [其他已知问题](#troubleshooting-more)
- [找不到渲染器或无法启动](#troubleshooting-install)
- [更新后首次启动时短暂卡顿](#troubleshooting-first-start)
- [设置丢失或损坏](#troubleshooting-settings)
- [RTX VSR 正常，但 RTX 视频 HDR 不工作](#troubleshooting-rtx-hdr)
- [如何看懂 Ctrl+J](#troubleshooting-ctrl-j)
- [保存诊断报告](#troubleshooting-report)

<a id="troubleshooting-examples"></a>

## 常见场景

每次只更改一项设置，并对比同一场景。

| 情况 | 设置 | 检查要点 |
| --- | --- | --- |
| 视频卡顿，Ctrl+J 中的丢帧数不断增加。 | 将**画质**设为**快速**，或关闭着色器。 | **Render** 应低于每帧的可用时间。 |
| GPU 性能充足却仍然卡顿 (NVIDIA)。 | 为播放器将[电源管理模式](#troubleshooting-nvidia-player)设为**最高性能优先**。 | 丢帧数应停止增加。 |
| 一条水平线在画面中移动。 | 将 NVIDIA 的**垂直同步**设为**使用 3D 应用程序设置**。参见[画面撕裂](#troubleshooting-tearing)。 | 笔记本电脑还请检查[显卡选择](#troubleshooting-hybrid-laptop)。 |
| 黑色发灰，颜色平淡。 | 检查[RGB 输出级别](ZH-General.md#general-output-rgb-output-levels)。 | 显示器和驱动必须使用相同的范围。 |
| HDR 电影发白、发灰。 | 检查[HDR 模式](ZH-HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-hdr-mode)和 Windows HDR。 | Ctrl+J 显示当前的 HDR 处理方式。 |
| RTX VSR 没有效果，Ctrl+J 显示 **Image: native size**。 | 无需更改。 | 视频尺寸已与屏幕相同。 |
| 跳转后画面一直是黑的。 | 不使用其他滤镜，重复同样的跳转。参见[黑屏](#troubleshooting-black-picture)。 | 这样可以判断是渲染器还是滤镜的问题。 |
| 全屏时播放列表或进度条出现或隐藏，屏幕闪黑。 | NVIDIA：在驱动中将 [G-SYNC 设为 **Force Off**](#troubleshooting-mpo)。 | 重启播放器后应不再闪黑。 |

<a id="troubleshooting-first-checks"></a>

## 请先检查

1. 使用最新的 Nightly 版本和较新的显卡驱动。
2. 将**画质**设为**默认值**，并用[禁用所有着色器](ZH-Shaders.md#shaders-chain-controls-disable-all-shaders)关闭着色器。
3. 按 **Ctrl+J**，观察 **Drops** 和 **Render** 一分钟。
4. 如果问题消失，请逐项恢复你的设置，直到问题再次出现。

<a id="troubleshooting-nvidia-player"></a>

## NVIDIA：添加播放器并设为最高性能

负载较低时，NVIDIA 显卡会降低频率。遇到复杂场景时，显卡需要一点时间提速，个别帧因此迟到，表现为卡顿或重复帧。

1. 打开 **NVIDIA app**，进入**图形 > 程序设置**。
2. 选择**添加程序**，然后选择你的播放器，例如 `mpc-hc64.exe`、`mpc-be64.exe` 或 `PotPlayerMini64.exe`。
3. 将**电源管理模式**设为**最高性能优先**。
4. 将**垂直同步**设为**使用 3D 应用程序设置**。
5. 应用设置并重启播放器。

在较旧的 **NVIDIA 控制面板**中，相同的设置位于**管理 3D 设置 > 程序设置**。显卡只会在播放期间多耗一些电。

<a id="troubleshooting-hybrid-laptop"></a>

## 双显卡笔记本电脑

许多笔记本电脑同时有性能较弱的集成显卡和较强的独立显卡。Windows 常常用较弱的那个启动播放器。

1. 打开 Windows 的**设置 > 系统 > 屏幕 > 显示卡**。
2. 添加你的播放器，并选择**高性能**。
3. 重启播放器。Ctrl+J 会显示正在使用的 GPU。

笔记本屏幕通常连接在集成显卡上，每帧画面都要复制过去，可能引起撕裂或个别帧迟到。把外接显示器接到独立显卡的接口上可以避免这种复制。

<a id="troubleshooting-stutter"></a><a id="rendering-time-and-drops"></a>

## 卡顿与丢帧

1. 打开 Ctrl+J。**Drops** 不断增加表示画面来得太晚。如果 **Render** 接近或超过每帧的可用时间（60 Hz 时为 16.7 毫秒），说明 GPU 无法胜任当前设置。
2. 将**画质**设为**快速**，或关闭着色器。如果有改善，请逐项降低高开销的设置，例如着色器、放大器或误差扩散。
3. 设置 [NVIDIA 电源模式](#troubleshooting-nvidia-player)；笔记本电脑还需设置[显卡选择](#troubleshooting-hybrid-laptop)。
4. 在全屏下测试。窗口模式下，Windows 会先合成桌面，可能重复个别刷新。
5. 如果想在 60 Hz 显示器上流畅播放 24 fps 电影，请试用[启用平滑运动](ZH-Scaling.md#scaling-filters-enable-smooth-motion)。
6. 关闭其他带屏幕叠加层或录屏功能的程序，然后再次测试。

<a id="troubleshooting-black-picture"></a>

## 黑屏

1. **一开始就黑屏：** 播放另一个文件。如果只有一个文件黑屏，原因在于解码器或文件本身。在 LAV Video 中试用其他硬件解码器，或选择 **None**（软件解码）。
2. **仅在全屏或切换模式后黑屏：** 将**切换 Windows HDR**设为**不更改**，关闭**全屏切换显示模式**，然后再次测试。
3. **跳转后黑屏：** 不使用其他滤镜，重复同样的跳转（见下文关于滤镜的章节）。
4. 如果都没有帮助，请保存[诊断报告](#troubleshooting-report)。

<a id="troubleshooting-mpo"></a>

## 播放器控制栏或播放列表出现时短暂黑屏

全屏时，播放列表或进度条出现或隐藏，或鼠标移到另一个显示器，屏幕会黑一下，好像信号重新同步。madVR 也有同样的现象。

全屏时，Windows 将视频直接送往显示器。一旦出现控件，Windows 就改为自行合成画面。如果 NVIDIA 驱动中 G-SYNC 设为 **Fixed Refresh Rate**，切换时屏幕可能会黑一下。任何播放器都可能出现，渲染器的设置无法改变这一点。

**NVIDIA 的解决办法：** 将 G-SYNC 设为 **Force Off**。为此需要 [NVIDIA Profile Inspector](https://github.com/Orbmu2k/nvidiaProfileInspector/releases)。

1. 在顶部选择全局配置 **_GLOBAL_DRIVER_PROFILE (Base Profile)**。它适用于所有没有单独设定此值的播放器。
2. 找到 **Sync and Refresh > GSYNC - Application State**。
3. 将 **Fixed Refresh Rate** 改为 **Force Off** (`0x00000001`)。
4. 点击 **Apply Changes**，然后重启播放器。

全局配置也会影响游戏。如果你在游戏中使用 G-SYNC，请只在播放器自己的配置中更改。如果播放器自己的配置中有不同的值，也请在那里更改。

全新安装驱动可能会清除此设置。可用 **Export** 保存配置，再用 **Import** 恢复。

### 如果没有帮助：关闭 MPO

没有 **MPO**（多平面叠加，Multiplane Overlay）时，Windows 始终自行合成画面，因此不会发生这种切换。

以管理员身份打开 PowerShell，运行以下命令，然后重启 Windows。

```
reg add "HKLM\SYSTEM\CurrentControlSet\Control\GraphicsDrivers" /v DisableOverlays /t REG_DWORD /d 1 /f
```

一切功能照常，只是多耗一点 GPU 性能。如需撤销，请运行以下命令并重启：

```
reg delete "HKLM\SYSTEM\CurrentControlSet\Control\GraphicsDrivers" /v DisableOverlays /f
```

<a id="troubleshooting-filters"></a>

## 跳转时出错，或其他滤镜引起的问题

位于解码器和渲染器之间的滤镜可能改变尺寸、格式或时间：例如 DirectVobSub 或 xy-VSFilter 等字幕滤镜、ffdshow，以及 AviSynth 和 VapourSynth 脚本。

1. 在播放器中关闭这些滤镜，或在没有它们的情况下播放文件。
2. 重复同样的跳转或同一场景。
3. 如果问题消失，请逐个重新启用滤镜。最后启用的那个就是原因。报告问题时请注明其名称和版本。
4. 如果没有任何滤镜时问题仍然存在，请试用其他解码设置，例如开启或关闭硬件解码。

<a id="troubleshooting-tearing"></a>

## 画面撕裂

渲染器始终等待显示器刷新，因此撕裂来自外部原因。

1. 在 NVIDIA app 或控制面板中，将播放器的**垂直同步**设为**使用 3D 应用程序设置**，不要设为**关闭**或**快速**。
2. 双显卡笔记本电脑请参见[双显卡笔记本电脑](#troubleshooting-hybrid-laptop)。也可以试着关闭 Windows 的**游戏模式**。
3. 分别测试全屏和窗口模式。如果只在其中一种模式下出现，请在报告问题时注明。
4. 固定不动的线不是撕裂。这种情况请提供截图或用手机拍一段短视频。

<a id="troubleshooting-picture"></a>

## 画面显示不正常

| 现象 | 解决办法 |
| --- | --- |
| 黑色发灰，颜色平淡 | 使[RGB 输出级别](ZH-General.md#general-output-rgb-output-levels)与显示器和显卡驱动一致。 |
| 黑色区域糊成一片，没有暗部细节 | 原因相同，方向相反：显示器期待完整范围而渲染器发送有限范围，或正好反过来。 |
| HDR 发白或发灰 | 检查[HDR 模式](ZH-HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-hdr-mode)以及 Windows HDR 是否开启。 |
| 人脸过红，草地呈荧光绿 | 为广色域显示器设置相符的[显示器色域](ZH-Color-Management.md#color-management-display-display-gamut)。 |
| 天空中有环纹或阶梯 | 开启[去色带](ZH-Processing.md#processing-debanding-debanding)。输出产生的阶梯由[抖动](ZH-Processing.md#processing-dithering)处理。 |
| 画面倾斜、拉伸或大小不对 | 记下文件的分辨率和所用解码器，然后保存[诊断报告](#troubleshooting-report)。 |

<a id="troubleshooting-more"></a>

## 其他已知问题

| 问题 | 解决办法 |
| --- | --- |
| 没有使用 HDR10+ | 开启[使用 HDR10+](ZH-HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-use-hdr10plus)。只有文件包含色调曲线时，**自动 (元数据)** 才会选择 ST 2094-40，否则使用样条曲线。这是正常现象。 |
| PotPlayer 中画面被旋转 | 右键 > **视频 > 旋转**：关闭自动旋转。 |
| XySubFilter 截掉字幕左侧 | 将 XySubFilter 更新到 2026 年 12 月 17 日或更新的版本。 |
| 播放器自带的着色器 (HLSL) 不起作用 | 渲染器不支持它们。请使用渲染器设置中的[着色器](ZH-Shaders.md)页面。 |
| 硬件解码不工作 | 在解码器中选择 **D3D11**。不支持 DXVA2 (native)。 |

<a id="troubleshooting-install"></a>

## 找不到渲染器或无法启动

1. 将**整个** ZIP 解压到一个固定的文件夹，例如 `C:\FrankyRenderer`。只复制单个 `.ax` 文件无法使用。
2. 关闭所有播放器，右键点击 **Install.cmd**，选择**以管理员身份运行**。
3. 使用 64 位播放器。
4. 在播放器中选择 FrankyRenderer：
   - **MPC-HC：** 选项 > 回放 > 输出 > 视频渲染器 (Options > Playback > Output)。
   - **MPC-BE：** 选项 > 视频 > 视频渲染器 (Options > Video)。
   - **PotPlayer：** 选项 (F5) > 视频 > 视频渲染器 (Preferences > Video)。
5. 移动文件夹后，请在新位置再次运行 Install.cmd。

<a id="troubleshooting-first-start"></a>

## 更新后首次启动时短暂卡顿

更新后，渲染器会重新编译一次着色器。第一个视频的开头几秒可能出现少量重复帧。结果保存在 `%LOCALAPPDATA%\FrankyRenderer\Cache` 中，从第二次启动起就会流畅。更改放大器或着色器等较大的设置后，也会出现一次同样的情况。

<a id="troubleshooting-settings"></a>

## 设置丢失或损坏

所有设置都在一个文件中：`%APPDATA%\FrankyRenderer\Settings.ini`。在菜单的**配置文件 > 设置文件夹 > 打开**中可以找到它。

- **备份：** 运行渲染器文件夹中的 **Backup Settings.cmd**。它会把文件复制到该文件夹。
- **恢复：** 将 `Settings.ini` 放入渲染器文件夹，然后运行 **Import Settings.cmd**。
- **从头开始：** 关闭播放器并删除 `Settings.ini`。渲染器随后会使用默认设置启动。

更多内容请参见[设置的备份与恢复](ZH-Profiles.md#settings-backup-and-restore)。

<a id="troubleshooting-rtx-hdr"></a>

## RTX VSR 正常，但 RTX 视频 HDR 不工作

1. 检查 RTX 显卡、驱动，以及 NVIDIA app 中的 **RTX Video HDR** 开关。
2. 为正确的显示器开启 Windows HDR，并播放一段 SDR 视频。检查渲染器 HDR 菜单中的**RTX 视频 HDR**。
3. 完整阅读 Ctrl+J 中的 **RTX Video** 一行。**HDR extension** 表示驱动请求失败，**HDR white validation** 表示启动检查失败。VSR 仍可能正常工作。如果提示与输入尺寸或格式有关，请换一段视频再试。

<a id="troubleshooting-ctrl-j"></a>

## 如何看懂 Ctrl+J

| 行 | 含义 |
| --- | --- |
| **Drops** | 来得太晚的画面。播放期间不断增加表示卡顿。 |
| **Render** | 每帧的 GPU 时间。应明显低于每帧的可用时间。 |
| **Output** | 送往显示器的格式和位深，以及 HDR 处理方式。 |
| **GPU** | 负责渲染的显卡。对笔记本电脑尤其重要。 |
| **Transfer** | **CPU memory → GPU upload** 或 **D3D11 texture (GPU direct)**。由解码器决定。 |
| **RTX Video** | VSR 或 RTX Video HDR 是否运行，以及未运行的原因。 |
| **Clock** | 音频时钟的漂移程度。几秒后会稳定下来。 |

HDR 或杜比视界等片源元数据描述的是文件。HDR 是否真正送达显示器，请看 **Output** 一行、Windows HDR 以及显示器自身的指示。

<a id="troubleshooting-report"></a>

## 保存诊断报告

在**常规 > 诊断**中启用**诊断日志**。重启播放器，重现问题，然后选择**保存报告**。日志只记录一次播放器启动。附上报告前，请检查其中是否有私人路径。请注明版本号、播放器版本、解码器、GPU 和重现步骤。[报告问题](https://github.com/mryx007/FrankyRenderer/issues)
