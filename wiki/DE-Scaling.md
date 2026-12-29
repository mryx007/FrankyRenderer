[English](Scaling.md) · **Deutsch** · [中文](ZH-Scaling.md) · [Русский](RU-Scaling.md)

[Startseite](DE-Home.md) · [Menü bedienen](DE-Using-the-menu.md) · [Quellen](DE-Sources.md)

Filter für Bildgröße, Farbkanten und Bewegung.

**Auf dieser Seite**

- [Was nehme ich wann?](#scaling-filters)
- [RTX Video Super Resolution](#scaling-rtx-video-super-resolution)
- [Image Upscaler (Bild wird größer)](#scaling-filters-image-upscaler)
- [Image Downscaler (Bild wird kleiner)](#scaling-filters-image-downscaler)
- [Downscale in Linear Light (In linearem Licht verkleinern)](#scaling-filters-downscale-in-linear-light)
- [Plane Upscaler (Farbe vergrößern)](#scaling-filters-plane-upscaler-chroma-alpha)
- [Plane Downscaler (Farbe verkleinern)](#scaling-filters-plane-downscaler-chroma-alpha)
- [Global Anti-Ringing (Globale Unterdrückung von Ringing)](#scaling-filters-global-anti-ringing)
- [Enable Smooth Motion (Smooth Motion aktivieren)](#scaling-filters-enable-smooth-motion)
- [Frame Mixer (Bewegung)](#scaling-filters-frame-mixer)
- [Present in Advance (Bilder im Voraus ausgeben)](#scaling-filters-present-in-advance)
- [Oversample Threshold (Schwellenwert für Oversampling)](#scaling-filters-oversample-threshold)
- [Skip Downscale Anti-Aliasing (Kantenglättung beim Herunterskalieren überspringen)](#scaling-filters-skip-downscale-anti-aliasing)
- [Preserve Frame Mixer Cache (Zwischenspeicher des Bildmischers beibehalten)](#scaling-filters-preserve-frame-mixer-cache)
- [Custom Filters (eigene Filter, für Fortgeschrittene)](#custom-filters)

---

<a id="choosing-a-filter"></a>
<a id="filter-for-each-field"></a>
<a id="scaling-filters"></a>

## Was nehme ich wann?

| Du schaust | Was passiert | Nimm das |
| --- | --- | --- |
| Einen 1080p-Film auf einem 4K-Fernseher | Das Bild wird größer: [Image Upscaler](#scaling-filters-image-upscaler) | **ewa_lanczos** |
| Einen 4K-Film auf einem 1080p-Monitor | Das Bild wird kleiner: [Image Downscaler](#scaling-filters-image-downscaler) | **mitchell** |
| Fast jeden Film | Die Farbe wird vergrößert: [Plane Upscaler](#scaling-filters-plane-upscaler-chroma-alpha) | **ewa_lanczos** |
| Einen Film, der bei Schwenks ruckelt | Bilder werden gemischt: [Frame Mixer](#scaling-filters-frame-mixer) | Smooth Motion **Ein**, **oversample** |

Nicht sicher? Drücke beim Abspielen **Strg+J**. In der Zeile **Image** steht **Upscaler** oder **Downscaler**. Steht dort **native size**, brauchst du keins von beiden.

Die Einstellungen darunter stehen in derselben Reihenfolge wie im Menü.

![Videogrößen im Vergleich](images/resolutions-719x282.webp)

Videogrößen im Vergleich. Ein 4K-Bildschirm hat viermal so viele Pixel wie ein Full-HD-Video.

![Welcher Filter arbeitet](images/scale-factors-719x210.webp)

Welcher Filter arbeitet. Blau nach rechts: Das Bild wird größer. Orange nach links: Es wird kleiner.

![Filter im Vergleich, gemessen an einer harten Kante ohne Anti-Ringing](images/filter-map-719x325.webp)

Filter im Vergleich, gemessen an einer harten Kante ohne Anti-Ringing. Weiter rechts ist schärfer, weiter oben heißt stärkere Ränder.

<a id="scaling-rtx-video-super-resolution-rtx-video-super-resolution"></a>
<a id="scaling-rtx-video-super-resolution"></a>

## RTX Video Super Resolution

Bei **Ein** fordert FrankyRenderer beim Vergrößern KI-Skalierung vom NVIDIA-Treiber an. Super Resolution muss auch in der NVIDIA-App aktiv sein. Bei **Aus** greift der normale Skalierungsfilter.

<a id="scaling-filters-image-upscaler"></a>

## Image Upscaler (Bild wird größer)

**Im deutschen Menü:** Bild-Hochskalierer. Er arbeitet, wenn das Bild **größer** wird, zum Beispiel bei einem 1080p-Film im Vollbild auf einem 4K-Fernseher.

**Nimm ewa_lanczos.** Bei schwächerer Grafikkarte nimm **lanczos**, bei sehr schwacher **bilinear**.

![Nahaufnahme von Schrift und Dachkante](images/upscaling-719x335.webp)

Nahaufnahme von Schrift und Dachkante. **nearest** zeigt Treppen, **bicubic** ist verwaschen, **ewa_lanczos** ist scharf und glatt.

![Nahaufnahme von Schrift](images/upscaling-soft-719x174.webp)

Nahaufnahme von Schrift. **catmull_rom** ist knackig, **mitchell** weicher, **gaussian** am weichsten von den dreien.

![Pixelgrafik: nearest und oversample behalten die harten Pixel, lanczos verwischt sie](images/pixel-art-722x174.webp)

Pixelgrafik: **nearest** und **oversample** behalten die harten Pixel, **lanczos** verwischt sie.

![Feine Äste in doppelter Größe mit neun Filtern](images/upscaling-branches-719x536.webp)

Feine Äste in doppelter Größe mit neun Filtern. **bicubic** ist am weichsten. **spline36** und **lanczos** zeigen die meisten Details.

![Schrift in doppelter Größe mit denselben Filtern](images/upscaling-lettering-719x536.webp)

Schrift in doppelter Größe mit denselben Filtern. Je schärfer der Filter, desto deutlicher die dunklen Ränder um die Buchstaben.

| Filter | Das siehst du | Nimm ihn zum Beispiel für | GPU-Last |
| --- | --- | --- | --- |
| **ewa_lanczos** (empfohlen) | Einzelne Haare und Wimpern sind klar. Eine schräge Dachkante oder Stromleitung läuft glatt, ohne kleine Treppen | Eine 1080p-Blu-ray oder eine Netflix-Serie auf einem 4K-Fernseher | hoch |
| **ewa_lanczossharp** | Barthaare, Strickpullover und Hautporen treten stärker hervor als mit ewa_lanczos. Filmkorn und Blöcke aber auch | Eine saubere 1080p-Blu-ray, die dir etwas zu weich aussieht | hoch |
| **ewa_lanczos4sharpest** | Kleine Schrift und feine Haare sind so scharf wie möglich. Dunkle Äste vor hellem Himmel können einen dünnen hellen Rand bekommen | Ein sehr gutes 1080p-Video auf einem großen 4K-Fernseher, wenn du nah dran sitzt und eine schnelle Grafikkarte hast | sehr hoch |
| **lanczos** (das ist **auto**) | Etwa so klar wie ewa_lanczos. Schräge Linien wirken etwas rauer, weiße Schrift kann einen leichten Schatten bekommen | Einen 1080p-Film auf einem Laptop oder einer älteren Grafikkarte, wenn es mit ewa_lanczos ruckelt | mittel |
| **spline36**, **spline64**, **lanczos4** | Einen Unterschied zu lanczos siehst du nur, wenn du anhältst und genau hinschaust, etwa bei Haaren oder Gras | Zum Ausprobieren, ob er dir besser gefällt als lanczos. Sonst überspringen | mittel |
| **catmull_rom** | Gesichter und Kleidung wirken natürlich, feine Haare etwas weniger scharf als mit lanczos | Eine 720p-Serie, wenn dir lanczos zu hart aussieht | mittel |
| **bicubic** | Der weichste Filter von allen. Haare und Schrift sind verwaschen, mehr als mit **bilinear**. Körnung und Blöcke fallen viel weniger auf | Ein altes Video mit viel Rauschen oder Blöcken, wenn dich das mehr stört als die Unschärfe | gering |
| **bilinear** | Haare und kleine Schrift, etwa auf einem Straßenschild, wirken etwas weich | Einen alten Büro-Laptop, wenn alles andere ruckelt | sehr gering |
| **gaussian** | Das ganze Bild sieht aus wie durch leichten Nebel. Blöcke verschwinden fast, Details aber auch | Ein sehr altes Internetvideo voller Blöcke, wenn dich die Blöcke mehr stören als die Unschärfe | gering |
| **nearest** | Jeder Bildpunkt wird ein sichtbares Quadrat. Runde Formen bekommen Stufen wie eine Treppe | Die Aufnahme eines Game-Boy- oder Super-Nintendo-Spiels. Nicht für Filme | sehr gering |
| **oversample** | Wie nearest, aber alle Quadrate wirken gleich groß, auch wenn das Bild nicht genau auf den Bildschirm passt | Eine Retro-Spielaufnahme im Vollbild, wenn mit nearest manche Pixel breiter aussehen als andere | sehr gering |

**none** heißt: einfache Skalierung durch die Grafikkarte ohne Filter. **custom** ist dein eigener Filter, siehe [unten](#custom-filters).

<a id="scaling-filters-image-downscaler"></a>

## Image Downscaler (Bild wird kleiner)

**Im deutschen Menü:** Verkleinerung des Bildes. Sie arbeitet, wenn das Bild **kleiner** wird, zum Beispiel bei einem 4K-Film auf einem 1080p-Monitor oder bei jedem Film in einem kleinen Fenster.

**Nimm mitchell.** Willst du es schärfer, nimm **lanczos**.

![Nahaufnahme von Rollladen und Schrift](images/downscaling-719x364.webp)

Nahaufnahme von Rollladen und Schrift. **lanczos** hat mehr Kontrast, aber dunkle Ränder um die Buchstaben. **mitchell** wirkt ruhiger.

![Nahaufnahme von Schrift, verkleinert](images/downscaling-soft-718x164.webp)

Nahaufnahme von Schrift, verkleinert. **catmull_rom** ist am schärfsten mit dunklen Rändern, **hermite** hat keine, **bicubic** ist am weichsten.

![Feine Äste, von 4K verkleinert](images/downscaling-branches-719x536.webp)

Feine Äste, von 4K verkleinert. **gaussian**, **bilinear** und **bicubic** verwischen sie. **spline36** und **lanczos** halten sie klar.

![Schrift, von 4K verkleinert](images/downscaling-lettering-718x506.webp)

Schrift, von 4K verkleinert. **hermite** bleibt sauber und ohne Ränder. **lanczos** und **ewa_lanczos** sind schärfer, zeigen aber dunkle Ränder.

| Filter | Das siehst du | Nimm ihn zum Beispiel für | GPU-Last |
| --- | --- | --- | --- |
| **mitchell** (empfohlen) | Ein Zaun, ein gestreiftes Hemd oder Dachziegel bleiben ruhig, wenn die Kamera schwenkt. Gesichter wirken natürlich | Einen 4K-Film auf einem 1080p- oder 1440p-Monitor | mittel |
| **lanczos** | Schrift und Haare sind schärfer als mit mitchell. Ein Zaun oder ein gestreiftes Hemd kann beim Schwenk flimmern | Einen 4K-Film mit vielen Nahaufnahmen von Gesichtern oder eine Talkshow | mittel |
| **catmull_rom** | Haare sind schärfer als mit mitchell, und ein Zaun bleibt ruhiger als mit lanczos | Einen 4K-Film, wenn dir mitchell zu weich und lanczos zu unruhig ist | mittel |
| **spline36**, **spline64**, **lanczos4** | Ohne anzuhalten siehst du kaum einen Unterschied zu lanczos | Zum Ausprobieren, ob er dir besser gefällt als lanczos. Sonst überspringen | mittel |
| **hermite** (das ist **auto**) | Sehr ähnlich wie mitchell: ruhig und ohne helle Ränder um Schrift | Einen 4K-Film auf einem Laptop. Du musst nichts einstellen, auto nimmt ihn schon | gering |
| **bicubic**, **bilinear** | Feine Haare und kleine Schrift verschwimmen, dafür flimmert kaum etwas. **bicubic** ist der weichere von beiden | Ein 4K-Video in einem kleinen Fenster neben der Arbeit oder einen schwachen Laptop | gering |
| **box** | Dünne Linien können mal dicker und mal dünner aussehen, zum Beispiel an einem Geländer | Ein Bild, das genau halb so groß wird, etwa 4K auf einem 1080p-Monitor, mit sehr schwacher Grafikkarte | sehr gering |
| **gaussian** | Das ganze Bild wirkt leicht unscharf | Kaum etwas. mitchell ist fast immer besser | gering |
| **ewa_lanczos** und andere ewa-Filter | Scharf wie lanczos. Den Mehraufwand siehst du im Bild kaum | Zum Ausprobieren mit einer schnellen Grafikkarte. Sonst nimm mitchell | hoch |

<a id="scaling-filters-downscale-in-linear-light"></a>

## Downscale in Linear Light (In linearem Licht verkleinern)

Bei **Ein (Standard)** bleiben feine helle Details beim Verkleinern erhalten, zum Beispiel Sterne oder kleine Lichter in der Nacht. Bei **Aus** gibt es weniger Halos an harten Kanten, aber diese Details werden dunkler.

![Nahaufnahme eines Nachthimmels, von 4K verkleinert](images/linear-light-719x184.webp)

Nahaufnahme eines Nachthimmels, von 4K verkleinert. Bei **Off** (Aus) verschwinden die Sterne fast.

![Warum es In linearem Licht verkleinern gibt: Feine schwarze und weiße Pixel wirken aus der Ferne wie die rechte Fläche](images/linear-average-719x117.webp)

Warum es **In linearem Licht verkleinern** gibt: Feine schwarze und weiße Pixel wirken aus der Ferne wie die rechte Fläche. Ohne die Option werden sie zu dunkel.

<a id="scaling-filters-plane-upscaler-chroma-alpha"></a>

## Plane Upscaler (Farbe vergrößern)

**Im deutschen Menü:** Hochskalierung der Ebenen (Chroma / Alpha). **Chroma** heißt Farbe. Ein Video speichert Helligkeit und Farbe getrennt, als zwei Ebenen. Die meisten Videos speichern Farbe gröber als Helligkeit. Dieser Filter rechnet sie wieder hoch. Am ehesten siehst du es am Rand roter oder blauer Schrift, und selbst da ist der Unterschied klein.

**Nimm ewa_lanczos.** Bei schwacher Grafikkarte nimm **bilinear**.

![Rote Schrift, mit grober Farbe gespeichert wie in den meisten Videos](images/chroma-methods-716x307.webp)

Rote Schrift, mit grober Farbe gespeichert wie in den meisten Videos. Die normalen Filter unterscheiden sich nur wenig. Die Shader **KrigBilateral** und **CfL Prediction** machen die Kanten sauber.

![Die meisten Videos sind 4:2:0: Vier Pixel teilen sich eine Farbe](images/chroma-formats-719x165.webp)

Die meisten Videos sind **4:2:0**: Vier Pixel teilen sich eine Farbe. Der Plane Upscaler berechnet die fehlenden Farben.

| Filter | Das siehst du | Nimm ihn zum Beispiel für | GPU-Last |
| --- | --- | --- | --- |
| **ewa_lanczos** (empfohlen) | Ein rotes Neonschild oder ein rotes Trikot hat einen sauberen Rand, die Farbe läuft nicht in den Hintergrund | Filme, Serien und Anime | hoch |
| **lanczos** | Ohne anzuhalten siehst du kaum einen Unterschied zu ewa_lanczos | Eine Grafikkarte, die mit anderen Filtern oder Shadern schon viel zu tun hat | mittel |
| **bilinear** | Rote Schrift auf Schwarz wirkt am Rand leicht ausgewaschen. Gesichter sehen gleich aus | Einen Laptop oder wenn die Wiedergabe ruckelt | sehr gering |
| **auto** | Was du beim Upscaling gewählt hast, gilt auch für die Farbe | Alle, die nur einen Filter einstellen wollen |  |

Steht bei Strg+J in der Zeile **Chroma** der Text **skipped (done by shader)**, erledigt das ein Shader und der Filter hat keine Wirkung.

<a id="scaling-filters-plane-downscaler-chroma-alpha"></a>

## Plane Downscaler (Farbe verkleinern)

**Im deutschen Menü:** Verkleinerung der Ebenen (Chroma / Alpha). Sie arbeitet nur, wenn die Farbe kleiner gerechnet werden muss.

**Lass sie auf auto.** Normale Filme brauchen sie fast nie.

<a id="scaling-filters-global-anti-ringing"></a>

## Global Anti-Ringing (Globale Unterdrückung von Ringing)

Unterdrückt helle und dunkle Säume an kontrastreichen Kanten, etwa um weiße Schrift. Hohe Stärke kann Kanten weicher wirken lassen.

![Nahaufnahme von Schrift mit lanczos](images/anti-ringing-721x204.webp)

Nahaufnahme von Schrift mit **lanczos**. Bei 0 haben die Buchstaben dunkle Ränder, bei 1 sind sie weg.

![Eine harte Kante, vergrößert](images/edge-profile-719x310.webp)

Eine harte Kante, vergrößert. **lanczos** schießt über, das siehst du als Ränder. Mit Anti-Ringing (AR) ist das weg, und die Kante bleibt scharf.

<a id="scaling-filters-enable-smooth-motion"></a>

## Enable Smooth Motion (Smooth Motion aktivieren)

Bei **Ein** mischt der Renderer benachbarte Bilder. Das kann Ruckeln bei unpassender Bildrate verringern, aber Doppelkonturen erzeugen. Bei **Aus** bleiben die Bilder ungemischt.

![Schema: ein Film mit 24 Bildern pro Sekunde auf einem 60-Hz-Bildschirm, jedes Kästchen ist eine Bildschirmaktualisierung](images/smooth-motion-719x235.webp)

Schema: ein Film mit 24 Bildern pro Sekunde auf einem 60-Hz-Bildschirm, jedes Kästchen ist eine Bildschirmaktualisierung. Bei **Off** (Aus) bleiben die Bilder abwechselnd drei und zwei Takte stehen, das ruckelt. Bei **On** (Ein) werden beim Wechsel zwei Bilder gemischt, so steht jedes gleich lang.

<a id="scaling-filters-frame-mixer"></a>

## Frame Mixer (Bewegung)

**Im deutschen Menü:** Bildmischer. Er arbeitet nur, wenn **Smooth Motion aktivieren** auf **Ein** steht. Das hilft, wenn ein Film mit 24 Bildern pro Sekunde auf einem 60-Hz-Fernseher ruckelt.

**Nimm oversample.**

![Schema: Ein Ball läuft nach rechts, jedes Kästchen ist eine Bildschirmaktualisierung](images/frame-mixer-719x333.webp)

Schema: Ein Ball läuft nach rechts, jedes Kästchen ist eine Bildschirmaktualisierung. **none** mischt nie, **oversample** nur beim Wechsel, **hermite** oft und **cubic** immer.

| Filter | Das siehst du | Nimm ihn zum Beispiel für |
| --- | --- | --- |
| **oversample** (empfohlen, das ist **auto**) | Ein langsamer Schwenk läuft gleichmäßiger, Gesichter bleiben scharf. Ab und zu wirkt eine bewegte Kante kurz doppelt | Einen Film mit 24 Bildern pro Sekunde auf einem 60-Hz-Fernseher |
| **hermite**, **linear** | Der Schwenk läuft flüssiger, aber eine schnell winkende Hand kann doppelt erscheinen | Einen ruhigen Naturfilm mit langen Schwenks |
| **cubic**, **mitchell_clamp** | Bewegung wirkt sehr weich und fließend, bewegte Gesichter verlieren Schärfe | Langsame Landschaftsaufnahmen. Nicht für Actionfilme |
| **none** | Jedes Bild bleibt scharf, nichts wirkt doppelt. Lange Schwenks ruckeln leicht | Einen Actionfilm oder Sport, wenn dich Doppelkanten stören |

<a id="scaling-filters-present-in-advance"></a>

## Present in Advance (Bilder im Voraus ausgeben)

Wie viele Bildwiederholungen im Voraus Bilder an den Bildschirm gehen. Empfohlen ist **Automatisch**: Es beginnt niedrig und erhöht erst nach verspäteten Bildern. **1 Bildwiederholung** gibt die kleinste Verzögerung, aber jede Renderspitze kann ein Bild kosten. **2–4 Bildwiederholungen** fangen größere Spitzen ab, etwa bei aufwendigen Shadern, und erhöhen die Verzögerung.

<a id="scaling-filters-oversample-threshold"></a>

## Oversample Threshold (Schwellenwert für Oversampling)

Zeigt ein ganzes Bild statt einer Mischung, wenn das andere weniger als diesen Anteil einer Bildwiederholung abdeckt. Weniger Doppelkanten; 0 mischt immer.

<a id="scaling-filters-skip-downscale-anti-aliasing"></a>

## Skip Downscale Anti-Aliasing (Kantenglättung beim Herunterskalieren überspringen)

Bei **Aus (Standard)** bleibt die Kantenglättung beim Verkleinern aktiv. Bei **Ein** wird sie übersprungen, um GPU-Zeit zu sparen. Feine Linien und Muster können dann flimmern oder Treppenkanten zeigen.

![Nahaufnahme von Ästen und Dachkante](images/skip-anti-aliasing-719x364.webp)

Nahaufnahme von Ästen und Dachkante. Bei **On** (Ein) zerfallen dünne Äste und die Dachkante bekommt Treppen.

<a id="scaling-filters-preserve-frame-mixer-cache"></a>

## Preserve Frame Mixer Cache (Zwischenspeicher des Bildmischers beibehalten)

Bei **Aus (Standard)** berechnet der Bildmischer nach Änderungen die Bilder neu. Bei **Ein** nutzt er alte Bilder kurz weiter. Größenwechsel wirken flüssiger, können aber kurz unschärfer sein.

<a id="custom-filters"></a>

## Custom Filters (eigene Filter, für Fortgeschrittene)

Für normales Schauen brauchst du das nicht.

<a id="kernel-window-choices"></a>

### Filterkern und Fensterfunktion (eigene Filter)

**Lass auto eingestellt**, außer du baust einen eigenen Filter. Auto übernimmt Filterkern und Fensterfunktion des Ausgangsfilters.

![Die Kurven einiger Filterkerne](images/filter-kernels-719x310.webp)

Die Kurven einiger Filterkerne. Schmal mit Dellen unter 0 heißt scharf mit Rändern. Breit ohne Dellen heißt weich.

| Filterkern | Charakter |
| --- | --- |
| **box, triangle** | Einfaches Mitteln. Weich, kein Ringing. Vor allem zum Verkleinern. |
| **hermite, mitchell, robidoux** | Weiche kubische Kurven. Wenig Ringing, etwas weich. Gut zum Verkleinern. |
| **catmull_rom, robidouxsharp, bcspline** | Schärfere kubische Kurven. Ein knackiger Mittelweg. |
| **spline16, spline36, spline64** | Scharf mit mäßigem Ringing. Eine höhere Zahl nutzt mehr Pixel: schärfer und langsamer. spline36 ist zum Vergrößern beliebt. |
| **sinc** | Die Grundlage von Lanczos. Sehr scharf, aber ohne Fensterfunktion starkes Ringing. Mit einer Fensterfunktion verwenden. |
| **jinc** | Die runde Form von sinc und die Grundlage von ewa_lanczos. Mit **Polar (EWA)** an und einer Fensterfunktion verwenden. |
| **sphinx** | Ein weiterer runder Filterkern, ähnlich jinc. Für Experimente. |
| **gaussian, bicubic** | Sehr weich, kein Ringing. bicubic ist am weichsten. |
| **quadratic** | Weich und günstig, zwischen box und gaussian. |
| **cubic** | Eine allgemeine kubische Kurve; ihre Form kommt aus den Parametern des Filterkerns. |
| **oversample** | Behält harte Pixel und mischt nur an ihren Rändern. Für Pixelgrafik. |
| **cosine, hann, hamming, welch, kaiser, blackman, bohman** | Klassische Fensterfunktionen. Als Filterkern nur für Experimente; normalerweise als **Fensterfunktion** gewählt. |

![Die Kurven einiger Fensterfunktionen](images/filter-windows-719x310.webp)

Die Kurven einiger Fensterfunktionen. Je schneller eine Kurve fällt, desto weniger Ränder und desto weicher das Bild.

| Fensterfunktion | Charakter |
| --- | --- |
| **none** | Keine Fensterfunktion. Der Filterkern wirkt unverändert, mit sinc und jinc gibt das mehr Ringing. |
| **sinc, jinc** | Die Fensterfunktionen von lanczos und ewa_lanczos. |
| **hann, hamming** | Ausgewogenes Ausblenden. |
| **blackman, kaiser, bohman** | Weniger Ringing, etwas weicher. |
| **welch, cosine** | Schärfer, mit mehr Ringing. |

<a id="scaling-custom-image-upscaler"></a>

### Custom: Image Upscaler (Hochskalierung des Bildes)

![Radius 2, 3 und 8 mit dem Filterkern sinc: Je größer, desto mehr Ränder entstehen an Kanten](images/custom-radius-719x174.webp)

**Radius** 2, 3 und 8 mit dem Filterkern sinc: Je größer, desto mehr Ränder entstehen an Kanten.

![Unschärfe 0,8, 1,0 und 1,4: niedriger ist schärfer, höher ist weicher](images/custom-blur-719x174.webp)

**Unschärfe** 0,8, 1,0 und 1,4: niedriger ist schärfer, höher ist weicher.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="scaling-custom-image-upscaler-enable-custom-settings"></a>**Benutzerdefinierte Einstellungen aktivieren** | Bei **Ein** kannst du den gewählten Ausgangsfilter anpassen. Bei **Aus** kommt der Ausgangsfilter wieder direkt zum Einsatz. |
| <a id="scaling-custom-image-upscaler-starting-filter"></a>**Ausgangsfilter** | Basisvorlage für diesen benutzerdefinierten Filter. Ihre Werte werden übernommen, bis ein Parameter geändert wird. |
| <a id="scaling-custom-image-upscaler-kernel"></a>**Filterkern** | Rekonstruktionsfunktion. Automatisch übernimmt den Filterkern des Ausgangsfilters. Siehe [Filterkern und Fensterfunktion](#kernel-window-choices). |
| <a id="scaling-custom-image-upscaler-window"></a>**Fensterfunktion** | Auf den Filterkern angewendete Fensterfunktion. Automatisch übernimmt sie; Keine entfernt sie. Siehe [Filterkern und Fensterfunktion](#kernel-window-choices). |
| <a id="scaling-custom-image-upscaler-radius"></a>**Radius** | Stützradius des Filterkerns. Nur für größenveränderliche Filterkerne verfügbar. Größere Radien tasten mehr Pixel ab. |
| <a id="scaling-custom-image-upscaler-clamp"></a>**Begrenzung** | Unterdrückt negative Filtergewichte, um Ringing zu verringern. Höhere Werte machen das Ergebnis weicher. |
| <a id="scaling-custom-image-upscaler-blur"></a>**Unschärfe** | Multiplikator für die Filterbreite. Unter 1 wird das Bild schärfer, über 1 weicher. 0 verwendet den Standardwert des Filters. |
| <a id="scaling-custom-image-upscaler-taper"></a>**Abflachung** | Flacht das Zentrum des Rekonstruktionskerns ab. |
| <a id="scaling-custom-image-upscaler-anti-ringing"></a>**Unterdrückung von Ringing** | Unterdrückt Überschwinger für diesen Filter. 0 übernimmt die globale Stärke der Unterdrückung von Ringing. |
| <a id="scaling-custom-image-upscaler-kernel-parameter-1"></a>**Filterkernparameter 1** | Erster filterspezifischer Parameter. Nur verfügbar, wenn der ausgewählte Filterkern ihn unterstützt. |
| <a id="scaling-custom-image-upscaler-kernel-parameter-2"></a>**Filterkernparameter 2** | Zweiter filterspezifischer Parameter. Nur verfügbar, wenn der ausgewählte Filterkern ihn unterstützt. |
| <a id="scaling-custom-image-upscaler-window-parameter-1"></a>**Fensterparameter 1** | Erster fensterspezifischer Parameter. Nur verfügbar, wenn die ausgewählte Fensterfunktion ihn unterstützt. |
| <a id="scaling-custom-image-upscaler-window-parameter-2"></a>**Fensterparameter 2** | Zweiter fensterspezifischer Parameter. Nur verfügbar, wenn die ausgewählte Fensterfunktion ihn unterstützt. |
| <a id="scaling-custom-image-upscaler-polar-ewa"></a>**Polar (EWA)** | Bei **Ein** werden benachbarte Pixel in zwei Richtungen gemeinsam gewichtet (EWA). Bei **Aus** filtert der Renderer waagerecht und senkrecht getrennt. **Ausgangsfilter übernehmen** folgt der Vorlage. |

<a id="scaling-custom-image-downscaler"></a>

### Custom: Image Downscaler (Verkleinerung des Bildes)

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="scaling-custom-image-downscaler-enable-custom-settings"></a>**Benutzerdefinierte Einstellungen aktivieren** | Bei **Ein** kannst du den gewählten Ausgangsfilter anpassen. Bei **Aus** kommt der Ausgangsfilter wieder direkt zum Einsatz. |
| <a id="scaling-custom-image-downscaler-starting-filter"></a>**Ausgangsfilter** | Basisvorlage für diesen benutzerdefinierten Filter. Ihre Werte werden übernommen, bis ein Parameter geändert wird. |
| <a id="scaling-custom-image-downscaler-kernel"></a>**Filterkern** | Rekonstruktionsfunktion. Automatisch übernimmt den Filterkern des Ausgangsfilters. Siehe [Filterkern und Fensterfunktion](#kernel-window-choices). |
| <a id="scaling-custom-image-downscaler-window"></a>**Fensterfunktion** | Auf den Filterkern angewendete Fensterfunktion. Automatisch übernimmt sie; Keine entfernt sie. Siehe [Filterkern und Fensterfunktion](#kernel-window-choices). |
| <a id="scaling-custom-image-downscaler-radius"></a>**Radius** | Stützradius des Filterkerns. Nur für größenveränderliche Filterkerne verfügbar. Größere Radien tasten mehr Pixel ab. |
| <a id="scaling-custom-image-downscaler-clamp"></a>**Begrenzung** | Unterdrückt negative Filtergewichte, um Ringing zu verringern. Höhere Werte machen das Ergebnis weicher. |
| <a id="scaling-custom-image-downscaler-blur"></a>**Unschärfe** | Multiplikator für die Filterbreite. Unter 1 wird das Bild schärfer, über 1 weicher. 0 verwendet den Standardwert des Filters. |
| <a id="scaling-custom-image-downscaler-taper"></a>**Abflachung** | Flacht das Zentrum des Rekonstruktionskerns ab. |
| <a id="scaling-custom-image-downscaler-anti-ringing"></a>**Unterdrückung von Ringing** | Unterdrückt Überschwinger für diesen Filter. 0 übernimmt die globale Stärke der Unterdrückung von Ringing. |
| <a id="scaling-custom-image-downscaler-kernel-parameter-1"></a>**Filterkernparameter 1** | Erster filterspezifischer Parameter. Nur verfügbar, wenn der ausgewählte Filterkern ihn unterstützt. |
| <a id="scaling-custom-image-downscaler-kernel-parameter-2"></a>**Filterkernparameter 2** | Zweiter filterspezifischer Parameter. Nur verfügbar, wenn der ausgewählte Filterkern ihn unterstützt. |
| <a id="scaling-custom-image-downscaler-window-parameter-1"></a>**Fensterparameter 1** | Erster fensterspezifischer Parameter. Nur verfügbar, wenn die ausgewählte Fensterfunktion ihn unterstützt. |
| <a id="scaling-custom-image-downscaler-window-parameter-2"></a>**Fensterparameter 2** | Zweiter fensterspezifischer Parameter. Nur verfügbar, wenn die ausgewählte Fensterfunktion ihn unterstützt. |
| <a id="scaling-custom-image-downscaler-polar-ewa"></a>**Polar (EWA)** | Bei **Ein** werden benachbarte Pixel in zwei Richtungen gemeinsam gewichtet (EWA). Bei **Aus** filtert der Renderer waagerecht und senkrecht getrennt. **Ausgangsfilter übernehmen** folgt der Vorlage. |

<a id="scaling-custom-plane-upscaler-chroma-alpha"></a>

### Custom: Plane Upscaler (Hochskalierung der Ebenen)

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-enable-custom-settings"></a>**Benutzerdefinierte Einstellungen aktivieren** | Bei **Ein** kannst du den gewählten Ausgangsfilter anpassen. Bei **Aus** kommt der Ausgangsfilter wieder direkt zum Einsatz. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-starting-filter"></a>**Ausgangsfilter** | Basisvorlage für diesen benutzerdefinierten Filter. Ihre Werte werden übernommen, bis ein Parameter geändert wird. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-kernel"></a>**Filterkern** | Rekonstruktionsfunktion. Automatisch übernimmt den Filterkern des Ausgangsfilters. Siehe [Filterkern und Fensterfunktion](#kernel-window-choices). |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-window"></a>**Fensterfunktion** | Auf den Filterkern angewendete Fensterfunktion. Automatisch übernimmt sie; Keine entfernt sie. Siehe [Filterkern und Fensterfunktion](#kernel-window-choices). |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-radius"></a>**Radius** | Stützradius des Filterkerns. Nur für größenveränderliche Filterkerne verfügbar. Größere Radien tasten mehr Pixel ab. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-clamp"></a>**Begrenzung** | Unterdrückt negative Filtergewichte, um Ringing zu verringern. Höhere Werte machen das Ergebnis weicher. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-blur"></a>**Unschärfe** | Multiplikator für die Filterbreite. Unter 1 wird das Bild schärfer, über 1 weicher. 0 verwendet den Standardwert des Filters. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-taper"></a>**Abflachung** | Flacht das Zentrum des Rekonstruktionskerns ab. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-anti-ringing"></a>**Unterdrückung von Ringing** | Unterdrückt Überschwinger für diesen Filter. 0 übernimmt die globale Stärke der Unterdrückung von Ringing. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-kernel-parameter-1"></a>**Filterkernparameter 1** | Erster filterspezifischer Parameter. Nur verfügbar, wenn der ausgewählte Filterkern ihn unterstützt. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-kernel-parameter-2"></a>**Filterkernparameter 2** | Zweiter filterspezifischer Parameter. Nur verfügbar, wenn der ausgewählte Filterkern ihn unterstützt. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-window-parameter-1"></a>**Fensterparameter 1** | Erster fensterspezifischer Parameter. Nur verfügbar, wenn die ausgewählte Fensterfunktion ihn unterstützt. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-window-parameter-2"></a>**Fensterparameter 2** | Zweiter fensterspezifischer Parameter. Nur verfügbar, wenn die ausgewählte Fensterfunktion ihn unterstützt. |
| <a id="scaling-custom-plane-upscaler-chroma-alpha-polar-ewa"></a>**Polar (EWA)** | Bei **Ein** werden benachbarte Pixel in zwei Richtungen gemeinsam gewichtet (EWA). Bei **Aus** filtert der Renderer waagerecht und senkrecht getrennt. **Ausgangsfilter übernehmen** folgt der Vorlage. |

<a id="scaling-custom-plane-downscaler-chroma-alpha"></a>

### Custom: Plane Downscaler (Verkleinerung der Ebenen)

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-enable-custom-settings"></a>**Benutzerdefinierte Einstellungen aktivieren** | Bei **Ein** kannst du den gewählten Ausgangsfilter anpassen. Bei **Aus** kommt der Ausgangsfilter wieder direkt zum Einsatz. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-starting-filter"></a>**Ausgangsfilter** | Basisvorlage für diesen benutzerdefinierten Filter. Ihre Werte werden übernommen, bis ein Parameter geändert wird. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-kernel"></a>**Filterkern** | Rekonstruktionsfunktion. Automatisch übernimmt den Filterkern des Ausgangsfilters. Siehe [Filterkern und Fensterfunktion](#kernel-window-choices). |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-window"></a>**Fensterfunktion** | Auf den Filterkern angewendete Fensterfunktion. Automatisch übernimmt sie; Keine entfernt sie. Siehe [Filterkern und Fensterfunktion](#kernel-window-choices). |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-radius"></a>**Radius** | Stützradius des Filterkerns. Nur für größenveränderliche Filterkerne verfügbar. Größere Radien tasten mehr Pixel ab. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-clamp"></a>**Begrenzung** | Unterdrückt negative Filtergewichte, um Ringing zu verringern. Höhere Werte machen das Ergebnis weicher. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-blur"></a>**Unschärfe** | Multiplikator für die Filterbreite. Unter 1 wird das Bild schärfer, über 1 weicher. 0 verwendet den Standardwert des Filters. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-taper"></a>**Abflachung** | Flacht das Zentrum des Rekonstruktionskerns ab. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-anti-ringing"></a>**Unterdrückung von Ringing** | Unterdrückt Überschwinger für diesen Filter. 0 übernimmt die globale Stärke der Unterdrückung von Ringing. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-kernel-parameter-1"></a>**Filterkernparameter 1** | Erster filterspezifischer Parameter. Nur verfügbar, wenn der ausgewählte Filterkern ihn unterstützt. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-kernel-parameter-2"></a>**Filterkernparameter 2** | Zweiter filterspezifischer Parameter. Nur verfügbar, wenn der ausgewählte Filterkern ihn unterstützt. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-window-parameter-1"></a>**Fensterparameter 1** | Erster fensterspezifischer Parameter. Nur verfügbar, wenn die ausgewählte Fensterfunktion ihn unterstützt. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-window-parameter-2"></a>**Fensterparameter 2** | Zweiter fensterspezifischer Parameter. Nur verfügbar, wenn die ausgewählte Fensterfunktion ihn unterstützt. |
| <a id="scaling-custom-plane-downscaler-chroma-alpha-polar-ewa"></a>**Polar (EWA)** | Bei **Ein** werden benachbarte Pixel in zwei Richtungen gemeinsam gewichtet (EWA). Bei **Aus** filtert der Renderer waagerecht und senkrecht getrennt. **Ausgangsfilter übernehmen** folgt der Vorlage. |

<a id="scaling-custom-frame-mixer"></a>

### Custom: Frame Mixer (Bildmischer)

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="scaling-custom-frame-mixer-enable-custom-settings"></a>**Benutzerdefinierte Einstellungen aktivieren** | Bei **Ein** kannst du den gewählten Ausgangsfilter anpassen. Bei **Aus** kommt der Ausgangsfilter wieder direkt zum Einsatz. |
| <a id="scaling-custom-frame-mixer-starting-filter"></a>**Ausgangsfilter** | Basisvorlage für diesen benutzerdefinierten Filter. Ihre Werte werden übernommen, bis ein Parameter geändert wird. |
| <a id="scaling-custom-frame-mixer-kernel"></a>**Filterkern** | Rekonstruktionsfunktion. Automatisch übernimmt den Filterkern des Ausgangsfilters. Siehe [Filterkern und Fensterfunktion](#kernel-window-choices). |
| <a id="scaling-custom-frame-mixer-window"></a>**Fensterfunktion** | Auf den Filterkern angewendete Fensterfunktion. Automatisch übernimmt sie; Keine entfernt sie. Siehe [Filterkern und Fensterfunktion](#kernel-window-choices). |
| <a id="scaling-custom-frame-mixer-radius"></a>**Radius** | Stützradius des Filterkerns. Nur für größenveränderliche Filterkerne verfügbar. Größere Radien tasten mehr Pixel ab. |
| <a id="scaling-custom-frame-mixer-clamp"></a>**Begrenzung** | Unterdrückt negative Filtergewichte, um Ringing zu verringern. Höhere Werte machen das Ergebnis weicher. |
| <a id="scaling-custom-frame-mixer-blur"></a>**Unschärfe** | Multiplikator für die Filterbreite. Unter 1 wird das Bild schärfer, über 1 weicher. 0 verwendet den Standardwert des Filters. |
| <a id="scaling-custom-frame-mixer-taper"></a>**Abflachung** | Flacht das Zentrum des Rekonstruktionskerns ab. |
| <a id="scaling-custom-frame-mixer-anti-ringing"></a>**Unterdrückung von Ringing** | Unterdrückt Überschwinger für diesen Filter. 0 übernimmt die globale Stärke der Unterdrückung von Ringing. |
| <a id="scaling-custom-frame-mixer-kernel-parameter-1"></a>**Filterkernparameter 1** | Erster filterspezifischer Parameter. Nur verfügbar, wenn der ausgewählte Filterkern ihn unterstützt. |
| <a id="scaling-custom-frame-mixer-kernel-parameter-2"></a>**Filterkernparameter 2** | Zweiter filterspezifischer Parameter. Nur verfügbar, wenn der ausgewählte Filterkern ihn unterstützt. |
| <a id="scaling-custom-frame-mixer-window-parameter-1"></a>**Fensterparameter 1** | Erster fensterspezifischer Parameter. Nur verfügbar, wenn die ausgewählte Fensterfunktion ihn unterstützt. |
| <a id="scaling-custom-frame-mixer-window-parameter-2"></a>**Fensterparameter 2** | Zweiter fensterspezifischer Parameter. Nur verfügbar, wenn die ausgewählte Fensterfunktion ihn unterstützt. |
| <a id="scaling-custom-frame-mixer-polar-ewa"></a>**Polar (EWA)** | Beim Bildmischer ist diese Auswahl ausgegraut. Er bleibt eindimensional und mischt Bilder über die Zeit. |

---

[← Schwarze Balken / Zoom](DE-Black-Bars-and-Zoom.md) · [Farbanpassung →](DE-Color-Adjustment.md)
