# Zwergenstadt mit Distrikten und Werkhöfen

Stand: 2026-12-01. Dieses Dokument beschreibt zuerst den Zustand vor dem Umbau (Elfenstadt als Vorbild, alte Zwergenstadt) und danach den neuen Plan, so wie er im Quelltext steht. Alle Maße sind Blöcke, Winkel stehen im Bogenmaß oder in Grad (0 Grad = Richtung +x, gegen den Uhrzeigersinn). Quellen: `AdventureMod/03_Bauwerke/City.cpp`, `Werkhoefe.cpp`, `AdventureSDK/Cw/Bauteile.cpp`, `Gewaesser.h`, `Stationen.cpp`.

## 1. Zustand vor dem Umbau

### 1.1 Elfenstadt (das Vorbild)

Die Elfenstadt besteht aus einem Mutterbaum in der Mitte, sechs geschwungenen Alleen, geschwungenen Ringwegen, Baumhäusern mit Hängebrücken und einem Wald dazwischen. Die Stadtviertel sind keine Kreisringe, sondern unregelmäßige, große Flächen (Ellipse mit gewelltem Rand, `EDist`). Jedes Viertel hat eine Art: Arbeitsviertel, Händlerviertel, Alchemieviertel, Tempelviertel, Tierviertel oder Hof. Ein Viertel bekommt einen Platz in der Mitte, Bauwerke (Marktstände, Alchemistenhaus, Tempel), Gehege, Felder, Gärten, Wege zu jeder Tür und eigene Bodenfarben. Die Bewohner sind große Elfen, die auf den Wegen wandern. Die Viertel erscheinen auf der Weltkarte mit Namen (`MapLabels`).

### 1.2 Zwergenstadt (alt)

Die alte Zwergenstadt war ein Ringsystem: Festung in der Mitte (Platz bis Radius 106), danach Ringstraßen bei den Radien 110, 185, 260 und so weiter (Abstand 75) bis zur Gasse an der Mauer, acht Radialstraßen im Abstand von 45 Grad, vier Tore, Mauertürme, vier Brunnen, ein Landeplatz. Die Viertel waren kleine Blobs (Radius etwa 40 bis 80) im zweiten Ringband, die Werkstätten vier kleine Häuser im ersten Band (Schmiede, Zimmerei, Weberei, Schmiede mit je drei Stationen). Zwei Reihen Häuser füllten jedes Ringband, dazwischen lagen verstreut 70 bis 80 kleine Höfe. Es gab keinen eigenen Bodenbelag je Viertel und keine wandernden Bewohner, nur Händler und Tiere.

```
alt:   Festung  |  Ring 110  |  Ring 185  |  Ring 260 ...  (jedes Band: 2 Reihen Häuser,
       dazwischen kleine Blobs: Handel, Alchemie, Tempel, Tiere, Höfe, 3 Werkstätten)
```

## 2. Der neue Plan (Städte ab Radius 900)

Kleinere Zwergenstädte (Radius unter 900) behalten den alten Plan unverändert. Die Elfenstadt wird nicht angefasst (Abschnitt 8).

### 2.1 Distrikte

Der Mauerradius Rw (Stadtradius minus 10) wird in vier Zonen geteilt. Die Grenzen liegen bei 0,29, 0,55 und 0,80 von Rw und werden auf die nächste vorhandene Ringstraße gelegt (bei Radius 1170: 335, 635, 935). Die acht Sektoren zu 45 Grad zwischen den Radialstraßen ordnen die Distrikte an:

| Zone | Radius (bei R = 1170) | Sektoren | Distrikt |
|---|---|---|---|
| Festung | bis 114 | alle | Festung mit Platz, vier Brunnen |
| innen | 114 bis 335 | 7, 0, 1 (315 bis 90 Grad) | Handelsviertel, drei Marktplätze mit Hütten, Gärten |
| innen | 114 bis 335 | 2 (90 bis 135 Grad) | Tempelviertel, Tempel mit Statuen, Gärten |
| innen | 114 bis 335 | 3 (135 bis 180 Grad) | Alchemieviertel, Alchemistenhaus, Gärten, Feld |
| innen | 114 bis 335 | 4, 5, 6 | Wohnviertel |
| Mitte | 335 bis 635 | 1, 2, 3 (45 bis 180 Grad) | Handwerksviertel mit drei Werkhöfen |
| Mitte | 335 bis 635 | übrige | Wohnviertel |
| außen | 635 bis 935 | 5, 6 (225 bis 315 Grad) | Landwirtschaft, je Sektor vier Höfe (Gehege, Felder) |
| außen | 635 bis 935 | übrige | Wohnviertel |
| Rand | 935 bis Rw | alle | Wohnviertel, Landeplatz (bei 22,5 Grad) |

