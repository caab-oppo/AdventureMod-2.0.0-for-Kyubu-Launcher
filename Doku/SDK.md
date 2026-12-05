# AdventureSDK (`src/Cw`): die Funktionsbibliothek des AdventureMod

Die Bibliothek liegt seit Version 2.2 unter `src/Cw.h` und `src/Cw/`, die Strukturheader des Spiels unter `src/Spiel/`. Includes werden relativ zu `src/` geschrieben (`"Cw.h"`, `"Cw/Material.h"`).

Das AdventureSDK ist die einzige Stelle, an der der AdventureMod mit dem Spiel und mit dem Loader kyubu spricht. Jeder Baustein bindet nur `Cw.h` ein. Der Namensraum heißt `Cw` (Cube World); die Typen des Spiels stehen weiter im Namensraum `cube`.

## 1. Welche Regeln gelten für die Pflege?

1. Eine neue Spielstelle wird zuerst im SDK angelegt und erst danach in einem Baustein benutzt.
2. Was mehr als ein Baustein vom Spiel braucht, gehört in das SDK und nicht als Kopie in die Bausteine.
3. Kein Baustein schreibt selbst in den Spielcode. Jeder Eingriff läuft über `Cw::Hook` und damit über kyubu.
4. Kein Baustein ruft kyubu selbst auf. Ereignisse, Kanäle und Optionen laufen über `Cw::Takt`, `Cw::Netz` und `Cw::Kern`. Optionen werden mit `Cw::OptionBool(key, fallback)` gelesen; `Cw::BeiOptionGeaendert(fn)` meldet Änderungen nach dem Start (kyubu-Ereignis `config.changed`, Hauptthread, wiederholbar).
5. Ändert sich eine Schnittstelle des SDK, werden im selben Schritt alle Aufrufer nachgezogen und das ganze Projekt neu gebaut.

## 2. Woraus besteht das SDK?

