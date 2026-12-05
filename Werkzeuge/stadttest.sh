#!/bin/bash
# Planpruefung der Stadt nativ unter Linux (ohne Spiel). Aufruf: stadttest.sh <City.cpp> <Ausgabe> [ok]
#   <City.cpp>  Quelle (z. B. der Stand vor dem Umbau: git show <commit>:src/03_Bauwerke/City.cpp)
#   3. Argument "ok": Distrikte/Werkhoefe-Ausgabe einbinden (nur mit der neuen City.cpp)
# Es wird nur der Planungsteil der City.cpp uebersetzt (alles vor "static volatile LONG c_fences"); Spiel-Kopfzeilen sind durch
# Stubs unter /tmp/st/stub ersetzt (Cw.h, LabBridge.h und leere Kopfzeilen). Siehe Werkzeuge/stadttest_stubs.sh.
set -e
P=$(cd "$(dirname "$0")/.." && pwd)
SRC=${1:-$P/src/03_Bauwerke/City.cpp}; OUT=${2:-/tmp/st/stadttest}
 W=/tmp/st; mkdir -p $W
n=$(grep -n "static volatile LONG c_fences" "$SRC" | cut -d: -f1)
head -n "$n" "$SRC" > $W/city_cut.cpp; echo "}" >> $W/city_cut.cpp
# Stubs liegen flach in $W/stub; die Quellen binden "NN_Ordner/Datei.h" ein -> je Ordner Verweise auf die Stubs
for d in "$P"/src/[0-9]*/; do b=$(basename "$d"); mkdir -p "$W/stub/$b"; for f in "$W"/stub/*.h; do ln -sf "../$(basename "$f")" "$W/stub/$b/$(basename "$f")"; done; done
FL="-std=c++20 -O1 -fms-extensions -fpermissive -w -DNOMINMAX"
[ "$3" = ok ] && FL="$FL -DWERKHOEFE_OK"
g++ $FL -I$W/stub -I$W/shim -I$P/src -I$P/src/03_Bauwerke -I$P/src/09_Lab -DCITY_SRC="\"$W/city_cut.cpp\"" \
    $P/Werkzeuge/stadttest.cpp $P/src/03_Bauwerke/CityModels.cpp $P/src/03_Bauwerke/Werkhoefe.cpp $P/src/03_Bauwerke/Zwergenbauten.cpp $P/src/03_Bauwerke/Stadtnetz.cpp $P/src/03_Bauwerke/Zwergenhaeuser.cpp $P/src/Cw/Bauteile.cpp $P/src/Cw/Material.cpp $P/src/Cw/Zugang.cpp $P/src/Cw/Grossstationen.cpp $P/src/09_Lab/LabStructure.cpp -o "$OUT"
