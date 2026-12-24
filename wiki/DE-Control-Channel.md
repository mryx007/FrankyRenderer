[English](Control-Channel.md) · **Deutsch** · [中文](ZH-Control-Channel.md) · [Русский](RU-Control-Channel.md)

[Startseite](DE-Home.md) · [Menü bedienen](DE-Using-the-menu.md) · [Fehlerbehebung](DE-Troubleshooting.md)

Der Control Channel ist die API von FrankyRenderer. Andere Programme auf demselben PC können damit während der Wiedergabe Einstellungen lesen und ändern, zum Beispiel eine Fernbedienungs-App oder ein eigenes Skript. Das läuft über Windows-Nachrichten, ohne Netzwerk. Im Menü musst du dafür nichts einschalten. Diese Seite richtet sich an alle, die solche Programme schreiben.

<a id="control-channel-find"></a>

## Den Renderer finden

Solange ein Player FrankyRenderer geladen hat, gibt es ein verstecktes Nachrichtenfenster. Seine Klasse heißt `FrankyRendererControl`, sein Titel ist die Prozess-ID des Players als Dezimalzahl:

```c
HWND channel = FindWindowExW(HWND_MESSAGE, NULL, L"FrankyRendererControl", L"12345");
```

<a id="control-channel-send"></a>

## Einen Befehl senden

Schicke `WM_COPYDATA` an dieses Fenster. `wParam` ist dein eigenes Fenster, in `lpData` steht ein Befehl als UTF-8-Text.

Die Antwort kommt als `WM_COPYDATA` bei deinem Fenster an, bevor `SendMessage` zurückkehrt. Sie enthält dasselbe `dwData` wie deine Anfrage, so kannst du beides einander zuordnen.

Eine Antwort ist `ok`, `error` mit einem Grund oder besteht aus Zeilen der Form `key=value`.

<a id="control-channel-commands"></a>

## Befehle

