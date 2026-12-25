### Added

- Shortcut to open the settings while a video plays
- More scaling filters: Spline36, Spline64, Lanczos 4-tap, Mitchell for upscaling, EWA Lanczos for downscaling ([#106](https://github.com/mryx007/FrankyRenderer/issues/106))
- Downscale in Linear Light can be turned off for downscaling in gamma light ([#115](https://github.com/mryx007/FrankyRenderer/issues/115))
- The API (Control Channel) reports the aspect ratio of the picture without black bars

### Changed

- SSimDownscaler_AR is now the Anti-Ringing switch of SSimDownscaler; the old file in `shaders/Custom` can be deleted
- Frame Mixer is now directly below Enable Smooth Motion
- Custom scaling filters are now turned on only in Custom Filters

### Fixed

- Still DVD menus no longer stay black and follow the selected button ([#105](https://github.com/mryx007/FrankyRenderer/issues/105))
- The mouse hits the right button in 16:9 DVD menus, and highlights appear faster ([#105](https://github.com/mryx007/FrankyRenderer/issues/105))
- Flickering with Smooth Motion in some Dolby Vision and HDR10+ videos ([#107](https://github.com/mryx007/FrankyRenderer/issues/107))
- DPID blurry with turned videos ([#114](https://github.com/mryx007/FrankyRenderer/issues/114))
- Video Frame sizes such as Normal Size and Stretch To Window in MPC-HC with turned videos ([#113](https://github.com/mryx007/FrankyRenderer/issues/113))
- Smooth Motion display queue filling up over time, shown as high Render GPU time
- Playback stopped when changing the speed of Dolby Vision Profile 7 videos
