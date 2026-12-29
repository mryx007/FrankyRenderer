**English** · [Deutsch](DE-Control-Channel.md) · [中文](ZH-Control-Channel.md) · [Русский](RU-Control-Channel.md)

[Home](Home.md) · [Using the menu](Using-the-menu.md) · [Troubleshooting](Troubleshooting.md)

The control channel is FrankyRenderer's API. Other programs on the same PC can use it to read and change settings while a video plays, for example a remote app or your own script. It works through Windows messages, without a network. There is nothing to turn on in the menu. This page is for people who write such programs.

<a id="control-channel-find"></a>

## Find the renderer

While a player has FrankyRenderer loaded, there is a hidden message-only window. Its class is `FrankyRendererControl`, its title is the player's process ID as a decimal number:

```c
HWND channel = FindWindowExW(HWND_MESSAGE, NULL, L"FrankyRendererControl", L"12345");
```

<a id="control-channel-send"></a>

## Send a command

Send `WM_COPYDATA` to that window. `wParam` is your own window, `lpData` holds one command as UTF-8 text.

The reply arrives at your window as `WM_COPYDATA` before `SendMessage` returns. It carries the same `dwData` that you sent, so you can match requests and replies.

A reply is `ok`, `error` with a reason, or lines in the form `key=value`.

<a id="control-channel-commands"></a>

## Commands