| Befehl | Was er macht |
| --- | --- |
| `get Section.key` | Liest eine Einstellung. |
| `get` | Liest alle Einstellungen, eine pro Zeile. |
| `set Section.key=value` | Ändert eine Einstellung. |
| `commit` | Behält alle Änderungen, wie OK im Menü. |
| `revert` | Macht alle Änderungen rückgängig, wie Abbrechen im Menü. |
| `choices Section.key` | Zeigt, welche Werte eine Einstellung annimmt. |
| `profile <name>` | Schaltet das laufende Video auf dieses Profil. |
| `profile` | Kehrt zur automatischen Auswahl zurück. |
| `profiles` | Listet alle Profile auf, Main zuerst. |
| `shortcut <action>` | Führt eine Tastenkürzel-Aktion aus. |
| `shortcut` | Listet alle Tastenkürzel-Aktionen auf. |
| `status` | Zeigt Wiedergabezustand, Datei, Position, Länge, Profil, [Bildformat](#control-channel-ratio) (`ratio`) und Statistik. |

<a id="control-channel-settings"></a>

## Einstellungen ändern

Namen und Werte sind dieselben wie in der `Settings.ini`: Abschnitt und Schlüssel mit einem Punkt verbunden, zum Beispiel `Renderer.saturation`. Textwerte stehen in Anführungszeichen, etwa `Renderer.upscaler="ewa_lanczos"`. An und aus sind `1` und `0`. Bei Befehlen ist Groß- und Kleinschreibung egal, bei Namen nicht.

Eine Änderung ist sofort sichtbar. Sie landet dort, wo auch das Menü sie speichern würde: im Profil, das für das Video gilt, sonst in den Einstellungen des Bildschirms.

**Wichtig:** Schicke `commit`, um deine Änderungen zu behalten. Ohne `commit` werden sie beim Schließen des Players rückgängig gemacht, nach einem Absturz beim nächsten Start von FrankyRenderer. `revert` stellt alles auf den Stand vor dem ersten `set` zurück, auch Änderungen, die seitdem per Tastenkürzel gemacht wurden.

<a id="control-channel-choices"></a>

## Erlaubte Werte einer Einstellung

`choices` beschreibt eine Einstellung so, wie das Menü sie anbietet. Die erste Zeile ist der aktuelle Wert:

```ini
Scaling.upscaler.filter="ewa_lanczos"
label=Image Upscaler
type=choice
option="auto"<TAB>auto
option="ewa_lanczos"<TAB>ewa_lanczos
```

`type` kann `choice`, `switch`, `number` oder `text` sein. Bei `choice` und `switch` steht jeder Wert als `option=`, danach folgen ein Tabulator und der englische Name. Zahlen haben `minimum`, `maximum` und `step`, außer wenn es im Menü keinen Regler dafür gibt.

<a id="control-channel-profiles"></a>

## Profile wechseln

`profile Anime` schaltet auf das Profil mit diesem Namen, `profile Main` auf Haupt. In Befehlen heißt es immer `Main`, auch bei deutschem Menü. `profile` allein kehrt zur automatischen Auswahl zurück. Wie bei den Tastenkürzeln für Profile gilt das nur für die aktuelle Datei.

<a id="control-channel-shortcuts"></a>

## Tastenkürzel-Aktionen

Diese Aktionen funktionieren auch, wenn ihnen keine Taste zugewiesen ist. Ihre Änderungen werden sofort gespeichert.

| Aktion | Wirkung |
| --- | --- |
| `Statistics` | Statistik (Strg+J) ein oder aus |
| `Shaders` | Alle Shader aus oder wieder ein |
| `Quality` | Nächste Qualitätsstufe |
| `Profile` | Nächstes Profil |
| `PictureReset` | Bildregler zurücksetzen |
| `ResetStatistics` | Statistik zurücksetzen |
| `OpenSettings` | Einstellungsfenster öffnen |
| `MainProfile` | Auf Haupt schalten |

<a id="control-channel-status"></a>

## Status abfragen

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

`state` ist `running`, `paused` oder `stopped`. `profileChoice` ist `automatic` oder `chosen`. `editing` ist `1`, solange Änderungen auf `commit` oder `revert` warten.

`position` und `duration` sind die Stelle im Film und seine Länge in Sekunden. `position` ist bei gestoppter Wiedergabe leer, `duration` bei Live-Streams. Beide gibt es erst in Versionen nach nightly-20261223-2130.

Fest ist nur der Abschnitt `[Control]`. Die anderen Abschnitte sind die Zeilen aus Strg+J, auch wenn die Statistik ausgeblendet ist. Ihre Namen und Inhalte können sich mit jeder Version ändern, dein Programm sollte sich also nicht darauf verlassen.

<a id="control-channel-ratio"></a>

## Bildformat

`ratio` im Status ist das Seitenverhältnis des Bildes ohne schwarze Balken, zum Beispiel `2.39`. Dein Programm kann damit auf das Format des Films reagieren. Das klappt auch, wenn **Im Video enthaltene schwarze Balken erkennen** aus ist. `ratio` gibt es erst in Versionen nach 1.2.7.

- Der Wert ist leer, bis die Balken gemessen sind, meist in den ersten Sekunden.
- Er schwankt nicht, kann aber um etwa 0.02 danebenliegen, weil Franky eine verkleinerte Kopie des Bildes misst. Ein Film in 2.39 wird dann zum Beispiel als 2.38 oder 2.37 gemeldet.
- Vergleiche deshalb nicht mit einer genauen Zahl. Nimm das nächstgelegene Format, das dein Programm kennt, wie im Beispiel.
- Untertitel im schwarzen Balken ändern ihn nicht.
- Normalerweise bleibt er den ganzen Film über gleich. Soll er IMAX-Szenen hin und zurück folgen, schalte [Wechselnden schwarzen Balken folgen](DE-Black-Bars-and-Zoom.md#black-bars-zoom-detection-zoom-follow-changing-black-bars) ein.

Dieses Beispiel macht aus dem Wert das nächstgelegene Format einer Liste und gibt es bei jedem Wechsel aus: Aus 2.38 wird 2.39, aus 1.77 wird 1.78. Trage bei `formats` deine eigenen Formate ein. Auch ein Film in 2.30 wird hier zu 2.39, außer du nimmst 2.30 in die Liste auf. Deine eigene Aktion kommt an die Stelle von `print`. Es nutzt `ask` aus dem [Python-Beispiel](#control-channel-example):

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

## Fehlermeldungen

| Antwort | Bedeutung |
| --- | --- |
| `error no renderer` | Es ist kein Renderer geladen. |
| `error no video` | Es ist kein Video geöffnet. |
| `error unknown command` | Den Befehl gibt es nicht. |
| `error unknown setting` | Die Einstellung gibt es nicht. |
| `error expected Section.key=value` | Nach `set` fehlt der Wert. |
| `error invalid value` | Der Wert hat die falsche Form. |
| `error value out of range` | Der Wert liegt außerhalb des erlaubten Bereichs. |
| `error not applied` | Der Renderer konnte die Änderung nicht übernehmen. |
| `error profile not saved` | Das Profil konnte nicht gespeichert werden. |
| `error unknown profile` | Es gibt kein Profil mit diesem Namen. |
| `error unknown shortcut` | Es gibt keine Aktion mit diesem Namen. |

<a id="control-channel-example"></a>

## Beispiel in Python

Dieses Skript fragt jede Sekunde den Status ab und gibt ihn aus. Speichere es als `franky.py` und starte es mit `py franky.py`. Du kannst auch einen anderen Befehl angeben, zum Beispiel `py franky.py profiles`. Mit Strg+C beendest du es.

<details>
<summary>Skript anzeigen</summary>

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

## Kurze Beispiele

Befehle und ihre Antworten:

| Befehl | Antwort | Bedeutung |
| --- | --- | --- |
| `get Renderer.saturation` | `Renderer.saturation=1` | Sättigung lesen |
| `set Renderer.saturation=1.2` | `ok` | Sättigung erhöhen |
| `set Scaling.upscaler.filter="ewa_lanczos"` | `ok` | Bild-Upscaler wählen |
| `commit` | `ok` | Änderungen behalten |
| `profile Anime` | `ok` | Auf das Profil Anime schalten |
| `shortcut Statistics` | `ok` | Statistik (Strg+J) ein oder aus |
| `set Renderer.saturation=abc` | `error invalid value` | Keine Zahl, es ändert sich nichts |

Die folgenden Skripte nutzen `ask` aus dem Beispiel oben. Speichere sie im selben Ordner wie `franky.py`.

Sättigung erhöhen und behalten:

```python
from franky import ask

ask('set Renderer.saturation=1.2')
ask('commit')
```

Debanding 10 Sekunden lang ausprobieren, dann zurücksetzen:

```python
import time
from franky import ask

ask('set Renderer.deband=1')
time.sleep(10)
ask('revert')
```

Ab 20 Uhr ein eigenes Profil Evening verwenden, sonst die automatische Auswahl:

```python
import time
from franky import ask

evening = time.localtime().tm_hour >= 20
print(ask('profile Evening' if evening else 'profile'))
```

Anzeigen, was gerade läuft:

```python
from franky import ask

for line in (ask('status') or '').splitlines():
    if line.startswith(('state=', 'file=', 'profile=')):
        print(line)
```
