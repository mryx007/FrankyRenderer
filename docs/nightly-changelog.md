### Added
- Zoom Mode "Fill Small Bars Only": fills the screen when at most 5% of the picture is cropped ([#120](https://github.com/mryx007/FrankyRenderer/issues/120))
- Anamorphic Lens (Black Bars & Zoom): squeezes the full-screen picture for a projector with an anamorphic lens, factor adjustable
- Turkish menu translation
- Menu: click a list, then Up and Down switch it at once, to compare filters quickly

### Changed
- Image Analysis: scales for SDR, HDR10 and HLG with a white marker

### Fixed
- Dolby Vision Profile 7: no black picture or failed start with some MKV, MP4 and M2TS files and UHD Blu-ray ISOs ([#118](https://github.com/mryx007/FrankyRenderer/issues/118))
- Dolby Vision Profile 7: no stutter when the drive is briefly slow ([#118](https://github.com/mryx007/FrankyRenderer/issues/118))
- TV Levels (16–235): black is no longer raised twice ([#121](https://github.com/mryx007/FrankyRenderer/issues/121))
- Auto tone mapping: HDR10+ films with a straight-line curve are no longer too dark ([#124](https://github.com/mryx007/FrankyRenderer/issues/124))
- Switch Display Mode in Fullscreen: no stuttering when a listed mode is not available on the display
- PixelClipper: colors no longer turn grey at the top and bottom when black bars are cropped
- SDR video in BT.2020 or P3 keeps its strong colors when Windows HDR is on ([#127](https://github.com/mryx007/FrankyRenderer/issues/127))
- HDR to SDR: Display Gamma "Auto" now uses gamma 2.2 instead of sRGB, so shadows are no longer too dark. Display Contrast now works with every Display Gamma, 0 means infinite ([#129](https://github.com/mryx007/FrankyRenderer/issues/129))
