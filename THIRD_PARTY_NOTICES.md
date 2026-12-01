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

## 2. Andoryuuta/cwsdk (AdventureSDK/Spiel/)

Die Strukturheader in `AdventureSDK/Spiel/` (Typen des Spiels wie `cube::GameController`, `cube::Creature`, `cube::World`) gehen zu einem Teil auf das Projekt cwsdk von Andoryuuta zurück (https://github.com/Andoryuuta/cwsdk). Sie wurden angepasst, unter anderem mit MSVC-kompatiblen Containern und einem eigenen, schlanken Sammelheader `cwsdk.h`.

**Offener Punkt:** Eine Lizenz des Projekts cwsdk konnte nicht eindeutig festgestellt werden. Bis zur Klärung gilt für diese Dateien kein Lizenzanspruch des AdventureMod, und die MIT-Lizenz dieses Repositorys erstreckt sich nur auf die Teile, die der Autor des AdventureMod selbst geschrieben hat. Eine Anfrage bei den Urhebern oder der Ersatz der betroffenen Header durch eigene Fassungen steht aus.

## 3. Umgebauter Fremdcode und Quellen der Erkenntnisse im Quelltext

* `AdventureMod/02_Welt/SeedScout.h` ist laut Kopfkommentar aus dem Reverse-Engineering-Projekt CubeWorld_Seed_Scout (TestingRat-blip) portiert (Zufallsfolge, Rauschen, Regionen, Feature-Raster). **Offener Punkt:** Die Lizenz dieses Projekts ist nicht geprüft. Vor einer breiten Verbreitung sollte sie geklärt oder die Datei neu geschrieben werden.
* Kommentare im Quelltext verweisen auf die Projekte Infinite-Cubes, CubeWorld-Reversal und CubeWorld-Mods-TR (dessen Quelltext GPLv3 ist). Nach den Kommentaren wurden aus ihnen nur Befunde über das Spiel (Adressen, Strukturlayouts, Abläufe) übernommen und der Code selbst geschrieben. Es wurde nicht geprüft, ob in Einzelfällen mehr als Fakten übernommen wurde. Das bleibt offen.

## 4. Dokumentation zu fremden Mods (Doku/)

Die Dateien `Doku/ZUSATZ_*.md` beschreiben das Verhalten fremder Mods für Cube World Alpha (CommandsMod, StutterFix, UnlimitedItemStacks, CreatureLevelDisplay, MovingClouds, PetFoodNamesMod), das aus den veröffentlichten Programmdateien durch Analyse abgeleitet wurde. Sie enthalten keinen fremden Quelltext und keine fremden Programmdateien. Die entsprechenden Zusatzmods des AdventureMod (`AdventureMod/10_Zusatzmods/`) sind Eigenentwicklungen, die das beschriebene Verhalten nachbilden.

## 5. Cube World

Cube World ist ein Spiel von Picroma (Wollay). Der AdventureMod ist ein inoffizielles Fan-Projekt und steht in keiner Verbindung zu Picroma. Das Repository enthält keine Dateien des Spiels.
