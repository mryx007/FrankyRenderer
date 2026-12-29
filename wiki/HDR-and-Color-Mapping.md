**English** · [Deutsch](DE-HDR-and-Color-Mapping.md) · [中文](ZH-HDR-and-Color-Mapping.md) · [Русский](RU-HDR-and-Color-Mapping.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Sources](Sources.md)

**Menu path** HDR. Tone mapping fits brightness into the target range. Gamut mapping fits colors.

**On this page**

- [Everyday examples](#hdr-color-mapping-examples)
- [HDR Output](#hdr-color-mapping-hdr-output)
  - [Which tone mapping function should I choose?](#choosing-a-tone-mapping-function)
  - [Which gamut mapping function should I choose?](#choosing-a-gamut-mapping-function)
- [HDR Peak Detection](#hdr-color-mapping-hdr-peak-detection)
- [Tone Mapping Knee](#hdr-color-mapping-tone-mapping-knee)
- [Tone Mapping Constants](#hdr-color-mapping-tone-mapping-constants)
- [Contrast Recovery](#hdr-color-mapping-contrast-recovery)
- [Expansion & Metadata](#hdr-color-mapping-expansion-metadata)
- [Gamut Mapping Constants](#hdr-color-mapping-gamut-mapping-constants)
- [Mapping LUT Quality](#hdr-color-mapping-mapping-lut-quality)
- [Mapping Visualization](#hdr-color-mapping-mapping-visualization)
- [Shadows](#hdr-color-mapping-shadows)
- [Midtones](#hdr-color-mapping-midtones)
- [Highlights](#hdr-color-mapping-highlights)
- [Tone Controls](#hdr-color-mapping-tone-controls)

<a id="hdr-color-mapping-examples"></a>

## Everyday examples

Examples from everyday viewing. Change one setting at a time and compare the same scene.

| Situation | Setting | What to check |
| --- | --- | --- |
| HDR movie on a normal monitor without HDR. | [HDR Mode](#hdr-color-mapping-hdr-output-hdr-mode) **Tone Map HDR to SDR**. | Faces should look natural and bright windows should keep detail. |
| When converting to SDR, faces look too dark. | Compare [Tone Mapping Function](#hdr-color-mapping-hdr-output-tone-mapping-function) **BT.2390** with **Auto (Metadata)**. | Compare the same paused scene. |
| HDR TV with good built-in tone mapping, such as an OLED TV. | [HDR Mode](#hdr-color-mapping-hdr-output-hdr-mode) **Passthrough HDR to Display**. | The TV adapts the brightness itself. |
| HDR monitor without its own tone mapping: bright clouds and lamps blow out. | **Tone Map HDR to Display Peak**, [HDR Target Peak](#hdr-color-mapping-hdr-output-hdr-target-peak-0-auto) 0 or the monitor's value, such as 400. | Clouds should show structure. |
| Windows HDR should only be on while watching movies. | [Switch Windows HDR](#hdr-color-mapping-hdr-output-switch-windows-hdr) **Turn On** or **Turn On in Fullscreen**. | After playback, Windows returns to its previous state. |
| Normal videos should glow more on the HDR display (NVIDIA RTX). | [RTX Video HDR](#hdr-color-mapping-hdr-output-rtx-video-hdr) **On**. | Windows HDR and RTX Video HDR in the NVIDIA app must be on. |
| Normal videos look too dark while Windows HDR is on. | Raise [SDR Target Brightness](#hdr-color-mapping-hdr-output-sdr-target-brightness-nits), for example from 203 to 250. | White should look bright, not glaring. |
| A night scene with a single bright lamp looks too dark overall. | Lower [Percentile](#hdr-color-mapping-hdr-peak-detection-percentile) slightly, for example to 99.99. | Only applies when FrankyRenderer does the tone mapping. |
| Brightness visibly pumps at scene changes. | Raise [Smoothing Period](#hdr-color-mapping-hdr-peak-detection-smoothing-period). | Adaptation becomes calmer but slower. |
| Dark HDR scenes are too gloomy, the rest looks right. | Under [Shadows](#hdr-color-mapping-shadows), set **Exposure** to around +0.3. | Black should not turn gray. |
| A Dolby Vision movie (profile 7 or 8) looks different than expected. | Turn [Use Dolby Vision](#hdr-color-mapping-hdr-output-use-dolby-vision) **Off** to compare. | The HDR10 or HLG base layer then plays. |

<a id="hdr-color-mapping-hdr-output"></a>

## HDR Output

**HDR with and without tone mapping**

![HDR shown without conversion looks pale and gray (left)](images/hdr-washed-out-719x224.webp)

HDR shown without conversion looks pale and gray (left). With tone mapping it looks right (right).

| Goal | Mode |
| --- | --- |
| Let the display handle HDR | Passthrough HDR to Display |
| Fit HDR highlights to the display’s peak | Tone Map HDR to Display Peak |
| View HDR on an SDR screen | Tone Map HDR to SDR |

**Ctrl+J** shows the active HDR path and the selected tone mapping curve.

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-hdr-output-hdr-mode"></a>**HDR Mode** | Passes HDR to the display, fits highlights to its peak brightness, or converts HDR to SDR. **Passthrough** uses Windows HDR when it is on. When it is off, NVIDIA GPUs switch the display to HDR directly. Colours are then only right in fullscreen. |
| <a id="hdr-color-mapping-hdr-output-switch-windows-hdr"></a>**Switch Windows HDR** | **Do Not Change** leaves Windows HDR as it is. The Turn On modes can enable it for HDR, the Turn On/Off modes can also disable it for SDR. Fullscreen variants only turn it on in fullscreen. The original state returns after playback. **Turn On in Fullscreen** suits most desktop users. If Windows HDR is always on, keep **Do Not Change**. |
| <a id="hdr-color-mapping-hdr-output-hdr-target-peak-0-auto"></a>**HDR Target Peak (0 = Auto)** | Peak brightness for HDR tone mapping. 0 uses the value from Windows. The display’s own brightness setting is separate. |
| <a id="hdr-color-mapping-hdr-output-clipping-protection"></a><a id="hdr-color-mapping-hdr-output-sdr-target-brightness-nits"></a>**SDR Target Brightness (nits)** | Reference brightness for SDR and for converting HDR to SDR. One nit is one candela per square metre. |
| <a id="hdr-color-mapping-hdr-output-tone-mapping-function"></a>**Tone Mapping Function** | Controls how bright areas fit into the target range. The [guide below](#choosing-a-tone-mapping-function) shows when to use each curve. |
| <a id="hdr-color-mapping-hdr-output-gamut-mapping-function"></a>**Gamut Mapping Function** | Fits source colors into the range of the display. **Default (libplacebo)** is recommended. See [Which gamut mapping function should I choose?](#choosing-a-gamut-mapping-function) |
| <a id="hdr-color-mapping-hdr-output-rtx-video-hdr"></a>**RTX Video HDR** | **On** requests SDR-to-HDR conversion from the NVIDIA driver. Windows HDR and RTX Video HDR in the NVIDIA app must be on. **Off** skips it. |
| <a id="hdr-color-mapping-hdr-output-use-dolby-vision"></a>**Use Dolby Vision** | **On** processes Dolby Vision. **Off** plays the compatible HDR10 or HLG base layer of Profiles 7 and 8. Profile 5 always uses Dolby Vision. With SVP, each new picture uses the values of the nearest original one. Profile 7 then plays without its enhancement layer (FEL/MEL). |
| <a id="hdr-color-mapping-hdr-output-use-hdr10plus"></a>**Use HDR10+** | **On** uses the dynamic HDR10+ scene values from the file. **Off** plays HDR10+ as plain HDR10, for example when its HDR10+ data is faulty. Peak detection keeps working. |

<a id="choosing-a-tone-mapping-function"></a>

### Which tone mapping function should I choose?

**Start with Auto (Metadata).** For HDR on an SDR display, compare it with **BT.2390**, which is brighter. With HDR passthrough, the display handles tone mapping.

**The curves compared**

![How strongly each function darkens](images/curves-719x310.webp)

How strongly each function darkens. The higher the curve, the brighter the picture. **Clip** cuts everything off above 203 nits.

The pictures show a room and a sunset. **Spline** is always on the left, the function of the row on the right. Under **Spline** you see **Clip** on the left. The small graphic shows the shape of the curve. **Auto** usually looks like **Spline**.

| Function | When to use it and what changes |
| --- | --- |
| **Auto (Metadata)** | First choice. Usually uses Spline and switches to ST 2094-40 with suitable HDR10+ metadata. **Ctrl+J → Tone mapping** shows the curve in use. |
| **Spline** | For one curve on all sources, including HDR10+. Smooths highlight transitions. **Spline Contrast** trades stronger midtones against highlight and shadow detail. |
| ![Spline compared](images/tone-spline-719x366.webp) | |
| **BT.2390** | When clouds or reflections are too bright on an HDR screen and the rest already looks right. It rolls off bright peaks gently. |
| ![BT.2390 compared](images/tone-bt2390-719x366.webp) | |
| **BT.2446A** | For HDR→SDR. Keeps detail in bright areas, but makes faces and dark scenes darker than Spline. |
| ![BT.2446A compared](images/tone-bt2446a-719x366.webp) | |
| **Reinhard** | For gradual compression. It softens peaks and can subdue midtones. |
| ![Reinhard compared](images/tone-reinhard-719x366.webp) | |
| **Mobius** | If Reinhard changes too much. Largely keeps darker values up to an adjustable knee. |
| ![Mobius compared](images/tone-mobius-719x366.webp) | |
| **Hable** | For a filmic brightness curve. It can darken faces and shadows noticeably. |
| ![Hable compared](images/tone-hable-719x366.webp) | |
| **ST 2094-40 (HDR10+)** | Uses the supplied HDR10+ curve and adapts it to the target peak. libplacebo uses a fallback when that curve is missing. |
| ![ST 2094-40 (HDR10+) compared](images/tone-st-2094-40-719x366.webp) | |
| **ST 2094-10** | An alternative for scene comparisons. It uses scene-average brightness to shape the curve. |
| ![ST 2094-10 compared](images/tone-st-2094-10-719x366.webp) | |
| **Clip** | To see what is lost without a smooth roll-off. Everything above the target limit gets the same brightness. |
| ![Clip compared](images/tone-clip-719x366.webp) | |
| **Gamma** | An older comparison curve. It has a more abrupt transition and can make the image look flatter. |
| ![Gamma compared](images/tone-gamma-719x366.webp) | |
| **Linear** | Scales the whole range on the perceptual HDR scale (PQ). This can noticeably change midtones too. |
| ![Linear compared](images/tone-linear-719x366.webp) | |
| **Linear Light** | For small target-peak changes. Scales luminance proportionally and can make HDR-to-SDR very dark. |
| ![Linear Light compared](images/tone-linear-light-719x366.webp) | |

**Quick test:** Pause on a face next to a bright window. Change only the curve. Do skin tones look natural, and can you still see detail in the window? [libplacebo tone mapping documentation](https://github.com/haasn/libplacebo/blob/29a56f9290bacc3f7c6bd899ac7a64ec4e68c8e2/docs/options.md#tone_mappingfunction)

<a id="choosing-a-gamut-mapping-function"></a>

### Which gamut mapping function should I choose?

**Start with Default (libplacebo)**, which uses Perceptual. Gamut mapping only matters when the source has more colors than the display, for example BT.2020 HDR on a normal monitor.

The pictures show neon signs and flowers with very strong colors. **Perceptual** is always on the left, the function of the row on the right. Under **Perceptual** you see **Clip** on the left. Watch the signs and the flowers. Face and wall have normal colors and should barely change.

| Function | When to use it and what changes |
| --- | --- |
| **Default (libplacebo)** | First choice. Uses Perceptual. |
| **Perceptual** | Gently pulls colors that are too saturated into range and keeps their look. Colors inside the range barely change. |
| ![Perceptual compared](images/gamut-perceptual-719x224.webp) | |
| **Relative Colorimetric** | Keeps all colors inside the range exactly and clips the rest, keeping the hue. Accurate, but strong colors can lose gradation. |
| ![Relative Colorimetric compared](images/gamut-relative-719x224.webp) | |
| **Softclip** | Like Perceptual with a soft knee near the edge of the range. Tunable under Gamut Mapping Constants. |
| ![Softclip compared](images/gamut-softclip-719x224.webp) | |
| **Saturation** | Fits the whole range of the source onto the display. All colors shift, even faces, and look paler on a normal monitor. Not accurate. |
| ![Saturation compared](images/gamut-saturation-719x224.webp) | |
| **Desaturate** | Fades colors that are too saturated toward white. |
| ![Desaturate compared](images/gamut-desaturate-719x224.webp) | |
| **Darken** | Darkens the whole picture slightly so bright colors fit, then clips. |
| ![Darken compared](images/gamut-darken-719x224.webp) | |
| **Clip** | Simply cuts off what does not fit. Fastest; strong colors can shift in hue. |
| ![Clip compared](images/gamut-clip-719x224.webp) | |
| **Absolute Colorimetric** | Like Relative Colorimetric, but without adapting the white point. Whites can look tinted. Only for comparisons. |
| ![Absolute Colorimetric compared](images/gamut-absolute-719x224.webp) | |
| **Highlight Out-of-Gamut** | Diagnostic: marks the pixels that are outside the display's range. |
| ![Highlight Out-of-Gamut compared](images/gamut-highlight-719x224.webp) | |
| **Linear** | Reduces the saturation of the whole picture evenly until everything fits. |
| ![Linear compared](images/gamut-linear-719x224.webp) | |

<a id="hdr-color-mapping-hdr-peak-detection"></a>

## HDR Peak Detection

Peak detection measures how bright the current picture really is and uses that for tone mapping. Many HDR10 files have one fixed value for the whole film, often too high. With the measurement, dark scenes keep their brightness. They are not dimmed for peaks that never appear.

**When it runs:** only when brightness must be adjusted. That is HDR on an SDR display (**Tone Map HDR to SDR**). It also applies to HDR displays with a lower peak (**Tone Map HDR to Display Peak**).

**When it does not run:**

- **Passthrough HDR to Display.** The display does the tone mapping.
- **Dolby Vision with brightness values per scene.** The values in the stream take priority.
- **SDR video.** There is nothing to measure.
- **Enable Peak Detection** is **Off**. Then only the file's metadata is used.

**HDR10+:** The renderer prefers the scene values in the file. With [Use HDR10+](HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-use-hdr10plus) off, the measurement is used instead.

**Ctrl+J** shows the value in use in the **Peak** row. It is the scene brightness from Dolby Vision or HDR10+ metadata, otherwise the measured value.

Smoothing and scene thresholds control how fast the measured peak reacts. The defaults suit most films.

**Enable Peak Detection**

![Enable Peak Detection: a dark scene from a file that states 4000 nits](images/peak-detection-719x210.webp)

A dark scene from a file that states 4000 nits. With **Off** it becomes unnecessarily dark.

**Show Clipping**

![Show Clipping with the function Clip: with On, blue and violet mark the areas where detail is lost](images/show-clipping-719x210.webp)

**Show Clipping** with the function **Clip**: with **On**, blue and violet mark the areas where detail is lost.

**Smoothing Period**

![Example of the Smoothing Period without scene detection: with 0 the value jumps at once, with 20 and 60 it follows more and more slowly](images/peak-smoothing-719x250.webp)

Example of the **Smoothing Period** without scene detection: with 0 the value jumps at once, with 20 and 60 it follows more and more slowly.

**Percentile**

![Percentile 100, 99 and 95: lower ignores the brightest spots, so the rest gets brighter](images/peak-percentile-722x157.webp)

**Percentile** 100, 99 and 95: lower ignores the brightest spots, so the rest gets brighter.

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-hdr-peak-detection-enable-peak-detection"></a>**Enable Peak Detection** | **On** measures scene brightness for tone mapping. **Off** uses the available metadata instead. |
| <a id="hdr-color-mapping-hdr-peak-detection-allow-delayed-peak-detection"></a>**Allow Delayed Peak Detection** | **On** lets the measurement arrive one frame late. That can reduce GPU waiting but briefly uses the old brightness after a hard cut. **Off** measures the current frame. |
| <a id="hdr-color-mapping-hdr-peak-detection-show-clipping"></a><a id="hdr-color-mapping-hdr-output-show-clipping"></a>**Show Clipping** | **On** marks pixels outside the brightness or color range, for diagnostics. **Off** shows the normal picture. |
| <a id="hdr-color-mapping-hdr-peak-detection-smoothing-period"></a>**Smoothing Period** | Smooths the measured brightness so that small variations do not keep changing the tone mapping. It counts in frames, not seconds, and is not a fixed delay. |
| <a id="hdr-color-mapping-hdr-peak-detection-scene-threshold-low"></a>**Scene Threshold Low** | From this difference between current and average brightness, the smoothing starts to fade out. In percentage points of PQ encoding, not of ordinary RGB values. |
| <a id="hdr-color-mapping-hdr-peak-detection-scene-threshold-high"></a>**Scene Threshold High** | Above this brightness difference the smoothing is almost fully bypassed, for a fast reaction to scene changes. |
| <a id="hdr-color-mapping-hdr-peak-detection-percentile"></a>**Percentile** | Which upper brightness percentile counts as the scene peak. 100 uses the brightest measured pixel. 0 also means maximum, not “no peak”. |
| <a id="hdr-color-mapping-hdr-peak-detection-black-cutoff"></a>**Black Cutoff** | Smoothly leaves out values below a very low PQ brightness. This keeps almost-black areas and encoded bars from distorting the result. |

<a id="hdr-color-mapping-tone-mapping-knee"></a>

## Tone Mapping Knee

The knee is where the curve changes shape. Spline and the adaptive ST 2094 curves can move it between scenes. If you lose bright detail, first [compare the curves](#choosing-a-tone-mapping-function).

**Knee Adaptation**

![Knee Adaptation with Spline: here, higher makes the middle tones darker](images/curve-knee-adaptation-719x310.webp)

**Knee Adaptation** with Spline: here, higher makes the middle tones darker.

**Knee Minimum**

![Knee Minimum in a very dark scene with Spline: here, higher makes the middle tones brighter](images/curve-knee-minimum-719x310.webp)

**Knee Minimum** in a very dark scene with Spline: here, higher makes the middle tones brighter.

**Knee Default**

![Knee Default with Spline: it moves the point where the curve bends](images/curve-knee-default-719x310.webp)

**Knee Default** with Spline: it moves the point where the curve bends.

**BT.2390 Knee Offset**

![BT.2390 Knee Offset: higher starts the compression earlier, so the picture gets darker](images/curve-knee-offset-719x310.webp)

Higher starts the compression earlier, so the picture gets darker.

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-adaptation"></a>**Knee Adaptation** | Higher adapts the brightness around the knee more to the target range. Lower keeps it closer to the source. |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-minimum"></a>**Knee Minimum** | Lower limit for the knee. Raise it to keep the knee out of the deep shadows in dark scenes. |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-maximum"></a>**Knee Maximum** | Upper limit for the knee. Lower it to keep the knee out of the highlights in bright scenes. |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-default"></a>**Knee Default** | Position of the knee when the average scene brightness is unknown. Higher moves it toward brighter tones. |
| <a id="hdr-color-mapping-tone-mapping-knee-bt-2390-knee-offset"></a>**BT.2390 Knee Offset** | Only for BT.2390. Raise it to start compressing at lower brightness. |

<a id="hdr-color-mapping-tone-mapping-constants"></a>

## Tone Mapping Constants

**Reinhard Contrast**

![Reinhard Contrast with 0.1, 0.5 and 0.9: higher is brighter](images/reinhard-contrast-719x147.webp)

**Reinhard Contrast** with 0.1, 0.5 and 0.9: higher is brighter.

**Linear Exposure**

![Linear Exposure with 0.5, 1 and 2: higher is brighter](images/linear-exposure-719x147.webp)

**Linear Exposure** with 0.5, 1 and 2: higher is brighter.

**Spline Contrast**

![Spline Contrast: higher makes the curve steeper in the middle and brighter in the highlights](images/curve-spline-contrast-719x310.webp)

Higher makes the curve steeper in the middle and brighter in the highlights.

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-tone-mapping-constants-spline-slope-tuning"></a>**Spline Slope Tuning** | How strongly Spline adapts its slope to the scene. This changes the shape of the curve, not simply the overall brightness. |
| <a id="hdr-color-mapping-tone-mapping-constants-spline-slope-offset"></a>**Spline Slope Offset** | Fixed part of the Spline slope. It works together with Spline Slope Tuning and the scene statistics, so the effect depends on the scene. |
| <a id="hdr-color-mapping-tone-mapping-constants-spline-contrast"></a>**Spline Contrast** | Contrast of Spline around the knee. Higher makes the curve steeper and closer to clipping: more midtone contrast, less shadow and highlight detail. Lower compresses more gently. |
| <a id="hdr-color-mapping-tone-mapping-constants-reinhard-contrast"></a>**Reinhard Contrast** | Local contrast of Reinhard around the display peak. It changes how this curve distributes brightness, not the general Contrast control. |
| <a id="hdr-color-mapping-tone-mapping-constants-mobius-gamma-knee"></a>**Mobius / Gamma Knee** | The point where Mobius and Gamma start to compress the brighter range. |
| <a id="hdr-color-mapping-tone-mapping-constants-linear-exposure"></a>**Linear Exposure** | Gain for Linear and Linear Light. 1 changes nothing, 2 doubles it. |

<a id="hdr-color-mapping-contrast-recovery"></a>

## Contrast Recovery

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-contrast-recovery-contrast-recovery"></a>**Contrast Recovery** | Brings back local contrast that tone mapping can reduce. It keeps local differences instead of making the whole picture steeper. |
| <a id="hdr-color-mapping-contrast-recovery-contrast-smoothness"></a>**Contrast Smoothness** | Scale of Contrast Recovery: which size of brightness structures it works on. |

<a id="hdr-color-mapping-expansion-metadata"></a>

## Expansion & Metadata

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-expansion-metadata-inverse-tone-mapping"></a>**Inverse Tone Mapping** | **On** lets compatible curves expand brightness into a larger output range. **Off** does not. |
| <a id="hdr-color-mapping-expansion-metadata-gamut-expansion"></a>**Gamut Expansion** | **On** lets a compatible method stretch colors into a wider gamut. **Off** does not. |
| <a id="hdr-color-mapping-expansion-metadata-tone-mapping-metadata"></a>**Tone Mapping Metadata** | Which metadata or statistics tone mapping uses. Auto lets the renderer choose, None ignores that metadata. HDR10 uses the static mastering and content-light data. HDR10+ uses the dynamic data. CIE Y uses suitable luminance statistics. |

<a id="hdr-color-mapping-gamut-mapping-constants"></a>

## Gamut Mapping Constants

**Perceptual Deadzone**

![With 1 the colors stay stronger, but fine details such as the lines in the flowers are harder to see](images/perceptual-deadzone-719x224.webp)

With 1 the colors stay stronger, but fine details such as the lines in the flowers are harder to see.

**Perceptual Strength**

![With 1 fine details stay visible, but the colors get weaker](images/perceptual-strength-719x224.webp)

With 1 fine details stay visible, but the colors get weaker.

**Colorimetric Gamma**

![With 4 strong colors are brighter, but fine details are harder to see](images/colorimetric-gamma-719x224.webp)

With 4 strong colors are brighter, but fine details are harder to see.

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-gamut-mapping-constants-perceptual-deadzone"></a>**Perceptual Deadzone** | Protects a range of colors in perceptual gamut mapping. Colors that need little remapping stay unchanged, while more extreme ones can still be compressed. |
| <a id="hdr-color-mapping-gamut-mapping-constants-perceptual-strength"></a>**Perceptual Strength** | Strength of the perceptual saturation mapping. It shifts the balance of the compression, not the saturation of every color. |
| <a id="hdr-color-mapping-gamut-mapping-constants-colorimetric-gamma"></a>**Colorimetric Gamma** | Changes the relation of intensity and chroma for colorimetric clipping. An expert setting for the gamut boundary, not the display’s EOTF or the Gamma control in Color Adjustment. |
| <a id="hdr-color-mapping-gamut-mapping-constants-softclip-knee"></a>**Softclip Knee** | Where soft clipping or perceptual gamut compression starts. This is the transition at the gamut boundary, not the tone-mapping knee. |
| <a id="hdr-color-mapping-gamut-mapping-constants-softclip-desaturation"></a>**Softclip Desaturation** | How much Softclip reduces saturation near the gamut boundary. Extreme colors look more muted but fit in more smoothly. |

<a id="hdr-color-mapping-mapping-lut-quality"></a>

## Mapping LUT Quality

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-mapping-lut-quality-gamut-lut-intensity-size"></a>**Gamut LUT Intensity Size** | Resolution of the gamut-mapping table along the brightness/intensity axis. More is finer, but needs more setup time and memory for a larger table. |
| <a id="hdr-color-mapping-mapping-lut-quality-gamut-lut-chroma-size"></a>**Gamut LUT Chroma Size** | Resolution of the gamut-mapping table along the color intensity/chroma axis. More is finer, but needs more setup time and memory for a larger table. |
| <a id="hdr-color-mapping-mapping-lut-quality-gamut-lut-hue-size"></a>**Gamut LUT Hue Size** | Resolution of the gamut-mapping table along the hue/color angle axis. More is finer, but needs more setup time and memory for a larger table. |
| <a id="hdr-color-mapping-mapping-lut-quality-tricubic-gamut-interpolation"></a>**Tricubic Gamut Interpolation** | **On** calculates more precisely between color LUT entries. Color transitions can get smoother, at extra GPU cost. **Off** uses the simpler calculation. |
| <a id="hdr-color-mapping-mapping-lut-quality-tone-mapping-lut-size"></a>**Tone Mapping LUT Size** | Number of samples in the one-dimensional tone-curve table. More is finer, but can need more setup work. |

<a id="hdr-color-mapping-mapping-visualization"></a>

## Mapping Visualization

These overlays help you check the mapping. Switch them off for normal playback.

**Visualize Mapping LUT**

![Visualize Mapping LUT draws this graphic over the video](images/mapping-graphic-720x405.webp)

**Visualize Mapping LUT** draws this graphic over the video. The curved line shows the brightness curve, the colored shape shows the gamut.

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-mapping-visualization-force-tone-mapping-lut"></a>**Force Tone Mapping LUT** | **On** uses a lookup table (LUT) even for simple tone curves. **Off** calculates directly where possible. For comparing the two ways. |
| <a id="hdr-color-mapping-mapping-visualization-visualize-mapping-lut"></a>**Visualize Mapping LUT** | **On** overlays a graph of the brightness and color mapping. **Off** hides the graph. |
| <a id="hdr-color-mapping-mapping-visualization-visualization-left"></a>**Visualization Left** | Sets the left edge of the mapping-visualization rectangle in normalized output coordinates. Zero is the corresponding start of the screen dimension and one its far end. |
| <a id="hdr-color-mapping-mapping-visualization-visualization-top"></a>**Visualization Top** | Sets the top edge of the mapping-visualization rectangle in normalized output coordinates. Zero is the corresponding start of the screen dimension and one its far end. |
| <a id="hdr-color-mapping-mapping-visualization-visualization-right"></a>**Visualization Right** | Sets the right edge of the mapping-visualization rectangle in normalized output coordinates. Zero is the corresponding start of the screen dimension and one its far end. |
| <a id="hdr-color-mapping-mapping-visualization-visualization-bottom"></a>**Visualization Bottom** | Sets the bottom edge of the mapping-visualization rectangle in normalized output coordinates. Zero is the corresponding start of the screen dimension and one its far end. |
| <a id="hdr-color-mapping-mapping-visualization-visualization-hue-radians"></a>**Visualization Hue (radians)** | Chooses the hue slice shown by the gamut visualization. Radians measure angle; π radians corresponds to 180 degrees. |
| <a id="hdr-color-mapping-mapping-visualization-visualization-rotation-radians"></a>**Visualization Rotation (radians)** | Rotates the diagnostic mapping view within its allowed angular range. It changes how you inspect the visualization, not the orientation of the video frame. |

<a id="hdr-color-mapping-shadows"></a>

## Shadows

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-shadows-exposure"></a>**Exposure** | Changes exposure mainly in dark image regions. The ranges overlap smoothly. In stops: +1 doubles the light in this range, −1 halves it. |
| <a id="hdr-color-mapping-shadows-contrast"></a>**Contrast** | Changes contrast mainly in dark image regions. Zero is neutral. |
| <a id="hdr-color-mapping-shadows-saturation"></a>**Saturation** | Changes color intensity mainly in dark image regions. Zero is neutral, positive is more colorful, negative moves toward gray. |

<a id="hdr-color-mapping-midtones"></a>

## Midtones

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-midtones-exposure"></a>**Exposure** | Changes exposure mainly in middle-brightness regions such as many faces. The ranges overlap smoothly. In stops: +1 doubles the light in this range, −1 halves it. |
| <a id="hdr-color-mapping-midtones-contrast"></a>**Contrast** | Changes contrast mainly in middle-brightness regions such as many faces. Zero is neutral. |
| <a id="hdr-color-mapping-midtones-saturation"></a>**Saturation** | Changes color intensity mainly in middle-brightness regions such as many faces. Zero is neutral, positive is more colorful, negative moves toward gray. |

<a id="hdr-color-mapping-highlights"></a>

## Highlights

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-highlights-exposure"></a>**Exposure** | Changes exposure mainly in bright regions such as windows and reflections. The ranges overlap smoothly. In stops: +1 doubles the light in this range, −1 halves it. |
| <a id="hdr-color-mapping-highlights-contrast"></a>**Contrast** | Changes contrast mainly in bright regions such as windows and reflections. Zero is neutral. |
| <a id="hdr-color-mapping-highlights-saturation"></a>**Saturation** | Changes color intensity mainly in bright regions such as windows and reflections. Zero is neutral, positive is more colorful, negative moves toward gray. |

<a id="hdr-color-mapping-tone-controls"></a>

## Tone Controls

The [shadows](#hdr-color-mapping-shadows), [midtones](#hdr-color-mapping-midtones) and [highlights](#hdr-color-mapping-highlights) controls each affect a different part of the brightness range.

**Shadows, Midtones and Highlights**

![Exposure changed in one range at a time: shadows change the hill and the water, midtones the sky, highlights the clouds and the sun](images/tone-controls-719x427.webp)

Exposure changed in one range at a time. Shadows change the hill and the water, midtones the sky. Highlights change the clouds and the sun.

**Which control for which brightness?**

![Which brightness belongs to which control](images/tone-ranges-719x250.webp)

Which brightness belongs to which control. The ranges blend into each other.

---

[← Color Management](Color-Management.md) · [Shaders →](Shaders.md)
