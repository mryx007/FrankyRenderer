[English](Control-Channel.md) · [Deutsch](DE-Control-Channel.md) · [中文](ZH-Control-Channel.md) · **Русский**

[Главная](RU-Home.md) · [Работа с меню](RU-Using-the-menu.md) · [Устранение неполадок](RU-Troubleshooting.md)

Control Channel: это API FrankyRenderer. Через него другие программы на том же компьютере могут читать и менять настройки во время воспроизведения, например приложение-пульт или ваш собственный скрипт. Он работает через сообщения Windows, без сети. В меню ничего включать не нужно. Эта страница для тех, кто пишет такие программы.

<a id="control-channel-find"></a>

## Найти рендерер

Пока плеер держит FrankyRenderer загруженным, существует скрытое окно только для сообщений. Его класс `FrankyRendererControl`, а заголовок содержит ID процесса плеера в десятичном виде:

```c
HWND channel = FindWindowExW(HWND_MESSAGE, NULL, L"FrankyRendererControl", L"12345");
```

<a id="control-channel-send"></a>

## Отправить команду

Отправьте этому окну `WM_COPYDATA`. `wParam` это ваше собственное окно, а `lpData` содержит одну команду в виде текста UTF-8.

Ответ приходит вашему окну как `WM_COPYDATA` ещё до возврата из `SendMessage`. В нём то же значение `dwData`, что и в запросе, поэтому их можно сопоставить.

Ответом может быть `ok`, `error` с причиной или строки вида `key=value`.

<a id="control-channel-commands"></a>

## Команды