| Datei | Inhalt | Früher |
|---|---|---|
| `Cw/Kern` | Verbindung zu kyubu, Seite des Prozesses (Cube.exe oder Server.exe), Spielordner, Datenordner, Protokoll (`std::cout` geht in die Logdatei und in das kyubu-Protokoll) | `main.cpp`, `Host`, `CrashLogger` |
| `Cw/Seh` | Absturzschutz `CW_TRY { … } CW_EXCEPT { … }` mit echtem SEH-Rahmen; ersetzt `__try`/`__except`, die MinGW nicht kennt | MSVC-Schlüsselwörter |
| `Cw/Adresse` | `Cw::Adr(cubeVa)` rechnet Cube.exe-Adressen auf das laufende Programm um, im Server über die Tabelle `AddrMap_Server.inc`; `Cw::Symbol(name)` holt benannte kyubu-Symbole | `Host` |
| `Cw/Hook` | Funktions-Hooks, Hooks mitten in einer Funktion, Bytepatches, Aufrufstellen, Sprünge in Code-Höhlen, Funktionstabellen; alles über kyubu mit Konfliktprüfung; Liste aller Stellen für LAB und Protokoll | `Patch` mit MinHook |
| `Cw/Takt` | Grundklasse `Cw::Baustein` (OnInitialize, OnGameTick, OnZoneGenerated), Bild-Takt über kyubu `render.overlay`, Zonenmeldung, Server-Takt in der Weltsperre, Durchlauf aller Wesen einer Welt | `AdventureModFramework`, `ServerCore` |
| `Cw/Netz` | Mod-Kanal zwischen Server und Client über den kyubu-Kanal `adventuremod:netz`, mit Zerlegung großer Nachrichten | `ModNet` mit eigenen Paketen |
| `Cw/Ablage` | eigene Datenbank `AdventureMod.db` im Datenordner des Mods (kyubu `mod_data_dir`) mit Spielständen und Charakterdaten; übernimmt einmalig `Save\AdventureMod.db` und frühere Einträge aus `Save\characters.db` | `ModDb` |
| `Cw/Schalter` | Ein/Aus-Schalter und Zahlenwerte (LAB) | `ModSwitches` |
| `Cw/Spiel` | Chat, Spielerlevel, Weltsamen, `Trim`, `FloorDiv`, Speicher des Spiels (`Neu`, `Loesche`, `LoescheFeld`), Zeichenketten des Spiels (`WStrBauen`, `WStrFreigeben`, `WStrSetzen`) | `GameApi`, `Util`, `ChatLine` |
| `Cw/Hilfen` | `Cw::Sperre`, sichere Lese- und Schreibzugriffe (`LiesOder`, `LiesFeld`, `LiesZeiger`, `Schreib`), Dateilisten (`Dateien`), Ordnerbaum durchlaufen (`DateienRekursiv`, `EndetAuf`), Schluessel=Wert-Dateien lesen (`SchluesselWerte`), Text zerlegen und umwandeln (`Teile`, `Breit` auch mit Kuerzung), Takt-Drossel (`Drossel`), Spielerzeiger und Spielerposition | Kopien in den Bausteinen |
| `Cw/Wesen` | Wesen-Map einer Welt (Wesen per GUID finden, alle Wesen durchlaufen), Position lesen/schreiben/versetzen, Leben und Mana füllen, einfache Kreaturfelder, Namen von NPCs und Bossen wie auf dem Namensschild (Eigenname, vom Spiel erzeugter Name aus GUID und Rasse, Rassenname) | Kopien in `MobLab`, `NetSpawn`, `Aether`, `City` u. a. |
| `Cw/Handel` | Händlerkatalog einer Kreatur schreiben (`KatalogSchreiben`, `KatalogBauen`, `KatalogSetzen`, `HatWaren`), native Waren (`NativeWaren`), Händler einrichten (`VendorEinrichten`) | Kopien in `Vendors`, `AirshipTaxi`, `WanderingMerchant`, `City` |
| `Cw/Welt` | Zone holen (`HoleZone`), Saeulen einer Zone lesen und ersetzen (`Felder`, `SaeuleAn`, `SaeuleLesen`, `SaeuleSetzen`, `Oberkante`), Zone leeren, Oberflaeche aus der Zone (`ZoneOberflaeche`, `VoxelDaten`), Bloecke lesen und setzen (`BlockLesen`, `BlockSetzen`, `BlockFarbe`), Boden suchen (`ObersterBlock`), Chunks neu vermaschen (`ChunksNeuMeshen`), Weltsperre und Blocksperre (`WeltSperren`, `BlockSperren`, `BeideSperren`, `WeltBetreten`, `WeltVersuchen` u. a.), Modell in Welt drehen (`ModellZuWelt`), Kanalstück graben (`KanalSaeule`: Bett, zwei Lagen Wasser, Luft darüber; Bauwerksblöcke bleiben), Himmelsrichtung | Kopien in `Aether`, `Bergdorf`, `Showcase`, `MountainVillage`, `NativeHouseProbe`, `BiomeMod`, `City`, `LabBridge`, `Ships`, `AirshipSpawner`, `MobLab` u. a. |
| `Cw/Oberflaeche` | Widget-Knoten des Spiels (`Cw::Ui`, plasma::Node): Position lesen und setzen (`KnotenPos`, `KnotenSetzePos`), Sichtbarkeit lesen und setzen (`KnotenSichtbar`, `SetzeSichtbar`), Name pruefen, Kinder und Knoten suchen (`NameIst`, `Kinder`, `FindeKnoten`), Klon, Text setzen (`SetzeText`, `SetzeTextNamens`), Mausposition (`ElementUeber`) | Kopien in `Boat`, `Skills`, `BatchActions`, `InventorySort`, `NativeUi` |
| `Cw/Anzeige` | Textbloecke an einer Fensterecke ueber kyubu `ui_widget_create`/`ui_text_draw`/`ui_text_width` (API 1.6, Primitive `ui_widgets`): `Block(Ecke, text, Stil)` je Bild im Spielthread (mehrzeilig, Ecken oben/unten links/rechts und `UntenMitte` (zentriert), Groesse `kGroesse` = 10 px, schwarze Kontur, Zeilenabstand Groesse + 3 px, rechtsbuendig ueber `ui_text_width`, Kuerzen mit "..." ab 255 Byte oder 45 % der Fensterbreite, Position aus der Fenstergroesse des Rueckrufs), `Aus(Ecke)`, `Verfuegbar()`; ohne neuen Aufruf verschwindet der Block nach 300 ms; `Block` = false: Aufrufer nimmt seinen alten Weg | F9-Anzeige ueber `NativeUi::HudText` |
| `Cw/Symbole` | Pixelsymbole in einer Reihe unter einem Teil der Spieleranzeige (Widget unter einem Spielknoten, z. B. `experiencebar`), mit Restzeit und Balken | `Effects` |
| `Cw/Minimap` | Eingriff in die Minimap-Zeichnung (0x4BABAF, 0x5FD602): Rückruf im selben Bild mit der Projektion der Minimap | `MapMarkers` |
| `Cw/Inventar` | Inventar einer Kreatur oder Truhe (`Cw::Inventar`): Seiten lesen (`Seiten`), Gegenstand ins Inventar legen (`Gib`), Zufallsgegenstand erzeugen (`Erzeuge`), Seiten anlegen (`SeitenAnlegen`) | Kopien in `Items`, `Boat`, `Dungeons`, `Aether`, `InventorySort` |
| `Cw/Befehle` | Chatbefehle im Client: ein einziger Hook auf `handleKeyDown` 0x47E1B0, Anmelden von Befehlen mit Name, Syntaxtext und Behandler (`Melde`), Enter fragt die Behandler in Anmeldereihenfolge (true = Zeile verschlucken), Tab vervollstaendigt Befehlsnamen und zeigt die Syntax; Tastenhoerer fuer jedes WM_KEYDOWN des Spiels (`MeldeTaste`, im Hook vor allen Pruefungen des Spiels, unabhaengig von `GetAsyncKeyState`); Chatzeile lesen, setzen, schliessen (`ChatZeileLesen`, `ChatZeileSetzen`, `ChatZeileSchliessen`), Ausgabe ohne angehaengtes Zeilenende (`ChatRoh`); `Melde(name, syntax, fn, aktiv)` nimmt einen optionalen Zeiger `aktiv` (bool): steht er auf false, wird der Behandler nicht gefragt und der Name fehlt in Tab (Option `zusatz_commandsmod`; Optionen stehen in `config.toml`, Werte in `kyubu\config\adventuremod.toml`, zur Laufzeit z. B. `config adventuremod zusatz_stutterfix false`) | Hook und Hilfen in `Quests` |
| `Cw/Leistung` | Herzschläge, Zähler, Zonenzeiten, Adressraum | Teil des `CrashLogger` |
| `Cw/Schutz` | Absturzschutz des Spiels: XAudio 2.7 festnageln, COM-Entladen sperren, Glyphen-Schutz 0x65E340 | `main.cpp` |
| `Cw/Schiffe` | Luftschiff-Map einer Welt (World+0xC, im Client gc+0x2F0): Schiff finden (`Finde`), anlegen und aktualisieren (`Einfuegen`, `Aktualisieren`, `Eintragen`), alle durchlaufen (`Durchlauf`), Plausibilität (`MapGueltig`, `Verfuegbar`); gemeinsame Flug- und Geländerechnung der Taxi-Luftschiffe (`AmDock`, `Anflug`, `GelaendeZ`, `Gelaendefolge`, `Ankunft`, `Ruhig`) und ihre Konstanten | Kopien in `Ships` und `AirshipSpawner` |
| `Cw/Bau`, `Cw/BauFormel` | Platzieren aller Bauwerke: Arten anmelden (`Melde`), Zonenlauf in der Reihenfolge der Vorrangliste (`Strukturen\Bauvorrang.txt`), Belegungsprüfung gegen Gesetztes und gegen Geplantes mit höherem Vorrang (`ZoneFrei`, `Frei`, `Belege`), Abfrage für Handbau und LAB (`WasStehtHier`, `Belegt`), Zähler (`Bericht`); die Ortsformeln bitgenau (`Formel::Murmur`, `Stadt`, `Dungeon`, `Aether`, `Raster`, `IstDorfZone`, `RasterHash`), geprüft mit `Werkzeuge/formeltest.cpp` | Reihenfolge in `ZonePlaceAll`, Listen `pl`/`ZoneBlock`, Hash-Kopien in fünf Bausteinen |
| `Cw/Bauteile` | Wiederverwendbare Bauteile für prozedurale Gebäude, reine Rechnung (Linux-tauglich): Raster (`Raster`, gleiches Layout wie `Lab::Structure`), Grundkörper (`Quader`, `QuaderHohl`, `Zylinder`, `Schornstein`, `Haufen`, `Balken`, `Pflaster`), Wände (`Wand`, `Fachwerk`, `Pfeiler`, Öffnungen als Loch oder Tor), Dächer (`Satteldach`, `Pultdach`), `Treppe`, Wasserrad (`Rad`), Stapel (`Holzstapel`, `Bretterstapel`, `Ballenregal`), Farbhilfen (`Sicher` meidet Markerfarben, `Streuen`, `Mischen`), Lichtbausteine (`kGluten`), `SchreibeCub`; Zufall nur über `Hash` (= `Cw::Bau::Formel::Stadt`) | `Werkhoefe` (Schmiede, Sägewerk, Weberei), Vorschau `Werkzeuge/werkhoefe_vorschau.cpp` |
| `Cw/Gewaesser` | Künstliche Wasserläufe als Geometrie (Mühlbach, Teich): Mittellinie mit Windungen (`Windung`), Becken, Zellklassen Wasser, Ufer, kein (`KlasseAn`, `Rastern`, `Huelle`); die Welt schreibt `Cw::Welt::KanalSaeule`. Wasser fließt im Spiel nicht (statische Blöcke Typ 2, Farbe `kWasser`) | Mühlbach des Sägewerks in `City` |
| `Cw/Stationen` | Native Handwerksstationen als Weltobjekte: Typtabelle (Ofen 0x47, Amboss 0x48, Spinnrad 0x49, Webstuhl 0x4A, Säge 0x4B, Werkbank 0x4C, Anpassungsbank 0x4D, Lagerfeuer 0x41) mit Standardgrößen und Rezept-Stationscode (`Herstellstation`), `Modellstation` für Gebäudemodelle, `Setze` hängt ein 0x188-Objekt in die Zone (Zonen-Thread, vor dem Ortsindex) | `City` (`PushObjRaw`, Werkhöfe, Werkstätten, Alchemie) |
| `Cw/Grossstationen` | Große Arbeitsstationen (Große Säge, Esse, Webeinheit, Braueinheit): prozedurales Modell (`Bauen`) mit genau einer nativen Station (Säge, Ofen, Webstuhl, Lagerfeuer), mit [R] benutzbar; Laufzeitliste `Melde`/`Finde` (threadsicher). An einer großen Station stellt `BatchActions` nach dem ersten Herstellen automatisch in Stapeln zu je `kStapel` = 5 her, bis [Entf] oder Weggehen | `City` (Werkhöfe: Esse, Große Säge, Webeinheit, Braueinheit), `BatchActions` |
| `Spiel/` | Typen des Spiels (`cube::GameController`, `cube::Creature`, `cube::World` …) mit MSVC-kompatiblen Containern | `cwsdk` |

