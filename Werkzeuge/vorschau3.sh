#!/bin/bash
# Vorschauen der verwinkelten Zwergenstadt: Gesamtkarte und Isoansichten (Plaetze, Gasse, Handwerk, Bruecke, Tor).
# Aufruf: vorschau3.sh <stadttest-Programm> <Ausgabeordner> [Seed]
B=${1:-/tmp/st/neu2}; O=${2:-/home/claude/vorschau3}; SEED=${3:-4711}; T=/home/claude/pk/Werkzeuge; mkdir -p $O
CFG="2 5000 -3000 1170 $SEED"
$B $CFG $O/karte.ppm > $O/log.txt 2>&1; python3 $T/stadtkarte.py $O/karte.ppm $O/karte.png 1800
view() { # name x0 y0 w h scale zmax rot
  DUMP="$2,$3,$4,$5,$O/$1.raw" $B $CFG > /dev/null 2>&1; python3 $T/iso.py $O/$1.raw $O/$1.png $6 $7 $8; rm -f $O/$1.raw
}
while read -r name x0 y0 w h sk zm rot; do view $name $x0 $y0 $w $h $sk $zm $rot; done < ${O}/ansichten.txt
