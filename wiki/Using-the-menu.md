**English** · [Deutsch](DE-Using-the-menu.md) · [中文](ZH-Using-the-menu.md) · [Русский](RU-Using-the-menu.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Troubleshooting](Troubleshooting.md)

<a id="using-the-menu-examples"></a>

## Everyday examples

Examples from everyday viewing.

| Situation | Setting | What to check |
| --- | --- | --- |
| You are looking for a setting but do not know where it is. | Press Ctrl+F and type a word, such as **bars** or **gamma**. | Clear the search to return to the page. |
| You changed too much and the picture looks odd. | The round arrow next to the setting, or **Reset Page**. | **Reset All** affects the whole display. |
| You do not want to tune anything yourself, but want more quality. | Switch **Quality** to **High Quality**. | If playback stutters, go back to **Default**. |
| You want to try a change first. | Change the setting, check it in the running video, then **OK** or **Cancel**. | **Cancel** restores the previous state. |

## Finding settings in the current menu

The pages are **General, Processing, Scaling, Color, HDR, Shaders, Profiles and Shortcuts**. Open them with the icons on the left or the page menu in the title. You can hide the icon bar under General > Appearance. Black Bars / Zoom, once a page of its own, is now under Processing. Color holds Picture Controls and Calibration. HDR adjustments by brightness range are under Tone Controls. The Wiki page addresses for these topics stay the same.

- **Search settings** filters settings by text. Ctrl+F jumps to it. Clear the search to return to the normal view.
- **Number fields:** type a value or use minus and plus. Enter, Tab or leaving the field applies it, Escape restores the old value. Decimal settings accept fractions. The allowed range is beside the setting name; the centre is not a percentage.
- **Reset controls:** the round arrow resets one setting, Reset Page the current page. Reset All resets the selected display on Main; in a profile it returns that profile to neutral settings. Reset Shader resets the selected shader's parameters. Read the confirmation before a broad reset.
- **Quality:** Fast, Default and High Quality are starting points. Measure this PC tests the load on your display and GPU, with active shaders, sharpening and Smooth Motion. Measured marks a choice made that way. Changing a setting makes it Custom. Custom keeps your own settings while you try presets.
- **Profile:** the selector beside Quality chooses the settings you edit. Main holds the selected display's normal settings; see [Profiles](Profiles.md).
- **Appearance and language:** General > Appearance sets the menu's theme, accent, own colors, language and sidebar. Remember Last Page also restores the last tab and scroll position. None of this changes the video.
- **Live preview:** you can use the player while the menu is open. OK keeps the changes, Cancel restores the original settings and profiles. The menu closes when another file opens or the player closes.
- **Window size:** you can resize the menu and it remembers its size. Search and reset stay at the top.
- **Import / Export:** a Settings.ini backup holds display settings, content profiles and Custom quality. Import replaces the current settings. Keep external files separately. See [settings backup and restore](Profiles.md#settings-backup-and-restore).
- **Unavailable controls** need another switch, filter or processing route. For Custom Filters, choose the **Role** first; only its settings are shown.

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

## Basic terms

**Luminance** is brightness measured in nits. **Chroma** carries color information. **Gamut** is the range of colors. Tone mapping fits brightness and gamut mapping fits colors. **Ringing** appears as outlines at edges. **Banding** is visible stepping in a gradient. Debanding smooths existing bands. Dithering masks rounding steps.