## 3. Wie läuft ein Start ab?

Zunächst lädt kyubu `mods\adventuremod\bin\adventuremod.dll` und ruft `kyubu_mod_init` einmal je Seite auf. Danach wählt `Cw::StarteSeite` die Seite des Prozesses: In `Cube.exe` ist das die Client-Seite, in `Server.exe` die Server-Seite. Die Server-Seite in `Cube.exe` (Einzelspieler) bleibt ohne eigenen Start, genau wie früher.

Im Server wird anschließend sofort gestartet, damit alle Eingriffe in die Welterzeugung vor der ersten Zone stehen. Im Client wird gewartet, bis kyubu `lifecycle.game_ready` meldet (erstes Bild, Startmenü). Danach werden die Eingriffe gesetzt, die Bausteine angemeldet, der Bild-Takt abonniert und das LAB-Fenster gestartet.

## 4. Was ist beim Absturzschutz zu beachten?

`CW_TRY { A } CW_EXCEPT { B }` verhält sich wie `__try { A } __except (EXCEPTION_EXECUTE_HANDLER) { B }`. Im Block A sind `return`, `break` und `continue` erlaubt. Lokale Variablen, die in A geändert und in B gelesen werden, sollen `volatile` sein, weil der Fehlerzweig wie bei `setjmp` mit gesicherten Registern fortsetzt. Objekte mit Destruktor im Block A werden bei einem Fehler nicht abgebaut; das entspricht dem Verhalten von MSVC ohne `/EHa`.

## 5. Wie wird gebaut?

Gebaut wird mit CMake, unter Linux mit MinGW-w64 (`cmake/mingw-i686.cmake`), unter Windows mit MinGW oder Visual Studio (`-A Win32`). Einzelne Dateien prüft `Werkzeuge/pruefe.sh`. Die Schnittstelle zu kyubu liegt unverändert in `sdk/kyubu/` (MIT-Lizenz, `LICENSE_kyubu.txt`).


## Neu 2026-12-01

| Baustein | Inhalt |
|---|---|
| `Cw/Material.h` | natuerliche Oberflaechen: `Rauschen`, `Fraktal`, `Fleck`, `Pflaster` (unregelmaessige Steine), `Mauer`, `Holz`, `Boden`, `Dach`, Paletten |
| `Cw/Zugang.h` | `Treppe`, `Wendeltreppe`, `Tuer`, `Fenster` mit Regelpruefung (4 Bloecke frei, Podeste, Anschluss), `Pruefe`, `PruefeStruktur` fuer fertige Lab::Structure; Negativtests in Werkzeuge/zugangtest.cpp |
