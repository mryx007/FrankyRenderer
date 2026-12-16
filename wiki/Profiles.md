**English** · [Deutsch](DE-Profiles.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Troubleshooting](Troubleshooting.md)

<a id="profiles-examples"></a>

## Everyday examples

Examples from everyday viewing. Change one setting at a time and compare the same scene.

| Situation | Setting | What to check |
| --- | --- | --- |
| You want a different upscaler for anime than for movies. | A folder profile for the anime folder that overrides the upscaler or shaders. | Ctrl+J shows which profile is active. |
| Old DVD rips need deinterlacing and debanding, new movies do not. | A folder profile for the DVD folder with **Bwdif** and **Debanding**. | All other values still come from the default profile. |
| A few films have raised blacks and need Brightness -3. | A profile with that brightness; while each film plays, **Add Playing File** in it. | Only those films use it, even after moving them. |
| A PC monitor and a TV are connected to the same PC. | On **Profiles**, set up each display on its own, such as **TV Levels (16–235)** and display mode switching for the TV. | **Same Settings on All Displays** must be off for this. |
| The laptop cannot handle the desktop PC's settings. | Choose **Quality** **Fast** on the laptop. | Check with Ctrl+J whether the drops disappear. |
| You are moving to a new PC. | **Export** on the old PC, **Import** on the new one. | Bring ICC profiles, LUTs and your own shaders separately. |

## Default settings and display selection

Default is the normal settings baseline for the chosen display. Select the display on the Profiles page; selecting it does not move the player to that screen. Rename changes its friendly name, not its physical identity.

With **Same Settings on All Displays** enabled, the selected display's baseline is copied to the other displays and subsequent baseline changes remain linked. Turn it off to edit displays separately again. Menu themes and language are preferences for the menu itself.

## Create a folder profile

1. Open Profiles and click **+**. Give the profile a descriptive name.
2. Add one or more folders. Their subfolders are included. If folder rules overlap, the closest matching folder rule wins; display restrictions can limit where a profile applies.
3. In the header next to Quality, select the profile you want to edit.
4. Change the settings that should differ from Default. Enable the relevant overrides; values without overrides continue to inherit Default.
5. Play a file from a matching folder and check **Profile** in Ctrl+J.

Files without a matching rule use Default. A profile applies automatically only with a folder, file, Blu-ray ISO or video condition. For an anime folder, you can override its upscaler or shaders and inherit HDR settings from Default. Use a display restriction if a costly shader should apply on only one screen.

<a id="profiles-files"></a>

## Single files and Blu-ray ISOs

- **Files:** while a film plays, open its profile and click **Add Playing File**. The film always uses this profile, whatever its folder. It is found by its name, so moving it keeps the profile; renaming it does not.
- **Blu-ray ISOs:** **Add Playing Blu-ray ISO** does the same for a playing ISO, recognised by its content, not by its name or drive letter.

A file or ISO belongs to one profile only and wins over folders and video conditions. It applies at once, also to the playing video. The button next to the entry takes it out again.

## Editing and backups

A profile remembers its overrides, folder rules and applicable displays. When Default changes, inherited settings follow it. Check the profile selector before changing a setting so you edit the intended target.

Cancel restores profile settings, names, folders, display restrictions and profiles added or removed during that menu session. Accept changes with OK. External shader, LUT and ICC files are not embedded into a settings backup.

## Settings backup and restore

FrankyRenderer creates **%APPDATA%\FrankyRenderer\Settings.ini** automatically on the first settings change. The file includes display settings, folder profiles and Custom quality settings. On **Profiles**, use **Open Folder** to find it, **Export** to save a copy and **Import** to replace the current settings with a saved copy.

The package also includes **Backup Settings.cmd** and **Import Settings.cmd**. They write or read Settings.ini in the installation folder. Export a backup of the current setup before importing another one. Keep your external ICC profiles, LUTs and custom shaders with the backup.

The compiled shader cache is stored separately under **%LOCALAPPDATA%\FrankyRenderer\Cache**. The uninstaller deletes it when you choose to remove settings.
