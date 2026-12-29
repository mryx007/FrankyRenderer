**English** · [Deutsch](DE-Profiles.md) · [中文](ZH-Profiles.md) · [Русский](RU-Profiles.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Troubleshooting](Troubleshooting.md)

<a id="profiles-examples"></a>

## Everyday examples

Examples from everyday viewing. Change one setting at a time and compare the same scene.

| Situation | Setting | What to check |
| --- | --- | --- |
| You want a different upscaler for anime than for movies. | A profile with the anime folder and its own upscaler or shaders. | Ctrl+J shows which profile is active. |
| Old DVD rips need deinterlacing and debanding, new movies do not. | A folder profile for the DVD folder with **Bwdif** and **Debanding**. | A new profile starts with neutral settings, not with your values from Main. |
| A few films have raised blacks and need Brightness -3. | A profile with that brightness; while each film plays, **Add Playing File** in it. | Only those films use it, even after moving them. |
| All 4K HDR films should use their own settings. | A profile with **Lowest Resolution** 2160p and only the HDR ranges switched on. | No folder needed. Ctrl+J shows the profile with **(auto)**. |
| You want to switch profiles during playback. | A [shortcut](#profiles-shortcut) in the profile. | Pressing it again goes back to automatic. |
| A PC monitor and a TV are connected to the same PC. | On **Profiles**, set up each display on its own, such as **TV Levels (16–235)** and display mode switching for the TV. | **Same Settings on All Displays** must be off for this. |
| The laptop cannot handle the desktop PC's settings. | Choose **Quality** **Fast** on the laptop. | Check with Ctrl+J whether the drops disappear. |
| You are moving to a new PC. | **Export** on the old PC, **Import** on the new one. | Bring ICC profiles, LUTs and your own shaders separately. |

<a id="profiles-main"></a>

## Main and display selection

**Main** holds the normal settings for videos without a profile. Each display has its own. Select the display on the Profiles page; the player does not move to it. **Display Name** gives it a name of your own.

**Same Settings on All Displays** copies the selected display's settings to the others and keeps them in sync. Turn it off to edit displays separately again. Theme and language only affect the menu itself.

<a id="profiles-create"></a>

## Create a profile

1. Open Profiles and create a **New Profile**. Give it a descriptive name.
2. Choose when it applies: [folders or video conditions](#profiles-conditions), or [single files and Blu-ray ISOs](#profiles-files).
3. The selector next to Quality now shows the new profile. Changes on all pages go into this profile.
4. Change the settings you want. A new profile starts with neutral settings, as after a fresh installation, not with your values from Main.
5. Play a matching file and check **Profile** in Ctrl+J.

Videos without a matching profile use Main. A profile without any folder, file, Blu-ray ISO or video condition never applies automatically. You can still choose it with a shortcut.

<a id="profiles-conditions"></a>

## Folders, video conditions and displays

- **Folders:** subfolders are included. When folders are nested, the closest one wins.
- **Video:** **Lowest Resolution**, **Highest Resolution**, **Lowest Frame Rate**, **Highest Frame Rate** and the dynamic ranges SDR, HDR10, HDR10+, HLG and Dolby Vision. A 1920×800 film counts as 1080p, 23.976 fps as 24.
- **Displays:** limits the profile to certain displays, for example when a costly shader should run on only one screen.

All conditions of a profile must match. If several profiles match, the closest folder wins, then the profile with more conditions. The choice is made once at the start of each file and stays until the next file.

![Which profile is used when several match](images/profile-order-719x107.webp)

Which profile is used when several match.

<a id="profiles-shortcut"></a>

## Switch with a shortcut

Every profile, including Main, can have its own **Shortcut**. It switches the playing video to this profile; pressed again, it goes back to automatic. It also works in the open menu. **Next Profile** on the [Shortcuts](Shortcuts.md) page steps through all profiles.

<a id="profiles-files"></a>

## Single files and Blu-ray ISOs

- **Files:** while a film plays, open its profile and click **Add Playing File**. The film always uses this profile, whatever its folder. It is found by its name, so moving it keeps the profile; renaming it does not.
- **Blu-ray ISOs:** **Add Playing Blu-ray ISO** does the same for a playing ISO. It is recognised by its content, not by its name or drive letter.

A file or ISO belongs to one profile only and wins over folders and video conditions. It applies at once, also to the playing video. The button next to the entry takes it out again.

## Editing and backups

Check the profile next to Quality before you change a setting. The round arrow and **Reset All** return a profile to neutral values, not to those of Main.

Cancel restores profile settings, names, folders and display limits. Profiles you deleted come back, new ones disappear. OK keeps the changes. Shortcuts are saved at once and are not affected by Cancel. External shader, LUT and ICC files are not part of a settings backup.

<a id="settings-backup-and-restore"></a>

## Settings backup and restore

FrankyRenderer creates **%APPDATA%\FrankyRenderer\Settings.ini** on the first settings change. It holds display settings, profiles and Custom quality settings. On **Profiles**, **Open** next to **Settings Folder** shows it. **Export** saves a copy. **Import** replaces the current settings with a saved copy.

**Backup Settings.cmd** and **Import Settings.cmd** in the package write and read Settings.ini in the installation folder. Export your current setup before importing another one. Keep external ICC profiles, LUTs and custom shaders with the backup.

The compiled shaders are cached in **%LOCALAPPDATA%\FrankyRenderer\Cache**. The uninstaller deletes the cache when you choose to remove settings.
