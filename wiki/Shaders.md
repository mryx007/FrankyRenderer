**English** · [Deutsch](DE-Shaders.md) · [中文](ZH-Shaders.md) · [Русский](RU-Shaders.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Sources](Sources.md)

Bundled and custom shaders and the order they run in.

**On this page**

- [Everyday examples](#shaders-examples)
- [Chain Controls](#shaders-chain-controls)
- [AiUpscale Photo 2x](#shaders-aiupscale-photo-2x)
- [AMD CAS](#shaders-amd-cas)
- [Anime4K CNN 2x M](#shaders-anime4k-cnn-2x-m)
- [Anti-Ringing](#shaders-anti-ringing)
- [ArtCNN C4F16](#shaders-artcnn-c4f16)
- [Bilateral Denoise](#shaders-bilateral-denoise)
- [CfL Prediction](#shaders-cfl-prediction)
- [Chroma Denoise](#shaders-chroma-denoise)
- [Clarity](#shaders-clarity)
- [CuNNy 2x12 DS](#shaders-cunny-2x12-ds)
- [DPID](#shaders-dpid)
- [FineDehalo](#shaders-finedehalo)
- [FSRCNNX 2x](#shaders-fsrcnnx-2x)
- [Guided Detail Enhance](#shaders-guided-detail-enhance)
- [hdeband](#shaders-hdeband)
- [KrigBilateral](#shaders-krigbilateral)
- [neo-f3kdb](#shaders-neo-f3kdb)
- [NLMeans](#shaders-nlmeans)
- [PixelClipper](#shaders-pixelclipper)
- [RAVU Zoom AR R2](#shaders-ravu-zoom-ar-r2)
- [RAVU Zoom AR R3](#shaders-ravu-zoom-ar-r3)
- [RAVU Zoom R3](#shaders-ravu-zoom-r3)
- [SSimDownscaler](#shaders-ssimdownscaler)
- [Shader list and custom files](#shaders-shader-list-and-custom-files)

<a id="shaders-examples"></a>

## Everyday examples

Examples from everyday viewing. Change one setting at a time and compare the same scene.

**Shaders for enlarging: branches**

![Enlarging shaders compared with two normal filters, fine branches at double size](images/shader-upscalers-719x355.webp)

Enlarging shaders compared with two normal filters, fine branches at double size. **bilinear** and **ewa_lanczos** are softer, the shaders bring out the branches.

**Shaders for enlarging: lettering**

![The same comparison with lettering](images/shader-upscalers-lettering-719x355.webp)

The same comparison with lettering. The shaders have sharper edges than **ewa_lanczos**.

**Shaders for scaling down**

![Shaders for scaling down, fine branches from 4K](images/shader-downscalers-719x174.webp)

Shaders for scaling down, fine branches from 4K. **SSimDownscaler** has the most contrast, **DPID** keeps many fine twigs, **mitchell** without a shader is the softest.

| Situation | Setting | What to check |
| --- | --- | --- |
| Old anime DVD on a large screen. | [Anime4K CNN 2x M](#shaders-anime4k-cnn-2x-m) or [ArtCNN C4F16](#shaders-artcnn-c4f16). | Lines should be clean. Check the render time with Ctrl+J. |
| Old live-action DVD or 720p file on a 4K TV. | [FSRCNNX 2x](#shaders-fsrcnnx-2x) or [RAVU Zoom AR R2](#shaders-ravu-zoom-ar-r2). | Hair and fabric should look finer without artificial halos. |
| A phone video shot in the evening is very noisy. | [NLMeans](#shaders-nlmeans). | Fine textures and film grain should remain. |
| Colored blotches dance in dark areas. | [Chroma Denoise](#shaders-chroma-denoise). | Small colored details must not smear. |
| Streaming file with steps in dark gradients. | [hdeband](#shaders-hdeband) or [neo-f3kdb](#shaders-neo-f3kdb). | Alternatively, try [Debanding](Processing.md#processing-debanding) under Processing first. |
| Old film scan with bright outlines around dark objects. | [FineDehalo](#shaders-finedehalo). | Intended outlines should stay. |
| The picture looks slightly soft. | [AMD CAS](#shaders-amd-cas) at low strength. | Too much emphasizes noise and halos. |
| The picture looks flat and hazy. | [Clarity](#shaders-clarity). | Too much makes faces look harsh. |
| 4K video on a 1080p laptop. | [SSimDownscaler](#shaders-ssimdownscaler) with **mitchell** as the downscaler. | Fine patterns should not flicker during pans. |
| Red text or red clothing has blurry color edges. | [KrigBilateral](#shaders-krigbilateral) or [CfL Prediction](#shaders-cfl-prediction). | Color edges should line up with the outlines. |
| You want to compare quickly what the shaders do. | [Disable All Shaders](#shaders-chain-controls-disable-all-shaders), ideally with a [shortcut](Shortcuts.md). | Order and values stay saved. |

<a id="shaders-chain-controls"></a>

## Chain Controls

The processing stage sets when a shader runs. Some run only when enlarging or shrinking the picture. Compare one effect at a time.

| Setting | What it does |
| --- | --- |
| <a id="shaders-chain-controls-disable-all-shaders"></a>**Disable All Shaders** | Turns off all bundled shaders. Your values and the order stay saved. On the normal shader page this is called All Off. |

<a id="shaders-chain-controls-automatic-order"></a>

### Automatic Order

**On** orders compatible shaders within their processing stage. **Off** lets you set the positions of enabled shaders yourself, with **Chain Position** in the shader's settings.

<a id="shaders-aiupscale-photo-2x"></a>

## AiUpscale Photo 2x

<a id="shaders-aiupscale-photo-2x-enabled"></a>

2× upscaling for photographic material, with optional sharpening.

![Close-up of lettering at double size](images/shader-aiupscale-719x204.webp)

Close-up of lettering at double size. With **On** the edges are sharper, but get dark outlines.

| Setting | What it does |
| --- | --- |
| <a id="shaders-aiupscale-photo-2x-sharpen-sharp"></a>**Sharpen (SHARP)** | **On** adds sharpening during upscaling. Text or skin can look harsher. **Off** upscales normally. |

<a id="shaders-aiupscale-photo-2x-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-amd-cas"></a>

## AMD CAS

<a id="shaders-amd-cas-enabled"></a>

Contrast-adaptive sharpening. Compare fine texture and hard edges.

![Close-up of soft leaves](images/shader-cas-717x224.webp)

Close-up of soft leaves. With **On** the edges are clearer. **Strength (STR)** is 1 here.

| Setting | What it does |
| --- | --- |
| <a id="shaders-amd-cas-strength-str"></a>**Strength (STR)** | Higher strength makes edges and textures clearer. Too much accentuates noise and creates halos. |

<a id="shaders-amd-cas-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-anime4k-cnn-2x-m"></a>

## Anime4K CNN 2x M

<a id="shaders-anime4k-cnn-2x-m-enabled"></a>

Neural upscaling for drawn or animated material.

![Close-up of a cartoon at double size](images/anime4k-721x358.webp)

Close-up of a cartoon at double size. With **On** the outlines are sharper and cleaner.

<a id="shaders-anime4k-cnn-2x-m-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-anti-ringing"></a>

## Anti-Ringing

<a id="shaders-anti-ringing-enabled"></a>

Reduces bright or dark outlines left by scaling.

![Close-up of lettering scaled with lanczos](images/shader-anti-ringing-721x204.webp)

Close-up of lettering scaled with **lanczos**. With **On** the dark outlines disappear.

| Setting | What it does |
| --- | --- |
| <a id="shaders-anti-ringing-sample-taps-tap"></a>**Sample Taps (TAP)** | How large the area is that the shader uses to find the limits at an edge. Larger changes which edge values are accepted and costs more. |
| <a id="shaders-anti-ringing-strength-str"></a>**Strength (STR)** | Blends the anti-ringing correction into the image. Higher values constrain overshoot more strongly, potentially reducing the crispness produced by the scaler. |

<a id="shaders-anti-ringing-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-artcnn-c4f16"></a>

## ArtCNN C4F16

<a id="shaders-artcnn-c4f16-enabled"></a>

Neural upscaling. Check line art, color edges and GPU time.

![Close-up of lettering and a roof edge at double size](images/artcnn-719x388.webp)

Close-up of lettering and a roof edge at double size. With **On** both are much sharper than with ewa_lanczos alone.

<a id="shaders-artcnn-c4f16-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-bilateral-denoise"></a>

## Bilateral Denoise

<a id="shaders-bilateral-denoise-enabled"></a>

Reduces noise while accounting for differences in brightness or color across edges.

**Off and On**

![Close-up of a picture with fine noise](images/shader-bilateral-719x184.webp)

Close-up of a picture with fine noise. With **On** it becomes calmer.

| Setting | What it does |
| --- | --- |
| <a id="shaders-bilateral-denoise-sample-taps-tap"></a>**Sample Taps (TAP)** | How far the shader samples around each pixel, in both directions. A value of 5 therefore means more than five samples. |
| <a id="shaders-bilateral-denoise-ss-ss"></a>**SS (SS)** | Higher gives distant samples more weight. Lower keeps the effect near the center. |
| <a id="shaders-bilateral-denoise-sr-sr"></a>**SR (SR)** | Higher also mixes samples with larger brightness differences. |
| ![SR 0.05 and 0.3: higher removes more noise, but makes edges softer](images/bilateral-strength-719x204.webp) | **SR** 0.05 and 0.3: higher removes more noise, but makes edges softer. |

<a id="shaders-bilateral-denoise-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-cfl-prediction"></a>

## CfL Prediction

<a id="shaders-cfl-prediction-enabled"></a>

Uses brightness as a guide when reconstructing color resolution at edges.

![Red lettering, saved with coarse color as in most videos](images/shader-cfl-719x192.webp)

Red lettering, saved with coarse color as in most videos. With **On** the edges are clean.

| Setting | What it does |
| --- | --- |
| <a id="shaders-cfl-prediction-chroma-offset-x-chroma-offset-x"></a>**chroma offset x (chroma_offset_x)** | Moves the luma reference sideways when predicting chroma. This can fix a real shift, but causes one if the source was correct. |
| <a id="shaders-cfl-prediction-chroma-offset-y-chroma-offset-y"></a>**chroma offset y (chroma_offset_y)** | Moves the luma reference up or down when predicting chroma. This can fix a real shift, but causes one if the source was correct. |
| <a id="shaders-cfl-prediction-distance-coeff-distance-coeff"></a>**distance coeff (distance_coeff)** | How fast the weight of a reference falls with distance. Higher favors nearby samples, lower lets distant ones count more. |
| <a id="shaders-cfl-prediction-intensity-coeff-intensity-coeff"></a>**intensity coeff (intensity_coeff)** | How much a brightness difference lowers the weight of a reference. Higher only uses samples of similar brightness. That can protect edges, but averages fewer samples. |

<a id="shaders-cfl-prediction-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-chroma-denoise"></a>

## Chroma Denoise

<a id="shaders-chroma-denoise-enabled"></a>

Reduces color noise. Check fine color transitions.

![Close-up of a picture with color noise](images/shader-chroma-denoise-717x224.webp)

Close-up of a picture with color noise. With **On** the color spots disappear. **Threshold (THR)** is 25 here.

| Setting | What it does |
| --- | --- |
| <a id="shaders-chroma-denoise-threshold-thr"></a>**Threshold (THR)** | Controls the chroma-noise threshold in the shader’s 0–255 convention. It is intended for unwanted color speckles or color variation, rather than primarily removing monochrome grain. |

<a id="shaders-chroma-denoise-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-clarity"></a>

## Clarity

<a id="shaders-clarity-enabled"></a>

Enhances local contrast. Shadows and highlights have separate strength controls.

![A hazy picture](images/shader-clarity-719x224.webp)

A hazy picture. With **On** leaves and bricks stand out more. **Strength (STR)** and **Shadow Strength (STRD)** are 1 here.

| Setting | What it does |
| --- | --- |
| <a id="shaders-clarity-radius-rad"></a>**Radius (RAD)** | Blur preset that isolates the local contrast. The number selects a preset, not a radius in pixels. |
| <a id="shaders-clarity-shift-shift"></a>**SHIFT (SHIFT)** | Multiplies the sample offsets of the blur. Larger offsets reach farther from each pixel and affect larger structures. |
| <a id="shaders-clarity-strength-str"></a>**Strength (STR)** | Overall strength of the local contrast. It makes shapes and texture stand out. Too much changes the intended soft look and emphasizes compression. |
| <a id="shaders-clarity-shadow-strength-strd"></a>**Shadow Strength (STRD)** | Strength in dark areas. More can expose noise and disturb smooth dark gradients. |
| <a id="shaders-clarity-highlight-strength-strl"></a>**Highlight Strength (STRL)** | Strength in bright areas. Too much causes halos or excessive texture. |
| <a id="shaders-clarity-bm-bm"></a>**BM (BM)** | Blend formula: 1 Soft Light, 2 Overlay, 3 Hard Light, 4 Multiply, 5 Vivid Light, 6 Linear Light, 7 Addition. The numbers are modes, not levels of quality or strength. |
| <a id="shaders-clarity-cd-cd"></a>**CD (CD)** | Protection limit for dark tones, from 0–255. The mask fades the effect in dark values relative to it. |
| <a id="shaders-clarity-cl-cl"></a>**CL (CL)** | Protection limit for bright tones. The mask fades the effect toward the bright end. |
| <a id="shaders-clarity-debug-view-debug"></a>**Debug View (DEBUG)** | 0 is the normal picture, 1 the extracted detail, 2 the protection mask. A gray or unusual picture is normal in these modes. |
| <a id="shaders-clarity-halo-guard-halo-guard"></a>**Halo Guard (HALO_GUARD)** | Limits the effect beside hard edges. Flat areas next to them then get no bright or dark halos. 1 is full protection and the default, 0 turns it off. |

<a id="shaders-clarity-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-cunny-2x12-ds"></a>

## CuNNy 2x12 DS

<a id="shaders-cunny-2x12-ds-enabled"></a>

Neural upscaling. Check fine lines and GPU time.

![Close-up of lettering at double size](images/shader-cunny-719x204.webp)

Close-up of lettering at double size. With **On** the edges are sharper and stay clean.

<a id="shaders-cunny-2x12-ds-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-dpid"></a>

## DPID

<a id="shaders-dpid-enabled"></a>

Preserves detail when reducing the image. Check patterns in motion.

**Off and On**

![Close-up of lettering, scaled down](images/shader-dpid-719x192.webp)

Close-up of lettering, scaled down. With **On** the edges are harder and clearer.

| Setting | What it does |
| --- | --- |
| <a id="shaders-dpid-lbd-lbd"></a>**LBD (LBD)** | How strongly sample differences affect the detail-preserving weights. 0 weights all samples the same here. Higher emphasizes samples that differ more from their surroundings. |
| ![LBD 0 and 2.5: higher makes edges harder](images/dpid-detail-721x220.webp) | **LBD** 0 and 2.5: higher makes edges harder. |

<a id="shaders-dpid-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-finedehalo"></a>

## FineDehalo

<a id="shaders-finedehalo-enabled"></a>

Reduces halos at edges. Check light outlines around dark objects.

![Close-up of a drawn eye with bright halos](images/shader-finedehalo-717x224.webp)

Close-up of a drawn eye with bright halos. With **On** they are almost gone. **Bright Halo Strength (STR_B)** is 2, both radii are 3 here.

| Setting | What it does |
| --- | --- |
| <a id="shaders-finedehalo-horizontal-radius-rx"></a>**Horizontal Radius (RX)** | Horizontal range for finding and reducing halos at edges. Larger handles wider halos, but can affect more real detail. |
| <a id="shaders-finedehalo-vertical-radius-ry"></a>**Vertical Radius (RY)** | Vertical range for finding and reducing halos at edges. Larger handles wider halos, but can affect more real detail. |
| <a id="shaders-finedehalo-strong-edge-low-thmi"></a>**Strong Edge Low (THMI)** | Lower threshold of the strong-edge mask. Edges below it count as weaker. The upper threshold ends the transition. |
| <a id="shaders-finedehalo-strong-edge-high-thma"></a>**Strong Edge High (THMA)** | Upper threshold of the strong-edge mask. With Strong Edge Low it decides which edges count as strong. |
| <a id="shaders-finedehalo-light-edge-low-thlimi"></a>**Light Edge Low (THLIMI)** | Lower threshold of the lighter-edge mask, which protects edge structures when halos are removed. It changes the mask, not the overall brightness. |
| <a id="shaders-finedehalo-light-edge-high-thlima"></a>**Light Edge High (THLIMA)** | Upper threshold of the lighter-edge mask. Use it with Light Edge Low; the two should not be equal or reversed. |
| <a id="shaders-finedehalo-dark-halo-strength-str-d"></a>**Dark Halo Strength (STR_D)** | Correction of dark halos beside an edge. A dark halo is an unnaturally dark outline outside the original edge. |
| <a id="shaders-finedehalo-bright-halo-strength-str-b"></a>**Bright Halo Strength (STR_B)** | Correction of bright halos. These light outlines appear after too much sharpening or in already processed sources. |
| <a id="shaders-finedehalo-low-sensitivity-sens-l"></a>**Low Sensitivity (SENS_L)** | Sensitivity at the low end of the edge and mask processing. It shapes the mask and is not a sharpening strength. |
| <a id="shaders-finedehalo-high-sensitivity-sens-h"></a>**High Sensitivity (SENS_H)** | Sensitivity at the high end of the edge and mask processing. It interacts with the mask thresholds, so it is not a fixed percentage of halo removal. |
| <a id="shaders-finedehalo-debug-view-debug"></a>**Debug View (DEBUG)** | Shows an intermediate step: 0 is the picture, 1 the outside mask, 2 the shrink/smooth step. 3 is edge detection, 4 the strong mask. For diagnostics, not for viewing. |

<a id="shaders-finedehalo-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-fsrcnnx-2x"></a>

## FSRCNNX 2x

<a id="shaders-fsrcnnx-2x-enabled"></a>

Neural upscaling for 2× enlargement.

![Close-up of lettering at double size](images/shader-fsrcnnx-719x204.webp)

Close-up of lettering at double size. With **On** the edges are sharper.

<a id="shaders-fsrcnnx-2x-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-guided-detail-enhance"></a>

## Guided Detail Enhance

<a id="shaders-guided-detail-enhance-enabled"></a>

Brings out local detail. Watch for changes to textures and outlines.

![Close-up of soft leaves](images/shader-guided-detail-717x224.webp)

Close-up of soft leaves. With **On** leaf veins and edges stand out more. **Strength (STR)** is 2 here.

| Setting | What it does |
| --- | --- |
| <a id="shaders-guided-detail-enhance-radius-rad"></a>**Radius (RAD)** | Range of the base filter. Wider changes the size of the detail it extracts and looks at a larger area. |
| <a id="shaders-guided-detail-enhance-regularization-eps"></a>**Regularization (EPS)** | How closely the base follows local edges. Higher makes it smoother and less sensitive to small variations, which changes the extracted detail. |
| <a id="shaders-guided-detail-enhance-subsampling-subsam"></a>**Subsampling (SUBSAM)** | Higher calculates parts of the filter with fewer samples. That saves work, but is less precise. |
| <a id="shaders-guided-detail-enhance-strength-str"></a>**Strength (STR)** | How much of the extracted detail is added back. Higher can emphasize texture, noise and halos together. |
| <a id="shaders-guided-detail-enhance-halo-guard-halo-guard"></a>**Halo Guard (HALO_GUARD)** | Limits the effect beside hard edges. Flat areas next to them then get no bright or dark halos. 1 is full protection and the default, 0 turns it off. |

<a id="shaders-guided-detail-enhance-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-hdeband"></a>

## hdeband

<a id="shaders-hdeband-enabled"></a>

Smooths steps in gradients. Check dark transitions and film grain.

**Off and On**

![Dark evening sky, brightened here](images/shader-hdeband-719x194.webp)

Dark evening sky, brightened here. With **On** the steps disappear.

| Setting | What it does |
| --- | --- |
| <a id="shaders-hdeband-s-s"></a>**S (S)** | How fast the weight falls with distance. Higher reduces the influence of distant samples more. |
| <a id="shaders-hdeband-si-si"></a>**SI (SI)** | How fast the weight falls with brightness difference. Higher needs more similar brightness and mixes unlike samples less. |
| <a id="shaders-hdeband-sr-sr"></a>**SR (SR)** | Lower limit for continuing the search in a direction. Higher continues more easily past samples that fail the run test. |
| <a id="shaders-hdeband-sw-sw"></a>**SW (SW)** | Weight of the pixel itself. Higher stays closer to the original, so surrounding samples usually change it less. |
| <a id="shaders-hdeband-radius-radius"></a>**Radius (RADIUS)** | How many steps the shader searches outward. Sparsity sets the step size, so this is not the maximum distance in pixels. |
| ![RADIUS 4 and 32: the larger radius removes wide steps](images/hdeband-radius-719x194.webp) | **RADIUS** 4 and 32: the larger radius removes wide steps. Brightened here. |
| <a id="shaders-hdeband-sparsity-sparsity"></a>**SPARSITY (SPARSITY)** | Gap between the search steps. Larger covers a wider area with the same number of steps, not more samples. |
| <a id="shaders-hdeband-directions-directions"></a>**DIRECTIONS (DIRECTIONS)** | Number of search directions, up to eight (straight and diagonal). |
| <a id="shaders-hdeband-run-start-run-start"></a>**RUN START (RUN_START)** | **On** assumes a smooth run at the start of the search. **Off** checks it from the first samples. |
| <a id="shaders-hdeband-tolerance-tolerance"></a>**TOLERANCE (TOLERANCE)** | How much neighboring samples may vary and still count as a flat run. Larger accepts more small variation, but may take texture or noise for part of a band. |

<a id="shaders-hdeband-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-krigbilateral"></a>

## KrigBilateral

<a id="shaders-krigbilateral-enabled"></a>

Reconstructs color resolution using edges as a guide.

![Red lettering, saved with coarse color as in most videos](images/shader-krigbilateral-719x192.webp)

Red lettering, saved with coarse color as in most videos. With **On** the edges are clean.

<a id="shaders-krigbilateral-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-neo-f3kdb"></a>

## neo-f3kdb

<a id="shaders-neo-f3kdb-enabled"></a>

Another way to reduce banding, with optional grain.

**Off and On**

![Dark evening sky, brightened here](images/shader-neo-f3kdb-719x194.webp)

Dark evening sky, brightened here. With **On** the steps disappear. The three thresholds are 0.05 here.

| Setting | What it does |
| --- | --- |
| <a id="shaders-neo-f3kdb-range-range"></a>**RANGE (RANGE)** | How far away the random reference samples can be. Larger handles wider bands, but may cross real edges in the picture. |
| <a id="shaders-neo-f3kdb-grain-grain"></a>**Grain (GRAIN)** | Adds synthetic grain. It can hide remaining steps, but also changes a clean picture. It is not restored film texture. |
| ![GRAIN 0 and 0.04: higher adds visible noise](images/f3kdb-grain-719x194.webp) | **GRAIN** 0 and 0.04: higher adds visible noise. Brightened here. |
| <a id="shaders-neo-f3kdb-grad-grad"></a>**GRAD (GRAD)** | **On** adapts the thresholds to the local gradient. **Off** uses the set thresholds directly. |
| <a id="shaders-neo-f3kdb-average-threshold-thr-avg"></a>**Average Threshold (THR_AVG)** | Limit for the difference between the pixel and the average of its references. Larger corrects more, but risks smoothing texture. |
| <a id="shaders-neo-f3kdb-maximum-threshold-thr-max"></a>**Maximum Threshold (THR_MAX)** | Limit for the most different reference sample. It keeps a very different neighbor out of the correction. |
| <a id="shaders-neo-f3kdb-middle-threshold-thr-mid"></a>**Middle Threshold (THR_MID)** | Limit for a test that compares references in pairs (second difference). It helps tell a smooth gradient from structure that should stay. |
| <a id="shaders-neo-f3kdb-combined-threshold-thr-all"></a>**Combined Threshold (THR_ALL)** | **On** also uses Average Threshold for the maximum and paired checks. **Off** gives each check its own threshold. |
| <a id="shaders-neo-f3kdb-ab-ab"></a>**AB (AB)** | Only with GRAD on: how much the thresholds are raised where the gradients pass the consistency test. |
| <a id="shaders-neo-f3kdb-am-am"></a>**AM (AM)** | Tolerance when comparing gradient directions for the adaptive boost. An internal normalized value, not an angle in degrees. |

<a id="shaders-neo-f3kdb-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-nlmeans"></a>

## NLMeans

<a id="shaders-nlmeans-enabled"></a>

Reduces noise using similar image areas. Check whether grain and fine textures survive.

![Close-up of a picture with fine noise](images/nlmeans-719x204.webp)

Close-up of a picture with fine noise. With **On** the sky and the sign become smooth, the lettering stays sharp.

| Setting | What it does |
| --- | --- |
| <a id="shaders-nlmeans-reference-mode-ref"></a>**Reference Mode (REF)** | **Off** uses the basic NLMeans method. **On** adds an internal reference calculation to guide denoising. |

<a id="shaders-nlmeans-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-pixelclipper"></a>

## PixelClipper

<a id="shaders-pixelclipper-enabled"></a>

Limits local pixel overshoot. Check fine edges and highlights.

![Close-up of lettering enlarged with lanczos](images/shader-pixelclipper-717x214.webp)

Close-up of lettering enlarged with **lanczos**. With **On** the dark outlines disappear.

| Setting | What it does |
| --- | --- |
| <a id="shaders-pixelclipper-image-sampling-mode-taps-scale"></a>**Image Sampling Mode (TAPS_scale)** | **Off** uses four samples to estimate image-edge limits. **On** uses twelve to cover a larger area at extra GPU cost. |
| <a id="shaders-pixelclipper-chroma-sampling-mode-taps-cscale"></a>**Chroma Sampling Mode (TAPS_cscale)** | **Off** uses four samples to estimate color-edge limits. **On** uses twelve and costs more GPU time. |
| <a id="shaders-pixelclipper-upscaling-limit-clip-scale"></a>**Upscaling Limit (CLIP_scale)** | Limits overshoot when enlarging the picture, compared with the neighboring pixels. |
| <a id="shaders-pixelclipper-chroma-limit-clip-cscale"></a>**Chroma Limit (CLIP_cscale)** | Limits overshoot when enlarging chroma, compared with the neighboring pixels. |
| <a id="shaders-pixelclipper-downscaling-limit-clip-dscale"></a>**Downscaling Limit (CLIP_dscale)** | Limits overshoot when shrinking the picture, compared with the neighboring pixels. |

<a id="shaders-pixelclipper-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-ravu-zoom-ar-r2"></a>

## RAVU Zoom AR R2

![Fine branches at double size](images/shader-ravu-zoom-ar-r2-721x222.webp)

Fine branches at double size. With **Off**, **ewa_lanczos** enlarges the picture. With **On** the branches are clearer.

<a id="shaders-ravu-zoom-enabled"></a>

<a id="shaders-ravu-zoom"></a>

Upscales with edge protection. Check fine outlines for halos.

<a id="shaders-ravu-zoom-ar-r2-chain-position"></a>

<a id="shaders-ravu-zoom-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-ravu-zoom-ar-r3"></a>

## RAVU Zoom AR R3

RAVU upscaling with a radius of 3 and anti-ringing.

![Fine branches at double size](images/shader-ravu-zoom-ar-r3-721x222.webp)

Fine branches at double size. With **Off**, **ewa_lanczos** enlarges the picture. With **On** the branches are clearer.

<a id="shaders-ravu-zoom-ar-r3-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-ravu-zoom-r3"></a>

## RAVU Zoom R3

RAVU upscaling with a radius of 3.

![Fine branches at double size, without anti-ringing](images/shader-ravu-zoom-r3-721x222.webp)

Fine branches at double size, without anti-ringing. With **On** the branches have the most contrast, but also bright outlines.

<a id="shaders-ravu-zoom-r3-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-ssimdownscaler"></a>

## SSimDownscaler

<a id="shaders-ssimdownscaler-enabled"></a>

Uses local image detail when reducing size. Try Mitchell as a starting point. Oversharp (THR) adds sharpening.

![Close-up of lettering, scaled down](images/shader-ssimdownscaler-718x185.webp)

Close-up of lettering, scaled down from 4K. With **On** the letters are clearer, thin dark edges remain around them. With **Anti-Ringing (AR)** also on and [Global Anti-Ringing](Scaling.md#scaling-filters-global-anti-ringing) at 1, the dark edges are almost gone.

| Setting | What it does |
| --- | --- |
| <a id="shaders-ssimdownscaler-oversharp-thr"></a><a id="shaders-ssimdownscaler-threshold-thr"></a>**Oversharp (THR)** | Adjusts the oversharpening-related term in the structural correction and the threshold used by its debug view. It is not a generic noise threshold. |
| <a id="shaders-ssimdownscaler-anti-ringing-ar"></a><a id="shaders-ssimdownscaler-ar"></a>**Anti-Ringing (AR)** | **Off (default).** On limits halos at hard edges and costs more GPU. The strength follows [Global Anti-Ringing](Scaling.md#scaling-filters-global-anti-ringing). |
| <a id="shaders-ssimdownscaler-debug-view-debug"></a>**Debug View (DEBUG)** | **On** shows the correction in red and blue, for diagnostics. **Off** shows the normally scaled video. |

<a id="shaders-ssimdownscaler-chain-position"></a>

The [chain order](#shaders-chain-controls-automatic-order) sets when the shader runs within its stage.

<a id="shaders-shader-list-and-custom-files"></a>

## Shader list and custom files

<a id="eigene-shader"></a>

Switch shaders on and off in the list. **All Off** helps you compare. **Reset Shader** restores the selected shader’s settings. **Ctrl+J** shows shaders that are still preparing.

## Adding your own shaders

Place mpv-compatible **.glsl** or **.hook** files in **shaders\Custom** beside FrankyRenderer.ax. Unpack packs with an **input.conf** completely and keep their folder structure. The renderer shows the available parameters. The shader must support the current video and processing stage.

Bundled shaders are in **shaders\PlayKit**. Delete a file there and it leaves the list. A package update can bring it back.
