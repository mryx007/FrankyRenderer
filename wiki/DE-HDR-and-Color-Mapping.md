[English](HDR-and-Color-Mapping.md) · **Deutsch** · [中文](ZH-HDR-and-Color-Mapping.md) · [Русский](RU-HDR-and-Color-Mapping.md)

[Startseite](DE-Home.md) · [Menü bedienen](DE-Using-the-menu.md) · [Quellen](DE-Sources.md)

**Menüpfad** HDR. Tone Mapping passt die Helligkeit an. Gamut Mapping passt den Farbumfang an.

**Auf dieser Seite**

- [Typische Situationen](#hdr-color-mapping-examples)
- [Ausgabe von HDR](#hdr-color-mapping-hdr-output)
  - [Welche Tone-Mapping-Funktion soll ich wählen?](#choosing-a-tone-mapping-function)
  - [Welche Gamut-Mapping-Funktion soll ich wählen?](#choosing-a-gamut-mapping-function)
- [Erkennung der Spitzenhelligkeit für HDR](#hdr-color-mapping-hdr-peak-detection)
- [Knickpunkt des Tone Mappings](#hdr-color-mapping-tone-mapping-knee)
- [Konstanten für Tone Mapping](#hdr-color-mapping-tone-mapping-constants)
- [Kontrastwiederherstellung](#hdr-color-mapping-contrast-recovery)
- [Erweiterung und Metadaten](#hdr-color-mapping-expansion-metadata)
- [Konstanten für Gamut Mapping](#hdr-color-mapping-gamut-mapping-constants)
- [Qualität der LUTs für die Farbumrechnung](#hdr-color-mapping-mapping-lut-quality)
- [Visualisierung der Farbumrechnung](#hdr-color-mapping-mapping-visualization)
- [Tiefen](#hdr-color-mapping-shadows)
- [Mitteltöne](#hdr-color-mapping-midtones)
- [Lichter](#hdr-color-mapping-highlights)
- [Tonwertkorrektur](#hdr-color-mapping-tone-controls)

<a id="hdr-color-mapping-examples"></a>

## Typische Situationen

Beispiele aus dem Alltag. Ändere jeweils nur eine Einstellung und vergleiche dieselbe Szene.

| Situation | Einstellung | Worauf achten? |
| --- | --- | --- |
| HDR-Film auf einem normalen Monitor ohne HDR. | [Modus für HDR](#hdr-color-mapping-hdr-output-hdr-mode) **HDR in SDR umrechnen**. | Gesichter sollen natürlich wirken, helle Fenster Zeichnung behalten. |
| Bei der Umrechnung in SDR wirken Gesichter zu dunkel. | [Funktion für Tone Mapping](#hdr-color-mapping-hdr-output-tone-mapping-function) **BT.2390** mit **Automatisch (Metadaten)** vergleichen. | Vergleiche dieselbe angehaltene Szene. |
| HDR-Fernseher mit gutem eigenem Tone Mapping, etwa ein OLED-TV. | [Modus für HDR](#hdr-color-mapping-hdr-output-hdr-mode) **HDR an den Bildschirm weitergeben**. | Der Fernseher passt die Helligkeit selbst an. |
| HDR-Monitor ohne eigenes Tone Mapping: Helle Wolken und Lampen fressen aus. | **HDR an die Spitzenhelligkeit des Bildschirms anpassen**, [Zielspitzenhelligkeit](#hdr-color-mapping-hdr-output-hdr-target-peak-0-auto) 0 oder der Wert des Monitors, etwa 400. | Wolken sollen Struktur zeigen. |
| Windows HDR soll nur beim Filmschauen eingeschaltet sein. | [Windows-HDR umschalten](#hdr-color-mapping-hdr-output-switch-windows-hdr) **Einschalten** oder **Im Vollbild einschalten**. | Nach der Wiedergabe kehrt Windows zum vorherigen Zustand zurück. |
| Normale Videos sollen auf dem HDR-Bildschirm kräftiger leuchten (NVIDIA RTX). | [RTX Video HDR](#hdr-color-mapping-hdr-output-rtx-video-hdr) **Ein**. | Windows HDR und RTX Video HDR in der NVIDIA-App müssen an sein. |
| Normale Videos wirken bei eingeschaltetem Windows HDR zu dunkel. | [Zielhelligkeit für SDR](#hdr-color-mapping-hdr-output-sdr-target-brightness-nits) erhöhen, etwa von 203 auf 250. | Weiß soll hell, aber nicht grell wirken. |
| Eine Nachtszene mit einer einzelnen hellen Lampe wirkt insgesamt zu dunkel. | [Perzentil](#hdr-color-mapping-hdr-peak-detection-percentile) etwas senken, etwa auf 99,99. | Gilt nur, wenn FrankyRenderer das Tone Mapping übernimmt. |
| Die Helligkeit pumpt bei Szenenwechseln sichtbar. | [Glättungszeitraum](#hdr-color-mapping-hdr-peak-detection-smoothing-period) erhöhen. | Die Anpassung wird ruhiger, aber langsamer. |
| Dunkle HDR-Szenen sind zu finster, der Rest passt. | Unter [Tiefen](#hdr-color-mapping-shadows) die **Belichtung** etwa auf +0,3. | Schwarz soll nicht grau werden. |
| Ein Dolby-Vision-Film (Profil 7 oder 8) sieht anders aus als erwartet. | [Dolby Vision verwenden](#hdr-color-mapping-hdr-output-use-dolby-vision) zum Vergleich **Aus**. | Dann läuft die HDR10- oder HLG-Basisschicht. |

<a id="hdr-color-mapping-hdr-output"></a>

## Ausgabe von HDR

**HDR ohne und mit Tone Mapping**

![HDR ohne Umwandlung wirkt blass und grau (links)](images/hdr-washed-out-719x224.webp)

HDR ohne Umwandlung wirkt blass und grau (links). Mit Tone Mapping stimmt das Bild (rechts).

| Ziel | Passender Modus |
| --- | --- |
| HDR dem Bildschirm überlassen | HDR an den Bildschirm weitergeben |
| HDR-Spitzen an die Helligkeit des Bildschirms anpassen | HDR an die Spitzenhelligkeit des Bildschirms anpassen |
| HDR auf einem SDR-Bildschirm ansehen | HDR in SDR umrechnen |

Unter **Strg+J** siehst du den aktiven HDR-Pfad und die gewählte Tone-Mapping-Kurve.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="hdr-color-mapping-hdr-output-hdr-mode"></a>**Modus für HDR** | HDR an das Display weitergeben, an seine Spitze anpassen oder in SDR umrechnen. Das Anpassen senkt nur Spitzlichter über der Display-Spitze ab, für Bildschirme ohne eigenes Tone Mapping. **HDR an den Bildschirm weitergeben** nutzt Windows-HDR, wenn es an ist. Ist es aus, schalten NVIDIA-Grafikkarten den Bildschirm direkt auf HDR. Die Farben stimmen dann nur im Vollbild. |
| <a id="hdr-color-mapping-hdr-output-switch-windows-hdr"></a>**Windows-HDR umschalten** | **Nicht ändern** lässt Windows HDR, wie es ist. Die Einschaltmodi können es bei HDR aktivieren, die Ein-/Ausschaltmodi bei SDR auch abschalten. Vollbildvarianten schalten erst im Vollbild ein. Nach der Wiedergabe gilt wieder der ursprüngliche Zustand. **Im Vollbild einschalten** passt für die meisten am Desktop. Bleibt Windows HDR immer an, nimm **Nicht ändern**. |
| <a id="hdr-color-mapping-hdr-output-hdr-target-peak-0-auto"></a>**Zielspitzenhelligkeit für HDR (0 = automatisch)** | Bis zu dieser Helligkeit bildet der Renderer HDR-Spitzlichter ab. 0 übernimmt die Angabe von Windows. Die Helligkeit des Panels ändert sich nicht. |
| <a id="hdr-color-mapping-hdr-output-clipping-protection"></a><a id="hdr-color-mapping-hdr-output-sdr-target-brightness-nits"></a>**Zielhelligkeit für SDR (Nits)** | Zielleuchtdichte für die Umrechnung von HDR in SDR und das Referenzweiß für SDR bei der Ausgabe von HDR. |
| <a id="hdr-color-mapping-hdr-output-tone-mapping-function"></a>**Funktion für Tone Mapping** | Bestimmt, wie helle Bildteile in den verfügbaren Helligkeitsbereich passen. Die [Auswahlhilfe](#choosing-a-tone-mapping-function) zeigt, wann welche Kurve passt. |
| <a id="hdr-color-mapping-hdr-output-gamut-mapping-function"></a>**Funktion für Gamut Mapping** | Bringt die Quellfarben in den Farbumfang des Bildschirms. Empfohlen ist **Standard (libplacebo)**. Siehe [Welche Gamut-Mapping-Funktion soll ich wählen?](#choosing-a-gamut-mapping-function) |
| <a id="hdr-color-mapping-hdr-output-rtx-video-hdr"></a>**RTX Video HDR** | **Ein** fordert vom NVIDIA-Treiber die Umwandlung von SDR in HDR an. Windows HDR und RTX Video HDR in der NVIDIA-App müssen aktiv sein. **Aus** lässt sie weg. |
| <a id="hdr-color-mapping-hdr-output-use-dolby-vision"></a>**Dolby Vision verwenden** | **Ein** verarbeitet Dolby Vision. **Aus** spielt bei Profil 7 und 8 die kompatible HDR10- oder HLG-Basisschicht ab. Profil 5 nutzt immer Dolby Vision. Mit SVP nutzt jedes neue Bild die Werte des nächsten Originalbilds. Profil 7 läuft dann ohne Erweiterungsschicht (FEL/MEL). |
| <a id="hdr-color-mapping-hdr-output-use-hdr10plus"></a>**HDR10+ verwenden** | **Ein** nutzt die dynamischen HDR10+-Szenenwerte der Datei. **Aus** spielt HDR10+ wie normales HDR10 ab, etwa bei fehlerhaften HDR10+-Daten. Die Spitzenhelligkeitserkennung läuft weiter. |

<a id="choosing-a-tone-mapping-function"></a>

### Welche Tone-Mapping-Funktion soll ich wählen?

**Kurz gesagt:** Lass **Automatisch (Metadaten)** eingestellt. Für HDR auf einem SDR-Bildschirm lohnt sich ein Vergleich mit **BT.2390**, das heller ist. Bei HDR-Durchreichung übernimmt der Bildschirm das Tone Mapping.

**Die Kurven im Vergleich**

![So stark dunkelt jede Funktion ab](images/curves-719x310.webp)

So stark dunkelt jede Funktion ab. Je höher die Kurve, desto heller das Bild. **Clip** (Abschneiden) kappt alles über 203 Nits.

Die Bilder zeigen ein Zimmer und einen Sonnenuntergang. Links steht immer **Spline**, rechts die jeweilige Funktion. Unter **Spline** steht links **Clip** (Abschneiden). Die kleine Grafik zeigt die Form der Kurve. **Automatisch** sieht meist aus wie **Spline**.

| Funktion | Wann sie hilft und was sich ändert |
| --- | --- |
| **Automatisch (Metadaten)** | Erste Wahl. Nutzt meist Spline und schaltet bei passenden HDR10+-Metadaten auf ST 2094-40. Unter **Strg+J → Tone mapping** siehst du die gewählte Kurve. |
| **Spline** | Für eine feste Kurve, auch bei HDR10+. Glättet helle Übergänge. **Kontrast für Spline** wählt zwischen kräftigen Mitteltönen und Zeichnung in den Lichtern. |
| ![Spline im Vergleich](images/tone-spline-719x366.webp) | |
| **BT.2390** | Wenn Wolken oder Reflexe auf deinem HDR-Bildschirm zu hell sind und der Rest schon passt. Senkt helle Spitzen sanft ab. |
| ![BT.2390 im Vergleich](images/tone-bt2390-719x366.webp) | |
| **BT.2446A** | Für HDR→SDR. Behält Details in hellen Flächen, macht Gesichter und dunkle Szenen aber dunkler als Spline. |
| ![BT.2446A im Vergleich](images/tone-bt2446a-719x366.webp) | |
| **Reinhard** | Für eine gleichmäßige Kompression. Glättet helle Spitzen, kann aber auch Mitteltöne dämpfen. |
| ![Reinhard im Vergleich](images/tone-reinhard-719x366.webp) | |
| **Mobius** | Wenn Reinhard zu viel vom Bild verändert. Lässt dunklere Werte bis zum einstellbaren Knickpunkt weitgehend unverändert. |
| ![Mobius im Vergleich](images/tone-mobius-719x366.webp) | |
| **Hable** | Für eine filmische Helligkeitskurve. Die Umbildung kann Gesichter und Schatten sichtbar abdunkeln. |
| ![Hable im Vergleich](images/tone-hable-719x366.webp) | |
| **ST 2094-40 (HDR10+)** | Nutzt die mitgelieferte HDR10+-Kurve und passt sie an die Zielhelligkeit an. Fehlt sie, verwendet libplacebo eine Ersatzkurve. |
| ![ST 2094-40 (HDR10+) im Vergleich](images/tone-st-2094-40-719x366.webp) | |
| **ST 2094-10** | Alternative für einen Szenenvergleich. Bezieht die mittlere Szenenhelligkeit in die Anpassung ein. |
| ![ST 2094-10 im Vergleich](images/tone-st-2094-10-719x366.webp) | |
| **Abschneiden** | Zum Prüfen, was ohne sanfte Kompression verloren geht. Alles oberhalb der Zielgrenze wird gleich hell. |
| ![Abschneiden im Vergleich](images/tone-clip-719x366.webp) | |
| **Gamma** | Ältere Kurve für einen Vergleich. Der Übergang zur Kompression ist abrupter und das Bild kann flacher wirken. |
| ![Gamma im Vergleich](images/tone-gamma-719x366.webp) | |
| **Linear** | Skaliert den gesamten Bereich auf der HDR-Helligkeitsskala PQ. Verändert auch die Mitteltöne, oft deutlich. |
| ![Linear im Vergleich](images/tone-linear-719x366.webp) | |
| **Lineares Licht** | Für kleine Änderungen der Zielspitze. Skaliert die Leuchtdichte proportional. Kann bei HDR→SDR das ganze Bild stark abdunkeln. |
| ![Lineares Licht im Vergleich](images/tone-linear-light-719x366.webp) | |

**Schnelltest:** Halte ein Bild mit einem Gesicht und einem hellen Fenster an. Ändere nur die Kurve. Bleiben Hauttöne natürlich und Details im Fenster sichtbar? [Technische Beschreibung in libplacebo](https://github.com/haasn/libplacebo/blob/29a56f9290bacc3f7c6bd899ac7a64ec4e68c8e2/docs/options.md#tone_mappingfunction)

<a id="choosing-a-gamut-mapping-function"></a>

### Welche Gamut-Mapping-Funktion soll ich wählen?

**Kurz gesagt:** Lass **Standard (libplacebo)** eingestellt, das nutzt Wahrnehmungsorientiert. Gamut Mapping zählt nur, wenn die Quelle mehr Farben hat als der Bildschirm, etwa BT.2020-HDR auf einem normalen Monitor.

Die Bilder zeigen Leuchtschrift und Blumen mit sehr kräftigen Farben. Links steht immer **Perceptual** (Wahrnehmungsorientiert), rechts die jeweilige Funktion. Unter **Wahrnehmungsorientiert** steht links **Clip** (Abschneiden). Achte auf Schrift und Blumen. Gesicht und Wand haben normale Farben und sollten sich kaum ändern.

| Funktion | Wann und was sich ändert |
| --- | --- |
| **Standard (libplacebo)** | Erste Wahl. Nutzt Wahrnehmungsorientiert. |
| **Wahrnehmungsorientiert** | Holt zu gesättigte Farben sanft in den Farbumfang und erhält ihren Eindruck. Farben innerhalb des Umfangs ändern sich kaum. |
| ![Wahrnehmungsorientiert im Vergleich](images/gamut-perceptual-719x224.webp) | |
| **Relativ farbmetrisch** | Lässt alle Farben im Farbumfang exakt und schneidet den Rest ab, mit gleichem Farbton. Genau, aber kräftige Farben können Abstufungen verlieren. |
| ![Relativ farbmetrisch im Vergleich](images/gamut-relative-719x224.webp) | |
| **Softclip** | Wie Wahrnehmungsorientiert, mit weichem Übergang am Rand des Farbumfangs. Einstellbar unter Konstanten für Gamut Mapping. |
| ![Softclip im Vergleich](images/gamut-softclip-719x224.webp) | |
| **Sättigung** | Passt den ganzen Farbumfang der Quelle an den Bildschirm an. Dabei verschieben sich alle Farben, auch Gesichter, und wirken auf einem normalen Monitor blasser. Nicht farbgetreu. |
| ![Sättigung im Vergleich](images/gamut-saturation-719x224.webp) | |
| **Entsättigen** | Bleicht zu gesättigte Farben Richtung Weiß aus. |
| ![Entsättigen im Vergleich](images/gamut-desaturate-719x224.webp) | |
| **Abdunkeln** | Dunkelt das ganze Bild leicht ab, damit helle Farben passen, und schneidet dann ab. |
| ![Abdunkeln im Vergleich](images/gamut-darken-719x224.webp) | |
| **Abschneiden** | Schneidet einfach ab, was nicht passt. Am schnellsten; kräftige Farben können im Farbton kippen. |
| ![Abschneiden im Vergleich](images/gamut-clip-719x224.webp) | |
| **Absolut farbmetrisch** | Wie Relativ farbmetrisch, aber ohne Anpassung des Weißpunkts. Weiß kann einen Farbstich bekommen. Nur zum Vergleich. |
| ![Absolut farbmetrisch im Vergleich](images/gamut-absolute-719x224.webp) | |
| **Farben außerhalb des Farbumfangs hervorheben** | Diagnose: markiert die Pixel, die außerhalb des Farbumfangs liegen. |
| ![Farben außerhalb des Farbumfangs hervorheben im Vergleich](images/gamut-highlight-719x224.webp) | |
| **Linear** | Senkt die Sättigung des ganzen Bildes gleichmäßig, bis alles passt. |
| ![Linear im Vergleich](images/gamut-linear-719x224.webp) | |

<a id="hdr-color-mapping-hdr-peak-detection"></a>

## Erkennung der Spitzenhelligkeit für HDR

Die Erkennung misst, wie hell das aktuelle Bild wirklich ist, und nutzt das für das Tone Mapping. Viele HDR10-Dateien haben nur einen festen Wert für den ganzen Film, oft zu hoch. Mit der Messung behalten dunkle Szenen ihre Helligkeit. Sie werden nicht für Spitzen abgedunkelt, die nie vorkommen.

**Wann sie läuft:** nur, wenn die Helligkeit angepasst werden muss. Das gilt für HDR auf einem SDR-Bildschirm (**HDR in SDR umrechnen**). Es gilt auch für HDR-Bildschirme mit geringerer Spitzenhelligkeit (**HDR an die Spitzenhelligkeit des Bildschirms anpassen**).

**Wann sie nicht läuft:**

- **HDR an den Bildschirm weitergeben.** Der Bildschirm übernimmt das Tone Mapping.
- **Dolby Vision mit Helligkeitswerten pro Szene.** Die Werte im Stream haben Vorrang.
- **SDR-Video.** Es gibt nichts zu messen.
- **Spitzenhelligkeitserkennung aktivieren** steht auf **Aus**. Dann gelten nur die Metadaten der Datei.

**HDR10+:** Der Renderer bevorzugt die Szenenwerte aus der Datei. Ist [HDR10+ verwenden](DE-HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-use-hdr10plus) aus, gilt stattdessen die Messung.

**Strg+J** zeigt den benutzten Wert in der Zeile **Peak**. Das ist die Szenenhelligkeit aus Dolby Vision oder HDR10+, sonst der gemessene Wert.

Glättung und Szenenschwellen bestimmen, wie schnell die gemessene Spitzenhelligkeit auf Änderungen reagiert. Die Standardwerte passen für die meisten Filme.

**Spitzenhelligkeitserkennung aktivieren**

![Spitzenhelligkeitserkennung aktivieren: eine dunkle Szene aus einer Datei, die 4000 Nits angibt](images/peak-detection-719x210.webp)

Eine dunkle Szene aus einer Datei, die 4000 Nits angibt. Bei **Off** (Aus) wird sie unnötig dunkel.

**Übersteuerung anzeigen**

![Übersteuerung anzeigen mit der Funktion Abschneiden: Bei On (Ein) markieren Blau und Violett die Stellen, an denen Details verloren gehen](images/show-clipping-719x210.webp)

**Übersteuerung anzeigen** mit der Funktion **Abschneiden**: Bei **On** (Ein) markieren Blau und Violett die Stellen, an denen Details verloren gehen.

**Glättungszeitraum**

![Beispiel für den Glättungszeitraum ohne Szenenerkennung: Bei 0 springt der Wert sofort, bei 20 und 60 folgt er immer langsamer](images/peak-smoothing-719x250.webp)

Beispiel für den **Glättungszeitraum** ohne Szenenerkennung. Bei 0 springt der Wert sofort, bei 20 und 60 folgt er immer langsamer.

**Perzentil**

![Perzentil 100, 99 und 95: Niedriger ignoriert die hellsten Stellen, dadurch wird der Rest heller](images/peak-percentile-722x157.webp)

**Perzentil** 100, 99 und 95: Niedriger ignoriert die hellsten Stellen, dadurch wird der Rest heller.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="hdr-color-mapping-hdr-peak-detection-enable-peak-detection"></a>**Spitzenhelligkeitserkennung aktivieren** | **Ein** misst die Szenenhelligkeit für das Tone Mapping. **Aus** misst nicht und nutzt die vorhandenen Metadaten. |
| <a id="hdr-color-mapping-hdr-peak-detection-allow-delayed-peak-detection"></a>**Verzögerte Spitzenhelligkeitserkennung zulassen** | **Ein** lässt die Messung ein Bild später einfließen. Das kann GPU-Wartezeit sparen, nutzt nach einem harten Schnitt aber kurz die alte Helligkeit. **Aus** misst das aktuelle Bild. |
| <a id="hdr-color-mapping-hdr-peak-detection-show-clipping"></a><a id="hdr-color-mapping-hdr-output-show-clipping"></a>**Übersteuerung anzeigen** | **Ein** markiert zur Diagnose Pixel außerhalb des Helligkeits- oder Farbbereichs. **Aus** zeigt das normale Bild. |
| <a id="hdr-color-mapping-hdr-peak-detection-smoothing-period"></a>**Glättungszeitraum** | Glättet die gemessene Spitzenhelligkeit über die Zeit. Höher passt sich langsamer an. |
| <a id="hdr-color-mapping-hdr-peak-detection-scene-threshold-low"></a>**Untere Szenenwechselschwelle** | Ab diesem Helligkeitssprung reagiert die Messung schneller. Niedriger reagiert schon auf kleinere Änderungen, höher glättet mehr. |
| <a id="hdr-color-mapping-hdr-peak-detection-scene-threshold-high"></a>**Obere Szenenwechselschwelle** | Ab diesem Helligkeitssprung setzt die Glättung ganz aus. Niedriger übernimmt die neue Helligkeit schon bei kleineren Szenensprüngen sofort. |
| <a id="hdr-color-mapping-hdr-peak-detection-percentile"></a>**Perzentil** | Bei 100 zählt die hellste gemessene Stelle. Kleinere Werte geben winzigen Lichtpunkten weniger Einfluss, etwa einer Straßenlaterne in einer Nachtszene. |
| <a id="hdr-color-mapping-hdr-peak-detection-black-cutoff"></a>**Schwarzuntergrenze** | Lässt sehr dunkle Pixel bei der Messung der Spitzenhelligkeit weg. |

<a id="hdr-color-mapping-tone-mapping-knee"></a>

## Knickpunkt des Tone Mappings

Am Knickpunkt ändert die Kurve ihren Verlauf. Bei Spline und den adaptiven ST-2094-Kurven kann er von Szene zu Szene wandern. Fehlen vor allem helle Details, vergleiche zuerst die [Tone-Mapping-Funktionen](#choosing-a-tone-mapping-function).

**Knickpunktanpassung**

![Knickpunktanpassung mit Spline: Höher macht hier die mittleren Töne dunkler](images/curve-knee-adaptation-719x310.webp)

**Knickpunktanpassung** mit Spline: Höher macht hier die mittleren Töne dunkler.

**Minimaler Knickpunkt**

![Minimaler Knickpunkt in einer sehr dunklen Szene mit Spline: Höher macht hier die mittleren Töne heller](images/curve-knee-minimum-719x310.webp)

**Minimaler Knickpunkt** in einer sehr dunklen Szene mit Spline: Höher macht hier die mittleren Töne heller.

**Standardknickpunkt**

![Standardknickpunkt mit Spline: Er verschiebt die Stelle, an der die Kurve abknickt](images/curve-knee-default-719x310.webp)

**Standardknickpunkt** mit Spline: Er verschiebt die Stelle, an der die Kurve abknickt.

**Knickpunktversatz für BT.2390**

![Knickpunktversatz für BT.2390: Höher beginnt früher mit der Kompression, das Bild wird dunkler](images/curve-knee-offset-719x310.webp)

Höher beginnt früher mit der Kompression, das Bild wird dunkler.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-adaptation"></a>**Knickpunktanpassung** | Höher passt die Helligkeit um den Knickpunkt stärker an den Zielbereich an, niedriger bleibt näher an der Quelle. Vergleiche mit Spline ein Gesicht in einer dunklen und einer hellen Szene. |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-minimum"></a>**Minimaler Knickpunkt** | Untergrenze für den Knickpunkt. Höher verhindert, dass er in dunklen Szenen sehr weit in die Schatten rutscht. |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-maximum"></a>**Maximaler Knickpunkt** | Obergrenze für den Knickpunkt. Niedriger verhindert, dass er in hellen Szenen sehr weit in die Lichter rutscht. |
| <a id="hdr-color-mapping-tone-mapping-knee-knee-default"></a>**Standardknickpunkt** | Lage des Knickpunkts, wenn die mittlere Szenenhelligkeit fehlt. Höher verschiebt ihn zu helleren Bildteilen. |
| <a id="hdr-color-mapping-tone-mapping-knee-bt-2390-knee-offset"></a>**Knickpunktversatz für BT.2390** | Nur bei BT.2390. Höher beginnt die Kompression bei niedrigeren Helligkeiten. Niedriger lässt mehr mittlere und helle Töne nah am Original. |

<a id="hdr-color-mapping-tone-mapping-constants"></a>

## Konstanten für Tone Mapping

**Kontrast für Reinhard**

![Kontrast für Reinhard mit 0,1, 0,5 und 0,9: höher ist heller](images/reinhard-contrast-719x147.webp)

**Kontrast für Reinhard** mit 0,1, 0,5 und 0,9: höher ist heller.

**Lineare Belichtung**

![Lineare Belichtung mit 0,5, 1 und 2: höher ist heller](images/linear-exposure-719x147.webp)

**Lineare Belichtung** mit 0,5, 1 und 2: höher ist heller.

**Kontrast für Spline**

![Kontrast für Spline: Höher macht die Kurve in der Mitte steiler und die Lichter heller](images/curve-spline-contrast-719x310.webp)

Höher macht die Kurve in der Mitte steiler und die Lichter heller.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="hdr-color-mapping-tone-mapping-constants-spline-slope-tuning"></a>**Steigungsanpassung für Spline** | Wie stark der Unterschied zwischen Quell- und Zielspitze den Kontrast um den Knickpunkt beeinflusst. Die Wirkung hängt von Bild und Zielhelligkeit ab. |
| <a id="hdr-color-mapping-tone-mapping-constants-spline-slope-offset"></a>**Steigungsversatz für Spline** | Grundwert der Spline-Steigung. Ändert den Kontrast um den Knickpunkt auch dann, wenn Quell- und Zielspitze nah beieinanderliegen. |
| <a id="hdr-color-mapping-tone-mapping-constants-spline-contrast"></a>**Kontrast für Spline** | Höher gibt kontrastreichere Mitteltöne, niedriger mehr Abstufungen in Lichtern und Tiefen. Wirkt auch, wenn Automatisch Spline auswählt. |
| <a id="hdr-color-mapping-tone-mapping-constants-reinhard-contrast"></a>**Kontrast für Reinhard** | Nur bei Reinhard. Höher hellt mittlere Werte relativ zur Zielspitze auf, niedriger hält sie dunkler. |
| <a id="hdr-color-mapping-tone-mapping-constants-mobius-gamma-knee"></a>**Knickpunkt für Mobius / Gamma** | Nur bei Mobius und Gamma. Höher beginnt die Kompression erst bei helleren Bildteilen, niedriger schon bei mehr mittleren Tönen. |
| <a id="hdr-color-mapping-tone-mapping-constants-linear-exposure"></a>**Lineare Belichtung** | Helligkeit bei Linear und Lineares Licht. Höher hellt auf, niedriger dunkelt ab, 1 ändert nichts. |

<a id="hdr-color-mapping-contrast-recovery"></a>

## Kontrastwiederherstellung

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="hdr-color-mapping-contrast-recovery-contrast-recovery"></a>**Kontrastwiederherstellung** | Stellt lokalen Kontrast wieder her, der beim Tone Mapping verloren geht. 0 schaltet das aus. |
| <a id="hdr-color-mapping-contrast-recovery-contrast-smoothness"></a>**Kontrastglättung** | Räumlicher Maßstab der Kontrastwiederherstellung. Wirkt nur, wenn sie über 0 liegt. |

<a id="hdr-color-mapping-expansion-metadata"></a>

## Erweiterung und Metadaten

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="hdr-color-mapping-expansion-metadata-inverse-tone-mapping"></a>**Inverses Tone Mapping** | **Ein** lässt geeignete Kurven den Helligkeitsumfang erweitern, wenn der Ausgabebereich größer ist. **Aus** erweitert nicht. |
| <a id="hdr-color-mapping-expansion-metadata-gamut-expansion"></a>**Farbumfangserweiterung** | **Ein** lässt eine geeignete Methode die Farben in einen größeren Farbumfang strecken. **Aus** streckt nicht. |
| <a id="hdr-color-mapping-expansion-metadata-tone-mapping-metadata"></a>**Metadaten für Tone Mapping** | Standard wählt die Metadaten für Dolby Vision und HDR10+ automatisch. Eine eigene Auswahl überschreibt das. |

<a id="hdr-color-mapping-gamut-mapping-constants"></a>

## Konstanten für Gamut Mapping

**Wahrnehmungsbezogener Schonbereich**

![Bei 1 bleiben die Farben kräftiger, feine Details wie die Linien in den Blüten sieht man aber schlechter](images/perceptual-deadzone-719x224.webp)

Bei 1 bleiben die Farben kräftiger, feine Details wie die Linien in den Blüten sieht man aber schlechter.

**Stärke der Wahrnehmungsanpassung**

![Bei 1 bleiben feine Details sichtbar, die Farben werden aber schwächer](images/perceptual-strength-719x224.webp)

Bei 1 bleiben feine Details sichtbar, die Farben werden aber schwächer.

**Farbmetrisches Gamma**

![Bei 4 sind kräftige Farben heller, feine Details sieht man aber schlechter](images/colorimetric-gamma-719x224.webp)

Bei 4 sind kräftige Farben heller, feine Details sieht man aber schlechter.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="hdr-color-mapping-gamut-mapping-constants-perceptual-deadzone"></a>**Wahrnehmungsbezogener Schonbereich** | Schützt Farben, die schon im Zielfarbumfang liegen, vor der wahrnehmungsorientierten Anpassung. |
| <a id="hdr-color-mapping-gamut-mapping-constants-perceptual-strength"></a>**Stärke der Wahrnehmungsanpassung** | Gewichtet die wahrnehmungsorientierte Farbumfangskompression gegenüber der farbmetrischen Zuordnung. |
| <a id="hdr-color-mapping-gamut-mapping-constants-colorimetric-gamma"></a>**Farbmetrisches Gamma** | Gamma für die farbmetrische Begrenzung. Wirkt auf Relativ und verwandte Umrechnungsverfahren. |
| <a id="hdr-color-mapping-gamut-mapping-constants-softclip-knee"></a>**Knickpunkt für Softclip** | Sättigungsschwelle, ab der die weiche Begrenzung beginnt. |
| <a id="hdr-color-mapping-gamut-mapping-constants-softclip-desaturation"></a>**Entsättigung für Softclip** | Entsättigung nahe der Farbumfangsgrenze bei Verwendung von Softclip. |

<a id="hdr-color-mapping-mapping-lut-quality"></a>

## Qualität der LUTs für die Farbumrechnung

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="hdr-color-mapping-mapping-lut-quality-gamut-lut-intensity-size"></a>**LUT für den Farbumfang: Auflösung der Intensitätsachse** | Auflösung der Farbumfang-LUT auf der Intensitätsachse. 0 nutzt die Vorgabe der Bibliothek. |
| <a id="hdr-color-mapping-mapping-lut-quality-gamut-lut-chroma-size"></a>**LUT für den Farbumfang: Auflösung der Chromaachse** | Auflösung der Farbumfang-LUT auf der Chromaachse. 0 nutzt die Vorgabe der Bibliothek. |
| <a id="hdr-color-mapping-mapping-lut-quality-gamut-lut-hue-size"></a>**LUT für den Farbumfang: Auflösung der Farbtonachse** | Auflösung der Farbumfang-LUT auf der Farbtonachse. 0 nutzt die Vorgabe der Bibliothek. |
| <a id="hdr-color-mapping-mapping-lut-quality-tricubic-gamut-interpolation"></a>**Trikubische Interpolation des Farbumfangs** | **Ein** berechnet Farbwerte zwischen den LUT-Einträgen genauer. Das kann Farbübergänge glätten, kostet aber GPU-Zeit. **Aus** rechnet einfacher. |
| <a id="hdr-color-mapping-mapping-lut-quality-tone-mapping-lut-size"></a>**Größe der LUT für Tone Mapping** | Auflösung der LUT für die Tonwertkurve. 0 nutzt die Vorgabe der Bibliothek. |

<a id="hdr-color-mapping-mapping-visualization"></a>

## Visualisierung der Farbumrechnung

Diese Anzeigen helfen, die Zuordnung zu prüfen. Schalte sie für normale Wiedergabe aus.

**LUT für die Farbumrechnung visualisieren**

![LUT für die Farbumrechnung visualisieren legt diese Grafik über das Video](images/mapping-graphic-720x405.webp)

**LUT für die Farbumrechnung visualisieren** legt diese Grafik über das Video. Die gebogene Linie zeigt die Helligkeitskurve, die farbige Form den Farbumfang.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="hdr-color-mapping-mapping-visualization-force-tone-mapping-lut"></a>**LUT für Tone Mapping erzwingen** | **Ein** nutzt auch für einfache Helligkeitskurven eine Wertetabelle (LUT). **Aus** rechnet sie direkt, wo es geht. Dient dem Vergleich der Rechenwege. |
| <a id="hdr-color-mapping-mapping-visualization-visualize-mapping-lut"></a>**LUT für die Farbumrechnung visualisieren** | **Ein** legt eine Grafik zur Helligkeits- und Farbzuordnung über das Video. **Aus** blendet sie aus. |
| <a id="hdr-color-mapping-mapping-visualization-visualization-left"></a>**Visualisierung: Links** | Linker Rand der Visualisierung in normalisierten Ausgabekoordinaten (0 bis 1). |
| <a id="hdr-color-mapping-mapping-visualization-visualization-top"></a>**Visualisierung: Oben** | Oberer Rand der Visualisierung in normalisierten Ausgabekoordinaten (0 bis 1). |
| <a id="hdr-color-mapping-mapping-visualization-visualization-right"></a>**Visualisierung: Rechts** | Rechter Rand der Visualisierung in normalisierten Ausgabekoordinaten (0 bis 1). |
| <a id="hdr-color-mapping-mapping-visualization-visualization-bottom"></a>**Visualisierung: Unten** | Unterer Rand der Visualisierung in normalisierten Ausgabekoordinaten (0 bis 1). |
| <a id="hdr-color-mapping-mapping-visualization-visualization-hue-radians"></a>**Visualisierung: Farbton (Radiant)** | Farbtonschnitt der Farbumfangsvisualisierung von -pi bis pi. |
| <a id="hdr-color-mapping-mapping-visualization-visualization-rotation-radians"></a>**Visualisierung: Drehung (Radiant)** | Winkel der Farbumfangsvisualisierung von 0 bis pi/2. |

<a id="hdr-color-mapping-shadows"></a>

## Tiefen

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="hdr-color-mapping-shadows-exposure"></a>**Belichtung** | Ändert die Helligkeit dieses Tonwertbereichs in Blendenstufen. Positiv hellt auf, negativ dunkelt ab. |
| <a id="hdr-color-mapping-shadows-contrast"></a>**Kontrast** | Ändert den Kontrast dieses Tonwertbereichs. 0 ist neutral. |
| <a id="hdr-color-mapping-shadows-saturation"></a>**Sättigung** | Ändert die Farbintensität dieses Tonwertbereichs. 0 ist neutral. |

<a id="hdr-color-mapping-midtones"></a>

## Mitteltöne

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="hdr-color-mapping-midtones-exposure"></a>**Belichtung** | Ändert die Helligkeit dieses Tonwertbereichs in Blendenstufen. Positiv hellt auf, negativ dunkelt ab. |
| <a id="hdr-color-mapping-midtones-contrast"></a>**Kontrast** | Ändert den Kontrast dieses Tonwertbereichs. 0 ist neutral. |
| <a id="hdr-color-mapping-midtones-saturation"></a>**Sättigung** | Ändert die Farbintensität dieses Tonwertbereichs. 0 ist neutral. |

<a id="hdr-color-mapping-highlights"></a>

## Lichter

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="hdr-color-mapping-highlights-exposure"></a>**Belichtung** | Ändert die Helligkeit dieses Tonwertbereichs in Blendenstufen. Positiv hellt auf, negativ dunkelt ab. |
| <a id="hdr-color-mapping-highlights-contrast"></a>**Kontrast** | Ändert den Kontrast dieses Tonwertbereichs. 0 ist neutral. |
| <a id="hdr-color-mapping-highlights-saturation"></a>**Sättigung** | Ändert die Farbintensität dieses Tonwertbereichs. 0 ist neutral. |

<a id="hdr-color-mapping-tone-controls"></a>

## Tonwertkorrektur

Die Regler für [Schatten](#hdr-color-mapping-shadows), [Mitteltöne](#hdr-color-mapping-midtones) und [Lichter](#hdr-color-mapping-highlights) beeinflussen jeweils einen Teil des Helligkeitsbereichs.

**Tiefen, Mitteltöne und Lichter**

![Belichtung jeweils nur in einem Bereich geändert: Tiefen (Shadows) ändern Hügel und Wasser, Mitteltöne (Midtones) den Himmel, Lichter (Highlights) Wolken und Sonne](images/tone-controls-719x427.webp)

Belichtung jeweils nur in einem Bereich geändert. Tiefen (Shadows) ändern Hügel und Wasser, Mitteltöne (Midtones) den Himmel. Lichter (Highlights) ändern Wolken und Sonne.

**Welcher Regler für welche Helligkeit?**

![Welche Helligkeit zu welchem Regler gehört: Tiefen (Shadows), Mitteltöne (Midtones), Lichter (Highlights)](images/tone-ranges-719x250.webp)

Welche Helligkeit zu welchem Regler gehört: Tiefen (Shadows), Mitteltöne (Midtones), Lichter (Highlights). Die Bereiche gehen ineinander über.

---

[← Farbmanagement](DE-Color-Management.md) · [Shader →](DE-Shaders.md)
