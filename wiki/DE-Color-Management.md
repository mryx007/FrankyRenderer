[English](Color-Management.md) · **Deutsch** · [中文](ZH-Color-Management.md) · [Русский](RU-Color-Management.md)

[Startseite](DE-Home.md) · [Menü bedienen](DE-Using-the-menu.md) · [Quellen](DE-Sources.md)

**Menüpfad** Farbe > Kalibrierung. Hier passt du die Farben an deinen Bildschirm an.

**Auf dieser Seite**

- [Typische Situationen](#color-management-examples)
- [Bildschirm](#color-management-display)
- [ICC-Profil](#color-management-icc-profile)
- [3D-LUT](#color-management-3d-lut)
- [HDR-3D-LUT](#color-management-hdr-3d-lut)

<a id="color-management-examples"></a>

## Typische Situationen

Beispiele aus dem Alltag. Ändere jeweils nur eine Einstellung und vergleiche dieselbe Szene.

| Situation | Einstellung | Worauf achten? |
| --- | --- | --- |
| Du hast deinen Monitor mit einem Messgerät kalibriert, etwa mit DisplayCAL. | [ICC-Profildatei](#color-management-icc-profile-icc-profile-file) wählen und [ICC-Profil aktivieren](#color-management-icc-profile-enable-icc-profile) **Ein**. | Dieselbe Korrektur nicht zusätzlich per 3D-LUT oder im Grafiktreiber. |
| Monitor mit großem Farbraum: Gesichter wirken rot, Rasen leuchtet neongrün. | [Display-Farbraum](#color-management-display-display-gamut) passend einstellen, etwa **P3-D65**. | Nur im nativen Modus des Monitors, nicht im sRGB-Modus. |
| Der Fernseher ist für den dunklen Raum auf Gamma 2.4 eingestellt. | [Display-Gamma](#color-management-display-display-gamma) **2.40**. | Der Wert muss zur Einstellung des Fernsehers passen. |
| OLED-Fernseher mit Display-Gamma **BT.1886**. | [Display-Kontrast](#color-management-display-display-contrast) **0**. | 0 steht für unendlichen Kontrast. |
| Der Monitor arbeitet mit Gamma 2.2, Filme sollen wie auf einem 2.4-Bildschirm wirken. | [Display-Gamma](#color-management-display-display-gamma) **2.20**, [SDR-Gamma-Verarbeitung](#color-management-display-sdr-gamma-processing) **2.40**. | Dunkle Szenen werden etwas satter. |
| HDR-Filme auf einem SDR-Monitor sollen im dunklen Raum kräftiger wirken. | [HDR-zu-SDR-Gamma-Verarbeitung](#color-management-display-hdr-to-sdr-gamma-processing) **2.40**, oder **Wie SDR**, um den SDR-Wert zu übernehmen. | Derselbe Wert wie Display-Gamma ändert nichts. |
| Ein Film soll mit einer eigenen Farb-LUT laufen. | [LUT aus dem Videoordner](#color-management-3d-lut-lut-from-video-folder) **Ein**, **Film.cube** neben **Film.mkv** legen. | [3D-LUT aktivieren](#color-management-3d-lut-enable-3d-lut) muss eingeschaltet sein. |

<a id="color-management-display"></a>

## Bildschirm

Unter **Strg+J** siehst du das Quellgamma und, soweit verfügbar, das Ausgabegamma.

**Display-Farbraum**

![Auf einem P3-Bildschirm ohne eigenen sRGB-Modus: Mit BT.709 wirken die Farben zu kräftig, mit P3-D65 stimmen sie](images/display-gamut-719x219.webp)

Auf einem P3-Bildschirm ohne eigenen sRGB-Modus: Mit **BT.709** wirken die Farben zu kräftig, mit **P3-D65** stimmen sie.

**Farbräume im Vergleich**

![Die Farbräume im Vergleich](images/gamut-triangles-629x415.webp)

Die Farbräume im Vergleich. Ein größeres Dreieck enthält mehr Farben.

**Display-Gamma**

![Die Kurven für Display-Gamma in der dunklen Hälfte: Eine höhere Zahl macht dunkle Stellen dunkler](images/gamma-curves-719x310.webp)

Die Kurven für **Display-Gamma** in der dunklen Hälfte: Eine höhere Zahl macht dunkle Stellen dunkler.

**Anteil an BT.2020**

![So viel von BT.2020 decken die kleineren Farbräume ab](images/gamut-coverage-719x79.webp)

So viel von BT.2020 decken die kleineren Farbräume ab.

**BT.1886 und Bildschirmkontrast**

![Berechnete dunkle Töne mit BT.1886 bei drei Bildschirmkontrasten: Je kleiner der Kontrast, desto stärker werden dunkle Stellen aufgehellt, damit Details sichtbar bleiben](images/display-contrast-719x260.webp)

Berechnete dunkle Töne mit BT.1886 bei drei Bildschirmkontrasten. Je kleiner der Kontrast, desto stärker werden dunkle Stellen aufgehellt. So bleiben Details sichtbar.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="color-management-display-display-gamut"></a>**Display-Farbraum** | Die Farben, die dein Bildschirm zeigt. Nicht verfügbar, solange ein ICC-Profil genutzt wird. **BT.709** (Standard) passt für normale Monitore und Fernseher im sRGB-Modus. **P3-D65 (Display P3)** passt für Bildschirme mit großem Farbraum im nativen Modus; so wirken Farben nicht übersättigt. **BT.2020** nur für Bildschirme, die ihn wirklich abdecken. **DCI-P3 (DCI white)** ist für Kinoprojektoren; sein Weiß wirkt auf einem Monitor grünlich. **SMPTE C** und **EBU / PAL** sind für alte NTSC- und PAL-Röhrenbildschirme. |
| <a id="color-management-display-display-gamma"></a>**Display-Gamma** | Wie der Bildschirm das Signal dekodiert, z. B. 2.4 bei vielen TVs. Wird genutzt, wenn HDR auf SDR umgerechnet wird, und von der SDR-Gamma-Verarbeitung. |
| <a id="color-management-display-display-contrast"></a>**Display-Kontrast** | Für BT.1886: der gemessene Kontrast des Bildschirms, z. B. 1000 für 1000:1. 0 bedeutet unendlich (OLED), dann entspricht BT.1886 genau 2.40. |
| <a id="color-management-display-sdr-gamma-processing"></a>**SDR-Gamma-Verarbeitung** | Aus lässt SDR unverändert. Sonst sieht SDR auf dem Bildschirm wie diese Gamma aus. |
| <a id="color-management-display-hdr-to-sdr-gamma-processing"></a>**HDR-zu-SDR-Gamma-Verarbeitung** | Dasselbe für HDR auf einem SDR-Bildschirm: Das tongemappte Bild sieht wie die gewählte Gamma aus. **Aus** lässt es wie tongemappt, **Wie SDR** folgt der SDR-Gamma-Verarbeitung. |

<a id="color-management-icc-profile"></a>

## ICC-Profil

Ein ICC-Profil beschreibt die Farbwiedergabe des Displays. Beheben mehrere aktive Korrekturen dieselbe Abweichung, kann die Wirkung zu stark ausfallen.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="color-management-icc-profile-icc-profile-file"></a>**ICC-Profildatei** | Das ICC- oder ICM-Farbprofil des Bildschirms. Wähle es, bevor du die ICC-Korrektur aktivierst. |
| <a id="color-management-icc-profile-enable-icc-profile"></a>**ICC-Profil aktivieren** | **Ein** korrigiert die Farben bei SDR-Ausgabe mit einem gültigen ICC-Profil. **Aus** lässt diese Korrektur weg. |
| <a id="color-management-icc-profile-icc-rendering-intent"></a>**ICC-Wiedergabeabsicht** | Legt fest, wie das ICC-Profil Farben in den Farbumfang des Bildschirms überführt. |

<a id="color-management-3d-lut"></a>

## 3D-LUT

Eine 3D-LUT ersetzt Eingabefarben durch andere Farben. Bei **LUT aus dem Videoordner** passt etwa **Film.cube** zu **Film.mkv**.

![Beispiel für eine 3D-LUT, die helle Stellen wärmer macht](images/lut-719x219.webp)

Beispiel für eine 3D-LUT, die helle Stellen wärmer macht.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="color-management-3d-lut-lut-file"></a>**LUT-Datei** | Eine 3D-LUT-Datei im Format .cube. Wähle sie, bevor du die LUT-Verarbeitung aktivierst. |
| <a id="color-management-3d-lut-enable-3d-lut"></a>**3D-LUT aktivieren** | **Ein** wendet die 3D-LUT an der Stelle an, die der LUT-Typ festlegt. **Aus** überspringt sie. |
| <a id="color-management-3d-lut-lut-from-video-folder"></a>**LUT aus dem Videoordner** | **Ein** sucht neben dem Video zuerst eine gleichnamige .cube-Datei, sonst eine einzelne im Ordner. Bei **Aus** oder ohne eindeutigen Treffer gilt die gewählte LUT-Datei. **3D-LUT aktivieren** muss eingeschaltet sein. |
| <a id="color-management-3d-lut-lut-type"></a>**LUT-Typ** | Standard behält die SDR-Kalibrier-LUT. Normalisiert nutzt lineares RGB; Konvertierung ersetzt Farbumrechnung, Tone Mapping und ICC. Muss zur LUT passen. |

<a id="color-management-hdr-3d-lut"></a>

## HDR-3D-LUT

Diese LUT gilt, wenn FrankyRenderer HDR ausgibt, zum Beispiel zum Kalibrieren eines HDR-Bildschirms.

| Einstellung | Was sie bewirkt |
| --- | --- |
| <a id="color-management-hdr-3d-lut-hdr-lut-file"></a>**HDR-LUT-Datei** | Wählt eine 3D-LUT im Format .cube für die HDR-Ausgabe. Sie muss für ein PQ-BT.2020-Signal gemacht sein; eine LUT für SDR passt hier nicht. |
| <a id="color-management-hdr-3d-lut-enable-hdr-3d-lut"></a>**HDR-3D-LUT aktivieren** | Für Windows-HDR-Ausgabe. **Ein** wendet die HDR-LUT auf das fertige PQ-BT.2020-Signal an. SDR-Ausgabe ändert sie nicht, dafür ist die [3D-LUT](#color-management-3d-lut) oben zuständig. |

---

[← Farbanpassung](DE-Color-Adjustment.md) · [HDR und Farbzuordnung →](DE-HDR-and-Color-Mapping.md)