Ringstraßen gibt es nur noch an Distriktgrenzen und im Wohnviertel (Funktion `DwRingOn`). Im Handels-, Handwerks- und Landwirtschaftsdistrikt fehlen sie, damit dort große zusammenhängende Flächen entstehen. Die Radialstraßen bleiben und sind die Distriktgrenzen. Häuser stehen nur im Wohnviertel (zwei Reihen je Ringband wie bisher). Mauer, vier Tore, Türme, Landeplatz, Brunnen und Taxi bleiben.

Jeder Distrikt hat einen eigenen Bodenbelag: Handel Sandstein im Schachbrett, Handwerk Schiefer mit Rußflecken, Alchemie bemooste Platten, Tempel weißer Marmor mit Goldfugen alle 16 Blöcke, Wohnen Kies, Landwirtschaft natürlicher Boden. Die Werkhöfe haben einen eigenen Hofbelag (Schmiede rußiges Pflaster, Sägewerk Sägemehl und Rinde, Weberei helles Pflaster). Die Distrikte stehen mit Namen auf der Weltkarte: Handelsviertel, Tempelviertel, Alchemieviertel, Handwerksviertel, Wohnviertel, Landwirtschaft und je Werkhof sein Name.

### 2.2 Skizze (Norden unten, wie in der Vorschau)

```
              Wohnviertel (Rand 935 bis Rw)
        +---------------------------------------+
        |   Landwirtschaft (s5, s6)             |
        |      Höfe: Gehege, Felder             |
        |-------- Ring 935 / 635 --------------|
        |  Handwerksviertel (s1, s2, s3)        |
        |   [Weberei]  [Sägewerk ~~~]  [Schmiede]|
        |-------- Ring 335 ---------------------|
        | Alchemie | Tempel | Handel (3 Plätze)  |
        |        Festung (Radius 114)           |
        +---------------------------------------+
```

### 2.3 Rechengrundlage

Alles ist aus Weltsamen, Stadtmitte und Radius berechnet. Zufall kommt nur aus den vorhandenen Hashfunktionen (`Hash`, `U`). Dieselbe Planung läuft im Client und im Server (`StampZone` im Zonen-Thread). Neue Plan-Felder: `dwNew`, `dwG[3]`, `yards`, `brooks`, `dwLabels`.

## 3. Die drei Werkhöfe

Jeder Werkhof liegt in der Mitte seines Sektors (Sektor 1 Schmiede, 2 Sägewerk, 3 Weberei), das Haupthaus blickt zur Stadtmitte. Die Gebäude entstehen im Code (`Werkhoefe.cpp`, kein .cub) aus den neuen SDK-Bauteilen. Sie sind zonenübergreifend: `StampPiece` schneidet sie an Zonengrenzen zu, ein Hof darf also über Zonen reichen. Die Stationen sind native 0x188-Objekte auf Bodenhöhe (Fuß = erster Luftblock), erreichbar vom Eingang aus und frei von Modellblöcken (geprüft in `Werkzeuge/werkhoefe_vorschau.cpp`).

| Werkhof | Gebäude (x, y, z) | Grundstück | Stationen |
|---|---|---|---|
| Große Schmiede | 96 x 62 x 60 | etwa 165 x 127 | 8 Öfen, 8 Ambosse, 8 Anpassungsbänke |
| Sägewerk am Mühlbach | 84 x 64 x 38 | etwa 209 x 119 | 8 Sägen, 8 Werkbänke |
| Weberei | 88 x 58 x 44 | etwa 181 x 109 | 8 Webstühle, 8 Spinnräder |