| Command | What it does |
| --- | --- |
| `get Section.key` | Reads one setting. |
| `get` | Reads all settings, one per line. |
| `set Section.key=value` | Changes a setting. |
| `commit` | Keeps all changes, like OK in the menu. |
| `revert` | Undoes all changes, like Cancel in the menu. |
| `choices Section.key` | Shows which values a setting accepts. |
| `profile <name>` | Switches the playing video to this profile. |
| `profile` | Returns to the automatic choice. |
| `profiles` | Lists all profiles, Main first. |
| `shortcut <action>` | Runs a shortcut action. |
| `shortcut` | Lists all shortcut actions. |
| `status` | Shows playback state, file, position, length, profile, [picture ratio](#control-channel-ratio) (`ratio`) and statistics. |

There is a short script for every command under [Short examples](#control-channel-samples).

<a id="control-channel-settings"></a>

## Change settings

Names and values are the same as in `Settings.ini`: section and key joined with a dot, for example `Renderer.saturation`. Text values go in quotes, as in `Renderer.upscaler="ewa_lanczos"`. On and off are `1` and `0`. Commands are not case sensitive, names are.

A change shows at once. It goes where the menu would save it too: into the profile that applies to the video, otherwise into the display's settings.

**Important:** Send `commit` to keep your changes. Without it, they are undone when the player closes. After a crash, they are undone the next time FrankyRenderer starts. `revert` undoes everything back to the first `set`, including changes made by shortcuts since then.

<a id="control-channel-choices"></a>

## What a setting accepts

`choices` describes a setting as the menu offers it. The first line is the current value:

```ini
Scaling.upscaler.filter="ewa_lanczos"
label=Image Upscaler
type=choice
option="auto"<TAB>auto
option="ewa_lanczos"<TAB>ewa_lanczos
```

`type` can be `choice`, `switch`, `number` or `text`. Choices and switches list every value as `option=`, followed by a tab and the English name. Numbers have `minimum`, `maximum` and `step`, unless the menu has no control for them.

<a id="control-channel-profiles"></a>

## Switch profiles

`profile Anime` switches to the profile with that name, `profile Main` to the main settings. `profile` alone returns to the automatic choice. Like the profile shortcuts, this holds for the current file only.

<a id="control-channel-shortcuts"></a>

## Shortcut actions

These actions also work when no key is assigned to them. Their changes are saved at once.

| Action | Effect |
| --- | --- |
| `Statistics` | Ctrl+J statistics on or off |
| `Shaders` | All shaders off or back on |
| `Quality` | Next quality preset |
| `Profile` | Next profile |
| `PictureReset` | Reset picture controls |
| `ResetStatistics` | Reset statistics |
| `OpenSettings` | Open the settings window |
| `MainProfile` | Switch to Main |

<a id="control-channel-status"></a>

## Read the status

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

`state` is `running`, `paused` or `stopped`. `profileChoice` is `automatic` or `chosen`. `editing` is `1` while changes wait for `commit` or `revert`.

`position` and `duration` are the place in the film and its length in seconds. `position` is empty when playback is stopped, `duration` for live streams. Both need a build newer than nightly-20261223-2130.

Only the `[Control]` section is fixed. The other sections are the Ctrl+J rows, also while Ctrl+J is hidden. Their names and contents may change between versions, so your program should not depend on them.

<a id="control-channel-ratio"></a>

## Picture ratio

`ratio` in the status is the aspect ratio of the picture without its black bars, for example `2.39`. Your program can use it to react to the format of the film. This also works when **Detect Hardcoded Black Bars** is off. `ratio` needs a build newer than 1.2.7.

- The value is empty until the bars are measured, usually within the first seconds.
- It does not jitter, but it can be off by about 0.02, because Franky measures a smaller copy of the picture. A film in 2.39 may be reported as 2.38 or 2.37.
- Do not compare with an exact number. Use the nearest format that your program knows, as in the example.
- Subtitles in the black bar do not change it.
- It normally stays the same for the whole film. If it should follow IMAX scenes and back, turn on [Follow Changing Black Bars](Black-Bars-and-Zoom.md#black-bars-zoom-detection-zoom-follow-changing-black-bars).

This example turns the value into the nearest format of a list and prints it whenever it changes: 2.38 becomes 2.39, and 1.77 becomes 1.78. Put your own formats into `formats`. A film in 2.30 also becomes 2.39 here, unless you add 2.30 to the list. Your own action goes in place of `print`. It uses `ask` from the [Python example](#control-channel-example):

```python
import time
from franky import ask

formats = [1.33, 1.78, 1.85, 2.00, 2.20, 2.39]

last = 0
while True:
    status = ask('status') or ''
    ratio = status.partition('\nratio=')[2].partition('\n')[0]
    if ratio:
        nearest = min(formats, key=lambda f: abs(f - float(ratio)))
        if nearest != last:
            last = nearest
            print(f'{nearest:.2f}')
    time.sleep(1)
```

<a id="control-channel-errors"></a>

## Errors

| Reply | Meaning |
| --- | --- |
| `error no renderer` | No renderer is loaded. |
| `error no video` | No video is open. |
| `error unknown command` | The command does not exist. |
| `error unknown setting` | The setting does not exist. |
| `error expected Section.key=value` | The value is missing after `set`. |
| `error invalid value` | The value has the wrong form. |
| `error value out of range` | The value is outside the allowed range. |
| `error not applied` | The renderer could not apply the change. |
| `error profile not saved` | The profile could not be saved. |
| `error unknown profile` | There is no profile with this name. |
| `error unknown shortcut` | There is no action with this name. |

<a id="control-channel-example"></a>

## Example in Python

This script asks for the status every second and prints it. Save it as `franky.py` and start it with `py franky.py`. You can also pass another command, for example `py franky.py profiles`. Press Ctrl+C to stop it.

<details>
<summary>Show the script</summary>

```python
import ctypes, sys, time
from ctypes import wintypes as w

user32 = ctypes.WinDLL('user32')
MESSAGE_ONLY = w.HWND(-3)
WM_COPYDATA = 0x004A
PROC = ctypes.WINFUNCTYPE(ctypes.c_ssize_t, w.HWND, w.UINT, w.WPARAM, w.LPARAM)

class CopyData(ctypes.Structure):
    _fields_ = [('id', ctypes.c_size_t), ('size', w.DWORD), ('data', ctypes.c_void_p)]

user32.FindWindowExW.restype = user32.CreateWindowExW.restype = w.HWND
user32.FindWindowExW.argtypes = [w.HWND, w.HWND, w.LPCWSTR, w.LPCWSTR]
user32.SendMessageW.argtypes = user32.DefWindowProcW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
user32.DefWindowProcW.restype = ctypes.c_ssize_t
user32.SetWindowLongPtrW.argtypes = [w.HWND, ctypes.c_int, PROC]
replies = []

@PROC
def receive(window, message, sender, data):
    if message == WM_COPYDATA:
        reply = ctypes.cast(data, ctypes.POINTER(CopyData)).contents
        replies.append(ctypes.string_at(reply.data, reply.size).decode('utf-8'))
        return 1
    return user32.DefWindowProcW(window, message, sender, data)

client = user32.CreateWindowExW(0, 'Static', '', 0, 0, 0, 0, 0, MESSAGE_ONLY, None, None, None)
user32.SetWindowLongPtrW(client, -4, receive)

def ask(command):
    channel = user32.FindWindowExW(MESSAGE_ONLY, None, 'FrankyRendererControl', None)
    if not channel:
        return None
    text = command.encode('utf-8')
    data = CopyData(1, len(text), ctypes.cast(ctypes.c_char_p(text), ctypes.c_void_p))
    replies.clear()
    user32.SendMessageW(channel, WM_COPYDATA, client, ctypes.addressof(data))
    return replies[0] if replies else None

if __name__ == '__main__':
    while True:
        print(ask(sys.argv[1] if len(sys.argv) > 1 else 'status') or 'FrankyRenderer is not running')
        time.sleep(1)
```

</details>

<a id="control-channel-samples"></a>

## Short examples

Commands and their replies:

| Command | Reply | Meaning |
| --- | --- | --- |
| `get Renderer.saturation` | `Renderer.saturation=1` | Read the saturation |
| `set Renderer.saturation=1.2` | `ok` | Raise the saturation |
| `set Scaling.upscaler.filter="ewa_lanczos"` | `ok` | Choose the image upscaler |
| `commit` | `ok` | Keep the changes |
| `profile Anime` | `ok` | Switch to the profile Anime |
| `shortcut Statistics` | `ok` | Ctrl+J statistics on or off |
| `set Renderer.saturation=abc` | `error invalid value` | Not a number, nothing changes |

Below is a small script for every command. They use `ask` from the [Python example](#control-channel-example). Save them in the same folder as `franky.py`.

<details>
<summary>get Section.key: read one setting</summary>

Prints the saturation.

```python
from franky import ask

value = (ask('get Renderer.saturation') or '').partition('=')[2].strip()
print('Saturation:', value)
```

</details>

<details>
<summary>get: see what a click in the menu changes</summary>

Compares all settings before and after. This is how you find the name of a setting.

```python
from franky import ask

before = (ask('get') or '').splitlines()
input('Change something in the menu, then press Enter here.')
for line in (ask('get') or '').splitlines():
    if line not in before:
        print(line)
```

</details>

<details>
<summary>set Section.key=value: compare two upscalers</summary>

Switches between **bilinear** and **ewa_lanczos** every 3 seconds, then puts everything back.

```python
import time
from franky import ask

for name in ['bilinear', 'ewa_lanczos'] * 3:
    ask(f'set Scaling.upscaler.filter="{name}"')
    print(name)
    time.sleep(3)
ask('revert')
```

</details>

<details>
<summary>commit: keep a change</summary>

Raises the saturation and keeps it.

```python
from franky import ask

ask('set Renderer.saturation=1.2')
ask('commit')
```

</details>

<details>
<summary>revert: undo a change</summary>

Turns on debanding for 10 seconds, then undoes it.

```python
import time
from franky import ask

ask('set Renderer.deband=1')
time.sleep(10)
ask('revert')
```

</details>

<details>
<summary>choices Section.key: list all image upscalers</summary>

Prints every value that the setting accepts.

```python
from franky import ask

for line in (ask('choices Scaling.upscaler.filter') or '').splitlines():
    if line.startswith('option='):
        print(line.split('\t')[1])
```

</details>

<details>
<summary>profile Name: use a profile in the evening</summary>

From 8 p.m. it uses your own profile Evening, otherwise the automatic choice.

```python
import time
from franky import ask

evening = time.localtime().tm_hour >= 20
print(ask('profile Evening' if evening else 'profile'))
```

</details>

<details>
<summary>profile: see what a profile does</summary>

Shows the video with Main for 5 seconds, then returns to the automatic choice.

```python
import time
from franky import ask

ask('profile Main')
time.sleep(5)
ask('profile')
```

</details>

<details>
<summary>profiles: pick a profile from a list</summary>

Shows all profiles with numbers. Type a number to switch.

```python
from franky import ask

names = [line[8:] for line in (ask('profiles') or '').splitlines()]
for number, name in enumerate(names, 1):
    print(number, name)
choice = int(input('Number: '))
print(ask('profile ' + names[choice - 1]))
```

</details>

<details>
<summary>shortcut Action: compare with and without shaders</summary>

Turns all shaders off for 5 seconds, then on again.

```python
import time
from franky import ask

ask('shortcut Shaders')
time.sleep(5)
ask('shortcut Shaders')
```

</details>

<details>
<summary>shortcut: list all shortcut actions</summary>

Prints the names that you can use after `shortcut`.

```python
from franky import ask

print((ask('shortcut') or '').replace('shortcut=', ''))
```

</details>

<details>
<summary>status: when does the film end</summary>

Prints the file, the minutes left and the end time.

```python
import time
from franky import ask

status = dict(line.split('=', 1) for line in (ask('status') or '').splitlines() if '=' in line)
if status.get('position') and status.get('duration'):
    left = int(status['duration']) - int(status['position'])
    print(status['file'])
    print(left // 60, 'minutes left, ends at', time.strftime('%H:%M', time.localtime(time.time() + left)))
```

</details>

<details>
<summary>status: do something on play and pause</summary>

Prints a line when the video starts, pauses or stops. Put your own action in place of `print`, for example for your lights. Press Ctrl+C to stop it.

```python
import time
from franky import ask

last = None
while True:
    status = ask('status') or 'state=stopped'
    state = status.partition('state=')[2].partition('\n')[0]
    if state != last:
        last = state
        print('Lights off' if state == 'running' else 'Lights on')
    time.sleep(1)
```

</details>
