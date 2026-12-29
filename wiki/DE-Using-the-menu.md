[English](Using-the-menu.md) · **Deutsch** · [中文](ZH-Using-the-menu.md) · [Русский](RU-Using-the-menu.md)

[Startseite](DE-Home.md) · [Menü bedienen](DE-Using-the-menu.md) · [Fehlerbehebung](DE-Troubleshooting.md)

<a id="einstellungen-finden-und-ändern"></a>

## Das Menü auf einen Blick

![Das Menü mit Nummern](images/menu-overview-719x297.webp)

1. **Seiten:** Die Symbole oder der Seitenname öffnen eine andere Seite.
2. **Profil:** welches [Profil](DE-Profiles.md) du änderst. **Haupt** ist das normale.
3. **Qualität:** schneller Einstieg mit **Schnell**, **Standard** oder **Hohe Qualität**.
4. **Suche:** Strg+F drücken und ein Wort tippen.
5. **Zurücksetzen:** diese Seite oder alles. Der runde Pfeil neben einem geänderten Wert setzt nur diesen zurück.
6. **ⓘ** Mit der Maus darauf zeigen, dann steht da, was die Einstellung macht.
7. **Bereich:** der kleinste und größte erlaubte Wert.
8. **Zahl:** eintippen oder Minus und Plus benutzen.

Probiere Änderungen im laufenden Video aus. **OK** behält sie, **Abbrechen** nimmt sie zurück.

<a id="using-the-menu-examples"></a>

## Typische Situationen

Beispiele aus dem Alltag.

| Situation | Einstellung | Worauf achten? |
| --- | --- | --- |
| Du suchst eine Einstellung, weißt aber nicht, wo sie steht. | Strg+F drücken und ein Wort tippen, etwa **Balken** oder **Gamma**. | Leere die Suche, um zurück zur Seite zu kommen. |
| Du hast zu viel verstellt und das Bild sieht seltsam aus. | Runder Pfeil neben der Einstellung oder **Seite zurücksetzen**. | **Alles zurücksetzen** betrifft die ganze Anzeige. |
| Du willst nichts selbst einstellen, aber mehr Qualität. | Neben **Qualität** auf **Hohe Qualität** wechseln. | Ruckelt es, zurück auf **Standard**. |
| Du willst eine Änderung erst ausprobieren. | Einstellung ändern, im laufenden Video prüfen, dann **OK** oder **Abbrechen**. | **Abbrechen** stellt den vorherigen Stand wieder her. |

## Menü im Überblick

| Seite | Register und Themen |
| --- | --- |
| Allgemein | Ausgabe, Bildanalyse, Anzeige, Diagnose, Hintergrund und Darstellung |
| Verarbeitung | Bildbereinigung, Deinterlacing, Dithering sowie schwarze Balken und Zoom |
| Skalierung | Fertige Filter und eigene Filter nach Rolle |
| Farbe | Bildregler und Kalibrierung |
| HDR | Ausgabe, Spitzenerkennung, Tone Mapping, Gamut Mapping und Tonwertkorrektur |
| Shader | Shaderliste, Reihenfolge und Einstellungen je Shader |
| Profile | Haupt und Bildschirme, Profile für Ordner, Dateien und Videoarten, Einstellungsdatei |
| Tastenkürzel | Tasten für Einstellungen und Renderer-Aktionen |

## Mehr zum Menü

<details>
<summary>Was genau wird zurückgesetzt?</summary>

- **Seite zurücksetzen:** die aktuelle Seite.
- **Alles zurücksetzen** bei **Haupt:** der gewählte Bildschirm.
- **Alles zurücksetzen** in einem anderen Profil: Das Profil bekommt neutrale Einstellungen.
- **Shader zurücksetzen:** die Werte des gewählten Shaders.

</details>

<details>
<summary>Was bedeuten Gemessen und Benutzerdefiniert?</summary>

- **Diesen PC messen** prüft die Last auf deinem Bildschirm und deiner GPU, mit aktiven Shadern, Schärfung und Smooth Motion.
- **Gemessen** zeigt, dass die Auswahl so entstanden ist.
- **Benutzerdefiniert** erscheint, sobald du etwas änderst. Deine Werte bleiben erhalten, während du Vorgaben ausprobierst.

</details>

<details>
<summary>Warum ist eine Einstellung ausgegraut?</summary>

- Sie braucht einen anderen Schalter, einen Filter oder einen anderen Verarbeitungsweg.
- Bei eigenen Filtern wählst du zuerst den **Anwendungsbereich**. Nur dessen Einstellungen sind zu sehen.

</details>

<details>
<summary>Wie gebe ich Zahlen ein?</summary>

- Enter, Tab oder das Verlassen des Felds übernimmt den Wert.
- Escape stellt den alten Wert wieder her.
- Manche Einstellungen nehmen auch Kommazahlen.

</details>

<details>
<summary>Wann schließt sich das Menü?</summary>

- Wenn eine andere Datei geöffnet oder der Player geschlossen wird.
- Der Player bleibt bei offenem Menü bedienbar.
- **Abbrechen** stellt auch geänderte Profile wieder her.

</details>

<details>
<summary>Wie ändere ich Aussehen und Sprache?</summary>

- **Allgemein > Darstellung:** Design, Akzentfarbe, eigene Farben, Sprache und Sidebar. Am Video ändert sich nichts.
- **Letzte Seite merken** stellt auch Registerkarte und Scrollposition wieder her.
- Das Menü lässt sich vergrößern und verkleinern und merkt sich die Größe.

</details>

<details>
<summary>Wie sichere ich meine Einstellungen?</summary>

- **Import** und **Export** stehen auf der Seite Profile. Die Settings.ini enthält Bildschirmeinstellungen, Profile und die eigene Qualität.
- Import ersetzt die aktuellen Einstellungen. Externe Dateien sicherst du getrennt.
- Mehr dazu: [Einstellungen sichern und wiederherstellen](DE-Profiles.md#einstellungen-sichern-und-wiederherstellen).

</details>

## Begriffe

**Luminanz** bezeichnet Helligkeit und wird bei HDR in Nits angegeben. **Chroma** trägt die Farbinformation. **Farbraum** bezeichnet den darstellbaren Farbumfang. Tone Mapping passt den Helligkeitsumfang an, Gamut Mapping den Farbumfang. **Ringing** zeigt sich als Saum an Kanten. **Banding** sind sichtbare Stufen in Verläufen. Debanding glättet vorhandene Stufen, Dithering kaschiert Rundungsstufen bei der Ausgabe.
