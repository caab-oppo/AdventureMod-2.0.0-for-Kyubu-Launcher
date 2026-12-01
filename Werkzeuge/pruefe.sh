#!/bin/bash
# Prueft einzelne Quelldateien auf Uebersetzbarkeit (ohne Linken): Werkzeuge/pruefe.sh AdventureMod/03_Bauwerke/City.cpp ...
cd "$(dirname "$0")/.."
INC="-IAdventureSDK -IAdventureSDK/Spiel -Isdk/kyubu"
for d in AdventureMod/*/; do INC="$INC -I$d"; done
rc=0
for f in "$@"; do
  i686-w64-mingw32-g++-posix -std=c++20 -fsyntax-only -O0 -msse2 -fms-extensions -Wno-multichar -Wno-unknown-pragmas -Wno-attributes \
    -DWIN32 -D_WINDOWS -D_CRT_SECURE_NO_WARNINGS -DNOMINMAX -DWIN32_LEAN_AND_MEAN $INC "$f" || rc=1
done
[ $rc = 0 ] && echo "OK: $#" || echo "FEHLER"
exit $rc