Schmiede: offene Halle aus Stein mit Säulengang, Schieferdach, 16 Blöcke breiter Rauchfang über einer Gemeinschaftsesse (Feuergrube mit Glutblöcken) und einem etwa 35 Blöcke hohen Schornstein, acht Kaminzüge mit Schornsteinen an der Rückwand, Löschtröge, Kohlekästen, Laternen. Sägewerk: Holzhalle mit Schindeldach, Wasserrad (Achse durch die Vorderwand, Zahnrad innen, Kurbelstange zum Sägegatter mit Stamm auf dem Schlitten), Brett- und Rundholzstapel, Steg über den Bach. Weberei: Erdgeschoss aus Stein mit Torbögen, Obergeschoss in Fachwerk, steiles Ziegeldach, Treppe, Stoffballenregale in beiden Geschossen, Schafgehege und Feld neben dem Hof. Zusätzlich stehen Kleinteile im Hof: Kohlebunker, Erzlager, Holzlager, Bretterlager, Trockengestell, Färbebottiche. Ein Weg führt vom Hofeingang zur nächsten Radialstraße.

### 3.1 Mühlbach und Wasserrad

Der Bach ist ein künstlicher Lauf (`Cw::Gewaesser`): Mittellinie mit Windungen außerhalb des Gebäudes, gerade im Bereich des Sägewerks (Rinne y 8 bis 16 im Modell, Halbbreite 4), runde Teiche (Radius 9) an beiden Enden, Steinufer 1 bis 2 Blöcke breit. Beim Bauen einer Zone gräbt `Cw::Welt::KanalSaeule` jede Wasserzelle: Bett aus Fels (Typ 3) bei Boden minus 3, zwei Lagen Wasser (Typ 2, Farbe 70, 120, 190) bei Boden minus 2 und minus 1, darüber Luft. Das entspricht dem Aufbau der nativen Flüsse. Blöcke des Gebäudes (Wasserrad, Steg, Pfeiler) bleiben erhalten, weil `placeStructure` Blöcke mit Flag 0x40 nicht überschreibt. Das Wasser fließt im Spiel nicht (statische Blöcke), der Lauf liegt als Kanal zwischen zwei Teichen. Das Wasserrad steht still: Voxelmodelle lassen sich nicht drehen, ohne ein natives animiertes Objekt zu bauen.

## 4. SDK-Erweiterungen

Neu in `AdventureSDK/Cw` (Tabelle in `AdventureSDK/README.md`):

1. `Bauteile`: Raster und Bauteile (Quader, Wände, Fachwerk, Dächer, Zylinder, Schornstein, Treppe, Wasserrad, Stapel, Regale) als reine Rechnung, linuxtauglich.
2. `Gewaesser`: Läufe, Becken, Zellklassen.
3. `Stationen`: Typtabelle der nativen Stationen und `Setze`. `City::PushObjRaw` ruft jetzt `Cw::Stationen::Setze`.
4. `Welt::KanalSaeule`: Kanalstück in eine Säule schreiben.

## 5. Mehrfach herstellen (Batchcrafting)

Stand 2026-12-01 (zweite Fassung, nach der Fehlermeldung "das Batchcrafting 50 auf einmal funktioniert nicht"):

