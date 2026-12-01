#!/bin/bash
# Zwergenhaeuser pruefen und als .cub schreiben. Aufruf: stadthaeuser_test.sh [Ausgabeordner]
P=/home/claude/pk; O=${1:-}; [ -n "$O" ] && mkdir -p "$O"
g++ -std=c++20 -O1 -w -I$P/AdventureSDK -I$P/AdventureMod/03_Bauwerke $P/Werkzeuge/stadthaeuser_test.cpp $P/AdventureMod/03_Bauwerke/Zwergenhaeuser.cpp \
  $P/AdventureMod/03_Bauwerke/Werkhoefe.cpp $P/AdventureSDK/Cw/Bauteile.cpp $P/AdventureSDK/Cw/Material.cpp $P/AdventureSDK/Cw/Zugang.cpp -o /tmp/pkb/hauser_test && /tmp/pkb/hauser_test $O
