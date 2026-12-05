#!/bin/bash
# Prueft einzelne Quelldateien auf Uebersetzbarkeit (ohne Linken): Werkzeuge/pruefe.sh src/03_Bauwerke/City.cpp ...
cd "$(dirname "$0")/.."
INC="-Isrc -Isdk -Isdk/kyubu"          # genau wie der Katalogbau (kein -D, Vorgaben in src/Vorgaben.h)
rc=0
for f in "$@"; do
  i686-w64-mingw32-g++ -std=c++20 -fsyntax-only -O0 $INC "$f" || rc=1
done
[ $rc = 0 ] && echo "OK: $#" || echo "FEHLER"
exit $rc
