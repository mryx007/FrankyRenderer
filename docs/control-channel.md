# Control channel

Other programs on the same PC can read and change FrankyRenderer's settings during playback, for example a home-theater remote app. It works like MPC-HC's slave mode: Windows messages, no network.

## Finding the renderer

While a player has FrankyRenderer loaded, it has a hidden message-only window with the class `FrankyRendererControl` and the player's process ID (decimal) as its title:

```c
HWND channel = FindWindowExW(HWND_MESSAGE, NULL, L"FrankyRendererControl", L"12345");
```

## Requests and replies

Send `WM_COPYDATA` to that window, with `wParam` = your own window and one command as UTF-8 text in `lpData` (a closing NUL is optional). The reply arrives at your window as `WM_COPYDATA` before `SendMessage` returns. It carries the same `dwData` you sent, so you can match requests and replies.

A reply is `ok`, `error <reason>`, or lines of `key=value`. `src/Tools/control_client.py` is a small example client: `py control_client.py status`.

| Command | Reply |
|---|---|
| `get Section.key` | `Section.key=value` |
| `get` | every setting, one per line |
| `set Section.key=value` | `ok` or an error |
| `commit` | `ok` |
| `revert` | `ok` |
| `choices Section.key` | what the setting accepts |
| `profile <name>` | `ok`, or `error unknown profile` |
| `profile` | `ok` |
| `profiles` | `profile=<name>` per profile, Main first |
| `shortcut <action>` | `ok`, or `error unknown shortcut` |
| `shortcut` | `shortcut=<action>` per action |
| `status` | `key=value` lines in INI sections |

Names and values are the same as in Settings.ini: section and key joined with a dot (`Renderer.saturation`, `Scaling.upscaler.filter`), text values in quotes (`Renderer.upscaler="ewa_lanczos"`), on/off as `1`/`0`. Commands are not case sensitive; names are.

## Settings

`get` and `set` act on what the playing video uses: when a content profile applies, its values and the profile itself, otherwise the display's settings. That is what the settings menu and the keyboard shortcuts change too.

`set` shows at once and is saved like a menu preview. `commit` keeps all changes since the first `set`, like OK in the menu. `revert` puts every setting and profile back to how it was at the first `set`, like Cancel. Changes that were not committed are reverted when the player closes, and also after a crash, the next time FrankyRenderer starts.

Errors: `unknown setting`, `invalid value`, `value out of range`, `expected Section.key=value`, `not applied`.

## Choices

`choices` describes a setting as the settings menu offers it, with every value in Settings.ini form:

```ini
Scaling.upscaler.filter="ewa_lanczos"
label=Image Upscaler
type=choice
option="auto"<TAB>auto
option="ewa_lanczos"<TAB>ewa_lanczos
```

`type` is `choice` and `switch` (with `option=<value>`, a tab and the menu's English name), `number` (with `minimum`, `maximum` and `step`), or `text` and `number` without a range for settings the menu has no control for (paths, for example). The first line is the current value.

## Shortcuts

`shortcut <action>` does what that keyboard shortcut does, also when no key is assigned to it: `Statistics` (Ctrl+J on/off), `Shaders` (all shaders off/back on), `Quality` (next quality preset), `Profile` (next profile), `PictureReset`, `ResetStatistics`, `OpenSettings` (opens the settings window) and `MainProfile`. Their changes are saved at once, as with the keys. While `set` changes wait for `commit`, a `revert` also undoes changes made by shortcuts since the first `set`.

## Profiles

`profile Anime` switches the playing video to that content profile, `profile Main` to Main, and `profile` alone returns to the automatic choice. Like the profile shortcuts, the choice holds for the current file only.

## Status

```ini
[Control]
version=1
playing=1
state=running
file=D:\Movies\Film.mkv
profile=Main
profileChoice=automatic
editing=0
ratio=2.39
position=3725
duration=7384
[Display]
Signal=120.000 Hz · 10 bit RGB full
...
[Video]
Format=Dolby Vision Profile 8.1 / HDR10+
Peak=1001 nits source · 274 nits scene (DV)
...
```

The `[Control]` section is fixed: `state` is `running`, `paused` or `stopped`, `profileChoice` is `automatic` or `chosen`, and `editing` is `1` while changes wait for `commit` or `revert`. `ratio` is the aspect ratio of the movie picture without its black bars. It is empty until the bars are measured, usually within the first seconds, and works with black bar detection off too. It can be off by about 0.02, so compare with a tolerance. Films that change their format need Follow Changing Black Bars. `position` and `duration` are the place in the file and its length in seconds; they are empty while unknown, `duration` also for live streams. The other sections are the Ctrl+J statistics rows, also while Ctrl+J is hidden. Their labels and contents may change between versions.
