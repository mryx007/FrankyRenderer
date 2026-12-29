**English** · [Deutsch](DE-Scaling.md) · [中文](ZH-Scaling.md) · [Русский](RU-Scaling.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Sources](Sources.md)

Filters for image size, color edges and motion.

**On this page**

- [What do I use when?](#scaling-filters)
- [RTX Video Super Resolution](#scaling-rtx-video-super-resolution)
- [Image Upscaler (picture gets bigger)](#scaling-filters-image-upscaler)
- [Image Downscaler (picture gets smaller)](#scaling-filters-image-downscaler)
- [Downscale in Linear Light](#scaling-filters-downscale-in-linear-light)
- [Plane Upscaler (enlarging color)](#scaling-filters-plane-upscaler-chroma-alpha)
- [Plane Downscaler (shrinking color)](#scaling-filters-plane-downscaler-chroma-alpha)
- [Global Anti-Ringing](#scaling-filters-global-anti-ringing)
- [Enable Smooth Motion](#scaling-filters-enable-smooth-motion)
- [Frame Mixer (motion)](#scaling-filters-frame-mixer)
- [Present in Advance](#scaling-filters-present-in-advance)
- [Oversample Threshold](#scaling-filters-oversample-threshold)
- [Skip Downscale Anti-Aliasing](#scaling-filters-skip-downscale-anti-aliasing)
- [Preserve Frame Mixer Cache](#scaling-filters-preserve-frame-mixer-cache)
- [Custom Filters (for advanced users)](#custom-filters)

---

<a id="choosing-a-filter"></a>
<a id="filter-for-each-field"></a>
<a id="scaling-filters"></a>

## What do I use when?

| You are watching | What happens | Use this |
| --- | --- | --- |
| A 1080p movie on a 4K TV | The picture gets bigger: [Image Upscaler](#scaling-filters-image-upscaler) | **ewa_lanczos** |
| A 4K movie on a 1080p monitor | The picture gets smaller: [Image Downscaler](#scaling-filters-image-downscaler) | **mitchell** |
| Almost any movie | Color is enlarged: [Plane Upscaler](#scaling-filters-plane-upscaler-chroma-alpha) | **ewa_lanczos** |
| A movie that judders during pans | Frames are blended: [Frame Mixer](#scaling-filters-frame-mixer) | Smooth Motion **On**, **oversample** |

Not sure? Press **Ctrl+J** during playback. The **Image** row shows **Upscaler** or **Downscaler**. With **native size**, you need neither.

The settings below are in the same order as in the menu.

**Video sizes compared**

![Video sizes compared](images/resolutions-719x282.webp)

Video sizes compared. A 4K screen has four times as many pixels as a Full HD video.

**Bigger or smaller?**

![Which filter does the work](images/scale-factors-719x210.webp)

Which filter does the work. Blue to the right: the picture gets bigger. Orange to the left: it gets smaller.

**Sharpness and outlines**

![Filters compared, measured on a hard edge without Anti-Ringing](images/filter-map-719x325.webp)

Filters compared, measured on a hard edge without Anti-Ringing. Further right is sharper, further up means stronger outlines.

<a id="scaling-rtx-video-super-resolution-rtx-video-super-resolution"></a>
<a id="scaling-rtx-video-super-resolution"></a>

## RTX Video Super Resolution

**On** requests AI upscaling from the NVIDIA driver when enlarging. Super Resolution must also be on in the NVIDIA app. **Off** uses the normal scaling filter.

<a id="scaling-filters-image-upscaler"></a>

## Image Upscaler (picture gets bigger)

**Setting:** Image Upscaler. Only works when the picture gets **bigger**, such as a 1080p movie in fullscreen on a 4K TV.

**Use ewa_lanczos.** On a weaker graphics card use **lanczos**, on a very weak one **bilinear**.

The pictures show branches and lettering at double size, with the described filter on the right. **nearest** and **oversample** use pixel art.

| Filter | What you see | Take it, for example, for | GPU load |
| --- | --- | --- | --- |
| **ewa_lanczos** (recommended) | Single hairs and eyelashes are clear. A slanted roof edge or power line runs smoothly, without small steps. | A 1080p Blu-ray or a Netflix series on a 4K TV | high |
| ![ewa_lanczos compared](images/up-ewa-lanczos-719x174.webp) | | | |
| **ewa_lanczossharp** | Beard hair, knitwear and skin pores stand out more than with ewa_lanczos. Film grain and compression blocks stand out more too. | A clean 1080p Blu-ray that looks a bit too soft to you | high |
| ![ewa_lanczossharp compared](images/up-ewa-lanczossharp-719x174.webp) | | | |
| **ewa_lanczos4sharpest** | Small lettering and fine hair are as crisp as possible. Dark branches against a bright sky can get a thin bright outline. | A very good 1080p source on a big 4K TV, when you sit close and have a fast graphics card | very high |
| ![ewa_lanczos4sharpest compared](images/up-ewa-lanczos4sharpest-719x174.webp) | | | |
| **lanczos** (this is **auto**) | About as clear as ewa_lanczos. Slanted lines look slightly rougher, and white lettering can get a faint shadow around it. | A 1080p movie on a laptop or an older graphics card, when ewa_lanczos makes playback stutter | medium |
| ![lanczos compared](images/up-lanczos-719x174.webp) | | | |
| **spline36** | You need to pause and look closely to see a difference from lanczos, for example in hair or grass. | Trying out whether you like it better than lanczos. Otherwise skip it | medium |
| ![spline36 compared](images/up-spline36-719x174.webp) | | | |
| **spline64** | You need to pause and look closely to see a difference from lanczos, for example in hair or grass. | Trying out whether you like it better than lanczos. Otherwise skip it | medium |
| ![spline64 compared](images/up-spline64-719x174.webp) | | | |
| **lanczos4** | You need to pause and look closely to see a difference from lanczos, for example in hair or grass. | Trying out whether you like it better than lanczos. Otherwise skip it | medium |
| ![lanczos4 compared](images/up-lanczos4-719x174.webp) | | | |
| **catmull_rom** | Faces and clothing look natural, fine hair a little less crisp than with lanczos. | A 720p series, when lanczos looks too hard to you | medium |
| ![catmull_rom compared](images/up-catmull-rom-719x174.webp) | | | |
| **bicubic** | The softest filter of all. Hair and lettering are blurry, more than with **bilinear**. Grain and blocks are much less noticeable. | An old, very noisy or blocky video, when the noise bothers you more than the blur | low |
| ![bicubic compared](images/up-bicubic-719x174.webp) | | | |
| **bilinear** | Hair and small lettering, such as a street sign, look a little soft. | An old office laptop, when everything else stutters | very low |
| ![bilinear compared](images/up-bilinear-719x174.webp) | | | |
| **gaussian** | The whole picture looks as if seen through a light haze. Blocks almost disappear, but so do details. | A very blocky old web video, when the blocks bother you more than the blur | low |
| ![gaussian compared](images/up-gaussian-719x174.webp) | | | |
| **nearest** | Every pixel becomes a visible square. Round shapes get steps like a staircase. | A recording of a Game Boy or Super Nintendo game. Not for movies | very low |
| ![nearest compared](images/up-nearest-715x183.webp) | | | |
| **oversample** | Like nearest, but all squares look equally big, even if the picture does not fit the screen exactly. | A retro game recording in fullscreen, when some pixels look wider than others with nearest | very low |
| ![oversample compared](images/up-oversample-715x183.webp) | | | |

**none** means simple scaling by the graphics card without a filter. **custom** is your own filter, see [below](#custom-filters).

<a id="scaling-filters-image-downscaler"></a>

## Image Downscaler (picture gets smaller)

**Setting:** Image Downscaler. Only works when the picture gets **smaller**, such as 4K on a 1080p monitor or a movie in a small window.

**Use mitchell.** If you want it sharper, use **lanczos**.

The pictures show branches and lettering, scaled down from 4K. The described filter is on the right.

| Filter | What you see | Take it, for example, for | GPU load |
| --- | --- | --- | --- |
| **mitchell** (recommended) | A fence, a striped shirt or roof tiles stay calm when the camera moves. Faces look natural. | A 4K movie on a 1080p or 1440p monitor | medium |
| ![mitchell compared](images/down-mitchell-719x174.webp) | | | |
| **lanczos** | Lettering and hair are crisper than with mitchell. A fence or a striped shirt can shimmer when the camera moves. | A 4K movie with many close-ups of faces, or a talk show | medium |
| ![lanczos compared](images/down-lanczos-719x174.webp) | | | |
| **catmull_rom** | Hair is crisper than with mitchell, and a fence stays calmer than with lanczos. | A 4K movie, when mitchell looks too soft and lanczos too restless | medium |
| ![catmull_rom compared](images/down-catmull-rom-719x174.webp) | | | |
| **spline36** | You will hardly see a difference from lanczos without pausing. | Trying out whether you like it better than lanczos. Otherwise skip it | medium |
| ![spline36 compared](images/down-spline36-719x174.webp) | | | |
| **spline64** | You will hardly see a difference from lanczos without pausing. | Trying out whether you like it better than lanczos. Otherwise skip it | medium |
| ![spline64 compared](images/down-spline64-719x174.webp) | | | |
| **lanczos4** | You will hardly see a difference from lanczos without pausing. | Trying out whether you like it better than lanczos. Otherwise skip it | medium |
| ![lanczos4 compared](images/down-lanczos4-719x174.webp) | | | |
| **hermite** (this is **auto**) | Very similar to mitchell: calm, with no bright outlines around lettering. | A 4K movie on a laptop. You do not have to set anything, auto already uses it | low |
| ![hermite compared](images/down-hermite-719x174.webp) | | | |
| **bicubic** | Fine hair and small lettering blur, but hardly anything shimmers. **bicubic** is the softer of the two. | A 4K video in a small window while you work, or a weak laptop | low |
| ![bicubic compared](images/down-bicubic-719x174.webp) | | | |
| **bilinear** | Fine hair and small lettering blur, but hardly anything shimmers. **bicubic** is the softer of the two. | A 4K video in a small window while you work, or a weak laptop | low |
| ![bilinear compared](images/down-bilinear-719x174.webp) | | | |
| **box** | Thin lines can be thick in one place and thin in another, for example on railings. | A picture that is exactly half as big, such as 4K on a 1080p monitor, on a very weak graphics card | very low |
| ![box compared](images/down-box-719x174.webp) | | | |
| **gaussian** | The whole picture looks slightly blurred. | Hardly ever. mitchell is almost always better | low |
| ![gaussian compared](images/down-gaussian-719x174.webp) | | | |
| **ewa_lanczos** and other ewa filters | Crisp like lanczos. You will hardly notice the extra work in the picture. | Trying it out on a fast graphics card. Otherwise use mitchell | high |
| ![ewa_lanczos compared](images/down-ewa-lanczos-719x174.webp) | | | |

<a id="scaling-filters-downscale-in-linear-light"></a>

## Downscale in Linear Light

**On (default)** keeps fine bright details when shrinking, such as stars or small lights at night. **Off** gives fewer halos at hard edges, but darkens these details.

**Off and On**

![Close-up of a night sky, scaled down from 4K](images/linear-light-719x184.webp)

Close-up of a night sky, scaled down from 4K. With **Off** the stars almost disappear.

**Why it exists**

![Why Downscale in Linear Light exists: fine black and white pixels look like the right patch from a distance](images/linear-average-719x117.webp)

Why **Downscale in Linear Light** exists: fine black and white pixels look like the right patch from a distance. Without it they become too dark.

<a id="scaling-filters-plane-upscaler-chroma-alpha"></a>

## Plane Upscaler (enlarging color)

**Setting:** Plane Upscaler (Chroma / Alpha). **Chroma** means color. Videos store brightness and color separately, as two planes, and usually color at a lower resolution. This filter enlarges it. You notice it most at the edges of red or blue lettering, and even there only a little.

**Use ewa_lanczos.** On a weak graphics card use **bilinear**.

**Filters and shaders compared**

![Red lettering, saved with coarse color as in most videos](images/chroma-methods-716x150.webp)

Red lettering, saved with coarse color as in most videos. The shaders **KrigBilateral** and **CfL Prediction** make the edges cleaner than a normal filter.

**What is 4:2:0?**

![Most videos are 4:2:0: four pixels share one color](images/chroma-formats-719x165.webp)

Most videos are **4:2:0**: four pixels share one color. The Plane Upscaler calculates the missing colors.

The pictures show red lettering, with the described filter on the right. The normal filters differ only slightly.

| Filter | What you see | Take it, for example, for | GPU load |
| --- | --- | --- | --- |
| **ewa_lanczos** (recommended) | A red neon sign or a red jersey has a clean edge, the color does not run into the background. | Movies, series and anime | high |
| ![ewa_lanczos compared](images/plane-ewa-lanczos-719x200.webp) | | | |
| **lanczos** | Without pausing, you will hardly see a difference from ewa_lanczos. | A graphics card that is already busy with other filters or shaders | medium |
| ![lanczos compared](images/plane-lanczos-719x200.webp) | | | |
| **bilinear** | Red lettering on black looks slightly washed out at the edge. Faces look the same. | A laptop, or when playback stutters | very low |
| ![bilinear compared](images/plane-bilinear-719x200.webp) | | | |
| **auto** | Whatever you chose under Upscaling also applies to color | Everyone who only wants to set one filter |  |

If Ctrl+J shows **skipped (done by shader)** for **Chroma**, a shader does this job. The filter then has no effect.

<a id="scaling-filters-plane-downscaler-chroma-alpha"></a>

## Plane Downscaler (shrinking color)

**Setting:** Plane Downscaler (Chroma / Alpha). It only works when color has to be made smaller.

**Leave it on auto.** Ordinary movies almost never need it.

<a id="scaling-filters-global-anti-ringing"></a>

## Global Anti-Ringing

Reduces overshoot from the scaling filters. It looks like a bright outline beside a dark edge, or a dark one beside a bright edge.

**Off and On**

![Close-up of lettering with lanczos](images/anti-ringing-721x204.webp)

Close-up of lettering with **lanczos**. With 0 there are dark outlines around the letters, with 1 they are gone.

**What happens at an edge**

![A hard edge, enlarged](images/edge-profile-719x310.webp)

A hard edge, enlarged. **lanczos** overshoots, which you see as outlines. With Anti-Ringing (AR) the overshoot is gone and the edge stays sharp.

<a id="scaling-filters-enable-smooth-motion"></a>

## Enable Smooth Motion

**On** blends neighboring frames to reduce judder from a frame-rate mismatch. Moving edges can show double contours. **Off** does not blend.

![A car in a movie with 24 frames per second at 60 Hz](images/smooth-motion-719x239.webp)

A car in a movie with 24 frames per second at 60 Hz. Each box is one refresh, the number is the movie frame. With **Off**, frames stay for three or two refreshes in turn, which causes judder. With **On**, two frames are blended at the change, so each one stays equally long.

<a id="scaling-filters-frame-mixer"></a>

## Frame Mixer (motion)

**Setting:** Frame Mixer. Only works with **Enable Smooth Motion** set to **On**. Helps when a 24 fps movie judders on a 60 Hz TV.

**Use oversample.**

**none, oversample, hermite, cubic**

![A car drives to the right, each box is one refresh](images/frame-mixer-719x377.webp)

A car drives to the right, each box is one refresh. **none** never blends, **oversample** only at the change, **hermite** often and **cubic** always.

| Filter | What you see | Take it, for example, for |
| --- | --- | --- |
| **oversample** (recommended, this is **auto**) | A slow pan runs more evenly, and faces stay sharp. Now and then a moving edge looks double for a moment | A 24 fps movie on a 60 Hz TV |
| **hermite**, **linear** | The pan runs more smoothly, but a hand waving quickly can appear twice | A calm nature film with long pans |
| **cubic**, **mitchell_clamp** | Motion looks very soft and flowing, and moving faces lose sharpness | Slow landscape shots. Not for action movies |
| **none** | Every picture stays sharp, nothing looks double. Long pans judder slightly | An action movie or sports, when double edges bother you |

<a id="scaling-filters-present-in-advance"></a>

## Present in Advance

How many refreshes ahead pictures go to the display. **Automatic** is recommended: it starts low and adds more only after late pictures. **1 Refresh** gives the lowest delay, but every render peak can drop a picture. **2–4 Refreshes** absorb larger peaks, such as with expensive shaders, but add delay.

<a id="scaling-filters-oversample-threshold"></a>

## Oversample Threshold

Does not blend in a second picture that fills only a small share of a refresh. 0 always blends. Higher values reduce double contours but make the blend less exact.

<a id="scaling-filters-skip-downscale-anti-aliasing"></a>

## Skip Downscale Anti-Aliasing

**Off (default)** keeps anti-aliasing when shrinking. **On** skips it to save GPU time. Fine lines and patterns can then shimmer or look jagged.

![Close-up of branches and a roof edge](images/skip-anti-aliasing-719x364.webp)

Close-up of branches and a roof edge. With **On**, thin branches break up and the roof edge gets steps.

<a id="scaling-filters-preserve-frame-mixer-cache"></a>

## Preserve Frame Mixer Cache

**Off (default)** recalculates mixed frames after size or setting changes. **On** briefly reuses old frames. Resizing looks smoother but can be less sharp for a moment.

<a id="custom-filters"></a>

## Custom Filters (for advanced users)

You do not need this for normal viewing.

<a id="kernel-window-choices"></a>

### Kernel and window choices (custom filters)

**Keep auto** unless you build your own filter. Auto keeps the kernel and window of the starting filter.

**Kernel**

![The curves of some kernels](images/filter-kernels-719x310.webp)

The curves of some kernels. Narrow with dips below 0 means sharp with outlines. Wide without dips means soft.

| Kernel | Character |
| --- | --- |
| **box, triangle** | Simple averaging. Soft, no ringing. Mainly for downscaling. |
| **hermite, mitchell, robidoux** | Smooth cubic curves. Little ringing, slightly soft. Good for downscaling. |
| **catmull_rom, robidouxsharp, bcspline** | Sharper cubic curves. A crisp middle ground. |
| **spline16, spline36, spline64** | Sharp with moderate ringing. A higher number uses more samples: sharper and slower. spline36 is a popular choice for upscaling. |
| **sinc** | The base of Lanczos. Very sharp, but rings strongly without a window. Use it with a window. |
| **jinc** | The round version of sinc and the base of ewa_lanczos. Use it with **Polar (EWA)** on and a window. |
| **sphinx** | Another round kernel, similar to jinc. For experiments. |
| **gaussian, bicubic** | Very soft, no ringing. bicubic is the softest. |
| **quadratic** | Soft and cheap, between box and gaussian. |
| **cubic** | A general cubic curve whose shape comes from the kernel parameters. |
| **oversample** | Keeps hard pixels and blends only at their borders. For pixel art. |
| **cosine, hann, hamming, welch, kaiser, blackman, bohman** | Classic window functions. As a kernel only for experiments; normally chosen as **Window**. |

**Window**

![The curves of some windows](images/filter-windows-719x310.webp)

The curves of some windows. The faster a curve falls, the fewer outlines and the softer the picture.

| Window | Character |
| --- | --- |
| **none** | No window. The kernel is used as it is, which gives more ringing with sinc and jinc. |
| **sinc, jinc** | The windows of lanczos and ewa_lanczos. |
| **hann, hamming** | Balanced tapering. |
| **blackman, kaiser, bohman** | Less ringing, slightly softer. |
| **welch, cosine** | Sharper, with more ringing. |

<a id="scaling-custom-image-upscaler"></a>

### Custom: Image Upscaler

**Radius**

![Radius 2, 3 and 8 with the kernel sinc: the larger it is, the more outlines appear around edges](images/custom-radius-719x174.webp)

**Radius** 2, 3 and 8 with the kernel sinc: the larger it is, the more outlines appear around edges.

**Blur**

![Blur 0.8, 1.0 and 1.4: lower is sharper, higher is softer](images/custom-blur-719x174.webp)

**Blur** 0.8, 1.0 and 1.4: lower is sharper, higher is softer.

| Setting | What it does |
| --- | --- |
| <a id="scaling-custom-image-upscaler-enable-custom-settings"></a>**Enable Custom Settings** | **On** lets you adjust the starting filter. **Off** uses it unchanged. |
| <a id="scaling-custom-image-upscaler-starting-filter"></a>**Starting Filter** | The preset your filter is based on. Its values apply until you change them. It is not an extra filter pass. |
| <a id="scaling-custom-image-upscaler-kernel"></a>**Kernel** | The function that weights the samples. Auto uses the one from the starting filter. See [Kernel and window choices](#kernel-window-choices). |
| <a id="scaling-custom-image-upscaler-window"></a>**Window** | Fades out the outer samples of the kernel, which changes sharpness and ringing. See [Kernel and window choices](#kernel-window-choices). |
| <a id="scaling-custom-image-upscaler-radius"></a>**Radius** | How far from the target position samples count, for resizable kernels. Larger can change the detail, costs more and can increase ringing. |
| <a id="scaling-custom-image-upscaler-clamp"></a>**Clamp** | Reduces negative filter weights. They help some sharp filters rebuild edges, but can cause overshoot. |
| <a id="scaling-custom-image-upscaler-blur"></a>**Blur** | Multiplies the filter width. Below 1 is usually crisper, above 1 softer. |
| <a id="scaling-custom-image-upscaler-taper"></a>**Taper** | Sets how flat the center of the kernel is, so how much the inner samples weigh against the outer ones. |
| <a id="scaling-custom-image-upscaler-anti-ringing"></a>**Anti-Ringing** | Anti-ringing strength for this filter only. 0 uses the global setting. |
| <a id="scaling-custom-image-upscaler-kernel-parameter-1"></a>**Kernel Parameter 1** | First adjustable parameter of the kernel. Its meaning depends on the kernel; it is not a sharpness percentage. |
| <a id="scaling-custom-image-upscaler-kernel-parameter-2"></a>**Kernel Parameter 2** | Second adjustable parameter of the kernel, if it has one. Together with parameter 1 it sets the shape. |
| <a id="scaling-custom-image-upscaler-window-parameter-1"></a>**Window Parameter 1** | First adjustable parameter of the window. Its meaning depends on the window, for example how fast the outer weights fall. |
| <a id="scaling-custom-image-upscaler-window-parameter-2"></a>**Window Parameter 2** | Second adjustable parameter of the window, if it has one. Separate from the two kernel parameters. |
| <a id="scaling-custom-image-upscaler-polar-ewa"></a>**Polar (EWA)** | **On** weights nearby pixels in both directions together (EWA). **Off** filters horizontally and vertically in turn. **Inherit Starting Filter** uses the preset’s method. |

<a id="scaling-custom-image-downscaler"></a>

### Custom: Image Downscaler

| Setting | What it does |
| --- | --- |
| <a id="scaling-custom-image-downscaler-enable-custom-settings"></a>**Enable Custom Settings** | **On** lets you adjust the starting filter. **Off** uses it unchanged. |
| <a id="scaling-custom-image-downscaler-starting-filter"></a>**Starting Filter** | The preset your filter is based on. Its values apply until you change them. It is not an extra filter pass. |
| <a id="scaling-custom-image-downscaler-kernel"></a>**Kernel** | The function that weights the samples. Auto uses the one from the starting filter. See [Kernel and window choices](#kernel-window-choices). |
| <a id="scaling-custom-image-downscaler-window"></a>**Window** | Fades out the outer samples of the kernel, which changes sharpness and ringing. See [Kernel and window choices](#kernel-window-choices). |
| <a id="scaling-custom-image-downscaler-radius"></a>**Radius** | How far from the target position samples count, for resizable kernels. Larger can change the detail, costs more and can increase ringing. |
| <a id="scaling-custom-image-downscaler-clamp"></a>**Clamp** | Reduces negative filter weights. They help some sharp filters rebuild edges, but can cause overshoot. |
| <a id="scaling-custom-image-downscaler-blur"></a>**Blur** | Multiplies the filter width. Below 1 is usually crisper, above 1 softer. |
| <a id="scaling-custom-image-downscaler-taper"></a>**Taper** | Sets how flat the center of the kernel is, so how much the inner samples weigh against the outer ones. |
| <a id="scaling-custom-image-downscaler-anti-ringing"></a>**Anti-Ringing** | Anti-ringing strength for this filter only. 0 uses the global setting. |
| <a id="scaling-custom-image-downscaler-kernel-parameter-1"></a>**Kernel Parameter 1** | First adjustable parameter of the kernel. Its meaning depends on the kernel; it is not a sharpness percentage. |
| <a id="scaling-custom-image-downscaler-kernel-parameter-2"></a>**Kernel Parameter 2** | Second adjustable parameter of the kernel, if it has one. Together with parameter 1 it sets the shape. |
| <a id="scaling-custom-image-downscaler-window-parameter-1"></a>**Window Parameter 1** | First adjustable parameter of the window. Its meaning depends on the window, for example how fast the outer weights fall. |
| <a id="scaling-custom-image-downscaler-window-parameter-2"></a>**Window Parameter 2** | Second adjustable parameter of the window, if it has one. Separate from the two kernel parameters. |
| <a id="scaling-custom-image-downscaler-polar-ewa"></a>**Polar (EWA)** | **On** weights nearby pixels in both directions together (EWA). **Off** filters horizontally and vertically in turn. **Inherit Starting Filter** uses the preset’s method. |

<a id="scaling-custom-plane-upscaler-chroma-alpha"></a>

### Custom: Plane Upscaler (Chroma / Alpha)

| Setting | What it does |
| --- | --- |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-enable-custom-settings"></a>**Enable Custom Settings** | **On** lets you adjust the starting filter. **Off** uses it unchanged. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-starting-filter"></a>**Starting Filter** | The preset your filter is based on. Its values apply until you change them. It is not an extra filter pass. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-kernel"></a>**Kernel** | The function that weights the samples. Auto uses the one from the starting filter. See [Kernel and window choices](#kernel-window-choices). |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-window"></a>**Window** | Fades out the outer samples of the kernel, which changes sharpness and ringing. See [Kernel and window choices](#kernel-window-choices). |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-radius"></a>**Radius** | How far from the target position samples count, for resizable kernels. Larger can change the detail, costs more and can increase ringing. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-clamp"></a>**Clamp** | Reduces negative filter weights. They help some sharp filters rebuild edges, but can cause overshoot. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-blur"></a>**Blur** | Multiplies the filter width. Below 1 is usually crisper, above 1 softer. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-taper"></a>**Taper** | Sets how flat the center of the kernel is, so how much the inner samples weigh against the outer ones. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-anti-ringing"></a>**Anti-Ringing** | Anti-ringing strength for this filter only. 0 uses the global setting. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-kernel-parameter-1"></a>**Kernel Parameter 1** | First adjustable parameter of the kernel. Its meaning depends on the kernel; it is not a sharpness percentage. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-kernel-parameter-2"></a>**Kernel Parameter 2** | Second adjustable parameter of the kernel, if it has one. Together with parameter 1 it sets the shape. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-window-parameter-1"></a>**Window Parameter 1** | First adjustable parameter of the window. Its meaning depends on the window, for example how fast the outer weights fall. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-window-parameter-2"></a>**Window Parameter 2** | Second adjustable parameter of the window, if it has one. Separate from the two kernel parameters. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-polar-ewa"></a>**Polar (EWA)** | **On** weights nearby pixels in both directions together (EWA). **Off** filters horizontally and vertically in turn. **Inherit Starting Filter** uses the preset’s method. |

<a id="scaling-custom-plane-downscaler-chroma-alpha"></a>

### Custom: Plane Downscaler (Chroma / Alpha)

| Setting | What it does |
| --- | --- |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-enable-custom-settings"></a>**Enable Custom Settings** | **On** lets you adjust the starting filter. **Off** uses it unchanged. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-starting-filter"></a>**Starting Filter** | The preset your filter is based on. Its values apply until you change them. It is not an extra filter pass. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-kernel"></a>**Kernel** | The function that weights the samples. Auto uses the one from the starting filter. See [Kernel and window choices](#kernel-window-choices). |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-window"></a>**Window** | Fades out the outer samples of the kernel, which changes sharpness and ringing. See [Kernel and window choices](#kernel-window-choices). |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-radius"></a>**Radius** | How far from the target position samples count, for resizable kernels. Larger can change the detail, costs more and can increase ringing. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-clamp"></a>**Clamp** | Reduces negative filter weights. They help some sharp filters rebuild edges, but can cause overshoot. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-blur"></a>**Blur** | Multiplies the filter width. Below 1 is usually crisper, above 1 softer. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-taper"></a>**Taper** | Sets how flat the center of the kernel is, so how much the inner samples weigh against the outer ones. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-anti-ringing"></a>**Anti-Ringing** | Anti-ringing strength for this filter only. 0 uses the global setting. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-kernel-parameter-1"></a>**Kernel Parameter 1** | First adjustable parameter of the kernel. Its meaning depends on the kernel; it is not a sharpness percentage. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-kernel-parameter-2"></a>**Kernel Parameter 2** | Second adjustable parameter of the kernel, if it has one. Together with parameter 1 it sets the shape. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-window-parameter-1"></a>**Window Parameter 1** | First adjustable parameter of the window. Its meaning depends on the window, for example how fast the outer weights fall. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-window-parameter-2"></a>**Window Parameter 2** | Second adjustable parameter of the window, if it has one. Separate from the two kernel parameters. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-polar-ewa"></a>**Polar (EWA)** | **On** weights nearby pixels in both directions together (EWA). **Off** filters horizontally and vertically in turn. **Inherit Starting Filter** uses the preset’s method. |

<a id="scaling-custom-frame-mixer"></a>

### Custom: Frame Mixer

| Setting | What it does |
| --- | --- |
| <a id="scaling-custom-frame-mixer-enable-custom-settings"></a>**Enable Custom Settings** | **On** lets you adjust the starting filter. **Off** uses it unchanged. |
| <a id="scaling-custom-frame-mixer-starting-filter"></a>**Starting Filter** | The preset for blending frames that you start from. The parameters below override matching parts of it. |
| <a id="scaling-custom-frame-mixer-kernel"></a>**Kernel** | The function that weights the samples. Auto uses the one from the starting filter. See [Kernel and window choices](#kernel-window-choices). |
| <a id="scaling-custom-frame-mixer-window"></a>**Window** | Fades out the outer samples of the kernel, which changes sharpness and ringing. See [Kernel and window choices](#kernel-window-choices). |
| <a id="scaling-custom-frame-mixer-radius"></a>**Radius** | How far from the target position samples count, for resizable kernels. Larger can change the detail, costs more and can increase ringing. |
| <a id="scaling-custom-frame-mixer-clamp"></a>**Clamp** | Reduces negative filter weights. They help some sharp filters rebuild edges, but can cause overshoot. |
| <a id="scaling-custom-frame-mixer-blur"></a>**Blur** | Multiplies the filter width. Below 1 is usually crisper, above 1 softer. |
| <a id="scaling-custom-frame-mixer-taper"></a>**Taper** | Sets how flat the center of the kernel is, so how much the inner samples weigh against the outer ones. |
| <a id="scaling-custom-frame-mixer-anti-ringing"></a>**Anti-Ringing** | Anti-ringing strength for this filter only. 0 uses the global setting. |
| <a id="scaling-custom-frame-mixer-kernel-parameter-1"></a>**Kernel Parameter 1** | First adjustable parameter of the kernel. Its meaning depends on the kernel; it is not a sharpness percentage. |
| <a id="scaling-custom-frame-mixer-kernel-parameter-2"></a>**Kernel Parameter 2** | Second adjustable parameter of the kernel, if it has one. Together with parameter 1 it sets the shape. |
| <a id="scaling-custom-frame-mixer-window-parameter-1"></a>**Window Parameter 1** | First adjustable parameter of the window. Its meaning depends on the window, for example how fast the outer weights fall. |
| <a id="scaling-custom-frame-mixer-window-parameter-2"></a>**Window Parameter 2** | Second adjustable parameter of the window, if it has one. Separate from the two kernel parameters. |
| <a id="scaling-custom-frame-mixer-polar-ewa"></a>**Polar (EWA)** | Disabled for the frame mixer. It stays one-dimensional and blends frames over time. |

---

[← Black Bars / Zoom](Black-Bars-and-Zoom.md) · [Color Adjustment →](Color-Adjustment.md)
