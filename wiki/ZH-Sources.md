[English](Sources.md) · [Deutsch](DE-Sources.md) · **中文** · [Русский](RU-Sources.md)

[首页](ZH-Home.md) · [使用菜单](ZH-Using-the-menu.md) · [故障排除](ZH-Troubleshooting.md)

## 核对范围

于 **2026 年 11 月 18 日**对照开发版的设置模型、菜单和实现进行核对。已安装的着色器、显示器和配置文件会影响显示哪些选项。[Nightly 更新日志](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/docs/nightly-changelog.md)记录各版本之间的变化。

## 实现参考

- [菜单控件与默认绑定](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/UI/Direct2DSettingsModel.h)
- [可见的页面分组、数值、配置文件与着色器列表](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/UI/Direct2DSettingsHost.cpp)
- [可用选项](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Settings/SettingsChoices.h)
- [设置的默认值与校验](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Settings/Settings.h)
- [文件夹配置文件的匹配与保存](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Settings/ContentProfiles.h)
- [RTX 输入/输出、初始化校验与故障细节](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Renderer/RtxVideoProcessor.h)
- [RTX 帧复用、元数据，以及 HDR 与 VSR 各自独立的回退](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Renderer/RtxScaling.h)
- [渲染、显示输出与统计信息](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Renderer/Backend.cpp)
- [自定义着色器的查找](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Settings/CustomShaders.h)
- [诊断报告的内容](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Renderer/DiagnosticReport.h)

## 外部术语与算法参考

- [libplacebo 选项](https://libplacebo.org/options/)和[公开头文件](https://github.com/haasn/libplacebo/tree/master/src/include/libplacebo)：处理和滤镜概念以及参数定义。以 FrankyRenderer 内置的版本和集成方式为准，而不是上游的默认值。
- [mpv 手册](https://mpv.io/manual/master/)：时间滤镜、抖动和着色器的概念。mpv 命令不等同于 FrankyRenderer 的菜单设置。
- [NVIDIA RTX Video 常见问题](https://nvidia.custhelp.com/app/answers/detail/a_id/5448)：驱动和应用要求。渲染器的请求被接受，并不代表驱动已实际启用该功能。
- [Microsoft ICC 渲染方式](https://learn.microsoft.com/en-us/windows/win32/wcs/rendering-intents)：渲染方式的术语，与 libplacebo 的色域映射不同。
- [AMD FidelityFX CAS](https://gpuopen.com/fidelityfx-cas/)：对比度自适应锐化的背景资料。
- [PlayKit 着色器指南](https://github.com/hooke007/mpv_PlayKit/wiki/4_GLSL)以及渲染器内置的来源清单：说明安装包中各着色器版本的出处。
- [FSRCNNX](https://github.com/igv/FSRCNN-TensorFlow)、[RAVU](https://github.com/bjin/mpv-prescalers)、[Anime4K](https://github.com/bloc97/Anime4K)、[ArtCNN](https://github.com/Artoriuz/ArtCNN) 和 [CuNNy](https://github.com/funnyplanter/CuNNy)：上游着色器和模型系列。

说明和例子均为本指南撰写。代码审查、自动检查和在真实播放器中的测试是不同层次的依据；任何一种都无法保证适用于所有片源、滤镜和 GPU 的组合。如需提交可重现的报告，请参见[故障排除](ZH-Troubleshooting.md)。
