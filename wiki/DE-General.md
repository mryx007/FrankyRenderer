[English](General.md) · **Deutsch** · [中文](ZH-General.md) · [Русский](RU-General.md)

[Startseite](DE-Home.md) · [Menü bedienen](DE-Using-the-menu.md) · [Quellen](DE-Sources.md)

Ausgabe, Bildanalyse, Hintergrund, Anzeigemodus und Darstellung des Menüs.

**Auf dieser Seite**

- [Typische Situationen](#general-examples)
- [Ausgabe](#general-output)
- [Bildanalyse](#general-image-analysis)
- [Anzeigemodus](#general-display-mode)
- [Diagnose](#general-diagnostics)
- [Hintergrund und Transparenz](#general-background-transparency)
- [Darstellung](#general-themes)

<a id="general-examples"></a>

## Typische Situationen

Beispiele aus dem Alltag. Ändere jeweils nur eine Einstellung und vergleiche dieselbe Szene.

| Situation | Einstellung | Worauf achten? |
| --- | --- | --- |
| Am Fernseher wirkt Schwarz grau und das ganze Bild flau. | [Ausgabebereich für RGB](#general-output-rgb-output-levels) auf den anderen Wert stellen, etwa **Begrenzt (TV, 16-235)** statt **Voll (PC, 0-255)**. | Nachthimmel und dunkle Kleidung sollen satt schwarz sein und trotzdem Details zeigen. |
| Schatten versinken komplett, helle Wolken wirken ausgefressen. | Ebenfalls [Ausgabebereich für RGB](#general-output-rgb-output-levels) prüfen. | Bildschirm, Grafiktreiber und FrankyRenderer müssen denselben Bereich verwenden. |
| Kinofilme ruckeln bei Kameraschwenks am 60-Hz-Fernseher. | [Anzeigemodus im Vollbild wechseln](#general-display-mode-switch-display-mode-in-fullscreen) **Ein**, [Zulässige Modi](#general-display-mode-allowed-modes) `23, 24, 50, 59, 60`. | Strg+J zeigt die neue Bildwiederholrate. Ein 23,976-fps-Film läuft dann mit 23,976 Hz. |
| Nach dem Umschalten fehlen die ersten Sekunden, weil der Fernseher noch schwarz ist. | [Pause nach dem Wechsel](#general-display-mode-pause-after-switching-seconds) auf 3 bis 5 Sekunden. | Die Wiedergabe soll erst starten, wenn das Bild wieder da ist. |
| Bei CinemaScope-Filmen ist die Strg+J-Statistik klein. | [Statistik über unterem Balken](#general-image-analysis-statistics-over-bottom-bar) **Ein** (Standard). | Die Statistik darf dann über den schwarzen Balken unter dem Bild reichen und muss weniger schrumpfen. |
| Du willst sehen, ob Lichter oder Schatten abgeschnitten werden. | [Bildanalyse](#general-image-analysis-image-analysis) **Ein**, etwa mit Histogramm oder Falschfarben. | Für normales Schauen wieder ausschalten. |
| Ein Fehler tritt auf und du willst ihn melden. | [Diagnoseprotokoll](#general-diagnostics-diagnostic-log) **Ein**, Player neu starten, Fehler nachstellen, dann [Bericht speichern](#general-diagnostics-save-report). | Der Bericht liegt danach auf dem Desktop. |

<a id="general-output"></a>

## Ausgabe

Prüfe RGB-Ausgabepegel und Eingangsbereich am Display gemeinsam. Bei einem Pegelkonflikt können Schwarz und Weiß abgeschnitten oder ausgewaschen wirken.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="general-output-output-texture-format"></a>**Ausgabe-Texturformat** | Genauigkeit des fertigen Bildes, das zum Bildschirm geht. Empfohlen ist **Auto (Bildschirm)**. Siehe [Welches Ausgabeformat soll ich wählen?](#choosing-output-format) |
| <a id="general-output-rgb-output-levels"></a>**Ausgabebereich für RGB** | Stimmt den Schwarz- und Weißpegel auf Bildschirm und Treiber ab. Ein falscher Bereich macht Schwarz grau oder verschluckt Details in Schatten und Lichtern. |
| ![Bei falschem RGB-Bereich wirkt Schwarz grau (links) oder dunkle und helle Details verschwinden (rechts)](images/rgb-range-719x153.webp) | Bei falschem RGB-Bereich wirkt Schwarz grau (links) oder dunkle und helle Details verschwinden (rechts). |
| <a id="general-output-dither-target-bit-depth"></a>**Ziel-Bittiefe für Dithering** | Sagt dem [Dithering](DE-Processing.md#processing-dithering), wie viele Stufen der Bildschirm zeigt. **Auto (Ausgabe-Textur)** folgt dem Ausgabeformat und ist empfohlen. **8 Bit** oder **10 Bit** nur wählen, wenn die Verbindung zum Bildschirm eine andere Tiefe nutzt als das Ausgabeformat. **4–6 Bit** machen das Dithering deutlich sichtbar, nur für Vergleiche. **12 Bit** und **16 Bit** schalten Dithering auf normalen Bildschirmen praktisch ab. |
| <a id="general-output-cpu-queue"></a><a id="general-output-max-frames-in-flight"></a>**CPU-Warteschlange** | Dekodierte Bilder, die bereitliegen (1–32, Standard 16). Mehr glättet kurze Aussetzer des Decoders, etwa bei 4K-HEVC auf einer ausgelasteten CPU, braucht aber mehr Speicher. Ohne Grund beim Standard lassen. |
| <a id="general-output-gpu-queue"></a>**GPU-Warteschlange** | Bilder, die Smooth Motion vorab auf die GPU lädt (2–16, Standard 8). Mehr fängt Spitzen beim Hochladen ab, braucht aber mehr Grafikspeicher. Bei wenig Grafikspeicher, etwa mit Onboard-Grafik, 4 probieren. |

<a id="choosing-output-format"></a>

### Welches Ausgabeformat soll ich wählen?

**Kurz gesagt:** Lass **Auto (Bildschirm)** eingestellt. Die anderen Formate sind für Sonderfälle.

| Format | Wann und was sich ändert |
| --- | --- |
| **Auto (Bildschirm)** | Erste Wahl. 8 Bit, wenn der Bildschirm 8 Bit empfängt, sonst 10 Bit. |
| **8-bit Integer (SDR)** | Erzwingt 8 Bit bei SDR. Für Bildschirme, Aufnahmeprogramme oder Treiber, die mit 10 Bit Probleme haben. |
| **10-bit Integer bevorzugen** | 10 Bit, wann immer das System es erlaubt. Nur sinnvoll, wenn der Bildschirm wirklich 10 Bit empfängt; das zeigt der Grafiktreiber. |
| ![Ein winziger Teil eines Verlaufs: 10 Bit hat vier kleine Stufen, wo 8 Bit eine große hat](images/bit-depth-719x240.webp) | Ein winziger Teil eines Verlaufs: 10 Bit hat vier kleine Stufen, wo 8 Bit eine große hat. Deshalb sieht man bei 10 Bit weniger Streifen. |
| **16-bit Float bevorzugen** | Höchste Genauigkeit. Das Bild sieht aus wie mit 10 Bit, braucht aber mehr Grafikspeicher. Vor allem zum Testen. |

<a id="general-image-analysis"></a>

## Bildanalyse

Die Strg+J-Statistik und die Bildanalyse erscheinen direkt im Video.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="general-image-analysis-image-analysis"></a>**Bildanalyse** | **Ein** zeigt Messbilder wie Wellenform, Histogramm oder Falschfarben über dem Video. **Aus** blendet sie aus. |
| ![Die Bildanalyse bei einem HDR-Sonnenuntergang](images/image-analysis-720x624.webp) | Die Bildanalyse bei einem HDR-Sonnenuntergang. Blau ist vor dem Tone Mapping, Gelb danach. Unten rechts zeigen Falschfarben, wie hell jede Stelle ist. |
| <a id="general-image-analysis-statistics-over-top-bar"></a>**Statistik über oberem Balken** | Strg+J darf im schwarzen Balken über dem Bild beginnen, ganz oben im Fenster. Standardmäßig aus, die Statistik beginnt dann im Bild. |
| <a id="general-image-analysis-statistics-over-bottom-bar"></a><a id="general-image-analysis-statistics-text-size"></a><a id="general-image-analysis-statistics-in-video-area"></a>**Statistik über unterem Balken** | Strg+J darf über den schwarzen Balken unter dem Bild reichen. Standardmäßig ein. Aus hält die Statistik im Bild. Bei vielen Zeilen wird die Schrift bei breiten Filmen dann kleiner. Die Schriftgröße ist automatisch. |

<a id="general-display-mode"></a>

## Anzeigemodus

Verwende nur Modi, die dein Bildschirm über den aktuellen Anschluss unterstützt. Nach dem Vollbild oder Anhalten wird der ursprüngliche Modus wiederhergestellt.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="general-display-mode-switch-display-mode-in-fullscreen"></a>**Anzeigemodus im Vollbild wechseln** | **Ein** wählt im Vollbild einen passenden Modus aus „Zulässige Modi“ und stellt ihn danach zurück. **Aus** behält den aktuellen Anzeigemodus. |
| ![Ein Auto in einem Film mit 24 Bildern pro Sekunde](images/display-mode-719x239.webp) | Ein Auto in einem Film mit 24 Bildern pro Sekunde. Je breiter das Kästchen, desto länger steht das Bild. Bei 60 Hz stehen die Bilder verschieden lang, das ruckelt. Bei 24 Hz steht jedes gleich lang. |
| ![Welche Bildwiederholrate zu welchem Video passt](images/fps-hz-719x172.webp) | Welche Bildwiederholrate zu welchem Video passt. Grün: Jedes Bild steht gleich lang. Rot (uneven): Manche Bilder stehen länger, das kann ruckeln. |
| <a id="general-display-mode-allowed-modes"></a>**Zulässige Modi** | Durch Kommas getrennt, z. B. 2160p23. Nur 23 behält die Auflösung bei. 23, 29 und 59 stehen für 23,976, 29,97 und 59,94 Hz. |
| <a id="general-display-mode-pause-after-switching-seconds"></a>**Pause nach dem Wechsel (Sekunden)** | Pausiert die Wiedergabe, während sich der Bildschirm nach einem Moduswechsel neu synchronisiert. |

<a id="general-diagnostics"></a>

## Diagnose

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="general-diagnostics-diagnostic-log"></a>**Diagnoseprotokoll** | **Ein** protokolliert den nächsten Playerstart für die Fehlersuche und schaltet sich danach selbst aus. **Aus** protokolliert nicht. |
| <a id="general-diagnostics-save-report"></a>**Bericht speichern** | Speichert einen Bericht für eine Fehlermeldung auf dem Desktop. |

<a id="general-background-transparency"></a>

## Hintergrund und Transparenz

Das Schachbrett sieht man nur hinter durchsichtigen Stellen, zum Beispiel bei runden Ecken.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="general-background-transparency-background-red"></a><a id="general-background-transparency-background-green"></a><a id="general-background-transparency-background-blue"></a>**Hintergrund: Rot / Grün / Blau** | Die Farbe der unbedeckten Ränder und hinter transparenten Pixeln. Jede Farbe hat einen eigenen Regler von 0 (nichts) bis 1.0 (volle Stärke). Alle drei auf 0 ergibt Schwarz, alle drei auf 1.0 ergibt Weiß. |
| ![Hintergrund: Rot / Grün / Blau](images/background-719x156.webp) | |
| <a id="general-background-transparency-background-transparency"></a>**Hintergrundtransparenz** | 0 ist undurchsichtig, 1.0 ist ganz durchsichtig. Der Desktop oder das Fenster in Windows wird dadurch nicht durchsichtig. |
| <a id="general-background-transparency-corner-rounding"></a>**Eckenrundung** | Rundet die Ecken des Bildes. Höher schneidet mehr von jeder Ecke ab. 0 lässt die Ecken eckig, 1.0 rundet am stärksten. |
| ![Eckenrundung](images/corner-rounding-719x156.webp) | |
| <a id="general-background-transparency-skip-target-clearing"></a>**Löschen der Ausgabefläche überspringen** | **Aus (Standard)** zeichnet den Hintergrund um das Video neu. Bei **Ein** können alte Bildreste in den Rändern bleiben. |
| ![Löschen der Ausgabefläche überspringen](images/skip-clearing-719x224.webp) | |
| <a id="general-background-transparency-blend-against-tiles"></a>**Schachbretthintergrund verwenden** | **Ein** zeigt in transparenten Bildbereichen ein Schachbrett, **Aus (Standard)** den normalen Hintergrund. |
| ![Schachbretthintergrund verwenden](images/blend-tiles-719x224.webp) | |
| <a id="general-background-transparency-light-tile-red"></a><a id="general-background-transparency-light-tile-green"></a><a id="general-background-transparency-light-tile-blue"></a>**Helle Felder: Rot / Grün / Blau** | Die Farbe der hellen Felder im Schachbretthintergrund. Jede Farbe hat einen eigenen Regler von 0 (nichts) bis 1.0 (volle Stärke). |
| ![Helle Felder: Rot / Grün / Blau](images/light-tiles-719x224.webp) | |
| <a id="general-background-transparency-dark-tile-red"></a><a id="general-background-transparency-dark-tile-green"></a><a id="general-background-transparency-dark-tile-blue"></a>**Dunkle Felder: Rot / Grün / Blau** | Die Farbe der dunklen Felder im Schachbretthintergrund. Jede Farbe hat einen eigenen Regler von 0 (nichts) bis 1.0 (volle Stärke). |
| ![Dunkle Felder: Rot / Grün / Blau](images/dark-tile-719x224.webp) | |
| <a id="general-background-transparency-tile-size-pixels"></a>**Mustergröße (Pixel)** | Höher macht die Felder im Schachbrettmuster größer. |
| ![Mustergröße (Pixel)](images/checkerboard-719x225.webp) | |

<a id="general-themes"></a>

## Darstellung

- **Design** Nachtrose (Standard), Indigo, Graphit, Mitternacht, Ozean oder Hell.
- **Akzentfarbe** Wähle eine Farbe, mit **Windows** den Systemakzent oder **Theme-Akzent**.
- **Fensterhintergrund** Eigene Farbe für den Hintergrund. Mit Verlauf ist das die Farbe oben.
- **Hintergrundverlauf** Der Hintergrund ändert seine Farbe langsam von oben nach unten. **Ein** ist Standard und empfohlen. Bei **Aus** hat das ganze Fenster eine Farbe.
- **Hintergrund unten** Farbe am unteren Ende des Verlaufs. Wähle zwei ähnliche Farben, dann bleibt die Schrift überall gut lesbar.
- **Menüschrift**, **Hervorhebungen** Eigene Farben für Schrift und Hervorhebungen.
- **Eigene Farben** Mit **Theme-Farben verwenden** kommen die Farben des Designs zurück.
- **Sprache** Automatisch folgt der Windows-Anzeigesprache. Die verfügbaren Sprachen hängen vom Build ab.
- **Letzte Seite merken** Mit **Ein** öffnet das Menü die letzte Seite, Registerkarte und Scrollposition. Mit **Aus** öffnet es die Startansicht.
- **Sidebar anzeigen** Zeigt die Seitensymbole links. Bei **Aus** wählst du Seiten über das Seitenmenü im Titel.
