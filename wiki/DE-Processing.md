[English](Processing.md) · **Deutsch** · [中文](ZH-Processing.md) · [Русский](RU-Processing.md)

[Startseite](DE-Home.md) · [Menü bedienen](DE-Using-the-menu.md) · [Quellen](DE-Sources.md)

**Menüpfad** Verarbeitung. Für den Bildausschnitt siehe [Schwarze Balken und Zoom](DE-Black-Bars-and-Zoom.md).

**Auf dieser Seite**

- [Typische Situationen](#processing-examples)
- [Debanding](#processing-debanding)
- [Adaptives Nachschärfen](#processing-adaptive-sharpen)
- [Deinterlacing](#processing-deinterlacing)
- [Dithering](#processing-dithering)

<a id="processing-examples"></a>

## Typische Situationen

Beispiele aus dem Alltag. Ändere jeweils nur eine Einstellung und vergleiche dieselbe Szene.

| Situation | Einstellung | Worauf achten? |
| --- | --- | --- |
| Im blauen Himmel oder beim Sonnenuntergang siehst du Ringe statt eines weichen Verlaufs. | [Debanding](#processing-debanding-debanding) **Ein**, Standardwerte lassen. | Bleiben Haut, Haare und Filmkorn erhalten? |
| Bei Streaming-Dateien sind dunkle Szenen fleckig und stufig. | Debanding **Ein**, [Durchläufe](#processing-debanding-iterations) um 1 erhöhen. | Zu viel lässt dunkle Flächen glatt wie Wachs wirken. |
| Alte DVD oder TV-Aufnahme: Bei Bewegung zeigen Kanten Zacken wie ein Kamm. | Deinterlacing [Algorithmus](#processing-deinterlacing-algorithm) **Bwdif**. | Laufschrift und Bewegungen sollen glatt aussehen. |
| Nach dem Deinterlacing zittern Bewegungen vor und zurück. | [Halbbildreihenfolge](#processing-deinterlacing-field-order) auf die andere Reihenfolge stellen. | Nur ändern, wenn **Automatisch** sichtbar falsch liegt. |
| Das Bild wirkt auf dem großen Fernseher etwas weich. | [Kanten und Details verstärken](#processing-adaptive-sharpen-enhance-edges-and-details) **Ein**, [Stärke](#processing-adaptive-sharpen-strength) etwa 0,3. | Helle Säume um Schrift oder mehr Rauschen bedeuten: zu viel. |
| Ein körniger alter Film rauscht nach dem Schärfen stärker. | Stärke senken oder Schärfen **Aus**. | Filmkorn ist gewollt und soll nicht hervortreten. |
| Du willst Fehlerdiffusion wie bei madVR. | Dithering-[Algorithmus](#processing-dithering-algorithm) **Fehlerdiffusion: Floyd-Steinberg**. | Renderzeit mit Strg+J prüfen. Die meisten sehen keinen Unterschied zu blauem Rauschen. |
| In dunklen Flächen flimmert ein feines Muster. | [Dithermuster bei jedem Bild ändern](#processing-dithering-change-dither-for-every-frame) **Aus**. | Das Muster steht dann still. |

<a id="processing-debanding"></a>

## Debanding

Bei sichtbaren Stufen im Himmel hilft Debanding. [Dithering](#processing-dithering) hilft bei Stufen durch die Ausgabe.

**Debanding**

![Dunkler Abendhimmel, hier aufgehellt, damit man die Stufen sieht](images/debanding-719x224.webp)

Dunkler Abendhimmel, hier aufgehellt, damit man die Stufen sieht. Bei **On** (Ein) verschwinden sie.

**Durchläufe**

![Bei 1 bleiben Stufen, bei 2 sind sie schwach, bei 4 sind sie weg](images/deband-iterations-719x144.webp)

Bei 1 bleiben Stufen, bei 2 sind sie schwach, bei 4 sind sie weg. Kontrast hier verstärkt.

**Schwellenwert**

![Bei 1 bleiben Stufen, bei 6 sind sie weicher, bei 12 sind sie weg](images/deband-threshold-719x144.webp)

Bei 1 bleiben Stufen, bei 6 sind sie weicher, bei 12 sind sie weg. Kontrast hier verstärkt.

**Radius**

![2 ändert kaum etwas, 16 macht diese breiten Stufen weicher, 32 entfernt sie](images/deband-radius-719x144.webp)

2 ändert kaum etwas, 16 macht diese breiten Stufen weicher, 32 entfernt sie. Kontrast hier verstärkt.

**Körnung**

![0 ist glatt, 16 fügt feines Rauschen hinzu, 40 deutlich sichtbares](images/deband-grain-719x144.webp)

0 ist glatt, 16 fügt feines Rauschen hinzu, 40 deutlich sichtbares. Hier vergrößert und aufgehellt.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="processing-debanding-debanding"></a>**Debanding** | **Ein** glättet sichtbare Stufen in Verläufen, etwa im Himmel. Zu hohe Stärke kann Texturen verwischen. **Aus** überspringt das. |
| <a id="processing-debanding-iterations"></a>**Durchläufe** | Mehr Durchläufe entfernen stärkere Farbabstufungen, können aber Details verlieren lassen. |
| <a id="processing-debanding-threshold"></a>**Schwellenwert** | Höher glättet auch deutlichere Stufen. Zu hoch kann gewollte Farbgrenzen oder feine Texturen verwischen. |
| <a id="processing-debanding-radius"></a>**Radius** | Höher bezieht weiter entfernte Bildpunkte ein. Das hilft bei breiten Stufen, kann aber feine Strukturen glätten. |
| <a id="processing-debanding-grain"></a>**Körnung** | Fügt nach der Glättung leichtes Rauschen hinzu, das verbliebene Stufen kaschiert. Je höher, desto sichtbarer die Körnung. |

<a id="processing-adaptive-sharpen"></a>

## Adaptives Nachschärfen

![Nahaufnahme eines leicht weichen Bildes](images/sharpening-719x308.webp)

Nahaufnahme eines leicht weichen Bildes. **On** (Ein) hier mit Stärke 1.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="processing-adaptive-sharpen-enhance-edges-and-details"></a>**Kanten und Details verstärken** | **Ein** macht Konturen und Details deutlicher. Zu hohe Stärke kann Rauschen und Säume betonen. **Aus** überspringt das. |
| <a id="processing-adaptive-sharpen-strength"></a>**Stärke** | Stärke des adaptiven Nachschärfens. 0 deaktiviert den Schärfungseffekt. |

<a id="processing-deinterlacing"></a>

## Deinterlacing

**Algorithmus**

![Schrift und feine Zweige während eines Kameraschwenks](images/deinterlacing-719x268.webp)

Schrift und feine Zweige während eines Kameraschwenks. Bei **Off** (Aus) siehst du Kanten wie bei einem Kamm. **Bwdif** hält die feinen Zweige ganz, bei **Yadif** bekommen sie Lücken.

**Halbbildreihenfolge**

![Schema: Ein Ball läuft nach rechts](images/field-order-719x163.webp)

Schema: Ein Ball läuft nach rechts. Bei falscher **Halbbildreihenfolge** springt er immer wieder zurück.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="processing-deinterlacing-algorithm"></a>**Algorithmus** | Bwdif und Yadif bauen aus Halbbildern vollständige Bilder. Probier Bwdif zuerst, wenn bei alten TV-Aufnahmen Kammkanten auftreten. Aus lässt die Halbbilder unverarbeitet. |
| <a id="processing-deinterlacing-field-order"></a>**Halbbildreihenfolge** | Welches Halbbild zuerst kommt. Empfohlen ist **Automatisch (Quellkennzeichnungen)**: Es liest die Kennzeichnung der Quelle und prüft sie am Bild. Strg+J zeigt **(detected)**, wenn das Bild entschieden hat. **Oberes Halbbild zuerst** und **Unteres Halbbild zuerst** erzwingen eine Reihenfolge. Nur nötig, wenn Bewegungen mit Automatisch weiter vor und zurück springen. |

<a id="processing-dithering"></a>

## Dithering

Dithering versteckt die Rundungsstufen der Ausgabe mit feinem Rauschen. Es ändert nur die letzte Ausgabestufe (1/255 bei 8 Bit), der Effekt ist also klein. Sichtbar ist er vor allem in glatten, dunklen Verläufen wie einem Nachthimmel.

![Dunkler Nachthimmel, hier stark aufgehellt, damit man die Stufen sieht](images/dithering-719x184.webp)

Dunkler Nachthimmel, hier stark aufgehellt, damit man die Stufen sieht. Mit **Blue Noise** (Blaues Rauschen) verschwinden sie.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="processing-dithering-algorithm"></a>**Algorithmus** | Bestimmt, wie Rundungsstufen versteckt werden. Empfohlen ist **Blaues Rauschen**. Siehe [Welches Dithering soll ich wählen?](#choosing-dithering) |
| <a id="processing-dithering-change-dither-for-every-frame"></a>**Dithermuster bei jedem Bild ändern** | **Ein** wechselt das Muster bei jedem Bild. Das kaschiert ein festes Raster, kann aber flimmern. **Aus** lässt das Muster fest. Verfügbar bei blauem Rauschen, geordnetem und zufälligem Dithering. |

<a id="choosing-dithering"></a>

### Welches Dithering soll ich wählen?

**Kurz gesagt:** Nimm **Blaues Rauschen**. Fehlerdiffusion ist Geschmackssache. Wenn du sie willst, nimm **Floyd-Steinberg**.

**Off, Blue Noise, Ordered und Random**

![Ein Abendhimmel mit nur 4 Bit, damit man die Wirkung gut sieht](images/dither-patterns-719x455.webp)

Ein Abendhimmel mit nur 4 Bit, damit man die Wirkung gut sieht. Bei **Off** (Aus) zerfällt der Himmel in Flecken. **Blue Noise** (Blaues Rauschen) macht ihn wieder glatt, **Ordered** (Geordnet) zeigt ein feines Raster, **Random** (Zufällig) ist körnig. Bei 8 oder 10 Bit ist der Unterschied viel kleiner.

**Fehlerdiffusion**

![Derselbe Himmel mit 4 Bit, zum Vergleich Blue Noise (Blaues Rauschen)](images/error-diffusion-719x455.webp)

Derselbe Himmel mit 4 Bit, zum Vergleich **Blue Noise** (Blaues Rauschen). Alle sind glatt und sehen sich sehr ähnlich. **Atkinson** zeigt einen schwachen Ring um die Sonne, **Simple** feine schräge Linien. Die übrigen Verfahren unterscheiden sich davon kaum, du musst also nicht alle ausprobieren.

| Algorithmus | Wann und was sich ändert |
| --- | --- |
| **Blaues Rauschen (empfohlen)** | Erste Wahl. Sehr feines, gleichmäßiges Rauschen, das das Auge kaum bemerkt. Wenig GPU-Last. |
| **Geordnetes Dithering** | Am günstigsten. Ein regelmäßiges Muster, das in Verläufen als feines Raster sichtbar sein kann. |
| **Zufälliges Dithering** | Weißes Rauschen. Gröber und sichtbarer als blaues Rauschen. Nur zum Vergleich. |
| **Aus** | Kein Dithering. Verläufe können Stufen zeigen, besonders bei 8 Bit. Nur zum Testen. |
| **Fehlerdiffusion: Floyd-Steinberg** | Die übliche Fehlerdiffusion. Jeder Rundungsfehler wird an die Nachbarpixel weitergegeben. Manche finden das Bild etwas knackiger als mit blauem Rauschen. Kostet etwas mehr. |
| **Fehlerdiffusion: Sierra Lite** | Fast wie Floyd-Steinberg und etwas günstiger. Gut für schwache GPUs. |
| **Fehlerdiffusion: Sierra 3, Jarvis-Judice-Ninke, Stucki** | Große Filterkerne. Etwas glatter, mit weniger wurmartigen Mustern in Verläufen. Etwa fünfmal so teuer wie Floyd-Steinberg. |
| **Fehlerdiffusion: Sierra 2, Burkes** | Zwischen Floyd-Steinberg und den großen Filterkernen. Kein klarer Vorteil. |
| **Fehlerdiffusion: Simple, False Floyd-Steinberg** | Die günstigste Fehlerdiffusion, mit gröberen, sichtbareren Mustern. Nicht empfohlen. |
| **Fehlerdiffusion: Atkinson** | Gibt nur 75 % des Fehlers weiter. Das verändert den Kontrast in Schatten und Lichtern leicht. Für Grafiken gedacht, nicht für Video. |

**Schnelltest:** Halte bei einem dunklen Himmel oder einer Abblende an. Geh nah an den Bildschirm und wechsle zwischen blauem Rauschen und Floyd-Steinberg. Aus normalem Abstand sehen die meisten keinen Unterschied.

---

[← Allgemein](DE-General.md) · [Schwarze Balken / Zoom →](DE-Black-Bars-and-Zoom.md)
