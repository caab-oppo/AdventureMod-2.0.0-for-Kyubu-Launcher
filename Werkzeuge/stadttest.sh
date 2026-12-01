#!/bin/bash
# Planpruefung der Stadt nativ unter Linux (ohne Spiel). Aufruf: stadttest.sh <City.cpp> <Ausgabe> [ok]
#   <City.cpp>  Quelle (z. B. der Stand vor dem Umbau: git show <commit>:AdventureMod/03_Bauwerke/City.cpp)
#   3. Argument "ok": Distrikte/Werkhoefe-Ausgabe einbinden (nur mit der neuen City.cpp)
# Es wird nur der Planungsteil der City.cpp uebersetzt (alles vor "static volatile LONG c_fences"); Spiel-Kopfzeilen sind durch
# Stubs unter /tmp/st/stub ersetzt (Cw.h, LabBridge.h und leere Kopfzeilen). Siehe Werkzeuge/stadttest_stubs.sh.
set -e
SRC=${1:-/home/claude/pk/AdventureMod/03_Bauwerke/City.cpp}; OUT=${2:-/tmp/st/stadttest}
P=/home/claude/pk; W=/tmp/st; mkdir -p $W
n=$(grep -n "static volatile LONG c_fences" "$SRC" | cut -d: -f1)
head -n "$n" "$SRC" > $W/city_cut.cpp; echo "}" >> $W/city_cut.cpp
FL="-std=c++20 -O1 -fms-extensions -fpermissive -w -DNOMINMAX"
[ "$3" = ok ] && FL="$FL -DWERKHOEFE_OK"
g++ $FL -I$W/stub -I$W/shim -I$P/AdventureSDK -I$P/AdventureMod/03_Bauwerke -I$P/AdventureMod/09_Lab -DCITY_SRC="\"$W/city_cut.cpp\"" \
    $P/Werkzeuge/stadttest.cpp $P/AdventureMod/03_Bauwerke/CityModels.cpp $P/AdventureMod/03_Bauwerke/Werkhoefe.cpp $P/AdventureMod/03_Bauwerke/Zwergenbauten.cpp $P/AdventureMod/03_Bauwerke/Stadtnetz.cpp $P/AdventureMod/03_Bauwerke/Zwergenhaeuser.cpp $P/AdventureSDK/Cw/Bauteile.cpp $P/AdventureSDK/Cw/Material.cpp $P/AdventureSDK/Cw/Zugang.cpp $P/AdventureSDK/Cw/Grossstationen.cpp $P/AdventureMod/09_Lab/LabStructure.cpp -o "$OUT"
