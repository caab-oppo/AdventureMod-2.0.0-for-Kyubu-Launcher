#pragma once
//
// RegionExplorer.h -- Regionen-Liste auf der Weltkarte (M), 2026-11-10
// ---------------------------------------------------------------
// Links auf der offenen Karte: Staedte, Herausforderungen (Auftraege mit Zustand) und Orte (Wahrzeichen), die das Spiel
// schon erzeugt hat und noch im Speicher haelt, nach Abstand sortiert. Linksklick auf eine Zeile setzt das Ziel
// (MapMarkers: orangefarbener Punkt "Ziel: ..."), Linksklick auf das Ziel nochmal hebt es auf.
// Nur Lesen, keine Erzeugung, keine Schreibzugriffe aufs Spiel. Eigener Code; die Speicheranordnung ist am eigenen
// Cube.exe ermittelt (zuerst beschrieben in CubeWorld-Mods-TR region_explorer; von dort ist kein Code uebernommen):
//   WorldMap = GC+0x800D44, Blocktabelle +0xB0 (Index x*1024+y, Block = 16384 Bloecke), je Block bei +0x34000
//   64 Eintraege zu 0x68 Byte: +0x00/+0x08 x/y (Festkomma), +0x18 Art, +0x1C Unterart, +0x20 Namens-Samen, +0x24 Level,
//   +0x30 Auftrags-Samen, +0x34 Auftrag, +0x38 Rasse, +0x3C Auftrags-Level, +0x41 Zustand (0 offen, 1 laeuft, 2 erledigt).
//   Namen: Silbentabellen des Spiels 0x76B808/0x76B9F0 (vom Generator 0x5A0ED0 gefuellt), Auswahl wie 0x5A34B6:
//   Vorsilbe (s/7 + s*13) % 20, Nachsilbe (s*7 + s/10) % 20.
//   Farbe wie die Karte (0x43CA60): C(L) = 1 - 1/((L-1)*0.05+1); Region <= C(Spieler)-0.1 weiss, <= +0.1 tuerkis, sonst rot.
//
#include "Cw.h"
#include <string>

struct IDirect3DDevice9;

namespace RegionExplorer {
	void Draw(cube::GameController* gc, IDirect3DDevice9* dev, int w, int h);   // EndScene (Spielthread)
	std::string Status();
}
