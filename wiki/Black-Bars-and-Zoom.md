**English** · [Deutsch](DE-Black-Bars-and-Zoom.md) · [中文](ZH-Black-Bars-and-Zoom.md) · [Русский](RU-Black-Bars-and-Zoom.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Sources](Sources.md)

**Menu path** Processing > Black Bars / Zoom.

Adjust the crop and keep burned-in subtitles visible.

**On this page**

- [Everyday examples](#black-bars-zoom-examples)
- [Detection & Zoom](#black-bars-zoom-detection-zoom)
- [Detection and changing aspect ratios](#black-bars-zoom-detection-and-changing-aspect-ratios)

<a id="black-bars-zoom-examples"></a>

## Everyday examples

Examples from everyday viewing. Change one setting at a time and compare the same scene.

| Situation | Setting | What to check |
| --- | --- | --- |
| Widescreen movie (2.39:1) on a 16:9 TV. | [Zoom Mode](#black-bars-zoom-detection-zoom-zoom-mode) **Fit**. | Bars remain at the top and bottom, but nothing is cut off. |
| You want to fill the whole screen without bars. | [Zoom Mode](#black-bars-zoom-detection-zoom-zoom-mode) **Fill**. | The left and right edges are lost, such as people at the edge. |
| Thin black lines remain at the edges because the movie almost fits the screen. | [Zoom Mode](#black-bars-zoom-detection-zoom-zoom-mode) **Fill Small Bars Only** with [Crop Black Bars](#black-bars-zoom-detection-zoom-crop-black-bars) **On**. | The lines disappear, at most about 5% of the picture is lost. |
| 21:9 monitor or wide projection screen: the movie has bars inside the video and appears small in the middle. | [Detect Hardcoded Black Bars](#black-bars-zoom-detection-zoom-detect-hardcoded-black-bars) and [Crop Black Bars](#black-bars-zoom-detection-zoom-crop-black-bars) **On**. | The movie then fills the full width. |
| Subtitles sit in the bottom bar and disappear after cropping. | [Protect Burned-in Subtitles](#black-bars-zoom-detection-zoom-protect-burned-in-subtitles) **On**. | Separate subtitle tracks are drawn by the player. |
| You want one large bar at the bottom for subtitles instead of two small bars. | [Vertical Image Position](#black-bars-zoom-detection-zoom-vertical-image-position) **Top**. | The picture moves to the top edge. |
| Dark night scenes are cropped by mistake. | Lower [Black Threshold](#black-bars-zoom-detection-zoom-black-threshold), for example from 2 to 1. | Very dark picture areas should stay visible. |
| Dark gray bars are not detected. | Raise [Black Threshold](#black-bars-zoom-detection-zoom-black-threshold), for example to 4. | Too high treats dark picture areas as bars. |
| IMAX films: after a full-height scene the bars return and stay visible. | [Follow Changing Black Bars](#black-bars-zoom-detection-zoom-follow-changing-black-bars) **On**. | A new format is cropped after a few seconds, not at once. |
| Projector with an anamorphic lens and a wide screen. | [Anamorphic Lens](#black-bars-zoom-detection-zoom-anamorphic-lens) **On**, then enter the [Lens Factor](#black-bars-zoom-detection-zoom-lens-factor) of your lens. | In full screen, circles should look round on the screen. |

**How large are the black bars?**

![How much of the screen stays black when the whole picture is shown](images/aspect-ratios-719x280.webp)

How much of the screen stays black when the whole picture is shown.

**How much is cut off?**

![How much of the picture is cut off when it fills a 16:9 screen](images/crop-loss-719x148.webp)

How much of the picture is cut off when it fills a 16:9 screen. At 1.85:1 you hardly notice it, at 2.39:1 a quarter is missing.

<a id="black-bars-zoom-detection-zoom"></a>

## Detection & Zoom

**Crop Black Bars**

![Crop Black Bars on a wide 21:9 screen, with a movie that has bars encoded in the picture](images/crop-black-bars-719x224.webp)

**Crop Black Bars** on a wide 21:9 screen, with a movie that has bars encoded in the picture.

**Zoom Mode**

![Zoom Mode with a widescreen movie on a 16:9 screen](images/zoom-mode-719x224.webp)

**Zoom Mode** with a widescreen movie on a 16:9 screen. **Fit** shows everything, **Fill** cuts off the sides.

**Protect Burned-in Subtitles**

![Protect Burned-in Subtitles: the subtitle is in the black bar of the video](images/protect-subtitles-719x156.webp)

The subtitle is in the black bar of the video. With **Off** it is cut away together with the bar, with **On** it appears in the picture.

**Vertical Image Position**

![Vertical Image Position with a widescreen movie on a 16:9 screen](images/image-position-719x156.webp)

**Vertical Image Position** with a widescreen movie on a 16:9 screen.

**Fill Small Bars Only**

![Fill Small Bars Only: the small bars of a 1.85:1 movie disappear](images/small-bars-719x156.webp)

The small bars of a 1.85:1 movie disappear. The large ones of a 2.39:1 movie stay.

**Anamorphic Lens**

![Anamorphic Lens: the projector shows a squeezed picture (left), the lens stretches it back to normal width (right)](images/lens-719x224.webp)

The projector shows a squeezed picture (left), the lens stretches it back to normal width (right).

| Setting | What it does |
| --- | --- |
| <a id="black-bars-zoom-detection-zoom-vertical-image-position"></a>**Vertical Image Position** | Aligns the picture at the top or bottom. With **Protect Burned-in Subtitles** on, detected subtitles in the bars can stay visible. |
| <a id="black-bars-zoom-detection-zoom-detect-hardcoded-black-bars"></a>**Detect Hardcoded Black Bars** | **On** looks for black bars inside the video picture. **Off** does not. |
| <a id="black-bars-zoom-detection-zoom-crop-black-bars"></a>**Crop Black Bars** | **On** crops detected bars. This needs bar detection. **Off** only identifies the picture area. |
| <a id="black-bars-zoom-detection-zoom-follow-changing-black-bars"></a><a id="black-bars-zoom-detection-zoom-detection-stability-seconds"></a>**Follow Changing Black Bars** | **On** crops again when bars return during the video, for example in IMAX films or cutscenes. **Off (default)** never tightens the crop again after the start. |
| <a id="black-bars-zoom-detection-zoom-protect-burned-in-subtitles"></a>**Protect Burned-in Subtitles** | **On** can restore detected burned-in subtitles from hidden bars. **Off** leaves them hidden. |
| <a id="black-bars-zoom-detection-zoom-keep-a-stable-zoom"></a><a id="black-bars-zoom-detection-zoom-zoom-mode"></a>**Zoom Mode** | **Fit** keeps the whole active picture. **Fill** covers the output area and can crop the picture. **Fill Small Bars Only** fills it if this crops at most about 5%; otherwise it works like **Fit**. The picture is never stretched. |
| <a id="black-bars-zoom-detection-zoom-black-threshold"></a>**Black Threshold** | Raise it to detect dark gray bars. Too high can mistake dark picture content for a bar. |
| <a id="black-bars-zoom-detection-zoom-anamorphic-lens"></a>**Anamorphic Lens** | **On** squeezes the full-screen picture sideways so that it looks right again through the lens. Black bars are cropped even if **Crop Black Bars** is off. In a window the picture stays normal. Without such a lens, keep **Off (default)**. |
| <a id="black-bars-zoom-detection-zoom-lens-factor"></a>**Lens Factor** | How much the lens widens the picture. The value is usually in the data sheet of the lens; 1.33 is common. If circles look too wide on the screen, raise it a little. If they look too narrow, lower it. |

<a id="black-bars-zoom-detection-and-changing-aspect-ratios"></a>

## Detection and changing aspect ratios

Detection measures the bars inside the video at the start and can correct the crop during the first 30 seconds. After that the crop only opens when more picture appears. Dark scenes therefore cause no jumps. With **Follow Changing Black Bars** it also crops again when bars return.

With a widescreen film on a 16:9 screen, **Fit** keeps the whole picture. **Fill** can crop the sides. Subtitle protection can restore detected text at the edge of the screen. The player handles separate subtitle tracks.

**Follow Changing Black Bars**

![Follow Changing Black Bars on a 21:9 screen: with Off, the picture stays small after an IMAX scene](images/changing-bars-719x275.webp)

**Follow Changing Black Bars** on a 21:9 screen: with **Off**, the picture stays small after an IMAX scene. With **On** it fills the screen again.

---

[← Processing](Processing.md) · [Scaling →](Scaling.md)
