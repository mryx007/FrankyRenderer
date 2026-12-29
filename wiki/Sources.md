**English** · [Deutsch](DE-Sources.md) · [中文](ZH-Sources.md) · [Русский](RU-Sources.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Troubleshooting](Troubleshooting.md)

## Review scope

Reviewed against the development settings model, menu host and implementation. Installed shaders, displays and profiles affect which controls appear. The [Nightly changelog](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/docs/nightly-changelog.md) tracks changes between builds.

## Implementation references

- [Menu controls and default bindings](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/UI/Direct2DSettingsModel.h)
- [Visible page grouping, numbers, profiles and shader list](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/UI/Direct2DSettingsHost.cpp)
- [Available choices](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Settings/SettingsChoices.h)
- [Settings defaults and validation](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Settings/Settings.h)
- [Folder profile matching and inheritance](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Settings/ContentProfiles.h)
- [RTX input/output, initialization validation and failure detail](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Renderer/RtxVideoProcessor.h)
- [RTX frame reuse, metadata and independent HDR/VSR fallback](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Renderer/RtxScaling.h)
- [Rendering, display output and statistics](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Renderer/Backend.cpp)
- [Custom shader discovery](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Settings/CustomShaders.h)
- [Diagnostic report contents](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Renderer/DiagnosticReport.h)

## External terminology and algorithm references

- [libplacebo options](https://libplacebo.org/options/) and [public headers](https://github.com/haasn/libplacebo/tree/master/src/include/libplacebo): processing, filters and parameters. FrankyRenderer's own version and integration count, not the upstream defaults.
- [mpv manual](https://mpv.io/manual/master/): temporal filters, dithering and shaders. mpv commands are not automatically FrankyRenderer menu settings.
- [NVIDIA RTX Video FAQ](https://nvidia.custhelp.com/app/answers/detail/a_id/5448): driver and app requirements. An accepted request does not yet mean that the driver turned the feature on.
- [Microsoft ICC rendering intents](https://learn.microsoft.com/en-us/windows/win32/wcs/rendering-intents): the terms used, not the same as libplacebo gamut mapping.
- [AMD FidelityFX CAS](https://gpuopen.com/fidelityfx-cas/): background on contrast-adaptive sharpening.
- [PlayKit shader guide](https://github.com/hooke007/mpv_PlayKit/wiki/4_GLSL) and the renderer's source list: origin of the shader variants in the package.
- [FSRCNNX](https://github.com/igv/FSRCNN-TensorFlow), [RAVU](https://github.com/bjin/mpv-prescalers), [Anime4K](https://github.com/bloc97/Anime4K), [ArtCNN](https://github.com/Artoriuz/ArtCNN) and [CuNNy](https://github.com/funnyplanter/CuNNy): upstream shader/model families.

Explanations and examples are written for this guide. Code review, automated checks and tests in a real player give different certainty. None of them covers every mix of source, filter and GPU. For a reproducible report, see [Troubleshooting](Troubleshooting.md).
