### Added

- Shortcut to open the settings while a video plays

### Changed

- SSimDownscaler_AR is now the Anti-Ringing switch of SSimDownscaler; the old file in `shaders/Custom` can be deleted
- Frame Mixer is now directly below Enable Smooth Motion
- Custom scaling filters are now turned on only in Custom Filters

### Fixed

- Still DVD menus no longer stay black and follow the selected button ([#105](https://github.com/mryx007/FrankyRenderer/issues/105))
- The mouse hits the right button in 16:9 DVD menus, and highlights appear faster ([#105](https://github.com/mryx007/FrankyRenderer/issues/105))
- Flickering with Smooth Motion in some Dolby Vision and HDR10+ videos ([#107](https://github.com/mryx007/FrankyRenderer/issues/107))
- Smooth Motion display queue filling up over time, shown as high Render GPU time
