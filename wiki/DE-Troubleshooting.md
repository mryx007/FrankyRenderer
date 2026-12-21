[English](Troubleshooting.md) · **Deutsch** · [中文](ZH-Troubleshooting.md) · [Русский](RU-Troubleshooting.md)

[Startseite](DE-Home.md) · [Menü bedienen](DE-Using-the-menu.md) · [Fehlerbehebung](DE-Troubleshooting.md)

**Auf dieser Seite**

- [Typische Situationen](#troubleshooting-examples)
- [Zuerst prüfen](#troubleshooting-first-checks)
- [NVIDIA: Player hinzufügen und maximale Leistung einstellen](#troubleshooting-nvidia-player)
- [Laptop mit zwei GPUs](#troubleshooting-hybrid-laptop)
- [Ruckeln und Bildaussetzer](#troubleshooting-stutter)
- [Schwarzes Bild](#troubleshooting-black-picture)
- [Kurzes Schwarzbild, wenn Player-Leiste oder Playlist erscheint](#troubleshooting-mpo)
- [Sprünge beim Spulen oder Probleme mit anderen Filtern](#troubleshooting-filters)
- [Tearing](#troubleshooting-tearing)
- [Bild sieht falsch aus](#troubleshooting-picture)
- [Weitere bekannte Probleme](#troubleshooting-more)
- [Renderer fehlt oder startet nicht](#troubleshooting-install)
- [Kurzes Ruckeln beim ersten Start nach einem Update](#troubleshooting-first-start)
- [Einstellungen weg oder kaputt](#troubleshooting-settings)
- [RTX VSR läuft, RTX Video HDR nicht](#troubleshooting-rtx-hdr)
- [Was Strg+J verrät](#troubleshooting-ctrl-j)
- [Diagnosebericht speichern](#troubleshooting-report)

<a id="troubleshooting-examples"></a>

## Typische Situationen

Ändere jeweils nur eine Einstellung und vergleiche dieselbe Szene.

| Situation | Einstellung | Worauf achten? |
| --- | --- | --- |
| Das Video ruckelt und die Drops in Strg+J steigen. | **Qualität** auf **Schnell** stellen oder Shader ausschalten. | **Render** sollte unter der Zeit pro Bild bleiben. |
| Ruckeln, obwohl die GPU genug Leistung hat (NVIDIA). | [Energieverwaltungsmodus](#troubleshooting-nvidia-player) **Maximale Leistung bevorzugen** für den Player. | Die Drops sollten nicht mehr steigen. |
| Eine waagerechte Linie wandert durchs Bild. | NVIDIA **Vertikale Synchronisierung** auf **3D-Anwendungseinstellung verwenden**. Siehe [Tearing](#troubleshooting-tearing). | Bei Laptops auch die [GPU-Wahl](#troubleshooting-hybrid-laptop) prüfen. |
| Schwarz ist grau, Farben wirken flach. | [Ausgabebereich für RGB](DE-General.md#general-output-rgb-output-levels) prüfen. | Bildschirm und Treiber müssen denselben Bereich nutzen. |
| Ein HDR-Film wirkt blass und grau. | [Modus für HDR](DE-HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-hdr-mode) und Windows HDR prüfen. | Strg+J zeigt den aktiven HDR-Weg. |
| RTX VSR wirkt nicht und Strg+J zeigt **Image: native size**. | Nichts ändern. | Das Video hat schon die Größe des Bildschirms. |
| Nach dem Spulen bleibt das Bild schwarz. | Dasselbe Spulen ohne andere Filter testen. Siehe [Schwarzes Bild](#troubleshooting-black-picture). | So siehst du, ob der Renderer oder ein Filter die Ursache ist. |
| Im Vollbild wird der Bildschirm kurz schwarz, wenn Playlist oder Suchleiste erscheint oder verschwindet. | NVIDIA: Stelle [G-SYNC im Treiber auf **Force Off**](#troubleshooting-mpo). | Nach einem Neustart des Players sollte das Schwarzbild weg sein. |

<a id="troubleshooting-first-checks"></a>

## Zuerst prüfen

1. Nutze die neueste Nightly und einen aktuellen Grafiktreiber.
2. Stelle **Qualität** auf **Standard** und schalte die Shader mit [Alle Shader deaktivieren](DE-Shaders.md#shaders-chain-controls-disable-all-shaders) aus.
3. Drücke **Strg+J** und beobachte **Drops** und **Render** eine Minute lang.
4. Ist das Problem weg, schalte deine Einstellungen einzeln wieder ein, bis es zurückkommt.

<a id="troubleshooting-nvidia-player"></a>

## NVIDIA: Player hinzufügen und maximale Leistung einstellen

Bei wenig Last takten NVIDIA-Karten herunter. Kommt eine aufwendige Szene, braucht die Karte einen Moment, um hochzutakten, und einzelne Bilder kommen zu spät. Das zeigt sich als Ruckeln oder doppelte Bilder.

1. Öffne die **NVIDIA App** und geh zu **Grafik > Programmeinstellungen**.
2. Wähle **Programm hinzufügen** und wähle deinen Player, zum Beispiel `mpc-hc64.exe`, `mpc-be64.exe` oder `PotPlayerMini64.exe`.
3. Stelle **Energieverwaltungsmodus** auf **Maximale Leistung bevorzugen**.
4. Stelle **Vertikale Synchronisierung** auf **3D-Anwendungseinstellung verwenden**.
5. Übernimm die Einstellungen und starte den Player neu.

In der älteren **NVIDIA Systemsteuerung** stehen dieselben Einstellungen unter **3D-Einstellungen verwalten > Programmeinstellungen**. Die Karte braucht dann nur während der Wiedergabe mehr Strom.

<a id="troubleshooting-hybrid-laptop"></a>

## Laptop mit zwei GPUs

Viele Laptops haben eine schwache Onboard-GPU und eine starke Grafikkarte. Windows startet den Player oft auf der schwachen.

1. Öffne in Windows **Einstellungen > System > Anzeige > Grafik**.
2. Füge deinen Player hinzu und wähle **Hohe Leistung**.
3. Starte den Player neu. Strg+J zeigt die verwendete GPU.

Der Laptop-Bildschirm hängt oft an der Onboard-GPU. Jedes Bild wird dann hinüberkopiert, was Tearing oder einzelne verspätete Bilder verursachen kann. Ein externer Monitor am Anschluss der Grafikkarte vermeidet diese Kopie.

<a id="troubleshooting-stutter"></a><a id="renderzeit-und-bildaussetzer"></a>

## Ruckeln und Bildaussetzer

1. Öffne Strg+J. Steigende **Drops** heißen, Bilder kommen zu spät. Liegt **Render** nahe an der Zeit pro Bild oder darüber (16,7 ms bei 60 Hz), ist die GPU für die Einstellungen zu langsam.
2. Stelle **Qualität** auf **Schnell** oder schalte die Shader aus. Hilft das, senke die teuren Einstellungen einzeln, etwa Shader, Upscaler oder Fehlerdiffusion.
3. Stelle den [NVIDIA-Energiemodus](#troubleshooting-nvidia-player) ein und, bei einem Laptop, die [GPU-Wahl](#troubleshooting-hybrid-laptop).
4. Teste im Vollbild. Im Fenster setzt Windows erst den Desktop zusammen und kann einzelne Bildwiederholungen doppelt zeigen.
5. Für gleichmäßige Bewegung bei 24-fps-Filmen auf einem 60-Hz-Bildschirm probiere [Smooth Motion aktivieren](DE-Scaling.md#scaling-filters-enable-smooth-motion).
6. Schließe andere Programme mit Overlays oder Bildschirmaufnahme und teste erneut.

<a id="troubleshooting-black-picture"></a>

## Schwarzes Bild

1. **Schwarz von Anfang an:** Spiele eine andere Datei ab. Ist nur eine Datei schwarz, liegt es am Decoder oder an der Datei. Teste in LAV Video einen anderen Hardware-Decoder oder **None** (Software).
2. **Schwarz nur im Vollbild oder nach einem Moduswechsel:** Stelle **Windows-HDR umschalten** auf **Nicht ändern**, schalte **Anzeigemodus im Vollbild wechseln** aus und teste erneut.
3. **Schwarz nach dem Spulen:** Teste dasselbe Spulen ohne andere Filter (siehe nächster Abschnitt).
4. Hilft nichts, speichere einen [Diagnosebericht](#troubleshooting-report).

<a id="troubleshooting-mpo"></a>

## Kurzes Schwarzbild, wenn Player-Leiste oder Playlist erscheint

Im Vollbild wird der Bildschirm kurz schwarz, wie bei einer Signal-Neusynchronisierung, wenn die Playlist oder Suchleiste erscheint oder verschwindet oder die Maus auf einen anderen Bildschirm wechselt. Mit madVR passiert dasselbe.

Windows gibt das Video im Vollbild direkt aus. Erscheint ein Bedienelement, setzt Windows das Bild stattdessen selbst zusammen. Steht G-SYNC im NVIDIA-Treiber auf **Fixed Refresh Rate** (feste Aktualisierungsrate), kann der Bildschirm bei diesem Wechsel kurz schwarz werden. Das kann mit jedem Player passieren. Keine Renderer-Einstellung ändert es.

**Lösung für NVIDIA:** Stelle G-SYNC auf **Force Off**. Dafür brauchst du den [NVIDIA Profile Inspector](https://github.com/Orbmu2k/nvidiaProfileInspector/releases).

1. Wähle oben das globale Profil **_GLOBAL_DRIVER_PROFILE (Base Profile)**. Es gilt für alle Player ohne eigenen Wert.
2. Geh zu **Sync and Refresh > GSYNC - Application State**.
3. Ändere **Fixed Refresh Rate** auf **Force Off** (`0x00000001`).
4. Klicke auf **Apply Changes** und starte den Player neu.

Das globale Profil gilt auch für Spiele. Nutzt du dort G-SYNC, ändere den Wert nur im Profil deines Players. Hat dein Player ein eigenes Profil mit einem anderen Wert, ändere ihn ebenfalls dort.

Nach einer Neuinstallation des Treibers kann der Wert wieder weg sein. Mit **Export** sicherst du das Profil, mit **Import** holst du es zurück.

### Wenn das nicht hilft: MPO ausschalten

Ohne **MPO** (Multiplane Overlay) setzt Windows das Bild immer selbst zusammen, der Wechsel entfällt.

Öffne PowerShell als Administrator, führe diesen Befehl aus und starte Windows neu.

```
reg add "HKLM\SYSTEM\CurrentControlSet\Control\GraphicsDrivers" /v DisableOverlays /t REG_DWORD /d 1 /f
```

Alles funktioniert weiter, es kostet etwas mehr GPU-Leistung. Rückgängig machen: diesen Befehl ausführen und neu starten:

```
reg delete "HKLM\SYSTEM\CurrentControlSet\Control\GraphicsDrivers" /v DisableOverlays /f
```

<a id="troubleshooting-filters"></a>

## Sprünge beim Spulen oder Probleme mit anderen Filtern

Filter zwischen Decoder und Renderer können Größe, Format oder Timing ändern: Untertitelfilter wie DirectVobSub oder xy-VSFilter, ffdshow oder AviSynth- und VapourSynth-Skripte.

1. Schalte diese Filter im Player aus oder spiele die Datei ohne sie ab.
2. Wiederhole dasselbe Spulen oder dieselbe Szene.
3. Ist das Problem weg, schalte die Filter einzeln wieder ein. Der zuletzt eingeschaltete ist die Ursache. Nenne seinen Namen und seine Version im Fehlerbericht.
4. Bleibt das Problem auch ohne Filter, teste eine andere Decoder-Einstellung, etwa Hardware-Dekodierung an oder aus.

<a id="troubleshooting-tearing"></a>

## Tearing

Der Renderer wartet immer auf die Bildwiederholung des Bildschirms. Tearing kommt deshalb von außen.

1. Stelle in der NVIDIA App oder Systemsteuerung **Vertikale Synchronisierung** für den Player auf **3D-Anwendungseinstellung verwenden**, nicht auf **Aus** oder **Schnell**.
2. Bei einem Laptop mit zwei GPUs siehe [Laptop mit zwei GPUs](#troubleshooting-hybrid-laptop). Schalte testweise auch den **Spielmodus** in Windows aus.
3. Teste Vollbild und Fenster. Tritt es nur in einem davon auf, schreib das in den Fehlerbericht.
4. Eine feste Linie, die sich nicht bewegt, ist kein Tearing. Schick dann einen Screenshot oder ein kurzes Handyvideo.

<a id="troubleshooting-picture"></a>

## Bild sieht falsch aus

| Was du siehst | Was du tun kannst |
| --- | --- |
| Schwarz ist grau, Farben sind flach | [Ausgabebereich für RGB](DE-General.md#general-output-rgb-output-levels) an Bildschirm und Grafiktreiber anpassen. |
| Dunkle Flächen saufen ab, keine Details in Schatten | Dieselbe Ursache andersherum: Der Bildschirm erwartet vollen Bereich und bekommt eingeschränkten, oder umgekehrt. |
| HDR wirkt blass oder grau | [Modus für HDR](DE-HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-hdr-mode) prüfen und ob Windows HDR an ist. |
| Gesichter zu rot, Gras neongrün | [Display-Farbraum](DE-Color-Management.md#color-management-display-display-gamut) an einen Bildschirm mit großem Farbraum anpassen. |
| Ringe oder Stufen im Himmel | [Debanding](DE-Processing.md#processing-debanding-debanding) einschalten. Stufen durch die Ausgabe übernimmt das [Dithering](DE-Processing.md#processing-dithering). |
| Bild schräg, verzerrt oder falsche Größe | Auflösung der Datei und Decoder notieren und einen [Diagnosebericht](#troubleshooting-report) speichern. |

<a id="troubleshooting-more"></a>

## Weitere bekannte Probleme

| Problem | Was du tun kannst |
| --- | --- |
| HDR10+ wird nicht genutzt | [HDR10+ verwenden](DE-HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-use-hdr10plus) einschalten. **Automatisch (Metadaten)** nimmt ST 2094-40 nur, wenn die Datei eine Tonkurve enthält, sonst Spline. Das ist normal. |
| Das Bild ist in PotPlayer gedreht | Rechtsklick > **Video > Drehen**: automatisches Drehen ausschalten. |
| XySubFilter schneidet Untertitel links ab | XySubFilter auf eine Version vom 17. Dezember 2026 oder neuer aktualisieren. |
| Shader des Players (HLSL) wirken nicht | Der Renderer unterstützt sie nicht. Nutze die Seite [Shader](DE-Shaders.md) in seinen Einstellungen. |
| Hardware-Dekodierung funktioniert nicht | Im Decoder **D3D11** wählen. DXVA2 (nativ) wird nicht unterstützt. |

<a id="troubleshooting-install"></a>

## Renderer fehlt oder startet nicht

1. Entpacke das **ganze** ZIP in einen Ordner, der an seinem Platz bleibt, zum Beispiel `C:\FrankyRenderer`. Eine einzeln kopierte `.ax`-Datei funktioniert nicht.
2. Schließe alle Player, klicke mit rechts auf **Install.cmd** und wähle **Als Administrator ausführen**.
3. Nutze einen 64-Bit-Player.
4. Wähle FrankyRenderer im Player aus:
   - **MPC-HC:** Optionen > Wiedergabe > Ausgabe > Videorenderer.
   - **MPC-BE:** Optionen > Video > Videorenderer.
   - **PotPlayer:** Einstellungen (F5) > Video > Videorenderer.
5. Nach dem Verschieben des Ordners Install.cmd am neuen Ort erneut ausführen.

<a id="troubleshooting-first-start"></a>

## Kurzes Ruckeln beim ersten Start nach einem Update

Nach einem Update übersetzt der Renderer seine Shader einmal neu. In den ersten Sekunden des ersten Videos können ein paar Bilder doppelt kommen. Das Ergebnis wird in `%LOCALAPPDATA%\FrankyRenderer\Cache` gespeichert. Ab dem zweiten Start läuft es flüssig. Dasselbe passiert einmal nach dem Ändern großer Einstellungen wie Upscaler oder Shader.

<a id="troubleshooting-settings"></a>

## Einstellungen weg oder kaputt

Alle Einstellungen stehen in einer Datei: `%APPDATA%\FrankyRenderer\Settings.ini`. Im Menü zeigt **Profile > Einstellungsdatei > Öffnen** sie an.

- **Sichern:** Führe **Backup Settings.cmd** im Renderer-Ordner aus. Es kopiert die Datei in diesen Ordner.
- **Wiederherstellen:** Lege eine `Settings.ini` in den Renderer-Ordner und führe **Import Settings.cmd** aus.
- **Neu anfangen:** Schließe den Player und lösche `Settings.ini`. Der Renderer startet dann mit den Standardeinstellungen.

Mehr unter [Einstellungen sichern und wiederherstellen](DE-Profiles.md#einstellungen-sichern-und-wiederherstellen).

<a id="troubleshooting-rtx-hdr"></a>

## RTX VSR läuft, RTX Video HDR nicht

1. Prüfe RTX-GPU, Treiber und den Schalter **RTX Video HDR** in der NVIDIA App.
2. Schalte Windows HDR für den richtigen Bildschirm ein und spiele einen SDR-Clip ab. Prüfe **RTX Video HDR** im HDR-Menü des Renderers.
3. Lies die ganze Zeile **RTX Video** in Strg+J. **HDR extension** heißt, die Anfrage an den Treiber ist fehlgeschlagen. **HDR white validation** heißt, die Prüfung beim Start ist fehlgeschlagen. VSR kann trotzdem weiterlaufen. Nennt die Meldung Eingabegröße oder Format, teste einen zweiten Clip.

<a id="troubleshooting-ctrl-j"></a>

## Was Strg+J verrät

| Zeile | Was sie verrät |
| --- | --- |
| **Drops** | Bilder, die zu spät kamen. Steigen sie während der Wiedergabe, ruckelt es. |
| **Render** | GPU-Zeit pro Bild. Sie sollte deutlich unter der Zeit pro Bild bleiben. |
| **Output** | Format und Bittiefe zum Bildschirm sowie der HDR-Weg. |
| **GPU** | Welche Grafikkarte rendert. Wichtig bei Laptops. |
| **Transfer** | **CPU memory → GPU upload** oder **D3D11 texture (GPU direct)**. Das entscheidet der Decoder. |
| **RTX Video** | Ob VSR oder RTX Video HDR läuft und warum nicht. |
| **Clock** | Wie weit die Audio-Uhr abweicht. Der Wert pendelt sich nach einigen Sekunden ein. |

Metadaten der Quelle wie HDR oder Dolby Vision beschreiben die Datei. Ob HDR wirklich beim Bildschirm ankommt, zeigen **Output**, Windows HDR und die Anzeige des Bildschirms selbst.

<a id="troubleshooting-report"></a>

## Diagnosebericht speichern

Schalte unter **Allgemein > Diagnose** das **Diagnoseprotokoll** ein. Starte den Player neu, stelle das Problem nach und wähle **Bericht speichern**. Die Aufzeichnung gilt für einen Playerstart. Prüfe den Bericht vor dem Anhängen auf private Pfade. Gib Build-ID, Playerversion, Decoder, GPU und die Schritte zum Nachstellen an. [Fehler melden](https://github.com/mryx007/FrankyRenderer/issues)
