[English](Home.md) · [Deutsch](DE-Home.md) · **中文** · [Русский](RU-Home.md)

欢迎阅读 **FrankyRenderer 设置指南**。

更新于 **2026 年 12 月 21 日**。本指南以开发版为准。较新的选项可在 [Nightly 版本](https://github.com/mryx007/FrankyRenderer-Nightly/releases/latest)中使用。

[使用菜单](ZH-Using-the-menu.md)介绍如何查找设置以及如何重置设置。

## 设置与使用

| 指南 | 对应菜单 / 主题 |
| --- | --- |
| [常规](ZH-General.md) | 常规：输出、显示模式、图像分析、诊断、背景与外观 |
| [处理](ZH-Processing.md) | 处理：图像清理、去隔行与抖动 |
| [黑边与缩放](ZH-Black-Bars-and-Zoom.md) | 处理：黑边与缩放 |
| [图像缩放](ZH-Scaling.md) | 图像缩放：滤镜、平滑运动、RTX VSR 与自定义滤镜角色 |
| [色彩调整](ZH-Color-Adjustment.md) | 色彩：画面控制 |
| [色彩管理](ZH-Color-Management.md) | 色彩：校准、ICC 与 3D LUT |
| [HDR 与色彩映射](ZH-HDR-and-Color-Mapping.md) | HDR 输出、杜比视界，以及[该选哪种色调映射曲线](ZH-HDR-and-Color-Mapping.md#choosing-a-tone-mapping-function) |
| [着色器](ZH-Shaders.md) | 着色器：自动或手动排序、内置着色器与自定义文件 |
| [配置文件](ZH-Profiles.md) | 配置文件：主配置、显示器，以及针对文件夹、文件和视频类型的配置文件 |
| [快捷键](ZH-Shortcuts.md) | 快捷键：设置与渲染器操作 |
| [API (Control Channel)](ZH-Control-Channel.md) | 用其他程序控制 FrankyRenderer |
| [故障排除](ZH-Troubleshooting.md) | 统计信息、RTX 故障与诊断报告 |

## 近期变化

- 新增：[HDR 3D LUT](ZH-Color-Management.md#color-management-hdr-3d-lut)、[统计信息覆盖顶部黑边](ZH-General.md#general-image-analysis-statistics-over-top-bar)、[图像缩放](ZH-Scaling.md#scaling-filters)中的 spline36、spline64 和 lanczos4 滤镜，以及用于打开设置的[快捷键](ZH-Shortcuts.md)。
- [垂直画面位置](ZH-Black-Bars-and-Zoom.md#black-bars-zoom-detection-zoom-vertical-image-position)可将画面对齐到顶部或底部；启用字幕保护后，被裁剪的黑边中检测到的内嵌字幕仍会显示。
- [使用杜比视界](ZH-HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-use-dolby-vision)设为**关闭**时，配置文件 7 和 8 使用 HDR10 或 HLG 基础层播放。
- [使用视频文件夹中的 LUT](ZH-Color-Management.md#color-management-3d-lut-lut-from-video-folder)会选用视频旁边的 .cube 文件。
- [外观与统计信息](ZH-General.md#general-themes)、[着色器排序](ZH-Shaders.md#shaders-chain-controls-automatic-order)、[设置备份](ZH-Profiles.md#settings-backup-and-restore)和 [Ctrl+J 时间数据](ZH-Troubleshooting.md#rendering-time-and-drops)的说明已更新。

请先选好显示器和配置文件，每次只更改一项设置。对比同一场景，并按 **Ctrl+J** 查看当前实际生效的处理。

## 播放器与参考资料

请使用兼容的 64 位播放器。在 **MPC-BE 1.9.3 或更新版本**、带原生支持的 **PotPlayer 261030 Beta 64 位或更新版本**，或 **MPC-HC 2.8.5.14 或更新版本**的“选项 > 回放 > 输出”中选择 FrankyRenderer。

从 1.2.1 或更早版本升级到较新的 Nightly 时，请以管理员身份运行一次 Install.cmd，以清除旧的安装脚本和注册表备份。

[来源](ZH-Sources.md)说明本指南所依据的代码和文档。[下载稳定版](https://github.com/mryx007/FrankyRenderer/releases/latest) · [下载 Nightly 版](https://github.com/mryx007/FrankyRenderer-Nightly/releases/latest) · [报告问题](https://github.com/mryx007/FrankyRenderer/issues)