1. Grenze: `BatchActions::Limit()` liefert 50 (nativ) oder 999, wenn die Zusatzmod UnlimitedItemStacks aktiv ist (Option `zusatz_unlimitedstacks`, `Zusatzmods::g_an[kStapel]`). Mit der Mod entfällt die native Prüfung vollständig, 999 ist die Obergrenze je Serie.
2. Auslöser: Strg, Umschalt und H (Spieltakt, bei geschlossener Chatzeile) starten eine Serie mit so vielen Runden, wie Zutaten und Grenze erlauben; läuft schon eine, bricht dieselbe Taste sie ab. Der Chatbefehl `/serie [n]` (Aliase `/batch`, `/herstellen`) startet n Runden, `/serie stop` bricht ab. Die Befehle sind im Verteiler `Cw::Befehle` angemeldet (Protokollzeile `[Serie] Chatbefehle ... angemeldet`). Neu (2026-12-01): Umschalt halten + native Herstelltaste startet die Serie, unten Mitte steht eine Hinweiszeile mit Stand "Serie n/m", und jede erkannte Taste steht im Protokoll; Einzelheiten und Ursachenanalyse in `Doku\SERIE.md`.
3. Was das Spiel beim Herstellen wirklich tut (Cube.exe disassembliert): Je Bild prüft `GameController::update` (0x48F183 bis 0x48F229), ob das Herstellfenster sichtbar ist (Knoten GC+0x800AD4) und das Rezept-Widget (GC+0x800964) die Herstelltaste meldet (Byte +0x3C4; das Widget setzt es nur, wenn das Rezept bekannt ist, alle Zutaten da sind und das Ergebnis passt). Dann wird der Fortschritt GC+0x1000E78 auf 0 gesetzt und das gewählte Rezept (Widget+0x16C) nach GC+0x1000E7C kopiert (0x4685E0, kopiert auch die Zutatenliste ab +0x11C). Danach steigt der Fortschritt je Bild um dt[ms] mal 0,001; bei 1,0 (also nach einer Sekunde) wird er auf -1 gesetzt und 0x4709C0 schließt die Runde ab (Platzprüfung 0x43E4A0, Zutaten abziehen, Ergebnis ins Inventar 0x46EBE0, Ton, Meldung). Bei geschlossenem Fenster steht der Fortschritt still.
4. Ursache des Fehlers: Die alte Fassung rief 0x4709C0 in einer Schleife im selben Bild auf. Das umging die Prüfungen des Widgets, las das Rezept der letzten fertigen Runde statt des gewählten (vor der ersten Runde ist es leer, dann kam nur die Chatzeile "open a crafting station ... let one round finish first", die nicht ins Protokoll geht) und verglich den Bestand mit einem Gegenstand ohne das Flag +0xE Bit 0, das 0x4709C0 bei Ausrüstung setzt (Abbruch nach der ersten Runde).
5. Neue Ablaufsteuerung (Zustandsautomat `BatchActions::SeriesTick`, je Bild): Rezept und Voraussetzungen prüfen, den "Taste gedrückt"-Schritt des Spiels nachmachen (Fortschritt 0, Rezept kopieren), warten bis der Fortschritt wieder -1 ist (das Spiel schließt selbst ab, mit Balken, Ton und Meldung), Bestand vergleichen, nächste Runde. Abbruch bei fehlenden Zutaten, geschlossenem Fenster, Tragegrenze, anderem Rezept, Zeitüberschreitung (8 s je Runde) und wenn das Spiel nichts gutschreibt. Jede Ablehnung und jedes Ergebnis erscheint als Chatzeile und als Protokollzeile `[Serie] ...`. `0x4709C0` wird nicht mehr selbst aufgerufen.
6. Mehrspieler (Regel 14): kein Einzelspieler-Vorbehalt mehr. Weder die Bildschirmlogik noch das Widget noch 0x4709C0 fragen einen Netzzustand ab, und das Inventar der Figur liegt im Client. Wo das Spiel im Mehrspieler herstellen kann, kann es die Serie ebenso. Das Mehrfach-Kaufen (`BuyHovered`) bleibt vorerst Einzelspieler (offener Punkt, wird nicht ausgelöst).
7. Alle Stationsarten (Ofen, Amboss, Spinnrad, Webstuhl, Säge, Werkbank, Lagerfeuer) öffnen dasselbe native Herstellfenster, nur die Rezeptliste unterscheidet sich (Stationscode im Rezept). Die Serie liest Rezept und Fortschritt des Fensters und kennt keine Station.

## 6. Bewohner

Die Zwergenstadt hat untote Zwerge als Bewohner: Vorlagen `Strukturen\Mobs\zwerg-untot-m1..m5.mob` und `-w1..w5.mob` (gesucht auch in Unterordnern; Feindlichkeit wird auf 3 gesetzt, wie bei den Elfen; wandernd). Sie wandern über Radialstraßen, Ringstraßen, Viertelwege, die Hofwege und den Vorplatz vor dem Tor jedes Werkhofs (Handwerk) und in einem Ring um die Plätze der Handelsgebiete (Markt). Es gelten die Regeln der Elfen: bis zu 18 im Umkreis von 160 Blöcken um den Spieler, höchstens 40, Spawn 30 bis 150 Blöcke vom Spieler. Fehlen die Dateien, kommen native Zwerge (Rasse 9 und 10, Größe 1,0) und alle 60 s wird erneut gesucht. Das Protokoll nennt einmalig `[Stadt] Untote Zwerge: N Vorlagen`.

Ursache des Fehlers "die untoten Zwerge spawnen nicht": `DwarfResidents` rief nur `SpawnRaceAt` für die nativen Rassen auf und las die .mob-Dateien nie. Im Mehrspieler gab es gar keine wandernden Zwerge, weil der Client sie ausließ und der Server nur die Hochelfen setzte.