| Команда | Что она делает |
| --- | --- |
| `get Section.key` | Читает одну настройку. |
| `get` | Читает все настройки, по одной в строке. |
| `set Section.key=value` | Меняет настройку. |
| `commit` | Сохраняет все изменения, как OK в меню. |
| `revert` | Отменяет все изменения, как «Отмена» в меню. |
| `choices Section.key` | Показывает, какие значения принимает настройка. |
| `profile <name>` | Переключает текущее видео на этот профиль. |
| `profile` | Возвращает автоматический выбор. |
| `profiles` | Перечисляет все профили, Main первым. |
| `shortcut <action>` | Выполняет действие сочетания клавиш. |
| `shortcut` | Перечисляет все действия сочетаний клавиш. |
| `status` | Показывает состояние воспроизведения, файл, позицию, длительность, профиль, [формат изображения](#control-channel-ratio) (`ratio`) и статистику. |

<a id="control-channel-settings"></a>

## Изменить настройки

Имена и значения такие же, как в `Settings.ini`: раздел и ключ соединены точкой, например `Renderer.saturation`. Текстовые значения пишутся в кавычках, например `Renderer.upscaler="ewa_lanczos"`. Включено и выключено это `1` и `0`. Регистр букв в командах не важен, в именах важен.

Изменение видно сразу. Оно попадает туда же, куда его сохранило бы меню: в профиль, действующий для видео, а если его нет, в настройки дисплея.

**Важно:** чтобы сохранить изменения, отправьте `commit`. Без него они отменяются при закрытии плеера, а после сбоя при следующем запуске FrankyRenderer. `revert` возвращает всё к состоянию до первого `set`, включая изменения, сделанные с тех пор сочетаниями клавиш.

<a id="control-channel-choices"></a>

## Допустимые значения настройки

`choices` описывает настройку так, как её предлагает меню. Первая строка содержит текущее значение:

```ini
Scaling.upscaler.filter="ewa_lanczos"
label=Image Upscaler
type=choice
option="auto"<TAB>auto
option="ewa_lanczos"<TAB>ewa_lanczos
```

`type` может быть `choice`, `switch`, `number` или `text`. Для `choice` и `switch` каждое значение указано как `option=`, затем идут табуляция и английское название. У чисел есть `minimum`, `maximum` и `step`, если в меню есть элемент управления для них.

<a id="control-channel-profiles"></a>

## Переключить профиль

`profile Anime` переключает на профиль с этим именем, `profile Main` на основной. В командах всегда пишется `Main`, независимо от языка меню. `profile` без имени возвращает автоматический выбор. Как и сочетания клавиш профилей, это действует только для текущего файла.

<a id="control-channel-shortcuts"></a>

## Действия сочетаний клавиш

Эти действия работают, даже если им не назначена клавиша. Их изменения сохраняются сразу.

| Действие | Результат |
| --- | --- |
| `Statistics` | Включить или выключить статистику Ctrl+J |
| `Shaders` | Выключить все шейдеры или включить снова |
| `Quality` | Следующий пресет качества |
| `Profile` | Следующий профиль |
| `PictureReset` | Сбросить настройки изображения |
| `ResetStatistics` | Сбросить статистику |
| `OpenSettings` | Открыть окно настроек |
| `MainProfile` | Переключить на основной профиль |

<a id="control-channel-status"></a>

## Прочитать состояние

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

`state` принимает значения `running`, `paused` или `stopped`. `profileChoice` принимает значения `automatic` или `chosen`. `editing` равно `1`, пока изменения ждут `commit` или `revert`.

`position` и `duration` это место в фильме и его длительность в секундах. `position` пусто при остановленном воспроизведении, `duration` пусто для прямых трансляций. Оба значения доступны в версиях новее nightly-20261223-2130.

Постоянным остаётся только раздел `[Control]`. Остальные разделы это строки Ctrl+J, они доступны и при скрытой статистике. Их названия и содержимое могут меняться от версии к версии, поэтому не полагайтесь на них в своей программе.

<a id="control-channel-ratio"></a>

## Формат изображения

`ratio` в состоянии это соотношение сторон изображения без чёрных полос, например `2.39`. Ваша программа может по нему реагировать на формат фильма. Это работает и при выключенной настройке **Обнаруживать вшитые чёрные полосы**. `ratio` доступно в версиях новее 1.2.7.

- Значение пустое, пока полосы не измерены, обычно это первые секунды.
- Оно не колеблется, но может отличаться примерно на 0.02, так как Franky измеряет уменьшенную копию изображения. Для фильма 2.39 может быть указано, например, 2.38 или 2.37.
- Поэтому не сравнивайте с точным числом. Берите ближайший формат, который знает ваша программа, как в примере.
- Субтитры в чёрной полосе его не меняют.
- Обычно оно одинаково весь фильм. Чтобы оно следовало за сценами IMAX и обратно, включите [Следить за меняющимися чёрными полосами](RU-Black-Bars-and-Zoom.md#black-bars-zoom-detection-zoom-follow-changing-black-bars).

Этот пример превращает значение в ближайший формат из списка и выводит его при каждой смене: 2.38 становится 2.39, а 1.77 становится 1.78. Укажите в `formats` свои форматы. Фильм 2.30 здесь тоже станет 2.39, если не добавить 2.30 в список. Вместо `print` подставьте своё действие. Он использует `ask` из [примера на Python](#control-channel-example):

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

## Ошибки

| Ответ | Значение |
| --- | --- |
| `error no renderer` | Рендерер не загружен. |
| `error no video` | Видео не открыто. |
| `error unknown command` | Такой команды нет. |
| `error unknown setting` | Такой настройки нет. |
| `error expected Section.key=value` | После `set` не указано значение. |
| `error invalid value` | Значение имеет неверный вид. |
| `error value out of range` | Значение вне допустимого диапазона. |
| `error not applied` | Рендерер не смог применить изменение. |
| `error profile not saved` | Не удалось сохранить профиль. |
| `error unknown profile` | Профиля с таким именем нет. |
| `error unknown shortcut` | Действия с таким именем нет. |

<a id="control-channel-example"></a>

## Пример на Python

Этот скрипт раз в секунду запрашивает состояние и выводит его. Сохраните его как `franky.py` и запустите командой `py franky.py`. Можно указать и другую команду, например `py franky.py profiles`. Чтобы остановить скрипт, нажмите Ctrl+C.

<details>
<summary>Показать скрипт</summary>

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

## Короткие примеры

Команды и ответы на них:

| Команда | Ответ | Значение |
| --- | --- | --- |
| `get Renderer.saturation` | `Renderer.saturation=1` | Прочитать насыщенность |
| `set Renderer.saturation=1.2` | `ok` | Повысить насыщенность |
| `set Scaling.upscaler.filter="ewa_lanczos"` | `ok` | Выбрать способ увеличения изображения |
| `commit` | `ok` | Сохранить изменения |
| `profile Anime` | `ok` | Переключить на профиль Anime |
| `shortcut Statistics` | `ok` | Включить или выключить статистику Ctrl+J |
| `set Renderer.saturation=abc` | `error invalid value` | Не число, ничего не меняется |

Следующие скрипты используют `ask` из примера выше. Сохраните их в одной папке с `franky.py`.

Повысить насыщенность и сохранить:

```python
from franky import ask

ask('set Renderer.saturation=1.2')
ask('commit')
```

Попробовать дебандинг 10 секунд, затем отменить:

```python
import time
from franky import ask

ask('set Renderer.deband=1')
time.sleep(10)
ask('revert')
```

С 20 часов использовать свой профиль Evening, в остальное время автоматический выбор:

```python
import time
from franky import ask

evening = time.localtime().tm_hour >= 20
print(ask('profile Evening' if evening else 'profile'))
```

Показать, что сейчас воспроизводится:

```python
from franky import ask

for line in (ask('status') or '').splitlines():
    if line.startswith(('state=', 'file=', 'profile=')):
        print(line)
```
