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

![Bei falschem RGB-Bereich wirkt Schwarz grau (links) oder dunkle und helle Details verschwinden (rechts)](images/rgb-range-719x153.webp)

Bei falschem RGB-Bereich wirkt Schwarz grau (links) oder dunkle und helle Details verschwinden (rechts).

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="general-output-output-texture-format"></a>**Ausgabe-Texturformat** | Genauigkeit des fertigen Bildes, das zum Bildschirm geht. Empfohlen ist **Auto (Bildschirm)**. Siehe [Welches Ausgabeformat soll ich wählen?](#choosing-output-format) |
| <a id="general-output-rgb-output-levels"></a>**Ausgabebereich für RGB** | Stimmt den Schwarz- und Weißpegel auf Bildschirm und Treiber ab. Ein falscher Bereich macht Schwarz grau oder verschluckt Details in Schatten und Lichtern. |
| <a id="general-output-dither-target-bit-depth"></a>**Ziel-Bittiefe für Dithering** | Sagt dem [Dithering](DE-Processing.md#processing-dithering), wie viele Stufen der Bildschirm zeigt. **Auto (Ausgabe-Textur)** folgt dem Ausgabeformat und ist empfohlen. **8 Bit** oder **10 Bit** nur wählen, wenn die Verbindung zum Bildschirm eine andere Tiefe nutzt als das Ausgabeformat. **4–6 Bit** machen das Dithering deutlich sichtbar, nur für Vergleiche. **12 Bit** und **16 Bit** schalten Dithering auf normalen Bildschirmen praktisch ab. |
| <a id="general-output-cpu-queue"></a><a id="general-output-max-frames-in-flight"></a>**CPU-Warteschlange** | Dekodierte Bilder, die bereitliegen (1–32, Standard 16). Mehr glättet kurze Aussetzer des Decoders, etwa bei 4K-HEVC auf einer ausgelasteten CPU, braucht aber mehr Speicher. Ohne Grund beim Standard lassen. |
| <a id="general-output-gpu-queue"></a>**GPU-Warteschlange** | Bilder, die Smooth Motion vorab auf die GPU lädt (2–16, Standard 8). Mehr fängt Spitzen beim Hochladen ab, braucht aber mehr Grafikspeicher. Bei wenig Grafikspeicher, etwa mit Onboard-Grafik, 4 probieren. |

<a id="choosing-output-format"></a>

### Welches Ausgabeformat soll ich wählen?

**Kurz gesagt:** Lass **Auto (Bildschirm)** eingestellt. Die anderen Formate sind für Sonderfälle.

![Ein winziger Teil eines Verlaufs: 10 Bit hat vier kleine Stufen, wo 8 Bit eine große hat](images/bit-depth-719x240.webp)

Ein winziger Teil eines Verlaufs: 10 Bit hat vier kleine Stufen, wo 8 Bit eine große hat. Deshalb sieht man bei 10 Bit weniger Streifen.

| Format | Wann und was sich ändert |
| --- | --- |
| **Auto (Bildschirm)** | Erste Wahl. 8 Bit, wenn der Bildschirm 8 Bit empfängt, sonst 10 Bit. |
| **8-bit Integer (SDR)** | Erzwingt 8 Bit bei SDR. Für Bildschirme, Aufnahmeprogramme oder Treiber, die mit 10 Bit Probleme haben. |
| **10-bit Integer bevorzugen** | 10 Bit, wann immer das System es erlaubt. Nur sinnvoll, wenn der Bildschirm wirklich 10 Bit empfängt; das zeigt der Grafiktreiber. |
| **16-bit Float bevorzugen** | Höchste Genauigkeit. Das Bild sieht aus wie mit 10 Bit, braucht aber mehr Grafikspeicher. Vor allem zum Testen. |

<a id="general-image-analysis"></a>

## Bildanalyse

Die Strg+J-Statistik und die Bildanalyse erscheinen direkt im Video.

![Die Bildanalyse bei einem HDR-Sonnenuntergang](images/image-analysis-720x624.webp)

Die Bildanalyse bei einem HDR-Sonnenuntergang. Blau ist vor dem Tone Mapping, Gelb danach. Unten rechts zeigen Falschfarben, wie hell jede Stelle ist.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="general-image-analysis-image-analysis"></a>**Bildanalyse** | Bei **Ein** zeigt die Bildanalyse Messbilder wie Wellenform, Histogramm oder Falschfarben über dem Video. **Aus** blendet diese Anzeige aus. |
| <a id="general-image-analysis-statistics-over-top-bar"></a>**Statistik über oberem Balken** | Strg+J darf im schwarzen Balken über dem Bild beginnen, ganz oben im Fenster. Standardmäßig aus, die Statistik beginnt dann im Bild. |
| <a id="general-image-analysis-statistics-over-bottom-bar"></a><a id="general-image-analysis-statistics-text-size"></a><a id="general-image-analysis-statistics-in-video-area"></a>**Statistik über unterem Balken** | Ctrl+J darf nach unten über den schwarzen Balken unter dem Bild reichen. Standardmäßig ein. Aus hält die Statistik im Bild; bei vielen Zeilen wird die Schrift bei breiten Filmen dann kleiner. Die Schriftgröße ist automatisch. |

<a id="general-display-mode"></a>

## Anzeigemodus

Verwende nur Modi, die dein Bildschirm über den aktuellen Anschluss unterstützt. Nach dem Vollbild oder Anhalten wird der ursprüngliche Modus wiederhergestellt.

![Schema: ein Film mit 24 Bildern pro Sekunde](images/display-mode-719x163.webp)

Schema: ein Film mit 24 Bildern pro Sekunde. Bei 60 Hz stehen die Bilder verschieden lang, das ruckelt. Bei 24 Hz steht jedes gleich lang.

![Welche Bildwiederholrate zu welchem Video passt](images/fps-hz-719x172.webp)

Welche Bildwiederholrate zu welchem Video passt. Grün: Jedes Bild steht gleich lang. Rot (uneven): Manche Bilder stehen länger, das kann ruckeln.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="general-display-mode-switch-display-mode-in-fullscreen"></a>**Anzeigemodus im Vollbild wechseln** | Bei **Ein** wählt FrankyRenderer im Vollbild einen passenden Modus aus „Zulässige Modi“ und stellt ihn danach zurück. Bei **Aus** bleibt der aktuelle Anzeigemodus aktiv. |
| <a id="general-display-mode-allowed-modes"></a>**Zulässige Modi** | Durch Kommas getrennt, z. B. 2160p23. Nur 23 behält die Auflösung bei. 23, 29 und 59 stehen für 23,976, 29,97 und 59,94 Hz. |
| <a id="general-display-mode-pause-after-switching-seconds"></a>**Pause nach dem Wechsel (Sekunden)** | Pausiert die Wiedergabe, während sich der Bildschirm nach einem Moduswechsel neu synchronisiert. |

<a id="general-diagnostics"></a>

## Diagnose

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="general-diagnostics-diagnostic-log"></a>**Diagnoseprotokoll** | Bei **Ein** wird der nächste Playerstart für die Fehlersuche protokolliert. Danach schaltet sich die Aufzeichnung selbst aus. Bei **Aus** startet der Player ohne diese Aufzeichnung. |
| <a id="general-diagnostics-save-report"></a>**Bericht speichern** | Speichert einen Bericht für eine Fehlermeldung auf dem Desktop. |

<a id="general-background-transparency"></a>

## Hintergrund und Transparenz

![Hintergrund: Rot / Grün / Blau: die Farbe der unbedeckten Ränder](images/background-719x156.webp)

**Hintergrund: Rot / Grün / Blau**: die Farbe der unbedeckten Ränder.

![Eckenrundung mit 0, 0,15 und 0,5](images/corner-rounding-719x156.webp)

**Eckenrundung** mit 0, 0,15 und 0,5.

![Mustergröße mit 16 und 96, hinter einem Bild mit durchsichtigen Ecken](images/checkerboard-719x225.webp)

**Mustergröße** mit 16 und 96, hinter einem Bild mit durchsichtigen Ecken.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="general-background-transparency-background-red"></a>**Hintergrund: Rot** | Rotanteil für unbedeckte Ränder und transparente Pixel. |
| <a id="general-background-transparency-background-green"></a>**Hintergrund: Grün** | Grünanteil für unbedeckte Ränder und transparente Pixel. |
| <a id="general-background-transparency-background-blue"></a>**Hintergrund: Blau** | Blauanteil für unbedeckte Ränder und transparente Pixel. |
| <a id="general-background-transparency-background-transparency"></a>**Hintergrundtransparenz** | 0 ist undurchsichtig, 1 ist transparent. Ändert den gerenderten Alphawert, nicht die Transparenz des Desktops oder Fensters in Windows. |
| <a id="general-background-transparency-corner-rounding"></a>**Eckenrundung** | Relative Rundung der Videoecken. 0 behält rechteckige Ecken bei, 1 wendet die maximale Rundung an. |
| <a id="general-background-transparency-skip-target-clearing"></a>**Löschen der Ausgabefläche überspringen** | Bei **Aus (Standard)** wird der Hintergrund um das Video neu gezeichnet. Bei **Ein** können alte Bildreste in den Rändern stehen bleiben. |
| <a id="general-background-transparency-blend-against-tiles"></a>**Schachbretthintergrund verwenden** | Bei **Ein** siehst du in transparenten Bildbereichen ein Schachbrett. Bei **Aus (Standard)** erscheint dort der normale Hintergrund. |
| <a id="general-background-transparency-light-tile-red"></a>**Helle Felder: Rot** | Rotanteil der hellen Schachbrettfelder. Wird mit dem Schachbretthintergrund verwendet. |
| <a id="general-background-transparency-light-tile-green"></a>**Helle Felder: Grün** | Grünanteil der hellen Schachbrettfelder. Wird mit dem Schachbretthintergrund verwendet. |
| <a id="general-background-transparency-light-tile-blue"></a>**Helle Felder: Blau** | Blauanteil der hellen Schachbrettfelder. Wird mit dem Schachbretthintergrund verwendet. |
| <a id="general-background-transparency-dark-tile-red"></a>**Dunkle Felder: Rot** | Rotanteil der dunklen Schachbrettfelder. Wird mit dem Schachbretthintergrund verwendet. |
| <a id="general-background-transparency-dark-tile-green"></a>**Dunkle Felder: Grün** | Grünanteil der dunklen Schachbrettfelder. Wird mit dem Schachbretthintergrund verwendet. |
| <a id="general-background-transparency-dark-tile-blue"></a>**Dunkle Felder: Blau** | Blauanteil der dunklen Schachbrettfelder. Wird mit dem Schachbretthintergrund verwendet. |
| <a id="general-background-transparency-tile-size-pixels"></a>**Mustergröße (Pixel)** | Höher macht die einzelnen Felder im Schachbrettmuster größer. |

<a id="general-themes"></a>

## Darstellung

- **Design** Nachtrose (Standard), Indigo, Graphit, Mitternacht, Ozean oder Hell.
- **Akzentfarbe** Wähle eine Farbe, mit **Windows** den Systemakzent oder **Theme-Akzent**.
- **Fensterhintergrund**, **Menüschrift**, **Hervorhebungen** Eigene Farben für das Menü. **Theme-Farben verwenden** stellt die Farben des Designs wieder her.
- **Sprache** Automatisch folgt der Windows-Anzeigesprache. Die verfügbaren Sprachen hängen vom Build ab.
- **Letzte Seite merken** Bei **Ein** kehrt das Menü zur letzten Seite, Registerkarte und Scrollposition zurück. Bei **Aus** öffnet es die Startansicht.
- **Sidebar anzeigen** Zeigt die Seitensymbole links. Bei **Aus** wählst du Seiten über das Seitenmenü im Titel.

---

[← Startseite](DE-Home.md) · [Verarbeitung →](DE-Processing.md)
