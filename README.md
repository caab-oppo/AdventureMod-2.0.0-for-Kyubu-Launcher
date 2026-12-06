# AdventureMod

Der AdventureMod ist ein Mod für **Cube World Alpha 0.1.1** (Build vom 2013-07-20). Er läuft auf dem Modlader [kyubu](https://github.com/kyubumods/kyubu) 1.1 und erweitert das Spiel um eigene Biome, Bauwerke, Wesen, Händler, Aufträge und Werkzeuge. Er ist ein inoffizielles Fan-Projekt (siehe Abschnitt 10).

Aktuelle Version: 2.0.0 (siehe `CHANGELOG.md`).

## 1. Was bietet der Mod?

Die folgende Liste gibt wieder, was im Quelltext und in den Strukturdateien vorhanden ist. Die Ordnernamen in Klammern verweisen auf `src/` bzw. `assets/strukturen/`.

**Welt und Biome** (`02_Welt`, `assets/strukturen/Biome`)
* Eigene Biome, die über Dateien (`*.biom`) beschrieben werden, zum Beispiel Pilzwald, Sumpf, Kristallwüste, Sternmassiv und mehrere Varianten der nativen Landschaften. Pflanzen, Dungeons und Wesen werden je Biom zugeordnet.
* Eine Himmelswelt namens Aether als zweite Welt, die über ein Portal betreten wird, mit Rückweg in die Ursprungswelt.
* Ein Navigations- und Suchbaustein für Dörfer und Orte (Wegfinder, SeedScout).

**Bauwerke** (`03_Bauwerke`, `src/Cw/Bau*`)
* Alle Bauwerke werden über einen gemeinsamen Platzierer (`Cw::Bau`) gesetzt, der eine feste Vorrangliste (`assets/strukturen/Bauvorrang.txt`) und eine Belegungsprüfung verwendet. Angemeldete Arten sind: Elfen- und Zwergenstädte, Bergdörfer, kleine Tempel, Spawn-Tempel, Dungeons, Biom-Dungeons, Minen, Hangbäume, Biompflanzen, Aether-Portale, native Bauwerke und Zonenmodelle.
* Städte der Elfen und Zwerge mit Mauern, Toren, Plätzen, Gebäuden, Werkstätten und Statuen (`assets/strukturen/Stadt`).
* Die Zwergenstadt ist verwinkelt und in Distrikte gegliedert (Handel, Tempel, Alchemie, Handwerk, Wohnen, Landwirtschaft). Breite Wege verbinden Händlerplätze und Werkstätten, ein Stadtfluss mit Bogenbrücken läuft durch die ganze Stadt und verlässt sie durch Gitterdurchlässe in der Mauer. Im Handwerksviertel stehen drei große Werkstätten: Schmiede, Sägewerk mit Mühlrad und Weberei (`Doku/ZWERGENSTADT.md`).
* Bergdörfer mit Lufthafen, Schmiede und Luftschiff-Taxi.
* Kleine Tempel in sechs Ausführungen (Standard, Dschungel, Herbst, Schnee, Wüste, Pastell). Wer genug Tempel gefunden hat, erhält an der Tempelkugel einer Stadt eine Zielliste mit Teleport zu den eigenen Biomen.
* Ein Dungeon-Baukasten, der Dungeons aus Modulen zusammensetzt (`assets/strukturen/Dungeons`: Apfelhain, Bergtempel, Bibliotheksturm, Burg, Eispalast, Gruft, Kristallhöhle, Lavaschmiede, Pilzgrotte, Ruinenfestung, Sumpftempel, Tempel, Wurzelbau, Zwergenmine). Die eigenen Dungeons sind ab Werk ausgeschaltet; eingeschaltet werden sie im LAB oder mit `aktiv=1` in der jeweiligen `dungeon.txt` (Biom-Dungeons über `dungeon_anteil` in der `.biom`-Datei).
* Eine flache Testwelt mit dem Seed 0033, die alle Bauwerke und Dungeons ausgestellt zeigt.

**Wesen** (`04_Wesen`, `assets/strukturen/Mobs`)
* Eine eigene Tierwelt, deren Tiere nach Lebensraum (Wald, Wiese, Savanne, Wüste, Dschungel, Schnee, Gebirge, Sumpf, Küste, Süßwasser, Riff, Meer, Tiefsee) in den Zonen erscheinen.
* Elfen und untote Zwerge in je fünf Varianten sowie ein Hochelfenkönig und ein Tempelhüter.
* Das Mob-Labor, mit dem Wesen des Spiels erzeugt und neue Wesen aus `.cub`-Modellen zusammengesetzt werden.

**Spielsysteme** (`05_Spiel`)
* Ein Questsystem: Freundliche Dorf- und Stadtbewohner vergeben mit `R` Aufträge (Jagd, Erkundung, Säuberung, Kopfgeld). Die Ziele erscheinen auf der Karte.
* GemForge: Die native Waffenwerkbank (Weapon Customization) nimmt statt 32 bis zu 100 Cubes je Waffe auf.
* Eigene Fähigkeiten (Skills), eigene Gegenstände und eigene Rezepte, die über Textdateien in `assets/strukturen/Skills`, `assets/strukturen/Gegenstaende` und `assets/strukturen/Rezepte` definiert werden, außerdem Wirkungen eigener Tränke.
* Ein zweiter Spezialplatz für das Boot im Inventarfenster und das Ordnen des Rucksacks nach Art beim Öffnen.
* Serienherstellung an großen Stationen: In den großen Werkstätten der Zwergenstadt stehen große Stationen (Große Säge, Esse, Webeinheit, Braueinheit). Sie werden wie ihre kleinen Verwandten mit `R` benutzt und stellen fortlaufend 5 Stück je Durchgang her, bis `Entf` gedrückt oder die Station verlassen wird. An den normalen Stationen wird wie gewohnt einzeln hergestellt (`Doku/SERIE.md`).
* Wirkende Trankeffekte (Regeneration, Schnelligkeit, Nachtsicht, Stärke) erscheinen als kleine Symbole mit Restzeit unter der Spieleranzeige.
* Questmeldungen nennen den Questgeber und den Boss mit dem Namen, den auch das Namensschild im Spiel zeigt.

**Handel und Reisen** (`06_Handel_Reisen`)
* Ein wandernder Händler, der in der Nähe des Spielers erscheint und Waren passend zur Ausrüstung anbietet.
* Händler in Städten und Dörfern, die über Dateien in `assets/strukturen/Haendler` beschrieben werden (Markt, Alchemist, Händlerhäuser).
* Luftschiff-Taxi: Auf den Türmen der Bergdörfer steht ein Händler. Wer eine Fahrt kauft, wird mit einem Luftschiff zum nächsten Dorf in Nord, Ost, Süd oder West gebracht.

**Oberfläche und Werkzeuge** (`08_Oberflaeche`, `09_Lab`)
* Das LAB, ein eigenes Fenster neben dem Spiel (Taste `F10`), mit dem Strukturen, Händler, Gegenstände, Rezepte, Skills, Mobs und Schalter bearbeitet werden, einschließlich Struktureditor.
* Die F9-Anzeige unten rechts im Bild mit Koordinaten, Biom und den angehakten Strukturen.
* Auf der Weltkarte eine Regionenliste (Städte, Herausforderungen, Orte), die Namen der Stadtviertel und eigene Markierungen, die mit der rechten Maustaste gesetzt werden. Markierungen und Questziele erscheinen auch auf der Minimap.

**Mehrspieler** (`07_Netz`)
* Der Mod läuft auch in `Server.exe`. Das LAB kann einen Server auf dem eigenen Rechner starten und zeigt die Adressen im lokalen Netz. Wesen, die der Mod im Client erzeugt, werden an den Server gemeldet und dort angelegt. Alle Mitspieler brauchen den Mod mit denselben Strukturen.

**Zusatzmods** (`10_Zusatzmods`)
Sechs kleine Mods, die als Eigenentwicklung das Verhalten bekannter Alpha-Mods nachbilden und einzeln abschaltbar sind:

| Zusatzmod | Wirkung |
|---|---|
| CommandsMod | Chatbefehle mit Tab-Vervollständigung |
| StutterFix | weniger Ruckeln beim automatischen Speichern |
| UnlimitedItemStacks | Gegenstände stapeln ohne Obergrenze |
| CreatureLevelDisplay | Namensschild zeigt die Stufe, zum Beispiel `LV 12 Wolf` |
| MovingClouds | Wolken ziehen über den Himmel |
| PetFoodNames | Tierfutter zeigt zusätzlich die Tierart in Klammern |

## 2. Welche Voraussetzungen gelten?

* **Cube World Alpha 0.1.1** (Build vom 2013-07-20). Der kyubu-Installer prüft die Dateien anhand ihrer SHA-256-Summen:
  * `Cube.exe`: `84a7a132a84d4282338e7ea45a1940d32066d64e39cbafed8f2418d5a6dc30bf`
  * `Server.exe`: `1ffbcbce251e1506a63c9ce18ab0009d5553fcbb9e6202be2bc3a7d870d34fb1`
  * Der frühere Build vom 2013-07-02 wird nicht unterstützt.
* **kyubu 1.1** oder neuer (Schnittstelle, sogenannte API-Version, 1.6), installiert im Spielordner (Release: https://github.com/kyubumods/kyubu/releases, danach `install\install.cmd`). Es empfiehlt sich, vorher eine Kopie des Spielordners anzulegen.
* Windows 7 oder neuer (das Spiel ist 32 Bit). Zur Ausführung unter Linux gelten die Hinweise der kyubu-Dokumentation (Wine).

Dieses Repository enthält keine Dateien des Spiels. Diese müssen aus einer eigenen Kopie stammen.

## 3. Wie wird der Mod aus dem Release-Zip installiert?

1. Von der Seite *Releases* dieses Repositorys die Datei `AdventureMod-<Version>.zip` herunterladen.
2. Das Zip **in den Spielordner** entpacken, also in den Ordner, der `Cube.exe` enthält. Dabei entsteht `mods\adventuremod\` mit `mod.toml`, `config.toml`, `bin\adventuremod.dll` und dem Inhalt in `assets\strukturen\`. Außerhalb dieses Ordners wird nichts angelegt.
3. `Cube.exe` starten. Für Mehrspieler wird `Server.exe` aus demselben Ordner gestartet.
4. Das Protokoll des Mods steht in `AdventureMod_log.txt` (Server: `AdventureMod_server_log.txt`) im Datenordner des Mods, das von kyubu in `kyubu\logs\latest.log`.

Der Mod legt seine Daten im Datenordner an, den kyubu ihm zuweist (in der Regel `kyubu\data\adventuremod\`): die Datenbank `AdventureMod.db` mit Spielständen und Charakterdaten, das Protokoll und Laufzeitdateien des LAB. Bis Version 2.1 lagen diese Daten unter `Save\` (`AdventureMod.db`, zusätzliche Einträge in `characters.db`) und der Inhalt im Ordner `Strukturen\` neben `Cube.exe`. Beim ersten Start wird eine vorhandene `Save\AdventureMod.db` in den Datenordner kopiert, und Charakterdaten aus `characters.db` werden einmal übernommen; geschrieben wird dort nichts mehr. Der alte Ordner `Strukturen\` wird nur noch benutzt, wenn `assets\strukturen\` im Mod-Ordner fehlt, und kann sonst gelöscht werden.

## 4. Welche Optionen gibt es?

Nach dem ersten Start legt kyubu die Datei `kyubu\config\adventuremod.toml` an. Die Optionen stehen außerdem im Mods-Menü des Spiels (ModManager). Die Vorgaben und Beschreibungen stehen in `config.toml`.

| Option | Vorgabe | Wirkung |
|---|---|---|
| `entwicklung` | `false` | Entwicklungsfassung: Konsolenfenster, Testmenü `L`, Testtasten mit `STRG` und Sprechblasen |
| `karte_orte` | `true` | Regionenliste und Viertelnamen auf der Weltkarte anzeigen (wirkt sofort) |
| `zusatz_commandsmod` | `true` | Chatbefehle und Tab-Vervollständigung (`/quest` bleibt immer aktiv) |
| `zusatz_stutterfix` | `true` | weniger Ruckeln beim Speichern |
| `zusatz_unlimitedstacks` | `true` | Stapel ohne Obergrenze |
| `zusatz_creaturelevel` | `true` | Stufe im Namensschild |
| `zusatz_movingclouds` | `true` | ziehende Wolken |
| `zusatz_petfoodnames` | `true` | Tierart im Futternamen |

Die Zusatzmods wirken sofort, ohne Neustart. Auf der Konsole gilt zum Beispiel `config adventuremod zusatz_stutterfix false`. Weitere Schalter (etwa zur Leistung) liegen im LAB und werden in `Save\AdventureMod.db` gespeichert.

## 5. Welche Chatbefehle gibt es?

| Befehl | Wirkung |
|---|---|
| `/quest [list \| cancel \| test]`, kurz `/q` | Aufträge anzeigen, abbrechen, Selbsttest |
| `/help` | Liste der Befehle (CommandsMod) |
| `/coords` | Weltkoordinaten |
| `/chunks` | Chunk-Koordinaten |
| `/tp <x> <y> <z>` | Teleport zu Weltkoordinaten |
| `/tpch <chunk x> <chunk y>` | Teleport zu einem Chunk |
| `/move <x> <y> <z>` | Verschieben um die angegebenen Werte |
| `/settime <Stunde>:<Minute>` | Tageszeit setzen |

Mit `Tab` werden Befehlsnamen vervollständigt und die Syntax angezeigt.

## 6. Welche Tasten gelten?

| Taste | Wirkung |
|---|---|
| `F10` | LAB-Fenster ein oder aus |
| `F9` | Anzeige unten rechts ein oder aus (Koordinaten, Biom, Strukturen) |
| `R` | ansprechen, Aufträge annehmen, Tempelkugel benutzen |
| `M` | Weltkarte (rechte Maustaste setzt oder entfernt eine Markierung, linke Maustaste in der Regionenliste setzt ein Ziel) |
| `Entf` | Serie an einer großen Station beenden |
| `4`, `5`, `6`, `U` | Fähigkeiten, je nach Skill-Datei (zum Beispiel Teleport mit Runensteinen) |
| `6` und `P` an der Tempelkugel | nächstes Ziel wählen und dorthin teleportieren |

In der Entwicklungsfassung (Option `entwicklung`) kommen das Testmenü `L` und Tasten mit `STRG` hinzu.

## 7. Wie wird der Mod aus dem Quelltext gebaut?

Gebaut wird mit CMake und MinGW-w64 für 32 Bit (i686). Der Mod wird als statisch gelinkte DLL erzeugt.

Der Quelltext ist so angelegt, dass er auch ohne CMake übersetzt werden kann, wie es der kyubu-Katalog tut: alle Dateien `src/**/*.cpp` mit `-std=c++20 -I src -I sdk` und den beiden Kopfordnern von kyubu, ohne weitere Include-Pfade und ohne `-D`. Die Vorgaben für die Windows-Köpfe (`NOMINMAX`, `WIN32_LEAN_AND_MEAN` und andere) stehen in `src/Vorgaben.h`, das jede `.cpp` als erste Zeile einbindet. Includes sind relativ zu `src/` geschrieben (z. B. `"04_Wesen/MobLab.h"`). Gelinkt wird gegen `gdiplus`, `ws2_32`, `gdi32`, `comctl32`, `comdlg32`, `winmm`, `user32`, `shell32` (und `kernel32`). `Werkzeuge/pruefe.sh <datei.cpp>` prüft einzelne Dateien mit genau diesen Angaben.

**Linux** (Pakete `g++-mingw-w64-i686` und `cmake`; die posix-Variante der Compiler wird vom Toolchain-Skript gewählt):

```
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
```

Einzelne Übersetzungen brauchen viel Arbeitsspeicher. Bei knappem Speicher sollte eine kleinere Zahl als 4 gewählt werden, ein einfaches `-j` ohne Zahl startet alle Aufgaben gleichzeitig.

**Windows mit MSYS2** (Umgebung MINGW32, Pakete `mingw-w64-i686-gcc`, `mingw-w64-i686-cmake`, `mingw-w64-i686-ninja`): In der MINGW32-Shell dieselben Befehle ausführen oder die Vorgabe benutzen:

```
cmake --preset mingw-release
cmake --build --preset mingw-release
```

Auf Windows verwendet `cmake/mingw-i686.cmake` die MSYS2-Namen der Compiler (`gcc`, `g++`), auf Linux die Namen mit `-posix`. In Visual Studio kann der Ordner direkt geöffnet werden (*Ordner öffnen*), wenn `C:\msys64\mingw32\bin` im `PATH` steht. Der Preset `mingw-release` erscheint dann in der Konfigurationsauswahl. Mit dem MSVC-Compiler (`-A Win32`) lässt sich das Projekt ebenfalls übersetzen.

**Ergebnis:** `build/adventuremod/` mit `mod.toml`, `config.toml` und `bin/adventuremod.dll`. Dieser Ordner wird nach `mods\adventuremod\` im Spielordner kopiert, dazu der Ordner `assets/` des Repositorys nach `mods\adventuremod\assets\`.

**Inhalt gepackt:** Damit das Repository unter den Grenzen des Katalogs bleibt (2000 Dateien, 64 MiB), sind die `.cub`-Modelle in `assets/strukturen/` verdichtet (Kopf `CUBZ`, Läufe gleicher Farbe), und die Modellteile der Wesen liegen gesammelt in `assets/strukturen/Mobs/Teile.pak`. Der Mod liest beide Formen ebenso wie lose, unverdichtete Dateien; lose Dateien haben Vorrang. Zum Bearbeiten im LAB entpackt `python3 Werkzeuge/strukturen_packen.py entpacken assets/strukturen` alles, vor dem Einchecken packt `... packen assets/strukturen` es wieder.

**Release-Zip:** `Werkzeuge/paket.sh` baut bei Bedarf die DLL und erzeugt `dist/AdventureMod-<Version>.zip` mit demselben Inhalt wie das Release auf GitHub. Bei einem Tag der Form `v*` erledigt das der Workflow `.github/workflows/build.yml`.

## 8. Wie ist das Projekt aufgebaut?

| Ordner oder Datei | Inhalt |
|---|---|
| `src/Vorgaben.h` | Vorgaben für die Windows-Köpfe, erste Zeile jeder `.cpp` |
| `src/01_Kern` | Einstieg, Spieltakt, Leistungseingriffe |
| `src/02_Welt` | Biome, Weltgenerierung, Aether, Wegfinder |
| `src/03_Bauwerke` | Städte, Bergdörfer, Tempel, Dungeons, Testwelt |
| `src/04_Wesen` | Tierwelt, Mob-Labor, Tiermodelle |
| `src/05_Spiel` | Quests, GemForge, Skills, Gegenstände, Rezepte, Boot, Rucksack |
| `src/06_Handel_Reisen` | Händler, Schmied, Luftschiffe und Taxi |
| `src/07_Netz` | Mehrspieler, Wesen im Server |
| `src/08_Oberflaeche` | Karte, Markierungen, Anzeigen |
| `src/09_Lab` | LAB-Fenster und Struktureditor |
| `src/10_Zusatzmods` | die sechs Zusatzmods |
| `src/Cw.h`, `src/Cw/` | Funktionsbibliothek `Cw` (einzige Stelle, die mit Spiel und kyubu spricht), siehe `Doku/SDK.md` |
| `src/Spiel/` | Strukturheader des Spiels |
| `sdk/kyubu/` | Schnittstellenheader von kyubu (MIT) |
| `assets/strukturen/` | Spielinhalte: Biome, Dungeons, Städte, Modelle (`.cub`, verdichtet), Händler, Skills, Rezepte, Texte; im Spiel unter `mods\adventuremod\assets\strukturen\` |
| `Doku/` | technische Dokumentation, darunter die Analysen der Zusatzmods |
| `Werkzeuge/` | Hilfsprogramme (`paket.sh`, `pruefe.sh`, `strukturen_packen.py`, `formeltest.cpp`, `portiere.py`) sowie Linux-Prüfungen und Vorschauen für Stadtpläne und Werkstätten (`stadttest.sh`, `werkhoefe_vorschau.cpp`, `zugangtest.cpp`) |
| `cmake/mingw-i686.cmake`, `CMakeLists.txt`, `CMakePresets.json` | Bau |
| `mod.toml`, `config.toml` | Beschreibung und Optionen des Mods für kyubu |
| `ANLEITUNG.md` | Installation und Bau im Einzelnen |

## 9. Wie kann man mitwirken?

Fehler und Wünsche können als Issue gemeldet werden. Bei Änderungen am Quelltext sollte zuerst der Bau gelingen, einzelne Dateien lassen sich mit `Werkzeuge/pruefe.sh <datei.cpp>` prüfen. Neue Spielstellen werden zuerst in der Funktionsbibliothek `src/Cw/` angelegt und erst danach in einem Baustein benutzt (Regeln in `Doku/SDK.md`).

## 10. Lizenz und Dank

* Der Quelltext steht unter der **MIT-Lizenz** (`LICENSE`, Copyright (c) 2026 Sim).
* **kyubu** (MIT) liefert den Modlader und die Schnittstellenheader in `sdk/kyubu/`.
* Die Strukturheader in `src/Spiel/` gehen teilweise auf **Andoryuuta/cwsdk** (MIT) zurück. SeedScout geht auf CubeWorld_Seed_Scout (MIT) zurück.
* **Cube World** gehört Picroma (Wollay). Der AdventureMod ist ein inoffizielles Fan-Projekt, steht in keiner Verbindung zu Picroma und enthält keine Spieldateien.

---

## English summary

AdventureMod is an unofficial fan mod for **Cube World Alpha 0.1.1** (build 2013-07-20) that runs on the **kyubu 1.1** mod loader (API 1.6). It adds custom biomes, structures (cities, mountain villages, temples and dungeons, all placed through one shared builder, `Cw::Bau`), a wildlife system, a quest system, batch crafting with large workstations in the dwarven city, potion effect icons, minimap markers, wandering merchants and an airship taxi, GemForge (up to 100 cubes per weapon on the native customization bench), custom skills, items and recipes, a separate LAB editor window (F10), an on-screen info display (F9), and multiplayer support through `Server.exe`. Six small add-on mods (CommandsMod with tab completion, StutterFix, UnlimitedItemStacks, CreatureLevelDisplay, MovingClouds, PetFoodNames) can be switched on and off individually.

To install, extract the release zip into the game folder (the one containing `Cube.exe`); it creates `mods\adventuremod` (DLL, options and the content in `assets\strukturen`). kyubu 1.1 or newer (API 1.6) must already be installed. Saves, character data and the log live in the mod's data folder (`kyubu\data\adventuremod`). Options live in `kyubu\config\adventuremod.toml` and in the in-game mods menu.

To build from source, use CMake with MinGW-w64 i686 (`cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake -DCMAKE_BUILD_TYPE=Release`, then `cmake --build build -j4`). On Windows, use MSYS2 (MINGW32) and the `mingw-release` preset. The sources also build without CMake, as the kyubu catalog does: `src/**/*.cpp` with `-I src -I sdk` and the kyubu headers, no defines (see `src/Vorgaben.h`). `Werkzeuge/paket.sh` creates the release zip.

Licensed under the MIT License. See `THIRD_PARTY_NOTICES.md` for kyubu (MIT), cwsdk (MIT, headers in `src/Spiel/`) and CubeWorld_Seed_Scout (MIT). Cube World belongs to Picroma; this repository contains no game files.
