**English** · [Deutsch](DE-Color-Management.md) · [中文](ZH-Color-Management.md) · [Русский](RU-Color-Management.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Sources](Sources.md)

**Menu path** Color > Calibration. Match colors to your display.

**On this page**

- [Everyday examples](#color-management-examples)
- [Display](#color-management-display)
- [ICC Profile](#color-management-icc-profile)
- [3D LUT](#color-management-3d-lut)
- [HDR 3D LUT](#color-management-hdr-3d-lut)

<a id="color-management-examples"></a>

## Everyday examples

Examples from everyday viewing. Change one setting at a time and compare the same scene.

| Situation | Setting | What to check |
| --- | --- | --- |
| You calibrated your monitor with a meter, for example with DisplayCAL. | Choose the [ICC Profile File](#color-management-icc-profile-icc-profile-file) and set [Enable ICC Profile](#color-management-icc-profile-enable-icc-profile) **On**. | Do not apply the same correction again with a 3D LUT or in the GPU driver. |
| Wide-gamut monitor: faces look red and grass glows neon green. | Set [Display Gamut](#color-management-display-display-gamut) to match, for example **P3-D65**. | Only in the monitor's native mode, not in its sRGB mode. |
| The TV is set to gamma 2.4 for a dark room. | [Display Gamma](#color-management-display-display-gamma) **2.40**. | The value must match the TV's setting. |
| OLED TV with Display Gamma **BT.1886**. | [Display Contrast](#color-management-display-display-contrast) **0**. | 0 stands for infinite contrast. |
| The monitor uses gamma 2.2, but movies should look like on a 2.4 display. | [Display Gamma](#color-management-display-display-gamma) **2.20**, [SDR Gamma Processing](#color-management-display-sdr-gamma-processing) **2.40**. | Dark scenes become slightly richer. |
| HDR movies on an SDR monitor should look richer in a dark room. | [HDR to SDR Gamma Processing](#color-management-display-hdr-to-sdr-gamma-processing) **2.40**, or **Like SDR** to use the SDR value. | The same value as Display Gamma changes nothing. |
| A movie should play with its own color LUT. | [LUT from Video Folder](#color-management-3d-lut-lut-from-video-folder) **On**, put **Movie.cube** next to **Movie.mkv**. | [Enable 3D LUT](#color-management-3d-lut-enable-3d-lut) must be on. |

<a id="color-management-display"></a>

## Display

**Ctrl+J** shows the source gamma and, when available, the output gamma.

**Display Gamut**

![On a P3 screen without its own sRGB mode: with BT.709 the colors look too strong, with P3-D65 they are right](images/display-gamut-719x219.webp)

On a P3 screen without its own sRGB mode: with **BT.709** the colors look too strong, with **P3-D65** they are right.

**Color ranges compared**

![The color ranges compared](images/gamut-triangles-629x415.webp)

The color ranges compared. A larger triangle contains more colors.

**Display Gamma**

![The Display Gamma curves in the dark half: a higher number makes dark areas darker](images/gamma-curves-719x310.webp)

The **Display Gamma** curves in the dark half: a higher number makes dark areas darker.

**Share of BT.2020**

![How much of BT.2020 the smaller color ranges cover](images/gamut-coverage-719x79.webp)

How much of BT.2020 the smaller color ranges cover.

**BT.1886 and screen contrast**

![Calculated dark tones with BT.1886 for three screen contrasts: the lower the contrast, the more dark areas are brightened so that details stay visible](images/display-contrast-719x260.webp)

Calculated dark tones with BT.1886 for three screen contrasts. The lower the contrast, the more dark areas are brightened. This keeps details visible.

| Setting | What it does |
| --- | --- |
| <a id="color-management-display-display-gamut"></a>**Display Gamut** | The colors your display shows. Not available while an ICC profile is used. **BT.709** (default) fits normal monitors and TVs in sRGB mode. **P3-D65 (Display P3)** fits wide-gamut monitors and TVs in their native mode, so colors do not look oversaturated. **BT.2020** is only for displays that really cover it. **DCI-P3 (DCI white)** is for cinema projectors; its white looks greenish on a monitor. **SMPTE C** and **EBU / PAL** are for old NTSC and PAL tube displays. |
| <a id="color-management-display-display-gamma"></a>**Display Gamma** | How the display decodes the SDR signal. You can choose Auto, 1.80 to 2.80 or BT.1886. |
| <a id="color-management-display-display-contrast"></a>**Display Contrast** | Contrast ratio of the display for the BT.1886 curve. The black level affects the shape of that curve. |
| <a id="color-management-display-sdr-gamma-processing"></a>**SDR Gamma Processing** | Makes SDR look like the chosen gamma on the calibrated display. Off keeps the normal SDR processing. |
| <a id="color-management-display-hdr-to-sdr-gamma-processing"></a>**HDR to SDR Gamma Processing** | The same for HDR on an SDR display: the tone mapped picture looks like the chosen gamma. **Off** leaves it as tone mapped, **Like SDR** follows SDR Gamma Processing. |

<a id="color-management-icc-profile"></a>

## ICC Profile

An ICC profile describes how the display reproduces color. If several active corrections fix the same issue, the effect can become too strong.

| Setting | What it does |
| --- | --- |
| <a id="color-management-icc-profile-icc-profile-file"></a>**ICC Profile File** | The ICC/ICM profile of your display or target color space. It describes color behavior and is not an enhancement preset. |
| <a id="color-management-icc-profile-enable-icc-profile"></a>**Enable ICC Profile** | **On** corrects colors on SDR output with a valid ICC profile. **Off** skips that correction. |
| <a id="color-management-icc-profile-icc-rendering-intent"></a>**ICC Rendering Intent** | How the profile handles colors near or outside the display gamut. Relative Colorimetric keeps the relations of colors inside the gamut and moves the others to its boundary. Perceptual uses the profile’s perceptual treatment for the whole picture. |

<a id="color-management-3d-lut"></a>

## 3D LUT

A 3D LUT maps input colors to new colors. With **LUT from Video Folder**, a file such as **Film.cube** matches **Film.mkv**.

![Example of a 3D LUT that makes bright areas warmer](images/lut-719x219.webp)

Example of a 3D LUT that makes bright areas warmer.

| Setting | What it does |
| --- | --- |
| <a id="color-management-3d-lut-lut-file"></a>**LUT File** | An external .cube 3D LUT. It maps combinations of red, green and blue to new ones, for calibration or a certain look. |
| <a id="color-management-3d-lut-enable-3d-lut"></a>**Enable 3D LUT** | **On** applies the 3D LUT at the stage set by LUT Type. **Off** skips it. |
| <a id="color-management-3d-lut-lut-from-video-folder"></a>**LUT from Video Folder** | **On** looks for a matching .cube file beside the video, then for a single one in the folder. With **Off** or no clear match, the chosen LUT file is used. **Enable 3D LUT** must be on. |
| <a id="color-management-3d-lut-lut-type"></a>**LUT Type** | Where and in which RGB form the LUT is applied. Default (SDR Calibration) keeps FrankyRenderer’s normal output-calibration slot. |

<a id="color-management-hdr-3d-lut"></a>

## HDR 3D LUT

FrankyRenderer uses this LUT when it outputs HDR, for example to calibrate an HDR display.

| Setting | What it does |
| --- | --- |
| <a id="color-management-hdr-3d-lut-hdr-lut-file"></a>**HDR LUT File** | Selects a .cube 3D LUT for HDR output. It must be made for a PQ BT.2020 signal; a LUT for SDR does not fit here. |
| <a id="color-management-hdr-3d-lut-enable-hdr-3d-lut"></a>**Enable HDR 3D LUT** | For Windows HDR output. **On** applies the HDR LUT to the final PQ BT.2020 signal. It does not affect SDR output; use the [3D LUT](#color-management-3d-lut) above for that. |

---

[← Color Adjustment](Color-Adjustment.md) · [HDR & Color Mapping →](HDR-and-Color-Mapping.md)
