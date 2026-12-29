**English** · [Deutsch](DE-Using-the-menu.md) · [中文](ZH-Using-the-menu.md) · [Русский](RU-Using-the-menu.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Troubleshooting](Troubleshooting.md)

<a id="finding-settings-in-the-current-menu"></a>

## The menu at a glance

![The menu with numbers](images/menu-overview-719x297.webp)

1. **Pages:** the icons or the page name open another page.
2. **Profile:** which [profile](Profiles.md) you are changing. **Main** is the normal one.
3. **Quality:** a quick start with **Fast**, **Default** or **High Quality**.
4. **Search:** press Ctrl+F and type a word.
5. **Reset:** this page or everything. The round arrow next to a changed value resets only that one.
6. **ⓘ** Point at it to read what the setting does.
7. **Range:** the lowest and highest value allowed.
8. **Number:** type it or use minus and plus.

Try changes while the video plays. **OK** keeps them, **Cancel** takes them back.

<a id="using-the-menu-examples"></a>

## Everyday examples

Examples from everyday viewing.

| Situation | Setting | What to check |
| --- | --- | --- |
| You are looking for a setting but do not know where it is. | Press Ctrl+F and type a word, such as **bars** or **gamma**. | Clear the search to return to the page. |
| You changed too much and the picture looks odd. | The round arrow next to the setting, or **Reset Page**. | **Reset All** affects the whole display. |
| You do not want to tune anything yourself, but want more quality. | Switch **Quality** to **High Quality**. | If playback stutters, go back to **Default**. |
| You want to try a change first. | Change the setting, check it in the running video, then **OK** or **Cancel**. | **Cancel** restores the previous state. |

## Current page map

| Page | Tabs / topics |
| --- | --- |
| General | Output, display modes, analysis and diagnostics; Background; Appearance |
| Processing | Image Cleanup; Deinterlacing & Dithering; Black Bars / Zoom |
| Scaling | Filters; Custom Filters and their Role selector |
| Color | Picture Controls; Calibration |
| HDR | Output & Peak Detection; Tone Mapping; Gamut Mapping; Tone Controls |
| Shaders | Alphabetical list, automatic or manual order and each shader's parameters |
| Profiles | Main and displays, profiles for folders, files and video types, settings file |
| Shortcuts | Key assignments for settings and renderer actions |

## More about the menu

<details>
<summary>What exactly is reset?</summary>

- **Reset Page:** the current page.
- **Reset All** in **Main:** the selected display.
- **Reset All** in another profile: that profile goes back to neutral settings.
- **Reset Shader:** the parameters of the selected shader.

</details>

<details>
<summary>What do Measured and Custom mean?</summary>

- **Measure this PC** tests the load on your display and GPU, with active shaders, sharpening and Smooth Motion.
- **Measured** marks a choice made that way.
- **Custom** appears as soon as you change a setting. It keeps your own settings while you try presets.

</details>

<details>
<summary>Why is a setting grayed out?</summary>

- It needs another switch, filter or processing route.
- For Custom Filters, choose the **Role** first. Only its settings are shown.

</details>

<details>
<summary>How do I enter numbers?</summary>

- Enter, Tab or leaving the field applies the value.
- Escape restores the old value.
- Decimal settings accept fractions.

</details>

<details>
<summary>When does the menu close?</summary>

- When another file opens or the player closes.
- You can use the player while the menu is open.
- **Cancel** also restores changed profiles.

</details>

<details>
<summary>How do I change the look and language?</summary>

- **General > Appearance:** theme, accent, own colors, language and sidebar. The video does not change.
- **Remember Last Page** also restores the last tab and scroll position.
- The menu can be resized and remembers its size.

</details>

<details>
<summary>How do I back up my settings?</summary>

- **Import / Export** is on the Profiles page. The Settings.ini file holds display settings, profiles and Custom quality.
- Import replaces the current settings. Keep external files separately.
- More: [settings backup and restore](Profiles.md#settings-backup-and-restore).

</details>

## Basic terms

**Luminance** is brightness measured in nits. **Chroma** carries color information. **Gamut** is the range of colors. Tone mapping fits brightness and gamut mapping fits colors. **Ringing** appears as outlines at edges. **Banding** is visible stepping in a gradient. Debanding smooths existing bands. Dithering masks rounding steps.
