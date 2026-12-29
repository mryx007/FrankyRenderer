**English** · [Deutsch](DE-Troubleshooting.md) · [中文](ZH-Troubleshooting.md) · [Русский](RU-Troubleshooting.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Troubleshooting](Troubleshooting.md)

**On this page**

- [Everyday examples](#troubleshooting-examples)
- [Check these first](#troubleshooting-first-checks)
- [NVIDIA: add the player and set maximum performance](#troubleshooting-nvidia-player)
- [Laptop with two GPUs](#troubleshooting-hybrid-laptop)
- [Stutter and drops](#troubleshooting-stutter)
- [Black picture](#troubleshooting-black-picture)
- [Short black flash when the player bar or playlist appears](#troubleshooting-mpo)
- [Jumps when seeking, or problems with other filters](#troubleshooting-filters)
- [Tearing](#troubleshooting-tearing)
- [Picture looks wrong](#troubleshooting-picture)
- [More known problems](#troubleshooting-more)
- [Renderer missing or not starting](#troubleshooting-install)
- [Short stutter on the first start after an update](#troubleshooting-first-start)
- [Settings lost or broken](#troubleshooting-settings)
- [RTX VSR works but RTX Video HDR does not](#troubleshooting-rtx-hdr)
- [What Ctrl+J tells you](#troubleshooting-ctrl-j)
- [Save a diagnostic report](#troubleshooting-report)

<a id="troubleshooting-examples"></a>

## Everyday examples

Change one setting at a time and compare the same scene.

| Situation | Setting | What to check |
| --- | --- | --- |
| The video stutters and the drops in Ctrl+J keep rising. | Set **Quality** to **Fast** or turn shaders off. | **Render** should stay below the time per frame. |
| Stutter although the GPU has plenty of power (NVIDIA). | [Power management mode](#troubleshooting-nvidia-player) **Prefer maximum performance** for the player. | Drops should stop rising. |
| A horizontal line moves through the picture. | NVIDIA **Vertical sync** to **Use the 3D application setting**. See [Tearing](#troubleshooting-tearing). | On laptops also check the [GPU choice](#troubleshooting-hybrid-laptop). |
| Black is gray and colors look flat. | Check [RGB Output Levels](General.md#general-output-rgb-output-levels). | Display and driver must use the same range. |
| An HDR movie looks pale and gray. | Check [HDR Mode](HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-hdr-mode) and Windows HDR. | Ctrl+J shows the active HDR path. |
| RTX VSR has no effect and Ctrl+J shows **Image: native size**. | Change nothing. | The video already has the size of the screen. |
| The picture stays black after seeking. | Test the same seek without other filters. See [Black picture](#troubleshooting-black-picture). | This shows whether the renderer or a filter is the cause. |
| The screen flashes black when the playlist or seek bar appears or hides in fullscreen. | NVIDIA: set [G-SYNC in the driver to **Force Off**](#troubleshooting-mpo). | The flash should be gone after restarting the player. |

<a id="troubleshooting-first-checks"></a>

## Check these first

1. Use the latest Nightly and a current graphics driver.
2. Set **Quality** to **Default** and turn shaders off with [Disable All Shaders](Shaders.md#shaders-chain-controls-disable-all-shaders).
3. Press **Ctrl+J** and watch **Drops** and **Render** for a minute.
4. If the problem is gone, turn your settings back on one by one until it returns.

<a id="troubleshooting-nvidia-player"></a>

## NVIDIA: add the player and set maximum performance

With little load, NVIDIA cards drop to low clocks. When a demanding scene arrives, the card needs a moment to speed up and single frames come late. That shows as stutter or repeated frames.

1. Open the **NVIDIA app** and go to **Graphics > Program Settings**.
2. Choose **Add a program** and select your player, for example `mpc-hc64.exe`, `mpc-be64.exe` or `PotPlayerMini64.exe`.
3. Set **Power management mode** to **Prefer maximum performance**.
4. Set **Vertical sync** to **Use the 3D application setting**.
5. Apply and restart the player.

In the older **NVIDIA Control Panel** the same settings are under **Manage 3D settings > Program Settings**. The card then uses more power during playback only.

<a id="troubleshooting-hybrid-laptop"></a>

## Laptop with two GPUs

Many laptops have a weak integrated GPU and a strong graphics card. Windows often starts the player on the weak one.

1. Open Windows **Settings > System > Display > Graphics**.
2. Add your player and choose **High performance**.
3. Restart the player. Ctrl+J shows the GPU in use.

The laptop screen is often connected to the integrated GPU. Every picture is then copied across, which can cause tearing or single late frames. An external monitor on the graphics card's port avoids that copy.

<a id="troubleshooting-stutter"></a><a id="rendering-time-and-drops"></a>

## Stutter and drops

1. Open Ctrl+J. Rising **Drops** mean pictures come too late. Compare **Render** with the time per frame (16.7 ms at 60 Hz). If it is close to or above that, the GPU is too slow for the settings.
2. Set **Quality** to **Fast** or turn shaders off. If that helps, lower the expensive settings one by one, such as shaders, upscaler or error diffusion.
3. Set the [NVIDIA power mode](#troubleshooting-nvidia-player) and, on a laptop, the [GPU choice](#troubleshooting-hybrid-laptop).
4. Test in fullscreen. In a window, Windows composes the desktop first and can repeat single refreshes.
5. For even motion with 24 fps films on a 60 Hz display, try [Enable Smooth Motion](Scaling.md#scaling-filters-enable-smooth-motion).
6. Close other programs with screen overlays or recording, then test again.

<a id="troubleshooting-black-picture"></a>

## Black picture

1. **Black from the start:** play another file. If only one file is black, the decoder or the file is the cause. In LAV Video, test another hardware decoder or **None** (software).
2. **Black only in fullscreen or after switching modes:** set **Switch Windows HDR** to **Do Not Change**. Turn **Switch Display Mode in Fullscreen** off and test again.
3. **Black after seeking:** test the same seek without other filters (see the next section).
4. If nothing helps, save a [diagnostic report](#troubleshooting-report).

<a id="troubleshooting-mpo"></a>

## Short black flash when the player bar or playlist appears

In fullscreen the screen goes black for a moment, like a signal resync. It happens when the playlist or seek bar appears or hides, or when the mouse moves to another monitor. madVR shows the same.

In fullscreen, Windows sends the video directly to the display. When a control appears, Windows composes the picture itself. If G-SYNC is set to **Fixed Refresh Rate** in the NVIDIA driver, the screen can go black for a moment during this switch. This can happen with any player. No renderer setting changes it.

**Fix for NVIDIA:** set G-SYNC to **Force Off**. You need [NVIDIA Profile Inspector](https://github.com/Orbmu2k/nvidiaProfileInspector/releases) for this.

1. At the top, select the global profile **_GLOBAL_DRIVER_PROFILE (Base Profile)**. It applies to all players without their own value.
2. Go to **Sync and Refresh > GSYNC - Application State**.
3. Change **Fixed Refresh Rate** to **Force Off** (`0x00000001`).
4. Click **Apply Changes** and restart the player.

The global profile also applies to games. If you use G-SYNC there, change the value only in your player's profile. If your player has its own profile with a different value, change it there too.

A clean driver installation can remove the value. Use **Export** to save the profile and **Import** to bring it back.

### If that does not help: turn off MPO

Without **MPO** (Multiplane Overlay), Windows always composes the picture itself, so the switch does not happen.

Open PowerShell as administrator, run this command and restart Windows.

```
reg add "HKLM\SYSTEM\CurrentControlSet\Control\GraphicsDrivers" /v DisableOverlays /t REG_DWORD /d 1 /f
```

Everything keeps working, it costs a little more GPU power. To undo it, run this command and restart:

```
reg delete "HKLM\SYSTEM\CurrentControlSet\Control\GraphicsDrivers" /v DisableOverlays /f
```

<a id="troubleshooting-filters"></a>

## Jumps when seeking, or problems with other filters

Filters between the decoder and the renderer can change size, format or timing. Examples: subtitle filters such as DirectVobSub or xy-VSFilter, ffdshow, AviSynth and VapourSynth scripts.

1. Turn these filters off in the player, or play the file without them.
2. Repeat the same seek or the same scene.
3. If the problem is gone, turn the filters back on one by one. The last one is the cause. Mention its name and version in a bug report.
4. If the problem stays without any filters, test another decoder setting, such as hardware decoding on or off.

<a id="troubleshooting-tearing"></a>

## Tearing

The renderer always waits for the display refresh. Tearing therefore comes from outside.

1. In the NVIDIA app or Control Panel, set **Vertical sync** for the player to **Use the 3D application setting**. Do not use **Off** or **Fast**.
2. On a laptop with two GPUs, see [Laptop with two GPUs](#troubleshooting-hybrid-laptop). Also try turning off **Game Mode** in Windows.
3. Test fullscreen and window. If it only happens in one of them, mention that in a bug report.
4. A fixed line that does not move is not tearing. Then send a screenshot or a short phone video.

<a id="troubleshooting-picture"></a>

## Picture looks wrong

| What you see | What to do |
| --- | --- |
| Black is gray, colors are flat | Match [RGB Output Levels](General.md#general-output-rgb-output-levels) with the display and the graphics driver. |
| Black areas are crushed, no shadow detail | Same cause the other way round: the display expects full range and gets limited, or the opposite. |
| HDR looks pale or gray | Check [HDR Mode](HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-hdr-mode) and whether Windows HDR is on. |
| Faces too red, grass neon green | Set [Display Gamut](Color-Management.md#color-management-display-display-gamut) to match a wide-gamut display. |
| Rings or steps in the sky | Turn on [Debanding](Processing.md#processing-debanding-debanding). Steps from the output are handled by [dithering](Processing.md#processing-dithering). |
| Picture slanted, stretched or wrong size | Note the file's resolution and the decoder, then save a [diagnostic report](#troubleshooting-report). |

<a id="troubleshooting-more"></a>

## More known problems

| Problem | What to do |
| --- | --- |
| HDR10+ is not used | Turn on [Use HDR10+](HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-use-hdr10plus). **Auto (Metadata)** picks ST 2094-40 only if the file contains a tone curve. Otherwise it uses Spline. This is normal. |
| The picture is rotated in PotPlayer | Right-click > **Video > Rotate**: turn off automatic rotation. |
| XySubFilter cuts off subtitles on the left | Update XySubFilter to a build from 17 December 2026 or newer. |
| The player's own shaders (HLSL) do nothing | The renderer does not support them. Use the [Shaders](Shaders.md) page in its settings. |
| Hardware decoding does not work | Choose **D3D11** in the decoder. DXVA2 (native) is not supported. |

<a id="troubleshooting-install"></a>

## Renderer missing or not starting

1. Extract the **whole** ZIP into a folder that stays in place, for example `C:\FrankyRenderer`. A single copied `.ax` file does not work.
2. Close all players, right-click **Install.cmd** and choose **Run as administrator**.
3. Use a 64-bit player.
4. Select FrankyRenderer in the player:
   - **MPC-HC:** Options > Playback > Output > Video Renderer.
   - **MPC-BE:** Options > Video > Video Renderer.
   - **PotPlayer:** Preferences (F5) > Video > Video Renderer.
5. After moving the folder, run Install.cmd again from the new place.

<a id="troubleshooting-first-start"></a>

## Short stutter on the first start after an update

After an update, the renderer compiles its shaders again once. The first seconds of the first video can show a few repeated frames. The result is stored in `%LOCALAPPDATA%\FrankyRenderer\Cache`, so it runs smoothly from the second start on. The same happens once after changing large settings such as the upscaler or shaders.

<a id="troubleshooting-settings"></a>

## Settings lost or broken

All settings are in one file: `%APPDATA%\FrankyRenderer\Settings.ini`. In the menu, **Profiles > Settings File > Open** shows it.

- **Back up:** run **Backup Settings.cmd** in the renderer folder. It copies the file into that folder.
- **Restore:** put a `Settings.ini` into the renderer folder and run **Import Settings.cmd**.
- **Start fresh:** close the player and delete `Settings.ini`. The renderer then starts with the default settings.

More in [Settings backup and restore](Profiles.md#settings-backup-and-restore).

<a id="troubleshooting-rtx-hdr"></a>

## RTX VSR works but RTX Video HDR does not

1. Check the RTX GPU, driver and the **RTX Video HDR** switch in the NVIDIA app.
2. Turn on Windows HDR for the correct display and play an SDR clip. Check **RTX Video HDR** in the renderer’s HDR menu.
3. Read the full **RTX Video** line in Ctrl+J. **HDR extension** means the driver request failed. **HDR white validation** means the startup check failed. VSR can keep working. If the message points to input size or format, try a second clip.

<a id="troubleshooting-ctrl-j"></a>

## What Ctrl+J tells you

| Line | What it tells you |
| --- | --- |
| **Drops** | Pictures that came too late. Rising during playback means stutter. |
| **Render** | GPU time per picture. It should stay clearly below the time per frame. |
| **Output** | Format and bit depth going to the display, and the HDR path. |
| **GPU** | Which graphics card renders. Important on laptops. |
| **Transfer** | **CPU memory → GPU upload** or **D3D11 texture (GPU direct)**. The decoder decides this. |
| **RTX Video** | Whether VSR or RTX Video HDR runs, and why not. |
| **Clock** | How far the audio clock drifts. It settles after a few seconds. |

Source metadata such as HDR or Dolby Vision describes the file. Whether HDR really reaches the display is shown by **Output**, Windows HDR and the display's own indicator.

<a id="troubleshooting-report"></a>

## Save a diagnostic report

Under **General > Diagnostics**, enable **Diagnostic Log**. Restart the player, reproduce the problem and choose **Save Report**. Logging applies to one player start. Check the report for private paths before attaching it. Include the build ID, player version, decoder, GPU and steps to reproduce. [Report a bug](https://github.com/mryx007/FrankyRenderer/issues)
