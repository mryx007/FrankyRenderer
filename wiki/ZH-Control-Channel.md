[English](Control-Channel.md) · [Deutsch](DE-Control-Channel.md) · **中文** · [Русский](RU-Control-Channel.md)

[首页](ZH-Home.md) · [使用菜单](ZH-Using-the-menu.md) · [故障排除](ZH-Troubleshooting.md)

Control Channel 是 FrankyRenderer 的 API。同一台电脑上的其他程序可以通过它在播放视频时读取和更改设置，例如遥控应用或自己编写的脚本。它通过 Windows 消息工作，不需要网络，也无需在菜单中开启任何选项。本页面向编写此类程序的用户。

<a id="control-channel-find"></a>

## 查找渲染器

只要播放器加载了 FrankyRenderer，就会存在一个隐藏的纯消息窗口。窗口类名为 `FrankyRendererControl`，标题为播放器的进程 ID（十进制）：

```c
HWND channel = FindWindowExW(HWND_MESSAGE, NULL, L"FrankyRendererControl", L"12345");
```

<a id="control-channel-send"></a>

## 发送命令

向该窗口发送 `WM_COPYDATA`。`wParam` 是您自己的窗口，`lpData` 中是一条 UTF-8 文本命令。

回复会在 `SendMessage` 返回之前以 `WM_COPYDATA` 的形式到达您的窗口。它带有与请求相同的 `dwData`，因此可以将请求与回复对应起来。

回复可能是 `ok`、带有原因的 `error`，或若干 `key=value` 形式的行。

<a id="control-channel-commands"></a>

## 命令

