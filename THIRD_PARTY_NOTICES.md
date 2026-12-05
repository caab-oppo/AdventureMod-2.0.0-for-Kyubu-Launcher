# Drittanbieter-Hinweise (Third-Party Notices)

Der AdventureMod steht unter der MIT-Lizenz (siehe `LICENSE`). Dieses Dokument nennt die Bestandteile, die nicht vom Autor des AdventureMod stammen, und ihre Lizenzlage.

## 1. kyubu (sdk/kyubu/)

Die Schnittstellenheader des Modladers kyubu liegen unverändert in `sdk/kyubu/`. Projekt: https://github.com/kyubumods/kyubu. Lizenz: MIT. Der Lizenztext steht auch in `sdk/kyubu/LICENSE_kyubu.txt` und lautet:

```
MIT License

Copyright (c) 2026 the Kyubu contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## 2. Andoryuuta/cwsdk (src/Spiel/)

Die Strukturheader in `src/Spiel/` (Typen des Spiels wie `cube::GameController`, `cube::Creature`, `cube::World`) gehen zu einem Teil auf das Projekt cwsdk von Andoryuuta zurück (https://github.com/Andoryuuta/cwsdk). Sie wurden angepasst, unter anderem mit MSVC-kompatiblen Containern und einem eigenen, schlanken Sammelheader `cwsdk.h`.

Lizenz: MIT. Der Lizenztext steht auch in `sdk/kyubu/LICENSE_kyubu.txt` und lautet:

```
MIT License

Copyright (c) 2018 

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## 3. Umgebauter Fremdcode und Quellen der Erkenntnisse im Quelltext

* `src/02_Welt/SeedScout.h` ist laut Kopfkommentar aus dem Reverse-Engineering-Projekt CubeWorld_Seed_Scout (TestingRat-blip) portiert (Zufallsfolge, Rauschen, Regionen, Feature-Raster). Das Projekt steht unter der MIT-Lizenz; der Lizenztext folgt in Abschnitt 5.
* Kommentare im Quelltext verweisen auf die Projekte Infinite-Cubes, CubeWorld-Reversal und CubeWorld-Mods-TR (dessen Quelltext unter GPLv3 steht). Aus diesen Projekten sind nur Befunde über das Spiel übernommen (Adressen, Speicheranordnungen, Abläufe), die am eigenen `Cube.exe` nachgeprüft wurden. Quelltext aus CubeWorld-Mods-TR ist im AdventureMod nicht enthalten. Am 2026-12-05 wurde der gesamte Quelltext unter `src/` maschinell mit CubeWorld-Mods-TR (github.com/notBlubbll/CubeWorld-Mods-TR, Stand dieses Tages) verglichen: zeilenweise nach Entfernen von Leerraum und Kommentaren, gesucht wurden gleiche Zeilen ab 25 Zeichen und Folgen gleicher Zeilen. Die einzige Übereinstimmung war eine Tabelle mit 40 Adressen der Namenssilben in `Cube.exe` (Regionenliste, `src/08_Oberflaeche/RegionExplorer.cpp`). Sie wurde entfernt; der Mod liest die Silben jetzt aus den Tabellen, die das Spiel selbst anlegt (`0x76B808`, `0x76B9F0`, gefüllt vom Namensgenerator `0x5A0ED0`), und wählt sie wie das Spiel bei `0x5A34B6` aus. Weitere Übereinstimmungen gab es nicht.

## 4. Dokumentation zu fremden Mods (Doku/)

Die Dateien `Doku/ZUSATZ_*.md` beschreiben das Verhalten fremder Mods für Cube World Alpha (CommandsMod, StutterFix, UnlimitedItemStacks, CreatureLevelDisplay, MovingClouds, PetFoodNamesMod), das aus den veröffentlichten Programmdateien durch Analyse abgeleitet wurde. Sie enthalten keinen fremden Quelltext und keine fremden Programmdateien. Die entsprechenden Zusatzmods des AdventureMod (`src/10_Zusatzmods/`) sind Eigenentwicklungen, die das beschriebene Verhalten nachbilden.

## 5. Cube World

Cube World ist ein Spiel von Picroma (Wollay). Der AdventureMod ist ein inoffizielles Fan-Projekt und steht in keiner Verbindung zu Picroma. Das Repository enthält keine Dateien des Spiels.

## 5. CubeWorld_Seed_Scout (MIT-Lizenz)

Gilt für die aus CubeWorld_Seed_Scout portierten Teile in `src/02_Welt/SeedScout.h`.

```
MIT License

Copyright (c) TestingRat-blip

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

Die Copyright-Zeile nennt den Urheber so, wie er im Ursprungsprojekt auftritt; bei Abweichung ist sie an die Lizenzdatei von CubeWorld_Seed_Scout anzupassen.
