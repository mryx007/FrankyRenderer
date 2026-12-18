# FrankyRenderer

**A video renderer for Windows 11 x64, powered by libplacebo and Direct3D 11.** Works with MPC-BE, MPC-HC and PotPlayer.

After years of using madVR, I wanted to build my own renderer. I used libplacebo for scaling, HDR tone mapping and color management and reused a few pieces of code from MPC Video Renderer. I named it Franky after Frankenstein, who also built something new from existing parts.

[![Download latest release](https://img.shields.io/badge/Download-latest%20release-1F6F43?style=for-the-badge)](https://github.com/mryx007/FrankyRenderer/releases/latest)&ensp; [![Download latest nightly](https://img.shields.io/badge/Download-latest%20nightly-3155BA?style=for-the-badge)](https://github.com/mryx007/FrankyRenderer-Nightly/releases/latest)

[![Installation](https://img.shields.io/badge/Installation-245A85?style=for-the-badge)](#installation)&ensp; [![English guide](https://img.shields.io/badge/English%20guide-57458C?style=for-the-badge)](https://mryx007.github.io/FrankyRenderer/?lang=en)&ensp; [![Deutsche Anleitung](https://img.shields.io/badge/Deutsche%20Anleitung-80530C?style=for-the-badge)](https://mryx007.github.io/FrankyRenderer/)

## Screenshots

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

Click a preview to open the full-size image. The screenshots show example settings, not recommended presets.

## Features

### ![Video input and output](https://img.shields.io/badge/Video%20input%20and%20output-5B7290?style=for-the-badge)

- DirectShow renderer for Windows x64: libplacebo processing, Direct3D 11 output.
- D3D11 decoder textures and CPU input; Ctrl+J shows the active path.
- 8- to 16-bit input: NV12, P010/P012/P016, planar and packed YUV, RGB and grayscale.
- Output as 8-bit, 10-bit or 16-bit float (or automatic), with adjustable RGB levels, dither depth and frames in flight.
- Display mode switching in fullscreen like madVR: allowed modes per display, original mode restored, optional pause while the TV resyncs.
- Frame stepping in MPC-HC and MPC-BE.
- D3D11 subtitles from the player, and XySubFilter.

---

### ![Dolby Vision and HDR metadata](https://img.shields.io/badge/Dolby%20Vision%20and%20HDR%20metadata-5B7290?style=for-the-badge)

- Dolby Vision Profile 5.
- Dolby Vision Profile 7 FEL and MEL from local files, including UHD Blu-ray `.m2ts` clips and `.mpls` playlists, without an extra filter.
- Dolby Vision Profile 8.1 (HDR10 base), 8.2 (SDR base) and 8.4 (HLG base).
- HDR10 and HDR10+, including the HDR10+ tone-mapping curve.
- Dolby Vision and HDR10+ metadata is read from the file when the decoder does not pass it on.

---

### ![Scaling and Smooth Motion](https://img.shields.io/badge/Scaling%20and%20Smooth%20Motion-5B7290?style=for-the-badge)

- Separate filters for image and chroma upscaling and downscaling.
- EWA Lanczos / Jinc, Lanczos, Spline, Mitchell, Bicubic, Robidoux and more.
- Custom filter editor: kernel, window, radius, blur, taper, anti-ringing and EWA mode.
- Anti-ringing strength and downscaling anti-aliasing.
- Smooth Motion through frame mixing, with selectable mixers, "Present in Advance" and "Oversample Threshold".
- NVIDIA RTX Video Super Resolution through the driver, for SDR and HDR10.

---

### ![Image processing](https://img.shields.io/badge/Image%20processing-5B7290?style=for-the-badge)

- Debanding and Adaptive Sharpen.
- Bwdif and Yadif deinterlacing, automatic or manual field order.
- Blue-noise, ordered, random and error diffusion dithering, optionally temporal.
- Analysis overlay: waveform, histogram, RGB parade, false colour and gray ramp.

---

### ![HDR and colour mapping](https://img.shields.io/badge/HDR%20and%20colour%20mapping-5B7290?style=for-the-badge)

- HDR passthrough, tone mapping to the display's peak, or tone mapping to SDR.
- NVIDIA HDR10 passthrough without turning on Windows HDR; follows the video between displays.
- RTX Video HDR for SDR videos.
- "Switch Windows HDR": on for HDR videos, off for SDR, restored afterwards.
- Tone mapping to your display's real peak brightness, with Spline, BT.2390, BT.2446A, Reinhard, Mobius, Hable and ST 2094 curves.
- Fine-tune each curve: knee, slope, contrast and more.
- Peak detection measures every scene and adapts tone mapping to it, with smoothing and scene-change detection.
- Uses the scene brightness from Dolby Vision and HDR10+ metadata.
- Set the SDR brightness and your display's HDR peak, or override the video's peak.
- Contrast recovery brings back detail that tone mapping flattens.
- Gamut mapping and compression, LUT resolution and tricubic interpolation.
- HDR shadows, midtones and highlights, each with exposure, contrast and saturation.
- Inverse tone mapping, gamut expansion, metadata selection and clipping visualization.

---

### ![Colour adjustment and calibration](https://img.shields.io/badge/Colour%20adjustment%20and%20calibration-5B7290?style=for-the-badge)

- Brightness, contrast, saturation, gamma, hue and colour temperature.
- Display gamut (BT.709 to DCI-P3 and BT.2020) for wide-gamut displays.
- Display gamma (1.80–2.80 or BT.1886) for HDR to SDR, and SDR gamma processing.
- ICC profiles with selectable rendering intent.
- `.cube` LUTs, also picked up from the video folder.

---

### ![Shader chain](https://img.shields.io/badge/Shader%20chain-5B7290?style=for-the-badge)

- 23 bundled mpv shaders, with authors and licenses kept:
  - Upscaling: FSRCNNX, AiUpscale, RAVU Zoom (R3, AR R3), Anime4K, ArtCNN, CuNNy
  - Chroma: KrigBilateral, CfL Prediction
  - Sharpening and detail: AMD CAS, Guided Detail Enhance, Clarity
  - Cleanup: FineDehalo, Anti-Ringing, PixelClipper
  - Denoising and debanding: NLMeans, Bilateral Denoise, Chroma Denoise, hdeband, neo-f3kdb
  - Downscaling: SSimDownscaler, DPID
- Your own mpv shaders and packs (such as Anime4K) from `shaders\Custom`.
- Parameters per shader, automatic or manual order.
- Shaders compile in the background, so playback does not freeze.
- Shaders also work with RTX Video HDR.

---

### ![Black bars and zoom](https://img.shields.io/badge/Black%20bars%20and%20zoom-5B7290?style=for-the-badge)

- Detects hardcoded black bars; end credits are not mistaken for them.
- Crop and zoom to fit or fill the screen.
- Adjustable threshold; subtitles in the bars stay visible.

---

### ![Profiles and displays](https://img.shields.io/badge/Profiles%20and%20displays-5B7290?style=for-the-badge)

- Profiles switch by video folder, single file, Blu-ray ISO, display, resolution, frame rate or dynamic range (SDR, HDR10, HDR10+, HLG, Dolby Vision) and only store what differs.
- Each profile can have its own shortcut.
- Separate settings per display, or the same on all.
- Export and import everything in one INI file.

---

### ![Settings and diagnostics](https://img.shields.io/badge/Settings%20and%20diagnostics-5B7290?style=for-the-badge)

- Settings menu with themes and your own colours, in English, Czech, French, German, Japanese, Korean, Russian and Chinese (Simplified); more on Weblate.
- Quality presets, "Measure this PC" and Custom.
- Search, descriptions, defaults and ranges, Reset Page and Reset All.
- A shortcut for any setting.
- The menu reopens on the last page; the sidebar can be hidden.
- Background colour and quality/performance options.
- Ctrl+J statistics: display, video, audio, bitrate, processing and performance, Dolby Vision and HDR10+ scene brightness; on the picture or in the black bars.
- Control channel for remote apps: change settings, switch profiles and read status during playback.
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