| 命令 | 作用 |
| --- | --- |
| `get Section.key` | 读取一项设置。 |
| `get` | 读取所有设置，每行一项。 |
| `set Section.key=value` | 更改一项设置。 |
| `commit` | 保留所有更改，相当于菜单中的“确定”。 |
| `revert` | 撤销所有更改，相当于菜单中的“取消”。 |
| `choices Section.key` | 显示某项设置可接受的值。 |
| `profile <name>` | 将正在播放的视频切换到该配置文件。 |
| `profile` | 恢复自动选择。 |
| `profiles` | 列出所有配置文件，Main 排在最前。 |
| `shortcut <action>` | 执行一个快捷键操作。 |
| `shortcut` | 列出所有快捷键操作。 |
| `status` | 显示播放状态、文件、播放位置、时长、配置文件、[画面比例](#control-channel-ratio) (`ratio`) 和统计信息。 |

<a id="control-channel-settings"></a>

## 更改设置

名称和值与 `Settings.ini` 中相同：节名和键名用点连接，例如 `Renderer.saturation`。文本值需加引号，例如 `Renderer.upscaler="ewa_lanczos"`。开和关分别为 `1` 和 `0`。命令不区分大小写，名称区分大小写。

更改会立即显示，并写入菜单也会保存到的位置：适用于该视频的配置文件；如果没有，则写入显示器的设置。

**重要：** 发送 `commit` 才能保留更改。否则关闭播放器时更改会被撤销；如果发生崩溃，则在 FrankyRenderer 下次启动时撤销。`revert` 会恢复到第一次 `set` 之前的状态，包括此后通过快捷键所做的更改。

<a id="control-channel-choices"></a>

## 设置可接受的值

`choices` 按菜单提供的方式描述一项设置。第一行是当前值：

```ini
Scaling.upscaler.filter="ewa_lanczos"
label=Image Upscaler
type=choice
option="auto"<TAB>auto
option="ewa_lanczos"<TAB>ewa_lanczos
```

`type` 可以是 `choice`、`switch`、`number` 或 `text`。`choice` 和 `switch` 会以 `option=` 列出每个值，后面是制表符和英文名称。数值带有 `minimum`、`maximum` 和 `step`，除非菜单中没有对应的控件。

<a id="control-channel-profiles"></a>

## 切换配置文件

`profile Anime` 切换到该名称的配置文件，`profile Main` 切换到主配置。无论菜单使用哪种语言，命令中始终写作 `Main`。单独使用 `profile` 会恢复自动选择。与配置文件快捷键一样，这只对当前文件有效。

<a id="control-channel-shortcuts"></a>

## 快捷键操作

即使没有分配按键，这些操作也可以使用。它们的更改会立即保存。

| 操作 | 效果 |
| --- | --- |
| `Statistics` | 开关 Ctrl+J 统计信息 |
| `Shaders` | 关闭所有着色器或重新开启 |
| `Quality` | 下一个画质预设 |
| `Profile` | 下一个配置文件 |
| `PictureReset` | 重置画面控制 |
| `ResetStatistics` | 重置统计信息 |
| `OpenSettings` | 打开设置窗口 |
| `MainProfile` | 切换到主配置 |

<a id="control-channel-status"></a>

## 读取状态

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

`state` 为 `running`、`paused` 或 `stopped`。`profileChoice` 为 `automatic` 或 `chosen`。有更改等待 `commit` 或 `revert` 时，`editing` 为 `1`。

`position` 和 `duration` 是影片中的当前位置和总时长，单位为秒。停止播放时 `position` 为空，直播流的 `duration` 为空。两者都需要 nightly-20261223-2130 之后的版本。

只有 `[Control]` 部分是固定的。其他部分是 Ctrl+J 中的各行，即使统计信息处于隐藏状态也会提供。它们的名称和内容可能随版本变化，因此您的程序不应依赖它们。

<a id="control-channel-ratio"></a>

## 画面比例

状态中的 `ratio` 是去除黑边后的画面宽高比，例如 `2.39`。您的程序可以据此对影片的画面比例作出反应。即使关闭了**检测硬编码黑边** ，它也有效。 `ratio` 需要 1.2.7 之后的版本。

- 在测出黑边之前该值为空，通常在最初几秒内即可得到。
- 该值不会抖动，但可能有约 0.02 的误差，因为 Franky 测量的是缩小后的画面副本。例如 2.39 的影片可能报告为 2.38 或 2.37。
- 因此不要与精确数值比较。请像示例中那样，取您的程序所支持的最接近的比例。
- 黑边中的字幕不会改变它。
- 通常整部电影中保持不变。如果需要随 IMAX 场景来回切换，请开启[跟随黑边变化](ZH-Black-Bars-and-Zoom.md#black-bars-zoom-detection-zoom-follow-changing-black-bars)。

下面的示例会将该值换算为列表中最接近的比例，并在变化时输出：2.38 变为 2.39，1.77 变为 1.78。请在 `formats` 中填入您自己的比例。2.30 的影片在这里也会变为 2.39，除非您将 2.30 加入列表。请用您自己的操作替换 `print`。它使用 [Python 示例](#control-channel-example)中的 `ask`：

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

## 错误信息

| 回复 | 含义 |
| --- | --- |
| `error no renderer` | 没有加载渲染器。 |
| `error no video` | 没有打开视频。 |
| `error unknown command` | 该命令不存在。 |
| `error unknown setting` | 该设置不存在。 |
| `error expected Section.key=value` | `set` 后面缺少值。 |
| `error invalid value` | 值的格式不正确。 |
| `error value out of range` | 值超出允许范围。 |
| `error not applied` | 渲染器无法应用更改。 |
| `error profile not saved` | 无法保存配置文件。 |
| `error unknown profile` | 没有该名称的配置文件。 |
| `error unknown shortcut` | 没有该名称的操作。 |

<a id="control-channel-example"></a>

## Python 示例

此脚本每秒查询一次状态并输出。将其保存为 `franky.py`，然后用 `py franky.py` 启动。也可以指定其他命令，例如 `py franky.py profiles`。按 Ctrl+C 停止。

<details>
<summary>显示脚本</summary>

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

## 简短示例

命令及其回复：

| 命令 | 回复 | 含义 |
| --- | --- | --- |
| `get Renderer.saturation` | `Renderer.saturation=1` | 读取饱和度 |
| `set Renderer.saturation=1.2` | `ok` | 提高饱和度 |
| `set Scaling.upscaler.filter="ewa_lanczos"` | `ok` | 选择图像放大器 |
| `commit` | `ok` | 保留更改 |
| `profile Anime` | `ok` | 切换到配置文件 Anime |
| `shortcut Statistics` | `ok` | 开关 Ctrl+J 统计信息 |
| `set Renderer.saturation=abc` | `error invalid value` | 不是数字，不会有任何更改 |

以下脚本使用上方示例中的 `ask`。请将它们与 `franky.py` 保存在同一文件夹中。

提高饱和度并保留：

```python
from franky import ask

ask('set Renderer.saturation=1.2')
ask('commit')
```

试用去色带 10 秒，然后撤销：

```python
import time
from franky import ask

ask('set Renderer.deband=1')
time.sleep(10)
ask('revert')
```

20 点后使用自己的配置文件 Evening，其他时间使用自动选择：

```python
import time
from franky import ask

evening = time.localtime().tm_hour >= 20
print(ask('profile Evening' if evening else 'profile'))
```

显示正在播放的内容：

```python
from franky import ask

for line in (ask('status') or '').splitlines():
    if line.startswith(('state=', 'file=', 'profile=')):
        print(line)
```
