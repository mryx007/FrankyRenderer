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

| Setting | What it does |
| --- | --- |
| <a id="general-output-output-texture-format"></a>**Output Texture Format** | Precision of the finished picture that goes to the display. **Auto (Display)** is recommended. See [Which output format should I choose?](#choosing-output-format) |
| <a id="general-output-rgb-output-levels"></a>**RGB Output Levels** | Sets how black and white map to the RGB signal range. PC Levels uses the full range, TV Levels keeps the ends free. |
| ![With the wrong RGB range, black looks gray (left) or dark and bright details disappear (right)](images/rgb-range-719x153.webp) | With the wrong RGB range, black looks gray (left) or dark and bright details disappear (right). |
| <a id="general-output-dither-target-bit-depth"></a>**Dither Target Bit Depth** | Tells [dithering](Processing.md#processing-dithering) how many levels the display shows. **Auto (Output Texture)** follows the output format and is recommended. Set **8 Bit** or **10 Bit** only when the display connection uses a different depth. **4–6 Bit** make the dithering clearly visible, only for comparisons. **12 Bit** and **16 Bit** practically turn it off on normal displays. |
| <a id="general-output-cpu-queue"></a><a id="general-output-max-frames-in-flight"></a>**CPU Queue** | Decoded pictures kept ready (1–32, default 16). More smooths over short decoder hiccups, such as 4K HEVC on a busy CPU, but uses more memory. Keep the default unless you have a reason. |
| <a id="general-output-gpu-queue"></a>**GPU Queue** | Pictures that Smooth Motion uploads to the GPU ahead (2–16, default 8). More absorbs upload peaks but uses more video memory. On GPUs with little video memory, such as integrated graphics, try 4. |

<a id="choosing-output-format"></a>

### Which output format should I choose?

**Start with Auto (Display).** The other choices are for special cases.

| Format | When to use it and what changes |
| --- | --- |
| **Auto (Display)** | First choice. 8-bit when the display receives 8 bits, otherwise 10-bit. |
| **8-bit Integer (SDR)** | Forces 8 bits for SDR. For displays, capture tools or drivers that have trouble with 10 bits. |
| **Prefer 10-bit Integer** | 10 bits whenever the system allows. Only useful if the display really receives 10 bits; check this in the graphics driver. |
| ![A tiny part of a gradient: 10 bit has four small steps where 8 bit has one large step](images/bit-depth-719x240.webp) | A tiny part of a gradient: 10 bit has four small steps where 8 bit has one large step. That is why 10 bit shows fewer bands. |
| **Prefer 16-bit Float** | Highest precision. The picture looks the same as with 10-bit, but it uses more video memory. Mainly for testing. |

<a id="general-image-analysis"></a>

## Image Analysis

The Ctrl+J statistics and image analysis appear directly over the video.

| Setting | What it does |
| --- | --- |
| <a id="general-image-analysis-image-analysis"></a>**Image Analysis** | **On** shows overlays such as a waveform, histogram or false color over the video. **Off** hides them. |
| ![The image analysis with an HDR sunset](images/image-analysis-720x624.webp) | The image analysis with an HDR sunset. Blue is before tone mapping, yellow after it. At the bottom right, false colors show how bright each area is. |
| <a id="general-image-analysis-statistics-over-top-bar"></a>**Statistics Over Top Bar** | Ctrl+J may start in the black bar above the picture, at the top of the window. Off by default, so the statistics start inside the picture. |
| <a id="general-image-analysis-statistics-over-bottom-bar"></a><a id="general-image-analysis-statistics-text-size"></a><a id="general-image-analysis-statistics-in-video-area"></a>**Statistics Over Bottom Bar** | Ctrl+J may reach over the black bar below the picture. On by default. Off keeps the statistics inside the picture. With many rows the text then gets smaller on wide movies. The text size is automatic. |

<a id="general-display-mode"></a>

## Display Mode

Use only modes your display supports over its current connection. Leaving fullscreen or stopping playback restores the previous mode.

| Setting | What it does |
| --- | --- |
| <a id="general-display-mode-switch-display-mode-in-fullscreen"></a>**Switch Display Mode in Fullscreen** | **On** uses a suitable mode from Allowed Modes in fullscreen and restores the previous one afterwards. **Off** keeps the current display mode. |
| ![A car in a movie with 24 frames per second](images/display-mode-719x239.webp) | A car in a movie with 24 frames per second. The wider the box, the longer the frame stays. At 60 Hz the frames stay for different times, which causes judder. At 24 Hz each one stays equally long. |
| ![Which refresh rate fits which video](images/fps-hz-719x172.webp) | Which refresh rate fits which video. Green: every frame stays equally long. Red: some frames stay longer, which can cause judder. |
| <a id="general-display-mode-allowed-modes"></a>**Allowed Modes** | Display modes that switching in fullscreen may use, such as 2160p23, 2160p24, 2160p50 and 2160p60. Use the resolution of your display. |
| <a id="general-display-mode-pause-after-switching-seconds"></a>**Pause After Switching (seconds)** | Gives the display time to resynchronise after a mode change before playback continues. |

<a id="general-diagnostics"></a>

## Diagnostics

| Setting | What it does |
| --- | --- |
| <a id="general-diagnostics-diagnostic-log"></a>**Diagnostic Log** | **On** logs the next player start for troubleshooting, then turns itself off. **Off** logs nothing. |
| <a id="general-diagnostics-save-report"></a>**Save Report** | Saves a text report on the desktop. It holds renderer settings, system and player information and the session log, if there is one. |

<a id="general-background-transparency"></a>

## Background & Transparency

The checkerboard shows only behind transparent parts, for example with rounded corners.

| Setting | What it does |
| --- | --- |
| <a id="general-background-transparency-background-red"></a><a id="general-background-transparency-background-green"></a><a id="general-background-transparency-background-blue"></a>**Background Red / Green / Blue** | The color of the uncovered borders and behind transparent pixels. Each color has its own slider from 0 (none) to 1.0 (full strength). All three at 0 give black, all three at 1.0 give white. |
| ![Background Red / Green / Blue](images/background-719x156.webp) | |
| <a id="general-background-transparency-background-transparency"></a>**Background Transparency** | Transparency of the background. 0 is opaque, 1.0 is fully transparent. |
| <a id="general-background-transparency-corner-rounding"></a>**Corner Rounding** | Rounds the corners of the picture. Higher cuts off more of each corner and shows the background or transparent area there. |
| ![Corner Rounding](images/corner-rounding-719x156.webp) | |
| <a id="general-background-transparency-skip-target-clearing"></a>**Skip Target Clearing** | **Off (default)** clears the background around the video. **On** skips clearing, so old pixels can remain around the edges. |
| ![Skip Target Clearing](images/skip-clearing-719x224.webp) | |
| <a id="general-background-transparency-blend-against-tiles"></a>**Blend Against Tiles** | **On** shows a checkerboard behind transparent parts of the picture. **Off (default)** uses the normal background. |
| ![Blend Against Tiles](images/blend-tiles-719x224.webp) | |
| <a id="general-background-transparency-light-tile-red"></a><a id="general-background-transparency-light-tile-green"></a><a id="general-background-transparency-light-tile-blue"></a>**Light Tile Red / Green / Blue** | The color of the light tiles in the checkerboard. Each color has its own slider from 0 (none) to 1.0 (full strength). |
| ![Light Tile Red / Green / Blue](images/light-tiles-719x224.webp) | |
| <a id="general-background-transparency-dark-tile-red"></a><a id="general-background-transparency-dark-tile-green"></a><a id="general-background-transparency-dark-tile-blue"></a>**Dark Tile Red / Green / Blue** | The color of the dark tiles in the checkerboard. Each color has its own slider from 0 (none) to 1.0 (full strength). |
| ![Dark Tile Red / Green / Blue](images/dark-tile-719x224.webp) | |
| <a id="general-background-transparency-tile-size-pixels"></a>**Tile Size (pixels)** | Size of the checkerboard tiles in output pixels. Smaller gives a finer pattern, larger bigger squares. |
| ![Tile Size (pixels)](images/checkerboard-719x225.webp) | |

<a id="general-themes"></a>

## Appearance

- **Theme** Choose Night Rose (default), Indigo, Graphite, Midnight, Ocean or Light.
- **Accent Color** Choose a color, the Windows system accent or **Theme Accent**.
- **Window Background** Pick your own background color. With the gradient, it is the color at the top.
- **Background Gradient** The background slowly changes its color from top to bottom. **On** is the default and recommended. With **Off**, the whole window has one color.
- **Background Bottom** Color at the bottom of the gradient. Choose two similar colors, so that text stays easy to read everywhere.
- **Menu Text**, **Menu Highlights** Pick your own colors for text and highlights.
- **Custom Colors** With **Use Theme Colors**, the colors of the theme come back.
- **Language** Auto follows Windows. Available languages depend on the build.
- **Remember Last Page** With **On**, the menu reopens at the last page, tab and scroll position. With **Off**, it opens the start view.
- **Show Sidebar** Shows the page icons on the left. With **Off**, choose pages from the page menu in the title.
