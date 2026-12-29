[English](Profiles.md) · **Deutsch** · [中文](ZH-Profiles.md) · [Русский](RU-Profiles.md)

[Startseite](DE-Home.md) · [Menü bedienen](DE-Using-the-menu.md) · [Fehlerbehebung](DE-Troubleshooting.md)

<a id="profiles-examples"></a>

## Typische Situationen

Beispiele aus dem Alltag. Ändere jeweils nur eine Einstellung und vergleiche dieselbe Szene.

| Situation | Einstellung | Worauf achten? |
| --- | --- | --- |
| Für Anime willst du einen anderen Hochskalierer als für Filme. | Ein Profil mit dem Anime-Ordner und eigenem Hochskalierer oder eigenen Shadern. | Strg+J zeigt, welches Profil gerade gilt. |
| Alte DVD-Rips brauchen Deinterlacing und Debanding, neue Filme nicht. | Ordnerprofil für den DVD-Ordner mit **Bwdif** und **Debanding**. | Ein neues Profil startet mit neutralen Einstellungen, nicht mit deinen Werten aus Haupt. |
| Einige Filme haben angehobene Schwarzwerte und brauchen Helligkeit -3. | Ein Profil mit dieser Helligkeit; während der jeweilige Film läuft, darin **Laufende Datei hinzufügen**. | Nur diese Filme nutzen es, auch nach dem Verschieben. |
| Alle 4K-HDR-Filme sollen eigene Einstellungen nutzen. | Ein Profil mit **Niedrigste Auflösung** 2160p, bei dem nur die HDR-Bereiche eingeschaltet sind. | Kein Ordner nötig. Strg+J zeigt das Profil mit **(auto)**. |
| Du willst das Profil während der Wiedergabe wechseln. | Ein [Tastenkürzel](#profiles-shortcut) im Profil. | Erneutes Drücken schaltet zurück auf Automatisch. |
| PC-Monitor und Fernseher hängen am selben PC. | Auf **Profile** jede Anzeige einzeln einstellen, etwa beim Fernseher **Begrenzt (TV, 16-235)** und den Wechsel des Anzeigemodus. | **Gleiche Einstellungen auf allen Displays** muss dafür aus sein. |
| Der Laptop schafft die Einstellungen des Desktop-PCs nicht. | Auf dem Laptop **Qualität** **Schnell** wählen. | Prüfe mit Strg+J, ob die Drops verschwinden. |
| Du ziehst auf einen neuen PC um. | Auf dem alten PC **Exportieren**, auf dem neuen **Importieren**. | ICC-Profile, LUTs und eigene Shader separat mitnehmen. |

<a id="profiles-main"></a>

## Haupt und Bildschirme

**Haupt** enthält die normalen Einstellungen für Videos ohne Profil. Jeder Bildschirm hat eigene. Wähle auf der Seite **Profile** den Bildschirm, dessen Werte du bearbeiten willst. Die Wiedergabe bleibt auf ihrem Bildschirm. Du kannst jedem Bildschirm einen eigenen Namen geben.

**Gleiche Einstellungen auf allen Displays** kopiert die Einstellungen des ausgewählten Bildschirms auf die anderen und hält sie synchron. Schalte die Option aus, um die Bildschirme wieder einzeln anzupassen.

<a id="profiles-create"></a>

## Profil anlegen

1. Öffne **Profile** und lege ein **Neues Profil** an. Gib ihm einen Namen.
2. Lege fest, wann es gilt: [Ordner oder Videobedingungen](#profiles-conditions) oder [einzelne Dateien und Blu-ray-ISOs](#profiles-files).
3. Die Auswahl neben **Qualität** zeigt jetzt das neue Profil. Änderungen auf allen Seiten gehen in dieses Profil.
4. Ändere die gewünschten Einstellungen. Ein neues Profil startet mit neutralen Einstellungen wie nach einer frischen Installation. Deine Werte aus Haupt übernimmt es nicht.
5. Spiele eine passende Datei ab und prüfe unter **Strg+J**, welches Profil angewendet wird.

Videos ohne passendes Profil nutzen Haupt. Ein Profil ohne Ordner, Datei, Blu-ray-ISO oder Videobedingung gilt nie automatisch. Per Tastenkürzel kannst du es trotzdem wählen.

<a id="profiles-conditions"></a>

## Ordner, Videobedingungen und Bildschirme

- **Ordner:** Unterordner zählen mit. Bei verschachtelten Ordnern gilt der nächstgelegene.
- **Video:** **Niedrigste Auflösung**, **Höchste Auflösung**, **Niedrigste Bildrate**, **Höchste Bildrate** und die Dynamikumfänge SDR, HDR10, HDR10+, HLG und Dolby Vision. Ein Film mit 1920×800 zählt als 1080p, 23,976 fps zählen als 24.
- **Bildschirme:** begrenzt das Profil auf bestimmte Bildschirme, etwa wenn ein aufwendiger Shader nur auf einem laufen soll.

Alle Bedingungen eines Profils müssen zutreffen. Passen mehrere Profile, gewinnt der nächstgelegene Ordner, danach das Profil mit mehr Bedingungen. Die Wahl fällt einmal beim Start jeder Datei und bleibt bis zur nächsten Datei.

![Welches Profil gilt, wenn mehrere passen](images/profile-order-719x107.webp)

Welches Profil gilt, wenn mehrere passen: 1. Datei oder Blu-ray-ISO, 2. nächstgelegener Ordner, 3. die meisten Bedingungen, 4. Haupt.

<a id="profiles-shortcut"></a>

## Per Tastenkürzel wechseln

Jedes Profil, auch Haupt, kann ein eigenes **Tastenkürzel** haben. Es schaltet das laufende Video auf dieses Profil; erneut gedrückt, geht es zurück auf Automatisch. Das klappt auch im geöffneten Menü. **Nächstes Profil** auf der Seite [Tastenkürzel](DE-Shortcuts.md) geht alle Profile durch.

<a id="profiles-files"></a>

## Einzelne Dateien und Blu-ray-ISOs

- **Dateien:** Während ein Film läuft, im Profil **Laufende Datei hinzufügen** klicken. Der Film nutzt dann immer dieses Profil, egal in welchem Ordner er liegt. Er wird am Namen erkannt: Verschieben behält das Profil, Umbenennen nicht.
- **Blu-ray-ISOs:** **Laufende Blu-ray-ISO hinzufügen** macht dasselbe für eine laufende ISO. Sie wird an ihrem Inhalt erkannt, nicht an Name oder Laufwerksbuchstabe.

Eine Datei oder ISO gehört zu genau einem Profil und hat Vorrang vor Ordnern und Videobedingungen. Sie wirkt sofort, auch beim laufenden Video. Der Knopf neben dem Eintrag nimmt sie wieder heraus.

## Profile bearbeiten und sichern

Prüfe vor Änderungen das Profil neben **Qualität**. Der runde Pfeil und **Alles zurücksetzen** stellen in einem Profil neutrale Werte her, nicht die von Haupt.

**Abbrechen** stellt die Profilnamen, Ordner, Anzeigen und Werte vor der Bearbeitung wieder her. Es stellt auch gelöschte Profile wieder her und verwirft in der Sitzung neu angelegte Profile. **OK** übernimmt die Änderungen. Tastenkürzel werden sofort gespeichert, **Abbrechen** ändert daran nichts.

<a id="settings-backup-and-restore"></a><a id="einstellungen-sichern-und-wiederherstellen"></a>

## Einstellungen sichern und wiederherstellen

FrankyRenderer legt **%APPDATA%\FrankyRenderer\Settings.ini** bei der ersten Änderung an. Darin stehen die Anzeigeeinstellungen, Inhaltsprofile und benutzerdefinierten Qualitätseinstellungen. Auf **Profile** zeigt **Öffnen** neben **Einstellungsordner** das Verzeichnis. **Exportieren** speichert eine Kopie. **Importieren** ersetzt die aktuellen Einstellungen durch die Kopie.

**Backup Settings.cmd** sichert die Datei als Settings.ini im Installationsordner. **Import Settings.cmd** liest sie von dort ein. Sichere vor einem Import den aktuellen Stand. Bewahre externe ICC-Profile, LUTs und eigene Shader separat auf.

Die kompilierten Shader liegen unter **%LOCALAPPDATA%\FrankyRenderer\Cache**. Bei der Deinstallation wird dieser Cache zusammen mit den Einstellungen entfernt, wenn du das Löschen der Einstellungen auswählst.
