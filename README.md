# FrankyRenderer

**A video renderer for Windows 11 x64, powered by libplacebo and Direct3D 11.** 

Works with **MPC-BE, MPC-HC and PotPlayer.**

After years of using madVR, I wanted to build my own renderer. I used libplacebo for scaling, HDR tone mapping and color management and reused a few pieces of code from MPC Video Renderer. I named it Franky after Frankenstein, who also built something new from existing parts.

[![Download latest release](https://img.shields.io/badge/Download-latest%20release-1F6F43?style=for-the-badge)](https://github.com/mryx007/FrankyRenderer/releases/latest)&ensp; [![Download latest nightly](https://img.shields.io/badge/Download-latest%20nightly-3155BA?style=for-the-badge)](https://github.com/mryx007/FrankyRenderer-Nightly/releases/latest)

[![Installation](https://img.shields.io/badge/Installation-245A85?style=for-the-badge)](#installation)&ensp; [![Wiki](https://img.shields.io/badge/Wiki-555555?style=for-the-badge)](https://mryx007.github.io/FrankyRenderer/?lang=en)

## Screenshots

Click a preview to open the full-size image. The screenshots show example settings, not recommended presets.

<table>
  <tr>
    <td align="center"><a href="https://raw.githubusercontent.com/mryx007/FrankyRenderer/main/docs/screenshots/general.png"><img src="docs/screenshots/general.png" width="240" alt="General"></a><br><sub>General</sub></td>
    <td align="center"><a href="https://raw.githubusercontent.com/mryx007/FrankyRenderer/main/docs/screenshots/scaling.png"><img src="docs/screenshots/scaling.png" width="240" alt="Scaling"></a><br><sub>Scaling</sub></td>
    <td align="center"><a href="https://raw.githubusercontent.com/mryx007/FrankyRenderer/main/docs/screenshots/color-calibration.png"><img src="docs/screenshots/color-calibration.png" width="240" alt="Color calibration"></a><br><sub>Color calibration</sub></td>
  </tr>
  <tr>
    <td align="center"><a href="https://raw.githubusercontent.com/mryx007/FrankyRenderer/main/docs/screenshots/hdr.png"><img src="docs/screenshots/hdr.png" width="240" alt="HDR"></a><br><sub>HDR</sub></td>
    <td align="center"><a href="https://raw.githubusercontent.com/mryx007/FrankyRenderer/main/docs/screenshots/shaders.png"><img src="docs/screenshots/shaders.png" width="240" alt="Shaders"></a><br><sub>Shaders</sub></td>
    <td align="center"><a href="https://raw.githubusercontent.com/mryx007/FrankyRenderer/main/docs/screenshots/profiles.png"><img src="docs/screenshots/profiles.png" width="240" alt="Profiles"></a><br><sub>Profiles</sub></td>
  </tr>
</table>

<a href="https://mryx007.github.io/FrankyRenderer/?lang=en"><img src="docs/screenshots/wiki.webp" alt="FrankyRenderer Wiki: the settings explained in simple words, with pictures"></a>

<a href="https://mryx007.github.io/FrankyRenderer/?lang=en"><img src="https://img.shields.io/badge/Wiki-555555?style=for-the-badge" height="42" alt="Wiki"></a>&ensp;
<a href="https://mryx007.github.io/FrankyRenderer/?lang=en"><img src="https://img.shields.io/badge/English-57458C?style=for-the-badge" height="42" alt="English"></a>&ensp;
<a href="https://mryx007.github.io/FrankyRenderer/?lang=de"><img src="https://img.shields.io/badge/Deutsch-80530C?style=for-the-badge" height="42" alt="Deutsch"></a>&ensp;
<a href="https://mryx007.github.io/FrankyRenderer/?lang=zh"><img src="https://img.shields.io/badge/%E4%B8%AD%E6%96%87-9B2F3F?style=for-the-badge" height="42" alt="中文"></a>&ensp;
<a href="https://mryx007.github.io/FrankyRenderer/?lang=ru"><img src="https://img.shields.io/badge/%D0%A0%D1%83%D1%81%D1%81%D0%BA%D0%B8%D0%B9-1F6F6F?style=for-the-badge" height="42" alt="Русский"></a>

## Features

### ![Video input and output](https://img.shields.io/badge/Video%20input%20and%20output-5B7290?style=for-the-badge)

- DirectShow renderer for Windows x64 with libplacebo and Direct3D 11.
- D3D11 and CPU input; Ctrl+J shows which is used.
- 8- to 16-bit input: NV12, P010/P012/P016, YUV, RGB and grayscale.
- 8-bit, 10-bit or 16-bit float output, with RGB levels, dither depth and frames in flight.
- Display mode switching like madVR, per display, restored afterwards.
- Frame stepping in MPC-HC and MPC-BE.
- Player subtitles via D3D11, and XySubFilter.

---

### ![Dolby Vision and HDR metadata](https://img.shields.io/badge/Dolby%20Vision%20and%20HDR%20metadata-5B7290?style=for-the-badge)

- Dolby Vision Profile 5.
- Dolby Vision Profile 7 FEL and MEL, also UHD Blu-ray `.m2ts` and `.mpls`, no extra filter.
- Dolby Vision Profile 8.1, 8.2 and 8.4.
- HDR10 and HDR10+ with its tone-mapping curve.
- Reads Dolby Vision and HDR10+ from the file if the decoder drops it.

---

### ![Scaling and Smooth Motion](https://img.shields.io/badge/Scaling%20and%20Smooth%20Motion-5B7290?style=for-the-badge)

- Separate image and chroma scalers for up- and downscaling.
- EWA Lanczos / Jinc, Lanczos, Spline, Mitchell, Bicubic, Robidoux and more.
- Custom filter editor: kernel, window, radius, blur, taper, anti-ringing, EWA.
- Anti-ringing and downscaling anti-aliasing.
- Smooth Motion with selectable mixers, "Present in Advance" and "Oversample Threshold".
- NVIDIA RTX Video Super Resolution for SDR and HDR10.

---

### ![Image processing](https://img.shields.io/badge/Image%20processing-5B7290?style=for-the-badge)

- Debanding and Adaptive Sharpen.
- Bwdif and Yadif deinterlacing, automatic or manual field order.
- Blue-noise, ordered, random and error diffusion dithering, optionally temporal.
- Waveform, histogram, RGB parade, false colour and gray ramp.

---

### ![HDR and colour mapping](https://img.shields.io/badge/HDR%20and%20colour%20mapping-5B7290?style=for-the-badge)

- HDR passthrough, tone mapping to the display's peak, or to SDR.
- NVIDIA HDR10 passthrough without Windows HDR, across displays.
- RTX Video HDR for SDR videos.
- Switches Windows HDR on for HDR videos and back afterwards.
- Spline, BT.2390, BT.2446A, Reinhard, Mobius, Hable and ST 2094 curves.
- Each curve fine-tunable: knee, slope, contrast and more.
- Peak detection per scene, with smoothing and scene-change detection.
- Uses Dolby Vision and HDR10+ scene brightness.
- Set SDR brightness and display peak, or override the video's peak.
- Contrast recovery for detail lost in tone mapping.
- Gamut mapping and compression, LUT size and tricubic interpolation.
- HDR shadows, midtones and highlights: exposure, contrast and saturation.
- Inverse tone mapping, gamut expansion, metadata choice and clipping view.

---

### ![Colour adjustment and calibration](https://img.shields.io/badge/Colour%20adjustment%20and%20calibration-5B7290?style=for-the-badge)

- Brightness, contrast, saturation, gamma, hue and colour temperature.
- Display gamut from BT.709 to DCI-P3 and BT.2020.
- Display gamma (1.80–2.80 or BT.1886) and SDR gamma processing.
- ICC profiles with selectable rendering intent.
- `.cube` LUTs, also from the video folder.

---

### ![Shader chain](https://img.shields.io/badge/Shader%20chain-5B7290?style=for-the-badge)

- 23 bundled mpv shaders, with authors and licenses kept:
  - Upscaling: FSRCNNX, AiUpscale, RAVU Zoom (R3, AR R3), Anime4K, ArtCNN, CuNNy
  - Chroma: KrigBilateral, CfL Prediction
  - Sharpening and detail: AMD CAS, Guided Detail Enhance, Clarity
  - Cleanup: FineDehalo, Anti-Ringing, PixelClipper
  - Denoising and debanding: NLMeans, Bilateral Denoise, Chroma Denoise, hdeband, neo-f3kdb
  - Downscaling: SSimDownscaler, DPID
- Your own mpv shaders and packs from `shaders\Custom`.
- Parameters per shader, automatic or manual order.
- Shaders also work with RTX Video HDR.

---

### ![Black bars and zoom](https://img.shields.io/badge/Black%20bars%20and%20zoom-5B7290?style=for-the-badge)

- Detects hardcoded black bars, ignores end credits.
- Follows bars that change during the film, e.g. IMAX scenes.
- Crop and zoom to fit or fill.
- Picture can sit at the top or bottom, e.g. for a 2.35:1 screen.
- Burned-in subtitles in the bars stay visible.
- Adjustable threshold.

---

### ![Profiles and displays](https://img.shields.io/badge/Profiles%20and%20displays-5B7290?style=for-the-badge)

- Profiles by folder, file, Blu-ray ISO, display, resolution, frame rate or dynamic range (SDR, HDR10, HDR10+, HLG, Dolby Vision); only differences stored.
- Own shortcut per profile.
- Settings per display or shared.
- Export and import everything in one INI file.

---

### ![Settings and diagnostics](https://img.shields.io/badge/Settings%20and%20diagnostics-5B7290?style=for-the-badge)

- Settings menu with themes and own colours, in English, Czech, French, German, Japanese, Korean, Russian and Chinese; more on Weblate.
- Quality presets, "Measure this PC" and Custom.
- A shortcut for any setting.
- Ctrl+J statistics: display, video, audio, bitrate, processing, performance and HDR scene brightness, on the picture or in the black bars.
- Remote control channel: change settings, switch profiles, read status.
- Diagnostic log and report for bug reports.

## Installation

Tested on **Windows 11 x64**. Windows 10 x64 is expected to work and has yet to be tested.

| Player | Minimum version |
| --- | --- |
| [MPC-BE](https://github.com/Aleksoid1978/MPC-BE/releases/latest) | 1.9.3 |
| [MPC-HC](https://github.com/clsid2/mpc-hc/releases/) | 2.8.5.14 |
| [PotPlayer](https://t1.daumcdn.net/potplayer/beta/PotPlayerSetup64.exe) | 261030 Beta 64-bit |

1. Close your player and extract the [latest release ZIP](https://github.com/mryx007/FrankyRenderer/releases/latest) to a folder you can keep in place.
2. Run `Install.cmd` as administrator.
3. Reopen your player and choose **FrankyRenderer** as its video renderer.

**Settings backup.** Use **Export** and **Import** to back up or restore all display profiles in one INI file. Keep external ICC profiles and LUT files separately.

**Uninstall.** Run `Uninstall.cmd` from the installation folder.

## Feedback and translations

Use [Issues](https://github.com/mryx007/FrankyRenderer/issues) to report bugs.

Help translate the settings menu on [Weblate](https://hosted.weblate.org/projects/frankyrenderer/). New translations reach Nightly builds first.

[![Translation status](https://hosted.weblate.org/widget/frankyrenderer/svg-badge.svg)](https://hosted.weblate.org/projects/frankyrenderer/)
