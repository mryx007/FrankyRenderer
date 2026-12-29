**English** · [Deutsch](DE-Processing.md) · [中文](ZH-Processing.md) · [Русский](RU-Processing.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Sources](Sources.md)

**Menu path** Processing. To adjust the crop, see [Black Bars and Zoom](Black-Bars-and-Zoom.md).

**On this page**

- [Everyday examples](#processing-examples)
- [Debanding](#processing-debanding)
- [Adaptive Sharpen](#processing-adaptive-sharpen)
- [Deinterlacing](#processing-deinterlacing)
- [Dithering](#processing-dithering)

<a id="processing-examples"></a>

## Everyday examples

Examples from everyday viewing. Change one setting at a time and compare the same scene.

| Situation | Setting | What to check |
| --- | --- | --- |
| A blue sky or sunset shows rings instead of a smooth gradient. | [Debanding](#processing-debanding-debanding) **On**, keep the defaults. | Do skin, hair and film grain stay intact? |
| Dark scenes in streaming files look blotchy and stepped. | Debanding **On**, raise [Iterations](#processing-debanding-iterations) by 1. | Too much makes dark areas look waxy. |
| Old DVD or TV recording: edges show comb-like jaggies during motion. | Deinterlacing [Algorithm](#processing-deinterlacing-algorithm) **Bwdif**. | Scrolling text and motion should look smooth. |
| After deinterlacing, motion jitters back and forth. | Set [Field Order](#processing-deinterlacing-field-order) to the other order. | Only change it when **Automatic** is visibly wrong. |
| The picture looks a little soft on a large TV. | [Enhance Edges and Details](#processing-adaptive-sharpen-enhance-edges-and-details) **On**, [Strength](#processing-adaptive-sharpen-strength) around 0.3. | Bright halos around text or more noise mean it is too much. |
| A grainy old film gets noisier after sharpening. | Lower the strength or turn sharpening **Off**. | Film grain is intended and should not stand out. |
| You want error diffusion, as in madVR. | Dithering [Algorithm](#processing-dithering-algorithm) **Error Diffusion: Floyd-Steinberg**. | Check the render time with Ctrl+J. Most people see no difference to Blue Noise. |
| A fine pattern flickers in dark areas. | [Change Dither for Every Frame](#processing-dithering-change-dither-for-every-frame) **Off**. | The pattern then stays still. |

<a id="processing-debanding"></a>

## Debanding

Debanding helps with visible steps in skies. [Dithering](#processing-dithering) helps with steps introduced by the output.

**Debanding**

![Dark evening sky, brightened here so that you can see the steps](images/debanding-719x224.webp)

Dark evening sky, brightened here so that you can see the steps. With **On** they disappear.

**Iterations**

![With 1, steps remain](images/deband-iterations-719x144.webp)

With 1, steps remain. With 2 they are faint, with 4 they are gone. Contrast increased here.

**Threshold**

![With 1, steps remain](images/deband-threshold-719x144.webp)

With 1, steps remain. With 6 they are softer, with 12 they are gone. Contrast increased here.

**Radius**

![2 changes hardly anything, 16 softens these wide steps, 32 removes them](images/deband-radius-719x144.webp)

2 changes hardly anything, 16 softens these wide steps, 32 removes them. Contrast increased here.

**Grain**

![0 is smooth, 16 adds fine noise, 40 adds clearly visible noise](images/deband-grain-719x144.webp)

0 is smooth, 16 adds fine noise, 40 adds clearly visible noise. Enlarged and brightened here.

| Setting | What it does |
| --- | --- |
| <a id="processing-debanding-debanding"></a>**Debanding** | **On** smooths visible steps in gradients such as skies. Strong settings can soften texture. **Off** skips this smoothing. |
| <a id="processing-debanding-iterations"></a>**Iterations** | Number of debanding passes. More handle stronger or wider steps, but cost more and can soften small details. |
| <a id="processing-debanding-threshold"></a>**Threshold** | Raise it to smooth stronger gradient steps. Too high can blur real color boundaries or fine textures. |
| <a id="processing-debanding-radius"></a>**Radius** | Raise it to include more distant pixels. This can smooth wider bands and soften fine structures. |
| <a id="processing-debanding-grain"></a>**Grain** | Adds noise after smoothing to mask remaining steps. Higher values make the grain more visible. |

<a id="processing-adaptive-sharpen"></a>

## Adaptive Sharpen

![Close-up of a slightly soft picture](images/sharpening-719x308.webp)

Close-up of a slightly soft picture. **On** here with strength 1.

| Setting | What it does |
| --- | --- |
| <a id="processing-adaptive-sharpen-enhance-edges-and-details"></a>**Enhance Edges and Details** | **On** makes edges and details clearer. Too much strength can emphasize noise and halos. **Off** skips this sharpening step. |
| <a id="processing-adaptive-sharpen-strength"></a>**Strength** | Strength of the built-in adaptive sharpening. 0 has no effect. |

<a id="processing-deinterlacing"></a>

## Deinterlacing

**Algorithm**

![Lettering and fine branches during a camera pan](images/deinterlacing-719x268.webp)

Lettering and fine branches during a camera pan. With **Off** you see comb-like edges. **Bwdif** keeps the fine branches whole, with **Yadif** they get gaps.

**Field Order**

![Diagram: a ball moves to the right](images/field-order-719x163.webp)

Diagram: a ball moves to the right. With the wrong **Field Order** it keeps jumping back.

| Setting | What it does |
| --- | --- |
| <a id="processing-deinterlacing-algorithm"></a>**Algorithm** | Bwdif and Yadif turn interlaced fields into complete frames. Try Bwdif when movement in old TV recordings shows comb-like edges. Off skips this processing. |
| <a id="processing-deinterlacing-field-order"></a>**Field Order** | Which field comes first. **Auto (Source Flags)** is recommended: it reads the source's flags and checks them against the picture. Ctrl+J shows **(detected)** when the picture decided. **Top Field First** and **Bottom Field First** force an order. Only needed when motion still jitters back and forth with Auto. |

<a id="processing-dithering"></a>

## Dithering

Dithering hides the rounding steps of the output with fine noise. It only changes the last output level (1/255 at 8 bits), so the effect is small. It is mostly visible in smooth, dark gradients such as a night sky.

![Dark night sky, brightened a lot here so that you can see the steps](images/dithering-719x184.webp)

Dark night sky, brightened a lot here so that you can see the steps. With **Blue Noise** they disappear.

| Setting | What it does |
| --- | --- |
| <a id="processing-dithering-algorithm"></a>**Algorithm** | Chooses how rounding steps are hidden. **Blue Noise** is recommended. See [Which dithering should I choose?](#choosing-dithering) |
| <a id="processing-dithering-change-dither-for-every-frame"></a>**Change Dither for Every Frame** | **On** changes the pattern every frame. This hides a fixed pattern and can cause shimmer. **Off** keeps the pattern fixed. Available with Blue Noise, Ordered and Random Dithering. |

<a id="choosing-dithering"></a>

### Which dithering should I choose?

**Start with Blue Noise.** Error diffusion is a matter of taste. If you want it, choose **Floyd-Steinberg**.

The pictures show an evening sky with only 4 bits, strongly enlarged, with **Off** on the left. With 8 or 10 bits the difference is much smaller. The error diffusion methods look very similar, so you do not need to try them all.

| Algorithm | When to use it and what changes |
| --- | --- |
| **Blue Noise (recommended)** | First choice. Very fine, even noise that the eye barely notices. Low GPU cost. |
| ![Evening sky: Off and Blue Noise](images/dither-blue-noise-719x174.webp) | |
| **Ordered Dithering** | Lowest cost. A regular pattern that can show as a fine grid in gradients. |
| ![Evening sky: Off and Ordered](images/dither-ordered-719x174.webp) | |
| **Random Dithering** | White noise. Coarser and more visible than Blue Noise. Only for comparison. |
| ![Evening sky: Off and Random](images/dither-random-719x174.webp) | |
| **Off** | No dithering. Gradients can show steps, especially at 8 bits. Only for testing. |
| ![Evening sky: Off and Blue Noise](images/dither-off-719x174.webp) | |
| **Error Diffusion: Simple** | The cheapest error diffusion. Shows fine slanted lines. Not recommended. |
| ![Evening sky: Off and Simple](images/dither-simple-719x174.webp) | |
| **Error Diffusion: False Floyd-Steinberg** | A simplified Floyd-Steinberg with coarser, more visible patterns. Not recommended. |
| ![Evening sky: Off and False Floyd-Steinberg](images/dither-false-floyd-steinberg-719x174.webp) | |
| **Error Diffusion: Sierra Lite** | Almost like Floyd-Steinberg and slightly cheaper. Good for weak GPUs. |
| ![Evening sky: Off and Sierra Lite](images/dither-sierra-lite-719x174.webp) | |
| **Error Diffusion: Floyd-Steinberg** | The usual error diffusion. Each rounding error is passed on to the neighbouring pixels. Some viewers find it slightly crisper than Blue Noise. Costs a little more. |
| ![Evening sky: Off and Floyd-Steinberg](images/dither-floyd-steinberg-719x174.webp) | |
| **Error Diffusion: Atkinson** | Passes on only 75 % of the error. This slightly changes contrast in shadows and highlights. Made for graphics, not video. |
| ![Evening sky: Off and Atkinson](images/dither-atkinson-719x174.webp) | |
| **Error Diffusion: Jarvis-Judice-Ninke** | Large kernel. Slightly smoother, with fewer worm-like patterns in gradients. About five times the cost of Floyd-Steinberg. |
| ![Evening sky: Off and Jarvis-Judice-Ninke](images/dither-jarvis-judice-ninke-719x174.webp) | |
| **Error Diffusion: Stucki** | Large kernel. Slightly smoother, with fewer worm-like patterns in gradients. About five times the cost of Floyd-Steinberg. |
| ![Evening sky: Off and Stucki](images/dither-stucki-719x174.webp) | |
| **Error Diffusion: Burkes** | Between Floyd-Steinberg and the large kernels. No clear advantage. |
| ![Evening sky: Off and Burkes](images/dither-burkes-719x174.webp) | |
| **Error Diffusion: Sierra 2** | Between Floyd-Steinberg and the large kernels. No clear advantage. |
| ![Evening sky: Off and Sierra 2](images/dither-sierra-2-719x174.webp) | |
| **Error Diffusion: Sierra 3** | Large kernel. Slightly smoother, with fewer worm-like patterns in gradients. About five times the cost of Floyd-Steinberg. |
| ![Evening sky: Off and Sierra 3](images/dither-sierra-3-719x174.webp) | |

**Quick test:** Pause on a dark sky or a fade to black. Move close to the screen and switch between Blue Noise and Floyd-Steinberg. From the normal viewing distance most people see no difference.

---

[← General](General.md) · [Black Bars / Zoom →](Black-Bars-and-Zoom.md)
