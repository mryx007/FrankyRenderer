### Added

- Follow Changing Black Bars: crops again when black bars return during the video (IMAX films, cutscenes)
- Profiles for Blu-ray ISOs: a profile can belong to single ISOs, recognized by a fingerprint of the files inside, not by name or drive letter
- Statistics Over Top Bar: Ctrl+J may start in the black bar above the picture
- HDR 3D LUT: own 3D LUT for Windows HDR output, applied to the final PQ signal (also with RTX Video HDR)
- HDMI signals BT.2020 when Display Gamut is BT.2020 (NVIDIA)
- Control channel for remote apps: change settings, switch profiles and read status during playback
- Profiles can include single files, found by their name
- Czech menu translation

### Changed

- Ctrl+J of portrait videos sits in the black bar left of the picture and slides into it as the window narrows
- Dolby Vision and HDR10+ stay active with SVP; Profile 7 without the enhancement layer

### Fixed

- SDR videos carrying HDR metadata no longer look washed out (e.g. some YouTube videos with incorrect tags)
- Ctrl+J text no longer looks blurred when the picture is centred in the window
- Ctrl+J no longer lists the 3D LUT when it does not apply
- Videos turned by 90 degrees in the file (e.g. phone videos) are no longer letterboxed in MPC-HC
- Dolby Vision Profile 7 no longer freezes with SVP
- Ctrl+J shows the chroma scaler as skipped when a chroma shader does the work
- Profile tabs keep their order when they wrap to a second row
