[English](Black-Bars-and-Zoom.md) · **Deutsch** · [中文](ZH-Black-Bars-and-Zoom.md) · [Русский](RU-Black-Bars-and-Zoom.md)

[Startseite](DE-Home.md) · [Menü bedienen](DE-Using-the-menu.md) · [Quellen](DE-Sources.md)

**Menüpfad** Verarbeitung > Schwarze Balken / Zoom.

Passe den Bildausschnitt an und halte eingebrannte Untertitel sichtbar.

**Auf dieser Seite**

- [Typische Situationen](#black-bars-zoom-examples)
- [Erkennung und Zoom](#black-bars-zoom-detection-zoom)
- [Erkennung bei wechselnden Bildformaten](#black-bars-zoom-detection-and-changing-aspect-ratios)

<a id="black-bars-zoom-examples"></a>

## Typische Situationen

Beispiele aus dem Alltag. Ändere jeweils nur eine Einstellung und vergleiche dieselbe Szene.

| Situation | Einstellung | Worauf achten? |
| --- | --- | --- |
| Kinofilm im Breitbild (2,39:1) auf einem 16:9-Fernseher. | [Zoommodus](#black-bars-zoom-detection-zoom-zoom-mode) **Einpassen**. | Oben und unten bleiben Balken, dafür fehlt nichts vom Bild. |
| Du willst den ganzen Bildschirm ohne Balken füllen. | [Zoommodus](#black-bars-zoom-detection-zoom-zoom-mode) **Ausfüllen**. | Links und rechts geht Bild verloren, etwa Personen am Rand. |
| Am Rand bleiben schmale schwarze Streifen, weil der Film fast auf den Bildschirm passt. | [Zoommodus](#black-bars-zoom-detection-zoom-zoom-mode) **Nur kleine Balken füllen** und [Schwarze Balken abschneiden](#black-bars-zoom-detection-zoom-crop-black-bars) **Ein**. | Die Streifen verschwinden, höchstens etwa 5 % vom Bild gehen verloren. |
| 21:9-Monitor oder Breitbild-Leinwand: Der Film hat eingebrannte Balken und erscheint klein in der Mitte. | [Im Video enthaltene schwarze Balken erkennen](#black-bars-zoom-detection-zoom-detect-hardcoded-black-bars) und [Schwarze Balken abschneiden](#black-bars-zoom-detection-zoom-crop-black-bars) **Ein**. | Der Film füllt danach die ganze Breite. |
| Untertitel stehen im unteren Balken und verschwinden nach dem Abschneiden. | [Eingebrannte Untertitel schützen](#black-bars-zoom-detection-zoom-protect-burned-in-subtitles) **Ein**. | Separate Untertitelspuren zeigt der Player selbst an. |
| Du willst unten einen großen Balken für Untertitel statt zwei kleiner Balken. | [Vertikale Bildposition](#black-bars-zoom-detection-zoom-vertical-image-position) **Oben**. | Das Bild rückt an den oberen Rand. |
| Dunkle Nachtszenen werden fälschlich abgeschnitten. | [Schwarzschwelle](#black-bars-zoom-detection-zoom-black-threshold) senken, etwa von 2 auf 1. | Sehr dunkle Bildteile sollen sichtbar bleiben. |
| Dunkelgraue Balken werden nicht erkannt. | [Schwarzschwelle](#black-bars-zoom-detection-zoom-black-threshold) erhöhen, etwa auf 4. | Zu hoch hält dunkle Bildteile für Balken. |
| IMAX-Filme: Nach einer bildfüllenden Szene kommen die Balken zurück und bleiben sichtbar. | [Wechselnden schwarzen Balken folgen](#black-bars-zoom-detection-zoom-follow-changing-black-bars) **Ein**. | Ein neues Format wird erst nach einigen Sekunden zugeschnitten, nicht sofort. |
| Beamer mit Anamorphot-Linse und Breitbild-Leinwand. | [Anamorphot-Linse](#black-bars-zoom-detection-zoom-anamorphic-lens) **Ein** und den [Linsenfaktor](#black-bars-zoom-detection-zoom-lens-factor) deiner Linse eintragen. | Im Vollbild sollen Kreise auf der Leinwand rund sein. |

![So viel vom Bildschirm bleibt schwarz, wenn das ganze Bild zu sehen ist](images/aspect-ratios-719x280.webp)

So viel vom Bildschirm bleibt schwarz, wenn das ganze Bild zu sehen ist.

![So viel vom Bild fehlt, wenn es einen 16:9-Bildschirm ausfüllt](images/crop-loss-719x148.webp)

So viel vom Bild fehlt, wenn es einen 16:9-Bildschirm ausfüllt. Bei 1,85:1 merkt man es kaum, bei 2,39:1 fehlt ein Viertel.

<a id="black-bars-zoom-detection-zoom"></a>

## Erkennung und Zoom

![Schwarze Balken abschneiden auf einem breiten 21:9-Bildschirm, bei einem Film mit Balken im Bild](images/crop-black-bars-719x224.webp)

**Schwarze Balken abschneiden** auf einem breiten 21:9-Bildschirm, bei einem Film mit Balken im Bild. Links aus, rechts ein.

![Zoommodus bei einem Breitbildfilm auf einem 16:9-Bildschirm](images/zoom-mode-719x224.webp)

**Zoommodus** bei einem Breitbildfilm auf einem 16:9-Bildschirm. **Fit** (Einpassen) zeigt alles, **Fill** (Ausfüllen) schneidet die Seiten ab.

![Eingebrannte Untertitel schützen: Der Untertitel steht im schwarzen Balken des Videos](images/protect-subtitles-719x156.webp)

**Eingebrannte Untertitel schützen**: Der Untertitel steht im schwarzen Balken des Videos. Bei **Off** (Aus) wird er mit dem Balken abgeschnitten, bei **On** (Ein) erscheint er im Bild.

![Vertikale Bildposition bei einem Breitbildfilm auf einem 16:9-Bildschirm: oben, Mitte, unten](images/image-position-719x156.webp)

**Vertikale Bildposition** bei einem Breitbildfilm auf einem 16:9-Bildschirm: oben, Mitte, unten.

![Nur kleine Balken füllen: Die kleinen Balken eines 1,85:1-Films verschwinden](images/small-bars-719x156.webp)

**Nur kleine Balken füllen**: Die kleinen Balken eines 1,85:1-Films verschwinden. Die großen eines 2,39:1-Films bleiben.

![Anamorphot-Linse: Der Beamer zeigt ein gestauchtes Bild (links), die Linse zieht es wieder auf normale Breite (rechts)](images/lens-719x224.webp)

**Anamorphot-Linse**: Der Beamer zeigt ein gestauchtes Bild (links), die Linse zieht es wieder auf normale Breite (rechts).

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="black-bars-zoom-detection-zoom-vertical-image-position"></a>**Vertikale Bildposition** | Richtet das Bild oben oder unten aus. Mit „Eingebrannte Untertitel schützen“ bleiben Untertitel in den Balken sichtbar. |
| <a id="black-bars-zoom-detection-zoom-detect-hardcoded-black-bars"></a>**Im Video enthaltene schwarze Balken erkennen** | Bei **Ein** sucht der Renderer nach Balken im Videobild. Bei **Aus** bleibt die automatische Balkenerkennung aus. |
| <a id="black-bars-zoom-detection-zoom-crop-black-bars"></a>**Schwarze Balken abschneiden** | Bei **Ein** schneidet der Renderer erkannte Balken ab. Bei **Aus** dient die Erkennung nur zur Bestimmung des Bildbereichs. Die automatische Beschneidung braucht die Balkenerkennung. |
| <a id="black-bars-zoom-detection-zoom-follow-changing-black-bars"></a><a id="black-bars-zoom-detection-zoom-detection-stability-seconds"></a>**Wechselnden schwarzen Balken folgen** | **Ein** schneidet neu zu, wenn während des Videos wieder Balken erscheinen, etwa in IMAX-Filmen oder Zwischensequenzen. **Aus (Standard)** macht den Ausschnitt nach dem Start nie wieder enger. |
| <a id="black-bars-zoom-detection-zoom-protect-burned-in-subtitles"></a>**Eingebrannte Untertitel schützen** | Bei **Ein** kann der Renderer erkannte eingebrannte Untertitel aus ausgeblendeten Balken wieder anzeigen. Bei **Aus** wird ausgeblendeter Text in diesen Balken nicht wieder eingeblendet. |
| <a id="black-bars-zoom-detection-zoom-keep-a-stable-zoom"></a><a id="black-bars-zoom-detection-zoom-zoom-mode"></a>**Zoommodus** | **Einpassen** erhält den gesamten aktiven Inhalt. **Ausfüllen** bedeckt die Ausgabefläche und kann Bildinhalte abschneiden. **Nur kleine Balken füllen** füllt nur, wenn dabei höchstens etwa 5 % verloren gehen, sonst wirkt es wie **Einpassen**. Das Bild wird nie verzerrt. |
| <a id="black-bars-zoom-detection-zoom-black-threshold"></a>**Schwarzschwelle** | Höher erkennt auch dunkelgraue Balken, kann aber dunkle Bildteile für Balken halten. |
| <a id="black-bars-zoom-detection-zoom-anamorphic-lens"></a>**Anamorphot-Linse** | **Ein** staucht das Bild im Vollbild seitlich, damit es durch die Linse wieder richtig aussieht. Schwarze Balken werden dabei abgeschnitten, auch wenn **Schwarze Balken abschneiden** aus ist. Im Fenster bleibt das Bild normal. **Aus (Standard)** ist richtig, wenn du keine solche Linse hast. |
| <a id="black-bars-zoom-detection-zoom-lens-factor"></a>**Linsenfaktor** | Wie stark die Linse das Bild verbreitert. Der Wert steht meist in den Daten der Linse, üblich ist 1,33. Sind Kreise auf der Leinwand zu breit, erhöhe ihn etwas. Sind sie zu schmal, senke ihn. |

<a id="black-bars-zoom-detection-and-changing-aspect-ratios"></a>

## Erkennung bei wechselnden Bildformaten

Die Erkennung prüft Balken im Video selbst. Sie misst am Anfang und kann den Ausschnitt in den ersten 30 Sekunden noch korrigieren. Danach öffnet er sich nur noch, wenn mehr Bild erscheint. Dunkle Szenen lösen so keine Sprünge aus. Mit **Wechselnden schwarzen Balken folgen** schneidet sie auch neu zu, wenn die Balken zurückkommen.

Bei einem Breitbildfilm auf 16:9 behält **Einpassen** das ganze Bild. **Ausfüllen** kann links und rechts etwas abschneiden. Der Untertitelschutz kann erkannten Text am Bildschirmrand wieder einblenden. Separate Untertitelspuren laufen über den Player.

![Wechselnden schwarzen Balken folgen auf einem 21:9-Bildschirm: Bei Off (Aus) bleibt das Bild nach einer IMAX-Szene klein](images/changing-bars-719x275.webp)

**Wechselnden schwarzen Balken folgen** auf einem 21:9-Bildschirm: Bei **Off** (Aus) bleibt das Bild nach einer IMAX-Szene klein. Bei **On** (Ein) füllt es den Bildschirm wieder.

---

[← Verarbeitung](DE-Processing.md) · [Skalierung →](DE-Scaling.md)
