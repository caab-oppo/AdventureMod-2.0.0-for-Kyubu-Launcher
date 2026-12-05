# AdventureMod für kyubu: Installation und Bau

## 1. Wie wird kyubu installiert?
1. Zuerst wird eine Kopie des Spielordners angelegt, damit der bisherige Stand erhalten bleibt (sinnvoll, wenn zuvor andere Mod-Lader wie der CubeModLauncher benutzt wurden).
2. Danach wird das kyubu-Release (https://github.com/kyubumods/kyubu/releases) in diese Kopie entpackt und `install\install.cmd` ausgeführt. Die Frage nach 4 GB kann bejaht werden; eine bereits freigeschaltete Cube.exe wird angenommen.
3. Anschließend wird der Ordner `mods\adventuremod\` aus dem Release-Zip (oder `build\adventuremod\` aus dem eigenen Bau) in den Ordner `mods\` des Spielordners kopiert. Bei einer Kopie des Spielordners werden die alten Ordner `Mods\` und `Server_Mods\` sowie CubeModLauncher, CallbackManager und ServerCallbackManager werden in der Kopie nicht benutzt.
4. Der Inhalt (Biome, Städte, Modelle, Wesen) liegt seit Version 2.2 im Mod-Ordner unter `mods\adventuremod\assets\strukturen\`. Beim eigenen Bau wird dafür der Ordner `assets\` des Repositorys nach `mods\adventuremod\assets\` kopiert. Ein alter Ordner `Strukturen\` neben `Cube.exe` wird nur noch benutzt, wenn dieser Ordner fehlt.
5. Gestartet wird `Cube.exe` direkt (bzw. `Server.exe` für den Server). Das Protokoll `AdventureMod_log.txt` bzw. `AdventureMod_server_log.txt` steht im Datenordner des Mods (in der Regel `kyubu\data\adventuremod\`), das kyubu-Protokoll in `kyubu\logs\latest.log`. Dort liegt auch die Datenbank `AdventureMod.db`; eine alte `Save\AdventureMod.db` wird beim ersten Start dorthin kopiert.

## 2. Welche Einstellungen gibt es?
Nach dem ersten Start legt kyubu `kyubu\config\adventuremod.toml` an. Die Option `entwicklung = true` schaltet Konsolenfenster, [L]-Testmenü, STRG-Testtasten und Sprechblasen ein (früher `kDevBuild`). Das LAB ([F10]) gibt es immer. Alle übrigen Schalter liegen in der Datenbank `AdventureMod.db` im Datenordner des Mods.

Die sechs nachgebauten Zusatzmods lassen sich einzeln abschalten. Dafür gibt es die Optionen `zusatz_commandsmod`, `zusatz_stutterfix`, `zusatz_unlimitedstacks`, `zusatz_creaturelevel`, `zusatz_movingclouds` und `zusatz_petfoodnames` (Vorgabe jeweils `true`). Sie erscheinen im Mods-Menü des Spiels unter der Gruppe „Zusatzmods“ als Schalter, können aber auch in `kyubu\config\adventuremod.toml` oder mit dem Konsolenbefehl `config adventuremod zusatz_stutterfix false` gesetzt werden. Die Änderung wirkt sofort, ein Neustart ist nicht nötig. Ist ein Zusatzmod schon beim Start abgeschaltet, wird die zugehörige Spielstelle gar nicht verändert. Wird es später ausgeschaltet, bleibt der Hook eingehängt, tut aber nichts mehr (bei den Wolken stehen die Wolken still). Jede Umschaltung steht als Zeile `[Zusatz] <Name>: aus/an (Mods-Menue)` im Protokoll. Der Chatbefehl /quest gehört nicht dazu und bleibt immer aktiv.

## 3. Wie wird gebaut?
- Linux/WSL: `cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake -DCMAKE_BUILD_TYPE=Release && cmake --build build -j4` (bei wenig Arbeitsspeicher eine kleinere Zahl wählen; einzelne Übersetzungen brauchen mehrere hundert Megabyte)
- Windows mit MSYS2 (Umgebung MINGW32): dieselben Befehle in der MINGW32-Shell, oder `cmake --preset mingw-release && cmake --build --preset mingw-release`
- Windows mit Visual Studio: `cmake -B build -A Win32 && cmake --build build --config Release`
- Ohne CMake (wie der kyubu-Katalog): alle `src/**/*.cpp` mit `-std=c++20 -I src -I sdk` und den kyubu-Köpfen übersetzen, ohne `-D`, und gegen `gdiplus ws2_32 gdi32 comctl32 comdlg32 winmm user32 shell32` linken.
Das Ergebnis liegt in `build\adventuremod\` (mod.toml, config.toml, bin\adventuremod.dll). Das Release-Zip entsteht mit `Werkzeuge/paket.sh` und enthält zusätzlich `assets\strukturen\`.
Einzelne Dateien prüft `Werkzeuge/pruefe.sh <datei.cpp>`.