Einzelspieler: `PopulateTick` (Spielthread, `DwarfResidents`). Mehrspieler: der Server setzt sie in `ServerResidents` (aus `ServerElfResidents` verallgemeinert, je Volk eine Gruppe): Spawnhöhe vom Boden des Servers, Feindlichkeit 3 und Radius 600 je Takt, Rückholung nach einem Sturz. Händler, Alchemist, Tiere und Vogelscheuchen kommen wie bisher aus den Distrikt-Inhalten.

## 7. Prüfwerkzeuge

1. `Werkzeuge/werkhoefe_vorschau.cpp` und `.py`: schreibt die Gebäude als .cub und rendert Draufsicht, Grundriss (Dach abgeschnitten), Vorderansicht, Seitenansicht und Isometrie als PNG; prüft Stationen auf Kollision und Erreichbarkeit.
2. `Werkzeuge/stadttest.sh` und `stadttest.cpp`: übersetzt den Planungsteil der `City.cpp` nativ unter Linux und liefert eine Prüfsumme über den ganzen Plan und über die Bodenschicht von neun Zonen sowie bei Zwergen Kollisionsprüfung und eine Stadtkarte (`stadtkarte.py`).
3. `Werkzeuge/pruefe.sh` für die Syntaxprüfung neuer Dateien.

## 8. Elfenstadt unverändert

Die Elfenplanung (`BuildElf`, der Elfenzweig von `FillDistrict`, alle `Hash`-Aufrufe) ist nicht geändert; neue Felder sind für Elfen leer oder aus (`angOn = false`). Geprüft mit `stadttest`: Prüfsumme des Plans und der Bodenschicht (Zonen um die Mitte, Boden und Brückenschicht) vor und nach dem Umbau für fünf Elfenstädte (Radien 300, 600 und 1170, fünf Mitten, fünf Samen) bitgleich; ebenso für zwei Zwergenstädte unter Radius 900 (Radius 500 und 800, alter Plan).

## 9. Offene Risiken

1. Nicht im Spiel getestet: es gab keine Spielinstanz. Geprüft sind Plan, Gebäude und Prüfsummen nativ unter Linux sowie die Übersetzung des MinGW-Builds.
2. Wasser: Block-Flag und Farbe des Wassers sind nach dem Vorbild von Bergdorf geschrieben; ob die Beleuchtung der neuen Säulen sofort stimmt, zeigt erst das Spiel.
3. Stationen im Herstellfenster: Reichweite und Öffnen sind wie bei den bisherigen Werkstätten, aber nicht für die neuen Hofgrößen im Spiel belegt.
4. Untote Zwerge im Mehrspieler und die Serie im Mehrspieler sind nicht im Spiel getestet. Die Köpfe und Körper der .mob-Dateien (Teile\Zwerge\*.cub) müssen auf Client und Server unter `Strukturen\Mobs` liegen (feste Modellnummern, `ModelIds`).
5. Das Wasserrad dreht sich nicht.


## Stand 2026-12-01 (Nachtrag)

- **Fluss durch die Stadt:** Der Muehlbach am Saegewerk wird als Stadtfluss bis hinter die Mauer verlaengert (`PlanRiver` in City.cpp, DP ueber den seitlichen Versatz, weicht allen Bauwerken aus). In der Mauer liegen an beiden Kreuzungen Gitterdurchlaesse (Bogenoeffnung, Gitterstaebe aus dunklen Bloecken mit Luecken, Mauer darueber geschlossen, Wehrgang bleibt). Strassen und Fussweg ueberqueren den Fluss ueber Bruecken mit Gelaender; das Ufer hat eine niedrige Bruestung. Ausserhalb der Mauer endet der Graben in einem Teich.
- **Handwerksviertel:** `Zwergenbauten.cpp` (Werkstatt mit Dachboden und Treppe, Koehlerei, Lagerschuppen, Erzhalde) dicht um die drei Werkhoefe (`FillCraft`). Alle Treppen, Tueren und Fenster entstehen mit `Cw::Zugang` und bestehen `Zugang::Pruefe` (0 Fehler).
- **Requisiten:** Faesser, Kisten, Holzstapel, Erzloren mit Gleis, Ambosse, Steinbaenke, Pilzbeete, Banner und Moosflecken an den Strassenraendern (LayerDwarf).
- **Oberflaechen:** keine Muster mehr (Regel 15), siehe `Cw::Material`.
- **Offen:** Brunnen mit Wasser, Terrassen mit Treppen im Wohnviertel, gewachsene Plaetze; Geländegefaelle entlang des Flusses ist nicht geprueft (Stadtboden liegt auf einer Hoehe).
