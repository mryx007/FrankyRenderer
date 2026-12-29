**English** · [Deutsch](DE-HDR-and-Color-Mapping.md) · [中文](ZH-HDR-and-Color-Mapping.md) · [Русский](RU-HDR-and-Color-Mapping.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Sources](Sources.md)

**Menu path** HDR. Tone mapping fits brightness into the target range. Gamut mapping fits colors.

**On this page**

- [Everyday examples](#hdr-color-mapping-examples)
- [HDR Output](#hdr-color-mapping-hdr-output)
  - [Which tone mapping function should I choose?](#choosing-a-tone-mapping-function)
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
| <a id="hdr-color-mapping-hdr-output-hdr-mode"></a>**HDR Mode** | Passes HDR to the display, fits highlights to the display’s peak brightness, or converts HDR to SDR. **Passthrough** uses Windows HDR when it is on. With Windows HDR off, NVIDIA GPUs switch the display to HDR directly; colours are only right in fullscreen. |
| <a id="hdr-color-mapping-hdr-output-switch-windows-hdr"></a>**Switch Windows HDR** | **Do Not Change** leaves Windows HDR as set. The Turn On modes can enable it for HDR playback. The Turn On/Off modes can also disable it for SDR. The fullscreen variants only turn it on in fullscreen. The original state is restored after playback. **Turn On in Fullscreen** suits most desktop users. Keep **Do Not Change** if Windows HDR is always on. |
| <a id="hdr-color-mapping-hdr-output-hdr-target-peak-0-auto"></a>**HDR Target Peak (0 = Auto)** | Sets the peak brightness used by HDR tone mapping. 0 uses the value reported by Windows. The display’s own brightness setting is separate. |
| <a id="hdr-color-mapping-hdr-output-clipping-protection"></a><a id="hdr-color-mapping-hdr-output-sdr-target-brightness-nits"></a>**SDR Target Brightness (nits)** | Sets the nominal target/reference luminance used for SDR rendering and HDR-to-SDR mapping. A nit is one candela per square metre. |
| <a id="hdr-color-mapping-hdr-output-tone-mapping-function"></a>**Tone Mapping Function** | Controls how bright areas fit into the target brightness range. The [guide below](#choosing-a-tone-mapping-function) shows when to choose each curve. |
| <a id="hdr-color-mapping-hdr-output-gamut-mapping-function"></a>**Gamut Mapping Function** | Fits source colors into the range the display can reproduce. **Default (libplacebo)** is recommended. See [Which gamut mapping function should I choose?](#choosing-a-gamut-mapping-function) |
| <a id="hdr-color-mapping-hdr-output-rtx-video-hdr"></a>**RTX Video HDR** | **On** requests SDR-to-HDR conversion from the NVIDIA driver. Windows HDR and RTX Video HDR in the NVIDIA app must be enabled. **Off** skips this driver conversion. |
| <a id="hdr-color-mapping-hdr-output-use-dolby-vision"></a>**Use Dolby Vision** | **On** processes Dolby Vision. **Off** plays the compatible HDR10 or HLG base layer of Profiles 7 and 8. Profile 5 uses Dolby Vision in both states. With SVP, each new picture uses the values of the nearest original picture; Profile 7 then plays without its enhancement layer (FEL/MEL). |
| <a id="hdr-color-mapping-hdr-output-use-hdr10plus"></a>**Use HDR10+** | **On** uses the dynamic HDR10+ scene values from the file. **Off** plays HDR10+ as plain HDR10, for example when a file's HDR10+ data is faulty. Peak detection keeps working. |

<a id="choosing-a-tone-mapping-function"></a>

### Which tone mapping function should I choose?

**Start with Auto (Metadata).** For HDR on an SDR display, compare it with **BT.2390**, which is brighter. With HDR passthrough, the display handles tone mapping.

![HDR sunset on an SDR screen](images/tone-mapping-719x224.webp)

HDR sunset on an SDR screen. **Clip** burns out the clouds and the sun. **Spline** keeps the detail, but looks darker.

![A room with a face, a lamp and a bright window](images/curves-room-722x649.webp)

A room with a face, a lamp and a bright window. The small graphic shows the shape of each curve. **BT.2390**, **Reinhard** and **Mobius** keep the face brighter, **BT.2446A**, **Hable** and **Linear** make it darker. **Clip** burns out the window and the lamp, **Linear Light** makes almost everything too dark.

![The same curves with a sunset](images/curves-sunset-722x649.webp)

The same curves with a sunset. Compare the clouds and the reflections on the water.

![How strongly each function darkens](images/curves-719x310.webp)

How strongly each function darkens. The higher the curve, the brighter the picture. **Clip** cuts everything off above 203 nits.

| Function | When to use it and what changes |
| --- | --- |
| **Auto (Metadata)** | First choice. Usually uses Spline and switches to ST 2094-40 when suitable HDR10+ metadata arrives. Check **Ctrl+J → Tone mapping** for the selected curve. |
| **Spline** | To use one curve across sources, including HDR10+. It smooths highlight transitions. **Spline Contrast** trades stronger midtones against highlight and shadow detail. |
| **BT.2390** | When clouds or reflections are too bright on an HDR screen and the rest already looks right. It rolls off bright peaks gently. |
| **BT.2446A** | For HDR→SDR. Keeps detail in bright areas, but makes faces and dark scenes darker than Spline. |
| **Reinhard** | For gradual compression. It softens peaks and can subdue midtones. |
| **Mobius** | If Reinhard changes too much of the image. It largely preserves darker values up to an adjustable knee. |
| **Hable** | For a filmic brightness curve. It can darken faces and shadows noticeably. |
| **ST 2094-40 (HDR10+)** | Uses the supplied HDR10+ curve and adapts it to the target peak. libplacebo uses a fallback when that curve is missing. |
| **ST 2094-10** | An alternative for scene comparisons. It uses scene-average brightness to shape the curve. |
| **Clip** | To see what detail is lost without a smooth roll-off. Everything above the target limit is capped at the same brightness. |
| **Gamma** | An older comparison curve. It has a more abrupt transition and can make the image look flatter. |
| **Linear** | Scales the whole range on the perceptual HDR scale (PQ). This can noticeably change midtones too. |
| **Linear Light** | For small target-peak changes. It scales luminance proportionally and can make HDR-to-SDR output very dark. |

**Quick test:** Pause on a face next to a bright window. Change only the curve. Do skin tones look natural, and can you still see detail in the window? [libplacebo tone mapping documentation](https://github.com/haasn/libplacebo/blob/29a56f9290bacc3f7c6bd899ac7a64ec4e68c8e2/docs/options.md#tone_mappingfunction)

<a id="choosing-a-gamut-mapping-function"></a>

### Which gamut mapping function should I choose?

**Start with Default (libplacebo)**, which uses Perceptual. Gamut mapping only matters when the source has more colors than the display, for example BT.2020 HDR on a normal monitor.

![Very strong HDR colors on a normal screen](images/gamut-mapping-719x181.webp)

Very strong HDR colors on a normal screen. With **Clip** the pattern fades in the bright areas, **Perceptual** keeps more of it.

![Darken makes the whole picture darker](images/gamut-mapping-more-719x156.webp)

**Darken** makes the whole picture darker. **Highlight Out-of-Gamut** marks colors that the screen cannot show with false colors.

| Function | When to use it and what changes |
| --- | --- |
| **Default (libplacebo)** | First choice. Uses Perceptual. |
| **Perceptual** | Gently pulls colors that are too saturated into range and keeps their look. Colors inside the range barely change. |
| **Relative Colorimetric** | Keeps all colors inside the range exactly and clips the rest, keeping the hue. Accurate, but strong colors can lose gradation. |
| **Softclip** | Like Perceptual with a soft knee near the edge of the range. Tunable under Gamut Mapping Constants. |
| **Saturation** | Stretches the source colors over the whole display range. Looks more saturated, but not accurate. |
| **Desaturate** | Fades colors that are too saturated toward white. |
| **Darken** | Darkens the whole picture slightly so bright colors fit, then clips. |
| **Clip** | Simply cuts off what does not fit. Fastest; strong colors can shift in hue. |
| **Absolute Colorimetric** | Like Relative Colorimetric, but without adapting the white point. Whites can look tinted. Only for comparisons. |
| **Highlight Out-of-Gamut** | Diagnostic: marks the pixels that are outside the display's range. |
| **Linear** | Reduces the saturation of the whole picture evenly until everything fits. |

<a id="hdr-color-mapping-hdr-peak-detection"></a>

## HDR Peak Detection

Peak detection measures how bright the current picture really is and uses that value for tone mapping. Many HDR10 files carry one fixed brightness value for the whole film, often set too high. The measurement lets dark scenes keep their brightness instead of being dimmed for peaks that never appear.

**When it runs:** only when brightness must be adjusted, so for HDR on an SDR display or on an HDR display with a lower peak (**Tone Map HDR to SDR** or **Tone Map HDR to Display Peak**).

**When it does not run:**

- **Passthrough HDR to Display.** The display does the tone mapping.
- **Dolby Vision with brightness values per scene.** The values in the stream take priority.
- **SDR video.** There is nothing to measure.
- **Enable Peak Detection** is **Off**. Then only the file's metadata is used.

**HDR10+:** The renderer prefers the scene values in the file. With [Use HDR10+](HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-use-hdr10plus) off, the measurement is used instead.

**Ctrl+J** shows the value in use in the **Peak** row: the scene brightness from Dolby Vision or HDR10+ metadata, otherwise the measured value.

Smoothing and scene thresholds control how quickly the measured peak reacts to brightness changes. The defaults suit most films.

![Enable Peak Detection: a dark scene from a file that states 4000 nits](images/peak-detection-719x210.webp)

**Enable Peak Detection**: a dark scene from a file that states 4000 nits. With **Off** it becomes unnecessarily dark.

![Show Clipping with the function Clip: with On, blue and violet mark the areas where detail is lost](images/show-clipping-719x210.webp)

**Show Clipping** with the function **Clip**: with **On**, blue and violet mark the areas where detail is lost.

![Example of the Smoothing Period without scene detection: with 0 the value jumps at once, with 20 and 60 it follows more and more slowly](images/peak-smoothing-719x250.webp)

Example of the **Smoothing Period** without scene detection: with 0 the value jumps at once, with 20 and 60 it follows more and more slowly.

![Percentile 100, 99 and 95: lower ignores the brightest spots, so the rest gets brighter](images/peak-percentile-722x157.webp)

**Percentile** 100, 99 and 95: lower ignores the brightest spots, so the rest gets brighter.

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-hdr-peak-detection-enable-peak-detection"></a>**Enable Peak Detection** | **On** lets the renderer measure scene brightness for tone mapping. **Off** skips measurement and uses the available metadata. |
| <a id="hdr-color-mapping-hdr-peak-detection-allow-delayed-peak-detection"></a>**Allow Delayed Peak Detection** | **On** lets the measurement arrive one frame late. That can reduce GPU waiting but briefly use the old brightness after a hard cut. **Off** uses the current frame’s measurement. |
| <a id="hdr-color-mapping-hdr-peak-detection-show-clipping"></a><a id="hdr-color-mapping-hdr-output-show-clipping"></a>**Show Clipping** | **On** marks pixels outside the brightness or color range as a diagnostic overlay. **Off** shows the normal picture. |
| <a id="hdr-color-mapping-hdr-peak-detection-smoothing-period"></a>**Smoothing Period** | Smooths frame-to-frame changes in measured brightness so small variations do not continually change tone mapping. The library expresses its smoothing period in frames/filter terms, not seconds and not a fixed waiting delay. |
| <a id="hdr-color-mapping-hdr-peak-detection-scene-threshold-low"></a>**Scene Threshold Low** | Sets the lower boundary at which a difference between current and averaged brightness begins to disable peak-measurement smoothing. The units are percentage points in PQ encoding, not a percentage of ordinary RGB pixel values. |
| <a id="hdr-color-mapping-hdr-peak-detection-scene-threshold-high"></a>**Scene Threshold High** | Sets the upper boundary of the smooth transition into fast scene-change response. Above this brightness difference, the normal smoothing is bypassed more fully. |
| <a id="hdr-color-mapping-hdr-peak-detection-percentile"></a>**Percentile** | Chooses which upper brightness percentile represents the scene peak. At 100 the brightest measured pixel is used; the library also treats 0 as maximum rather than “no peak”. |
| <a id="hdr-color-mapping-hdr-peak-detection-black-cutoff"></a>**Black Cutoff** | Smoothly excludes values below a very low PQ-encoded brightness threshold from the peak-analysis statistics. It helps prevent almost-black areas and encoded bars from distorting adaptation. |

<a id="hdr-color-mapping-tone-mapping-knee"></a>

## Tone Mapping Knee

The knee is where the curve changes shape. Spline and the adaptive ST 2094 curves can move it between scenes. If you are losing bright detail, start by [comparing the curves](#choosing-a-tone-mapping-function).

![Knee Adaptation with Spline: here, higher makes the middle tones darker](images/curve-knee-adaptation-719x310.webp)

**Knee Adaptation** with Spline: here, higher makes the middle tones darker.

![Knee Minimum in a very dark scene with Spline: here, higher makes the middle tones brighter](images/curve-knee-minimum-719x310.webp)

**Knee Minimum** in a very dark scene with Spline: here, higher makes the middle tones brighter.

![Knee Default with Spline: it moves the point where the curve bends](images/curve-knee-default-719x310.webp)

**Knee Default** with Spline: it moves the point where the curve bends.

![BT.2390 Knee Offset: higher starts the compression earlier, so the picture gets darker](images/curve-knee-offset-719x310.webp)

**BT.2390 Knee Offset**: higher starts the compression earlier, so the picture gets darker.

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-adaptation"></a>**Knee Adaptation** | Higher values adapt the brightness around the transition more strongly to the target range. Lower values keep it closer to the source. |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-minimum"></a>**Knee Minimum** | Limits how far down the adaptive knee can move. Raise it if you want to keep the transition from moving deep into the shadows in dark scenes. |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-maximum"></a>**Knee Maximum** | Limits how far up the adaptive knee can move. Lower it if you want to keep the transition from moving far into the highlights in bright scenes. |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-default"></a>**Knee Default** | Places the knee when scene-average brightness is unavailable. A higher value moves this fallback point toward brighter tones. |
| <a id="hdr-color-mapping-tone-mapping-knee-bt-2390-knee-offset"></a>**BT.2390 Knee Offset** | Works with BT.2390. Raise it to start compressing at lower brightness levels. |

<a id="hdr-color-mapping-tone-mapping-constants"></a>

## Tone Mapping Constants

![Reinhard Contrast with 0.1, 0.5 and 0.9: higher is brighter](images/reinhard-contrast-719x147.webp)

**Reinhard Contrast** with 0.1, 0.5 and 0.9: higher is brighter.

![Linear Exposure with 0.5, 1 and 2: higher is brighter](images/linear-exposure-719x147.webp)

**Linear Exposure** with 0.5, 1 and 2: higher is brighter.

![Spline Contrast: higher makes the curve steeper in the middle and brighter in the highlights](images/curve-spline-contrast-719x310.webp)

**Spline Contrast**: higher makes the curve steeper in the middle and brighter in the highlights.

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-tone-mapping-constants-spline-slope-tuning"></a>**Spline Slope Tuning** | Adjusts how strongly Spline changes its slope in response to scene characteristics. This changes the shape/balance of the Spline curve rather than applying a simple global brightness offset. |
| <a id="hdr-color-mapping-tone-mapping-constants-spline-slope-offset"></a>**Spline Slope Offset** | Adds a baseline contribution to the Spline slope adjustment. It works with Spline Slope Tuning and the scene statistics, so its visual effect is context-dependent. |
| <a id="hdr-color-mapping-tone-mapping-constants-spline-contrast"></a>**Spline Contrast** | Controls Spline’s contrast around the knee. Higher values make the curve steeper and closer to clipping, preserving more midtone contrast at the expense of shadow/highlight detail; lower values make compression gentler. |
| <a id="hdr-color-mapping-tone-mapping-constants-reinhard-contrast"></a>**Reinhard Contrast** | Controls Reinhard’s local contrast coefficient around the display peak. It changes how this particular curve distributes brightness, rather than changing the general Contrast control. |
| <a id="hdr-color-mapping-tone-mapping-constants-mobius-gamma-knee"></a>**Mobius / Gamma Knee** | Sets the transition point for the Mobius/Gamma tone-mapping family. It determines where the curve changes behavior toward fitting the brighter range. |
| <a id="hdr-color-mapping-tone-mapping-constants-linear-exposure"></a>**Linear Exposure** | Sets a gain multiplier for Linear and Linear Light tone mapping. One is unchanged for that multiplier; two doubles it. |

<a id="hdr-color-mapping-contrast-recovery"></a>

## Contrast Recovery

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-contrast-recovery-contrast-recovery"></a>**Contrast Recovery** | Reintroduces local contrast that can be reduced by tone mapping. Instead of simply steepening the entire image, it attempts to retain more local separation. |
| <a id="hdr-color-mapping-contrast-recovery-contrast-smoothness"></a>**Contrast Smoothness** | Sets the spatial scale used by Contrast Recovery. It changes which size of local brightness structure participates in the recovery process. |

<a id="hdr-color-mapping-expansion-metadata"></a>

## Expansion & Metadata

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-expansion-metadata-inverse-tone-mapping"></a>**Inverse Tone Mapping** | **On** allows compatible curves to expand brightness into a larger output range. **Off** disables that expansion. |
| <a id="hdr-color-mapping-expansion-metadata-gamut-expansion"></a>**Gamut Expansion** | **On** allows a compatible method to stretch colors into a wider gamut. **Off** disables that expansion. |
| <a id="hdr-color-mapping-expansion-metadata-tone-mapping-metadata"></a>**Tone Mapping Metadata** | Controls which available metadata/statistics are used for tone mapping. Auto keeps renderer selection; None suppresses that metadata source; HDR10 selects static mastering/content-light information; HDR10+ selects available dynamic information; CIE Y uses applicable luminance statistics. |

<a id="hdr-color-mapping-gamut-mapping-constants"></a>

## Gamut Mapping Constants

![Perceptual Deadzone 0 and 1: with 1 the colors stay stronger, but fine patterns are harder to see](images/perceptual-deadzone-719x224.webp)

**Perceptual Deadzone** 0 and 1: with 1 the colors stay stronger, but fine patterns are harder to see.

![Perceptual Strength 0 and 1: with 1 the patterns stay visible, but the colors get weaker](images/perceptual-strength-719x224.webp)

**Perceptual Strength** 0 and 1: with 1 the patterns stay visible, but the colors get weaker.

![Colorimetric Gamma 0.5 and 4: with 4 the colors are brighter, but patterns disappear](images/colorimetric-gamma-719x224.webp)

**Colorimetric Gamma** 0.5 and 4: with 4 the colors are brighter, but patterns disappear.

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-gamut-mapping-constants-perceptual-deadzone"></a>**Perceptual Deadzone** | Defines a chromaticity protection region for perceptual gamut mapping. It helps keep colors that do not need strong remapping from being changed unnecessarily, while more extreme colors can still be compressed. |
| <a id="hdr-color-mapping-gamut-mapping-constants-perceptual-strength"></a>**Perceptual Strength** | Controls the perceptual saturation-mapping component. It changes the balance of the perceptual gamut-compression behavior rather than directly scaling every color’s saturation. |
| <a id="hdr-color-mapping-gamut-mapping-constants-colorimetric-gamma"></a>**Colorimetric Gamma** | Adjusts the intensity/chroma relationship used for colorimetric clipping. It is an expert gamut-boundary-shape parameter, not the display’s EOTF or the Color Adjustment Gamma control. |
| <a id="hdr-color-mapping-gamut-mapping-constants-softclip-knee"></a>**Softclip Knee** | Defines where compatible soft-clipping/perceptual gamut compression starts. It governs the transition near the gamut boundary, not the luminance tone-mapping knee. |
| <a id="hdr-color-mapping-gamut-mapping-constants-softclip-desaturation"></a>**Softclip Desaturation** | Controls how much saturation is reduced near the gamut boundary by the Softclip mapper. It can trade a more muted extreme color for a smoother fit into the available output range. |

<a id="hdr-color-mapping-mapping-lut-quality"></a>

## Mapping LUT Quality

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-mapping-lut-quality-gamut-lut-intensity-size"></a>**Gamut LUT Intensity Size** | Sets the resolution of the internal gamut-mapping lookup table along its brightness/intensity axis. More samples can approximate a complex mapping more finely, but increase table size, setup cost and memory. |
| <a id="hdr-color-mapping-mapping-lut-quality-gamut-lut-chroma-size"></a>**Gamut LUT Chroma Size** | Sets the resolution of the internal gamut-mapping lookup table along its color intensity/chroma axis. More samples can approximate a complex mapping more finely, but increase table size, setup cost and memory. |
| <a id="hdr-color-mapping-mapping-lut-quality-gamut-lut-hue-size"></a>**Gamut LUT Hue Size** | Sets the resolution of the internal gamut-mapping lookup table along its hue/color angle axis. More samples can approximate a complex mapping more finely, but increase table size, setup cost and memory. |
| <a id="hdr-color-mapping-mapping-lut-quality-tricubic-gamut-interpolation"></a>**Tricubic Gamut Interpolation** | **On** uses a more detailed calculation between color LUT entries. This can smooth color transitions at extra GPU cost. **Off** uses the simpler calculation. |
| <a id="hdr-color-mapping-mapping-lut-quality-tone-mapping-lut-size"></a>**Tone Mapping LUT Size** | Sets the number of samples in the internal one-dimensional tone-curve lookup table. A larger table can represent a curve more finely, but can increase setup work. |

<a id="hdr-color-mapping-mapping-visualization"></a>

## Mapping Visualization

Use these overlays to check the mapping. Switch them off for normal playback.

![Visualize Mapping LUT draws this graphic over the video](images/mapping-graphic-720x405.webp)

**Visualize Mapping LUT** draws this graphic over the video. The curved line shows the brightness curve, the colored shape shows the gamut.

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-mapping-visualization-force-tone-mapping-lut"></a>**Force Tone Mapping LUT** | **On** uses a lookup table (LUT) even for simple tone curves. **Off** allows direct calculation where possible. Use this to compare the two calculation paths. |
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
| <a id="hdr-color-mapping-shadows-exposure"></a>**Exposure** | Changes exposure primarily in dark image regions, using smoothly overlapping HDR luminance masks. The number is in stops: +1 doubles that zone’s light contribution; −1 halves it. |
| <a id="hdr-color-mapping-shadows-contrast"></a>**Contrast** | Changes contrast mainly within dark image regions. Zero is neutral in this HDR-zone control. |
| <a id="hdr-color-mapping-shadows-saturation"></a>**Saturation** | Changes color intensity primarily in dark image regions. Zero is neutral; a positive value intensifies color and a negative value moves it toward gray. |

<a id="hdr-color-mapping-midtones"></a>

## Midtones

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-midtones-exposure"></a>**Exposure** | Changes exposure primarily in middle-brightness regions such as many faces, using smoothly overlapping HDR luminance masks. The number is in stops: +1 doubles that zone’s light contribution; −1 halves it. |
| <a id="hdr-color-mapping-midtones-contrast"></a>**Contrast** | Changes contrast mainly within middle-brightness regions such as many faces. Zero is neutral in this HDR-zone control. |
| <a id="hdr-color-mapping-midtones-saturation"></a>**Saturation** | Changes color intensity primarily in middle-brightness regions such as many faces. Zero is neutral; a positive value intensifies color and a negative value moves it toward gray. |

<a id="hdr-color-mapping-highlights"></a>

## Highlights

| Setting | What it does |
| --- | --- |
| <a id="hdr-color-mapping-highlights-exposure"></a>**Exposure** | Changes exposure primarily in bright regions such as windows and reflections, using smoothly overlapping HDR luminance masks. The number is in stops: +1 doubles that zone’s light contribution; −1 halves it. |
| <a id="hdr-color-mapping-highlights-contrast"></a>**Contrast** | Changes contrast mainly within bright regions such as windows and reflections. Zero is neutral in this HDR-zone control. |
| <a id="hdr-color-mapping-highlights-saturation"></a>**Saturation** | Changes color intensity primarily in bright regions such as windows and reflections. Zero is neutral; a positive value intensifies color and a negative value moves it toward gray. |

<a id="hdr-color-mapping-tone-controls"></a>

## Tone Controls

The [shadows](#hdr-color-mapping-shadows), [midtones](#hdr-color-mapping-midtones) and [highlights](#hdr-color-mapping-highlights) controls each affect a different part of the brightness range.

![Exposure changed in one range at a time: shadows change the hill and the water, midtones the sky, highlights the clouds and the sun](images/tone-controls-719x427.webp)

Exposure changed in one range at a time: shadows change the hill and the water, midtones the sky, highlights the clouds and the sun.

![Which brightness belongs to which control](images/tone-ranges-719x250.webp)

Which brightness belongs to which control. The ranges blend into each other.

---

[← Color Management](Color-Management.md) · [Shaders →](Shaders.md)
