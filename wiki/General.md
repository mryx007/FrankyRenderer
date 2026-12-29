**English** · [Deutsch](DE-General.md) · [中文](ZH-General.md) · [Русский](RU-General.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Sources](Sources.md)

Output, image analysis, background, display modes and menu appearance.

**On this page**

- [Everyday examples](#general-examples)
- [Output](#general-output)
- [Image Analysis](#general-image-analysis)
- [Display Mode](#general-display-mode)
- [Diagnostics](#general-diagnostics)
- [Background & Transparency](#general-background-transparency)
- [Appearance](#general-themes)

<a id="general-examples"></a>

## Everyday examples

Examples from everyday viewing. Change one setting at a time and compare the same scene.

| Situation | Setting | What to check |
| --- | --- | --- |
| On the TV, black looks gray and the whole picture looks flat. | Set [RGB Output Levels](#general-output-rgb-output-levels) to the other value, such as **TV Levels (16–235)** instead of **PC Levels (0–255)**. | Night skies and dark clothing should be deep black and still show detail. |
| Shadows disappear completely and bright clouds look blown out. | Check [RGB Output Levels](#general-output-rgb-output-levels) as well. | Display, GPU driver and FrankyRenderer must use the same range. |
| Movies judder during camera pans on a 60 Hz TV. | [Switch Display Mode in Fullscreen](#general-display-mode-switch-display-mode-in-fullscreen) **On**, [Allowed Modes](#general-display-mode-allowed-modes) `23, 24, 50, 59, 60`. | Ctrl+J shows the new refresh rate. A 23.976 fps movie then plays at 23.976 Hz. |
| After the switch, the first seconds are missing because the TV is still black. | Set [Pause After Switching](#general-display-mode-pause-after-switching-seconds) to 3 to 5 seconds. | Playback should start only once the picture is back. |
| With CinemaScope movies, the Ctrl+J statistics are small. | [Statistics Over Bottom Bar](#general-image-analysis-statistics-over-bottom-bar) **On** (the default). | The statistics may then cover the black bar below the picture and need less shrinking. |
| You want to see whether highlights or shadows are clipped. | [Image Analysis](#general-image-analysis-image-analysis) **On**, for example with the histogram or false color. | Turn it off again for normal viewing. |
| Something goes wrong and you want to report it. | [Diagnostic Log](#general-diagnostics-diagnostic-log) **On**, restart the player, reproduce the problem, then [Save Report](#general-diagnostics-save-report). | The report is saved to the desktop. |

<a id="general-output"></a>

## Output

Match the RGB output levels to the display input. A mismatch can wash out blacks or clip shadow and highlight detail.

![With the wrong RGB range, black looks gray (left) or dark and bright details disappear (right)](images/rgb-range-719x153.webp)

With the wrong RGB range, black looks gray (left) or dark and bright details disappear (right).

| Setting | What it does |
| --- | --- |
| <a id="general-output-output-texture-format"></a>**Output Texture Format** | Precision of the finished picture that goes to the display. **Auto (Display)** is recommended. See [Which output format should I choose?](#choosing-output-format) |
| <a id="general-output-rgb-output-levels"></a>**RGB Output Levels** | Sets the relationship between black, white and the numerical RGB signal range. PC Levels uses the full RGB range; TV Levels reserves the end regions. |
| <a id="general-output-dither-target-bit-depth"></a>**Dither Target Bit Depth** | Tells [dithering](Processing.md#processing-dithering) how many levels the display shows. **Auto (Output Texture)** follows the output format and is recommended. Set **8 Bit** or **10 Bit** only when the display connection uses a different depth than the output format. **4–6 Bit** make the dithering clearly visible, only for comparisons. **12 Bit** and **16 Bit** practically turn dithering off on normal displays. |
| <a id="general-output-cpu-queue"></a><a id="general-output-max-frames-in-flight"></a>**CPU Queue** | Decoded pictures kept ready (1–32, default 16). More smooths over short decoder hiccups, for example 4K HEVC on a busy CPU, but uses more memory. Keep the default unless you have a reason. |
| <a id="general-output-gpu-queue"></a>**GPU Queue** | Pictures that Smooth Motion uploads to the GPU ahead (2–16, default 8). More absorbs upload peaks but uses more video memory. On GPUs with little video memory, such as integrated graphics, try 4. |

<a id="choosing-output-format"></a>

### Which output format should I choose?

**Start with Auto (Display).** The other choices are for special cases.

![A tiny part of a gradient: 10 bit has four small steps where 8 bit has one large step](images/bit-depth-719x240.webp)

A tiny part of a gradient: 10 bit has four small steps where 8 bit has one large step. That is why 10 bit shows fewer bands.

| Format | When to use it and what changes |
| --- | --- |
| **Auto (Display)** | First choice. 8-bit when the display receives 8 bits, otherwise 10-bit. |
| **8-bit Integer (SDR)** | Forces 8 bits for SDR. For displays, capture tools or drivers that have trouble with 10 bits. |
| **Prefer 10-bit Integer** | 10 bits whenever the system allows. Only useful if the display really receives 10 bits; check this in the graphics driver. |
| **Prefer 16-bit Float** | Highest precision. The picture looks the same as with 10-bit, but it uses more video memory. Mainly for testing. |

<a id="general-image-analysis"></a>

## Image Analysis

The Ctrl+J statistics and image analysis appear directly over the video.

![The image analysis with an HDR sunset](images/image-analysis-720x624.webp)

The image analysis with an HDR sunset. Blue is before tone mapping, yellow after it. At the bottom right, false colors show how bright each area is.

| Setting | What it does |
| --- | --- |
| <a id="general-image-analysis-image-analysis"></a>**Image Analysis** | **On** shows analysis overlays such as a waveform, histogram or false color over the video. **Off** hides the analysis overlay. |
| <a id="general-image-analysis-statistics-over-top-bar"></a>**Statistics Over Top Bar** | Ctrl+J may start in the black bar above the picture, at the top of the window. Off by default, so the statistics start inside the picture. |
| <a id="general-image-analysis-statistics-over-bottom-bar"></a><a id="general-image-analysis-statistics-text-size"></a><a id="general-image-analysis-statistics-in-video-area"></a>**Statistics Over Bottom Bar** | Ctrl+J may reach down over the black bar below the picture. On by default. Off keeps the statistics inside the picture; with many rows the text then gets smaller on wide movies. The text size is automatic. |

<a id="general-display-mode"></a>

## Display Mode

Use only modes your display supports over its current connection. Leaving fullscreen or stopping playback restores the previous mode.

![Diagram: a movie with 24 frames per second](images/display-mode-719x163.webp)

Diagram: a movie with 24 frames per second. At 60 Hz the frames stay for different times, which causes judder. At 24 Hz each one stays equally long.

![Which refresh rate fits which video](images/fps-hz-719x172.webp)

Which refresh rate fits which video. Green: every frame stays equally long. Red: some frames stay longer, which can cause judder.

| Setting | What it does |
| --- | --- |
| <a id="general-display-mode-switch-display-mode-in-fullscreen"></a>**Switch Display Mode in Fullscreen** | **On** uses a suitable mode from Allowed Modes in fullscreen and restores the previous mode afterwards. **Off** keeps the current display mode. |
| <a id="general-display-mode-allowed-modes"></a>**Allowed Modes** | Lists the display modes that automatic fullscreen switching may select. Examples are 2160p23, 2160p24, 2160p50 and 2160p60; use the resolution appropriate for your display. |
| <a id="general-display-mode-pause-after-switching-seconds"></a>**Pause After Switching (seconds)** | Allows the display time to resynchronise after a fullscreen mode change before playback continues. |

<a id="general-diagnostics"></a>

## Diagnostics

| Setting | What it does |
| --- | --- |
| <a id="general-diagnostics-diagnostic-log"></a>**Diagnostic Log** | **On** logs the next player start for troubleshooting, then resets to Off. **Off** leaves the next player start unlogged. |
| <a id="general-diagnostics-save-report"></a>**Save Report** | Saves a diagnostic text report on the desktop. It combines renderer settings, system/player information and the available session log. |

<a id="general-background-transparency"></a>

## Background & Transparency

![Background Red / Green / Blue: the color of the uncovered borders](images/background-719x156.webp)

**Background Red / Green / Blue**: the color of the uncovered borders.

![Corner Rounding with 0, 0.15 and 0.5](images/corner-rounding-719x156.webp)

**Corner Rounding** with 0, 0.15 and 0.5.

![Tile Size with 16 and 96, behind a picture with transparent corners](images/checkerboard-719x225.webp)

**Tile Size** with 16 and 96, behind a picture with transparent corners.

| Setting | What it does |
| --- | --- |
| <a id="general-background-transparency-background-red"></a>**Background Red** | Sets the red component of the renderer background, on a normalized scale from 0 to 1. The background is used for uncovered output areas and transparent pixels. |
| <a id="general-background-transparency-background-green"></a>**Background Green** | Sets the green component of the renderer background, on a normalized scale from 0 to 1. The background is used for uncovered output areas and transparent pixels. |
| <a id="general-background-transparency-background-blue"></a>**Background Blue** | Sets the blue component of the renderer background, on a normalized scale from 0 to 1. The background is used for uncovered output areas and transparent pixels. |
| <a id="general-background-transparency-background-transparency"></a>**Background Transparency** | Sets the alpha/transparency of the rendered background. Zero is opaque and one is fully transparent. |
| <a id="general-background-transparency-corner-rounding"></a>**Corner Rounding** | Rounds the corners of the rendered image. Increasing the value removes a larger curved area at each corner and exposes the background or transparent region there. |
| <a id="general-background-transparency-skip-target-clearing"></a>**Skip Target Clearing** | **Off (default)** clears the background around the video. **On** skips clearing, so old pixels can remain around the edges. |
| <a id="general-background-transparency-blend-against-tiles"></a>**Blend Against Tiles** | **On** shows a checkerboard behind transparent parts of the picture. **Off (default)** uses the normal background. |
| <a id="general-background-transparency-light-tile-red"></a>**Light Tile Red** | Sets the red channel of the light squares used by Blend Against Tiles. Values are normalized from 0 to 1. |
| <a id="general-background-transparency-light-tile-green"></a>**Light Tile Green** | Sets the green channel of the light squares used by Blend Against Tiles. Values are normalized from 0 to 1. |
| <a id="general-background-transparency-light-tile-blue"></a>**Light Tile Blue** | Sets the blue channel of the light squares used by Blend Against Tiles. Values are normalized from 0 to 1. |
| <a id="general-background-transparency-dark-tile-red"></a>**Dark Tile Red** | Sets the red channel of the dark squares used by Blend Against Tiles. Values are normalized from 0 to 1. |
| <a id="general-background-transparency-dark-tile-green"></a>**Dark Tile Green** | Sets the green channel of the dark squares used by Blend Against Tiles. Values are normalized from 0 to 1. |
| <a id="general-background-transparency-dark-tile-blue"></a>**Dark Tile Blue** | Sets the blue channel of the dark squares used by Blend Against Tiles. Values are normalized from 0 to 1. |
| <a id="general-background-transparency-tile-size-pixels"></a>**Tile Size (pixels)** | Sets the size/repeat scale of the transparency checkerboard in output pixels. Smaller values create a fine pattern; larger values create larger squares. |

<a id="general-themes"></a>

## Appearance

- **Theme** Choose Night Rose (default), Indigo, Graphite, Midnight, Ocean or Light.
- **Accent Color** Choose a color, the Windows system accent or **Theme Accent**.
- **Window Background**, **Menu Text**, **Menu Highlights** Pick your own colors for the menu. **Use Theme Colors** returns to the theme's colors.
- **Language** Auto follows Windows. Available languages depend on the build.
- **Remember Last Page** With **On**, the menu reopens at the last page, tab and scroll position. With **Off**, it opens the start view.
- **Show Sidebar** Shows the page icons on the left. With **Off**, choose pages from the page menu in the title.

---

[← Home](Home.md) · [Processing →](Processing.md)
