#pragma once
//
// BatchActions.h -- Mehrfach kaufen / mehrfach herstellen (Bausteine fuer spaeter, 2026-11-10)
// ---------------------------------------------------------------
// Nur Funktionen, noch ohne Oberflaeche. Jeder Schritt geht durch die NATIVE Funktion des Spiels (Preis, Geld,
// Tragegrenze 50, Zutaten bleiben Sache des Spiels); nach jedem Schritt wird geprueft, ob genau ein Stueck dazukam
// (und beim Kauf genau der Preis abging) -- sonst Abbruch. Nur Spielthread, nur Einzelspieler, nichts in der Hand.
// Belege (am eigenen Cube.exe gegengeprueft; Fakten aus CubeWorld-Mods-TR batch_actions SOURCES.md / batch.hpp, GPLv3,
// eigener Code):
//   Kauf:   GameController 0x47B600 thiscall(GC, int Taste), Taste 2 = Kaufzweig. Laden-Widget GC+0x80095C
//           (Zeile/Spalte unter der Maus +0x184/+0x188, Modus +0x1B4 = 0), Ladenware GC+0x800C0C (Seiten wie das
//           Inventar), Rucksack-Widget GC+0x800954 (+0x184/+0x188 = -1 waehrend des Kaufs), GC+0x8008F0 (Ausruestungs-
//           Hinweis aus), Haendler GC+0x8008D8 (+0x140 Rolle 0x80), Haendlerfenster GC+0x8008C4, Geld Kreatur+0x1304.
//   Herstellen: 0x4709C0 thiscall(GC) schliesst EINE Runde ab (verbraucht die Zutaten aus der Liste GC+0x1000F98 =
//           vector<{Item, int Anzahl}>, legt das Ergebnis GC+0x1000E7C an). Nur aufrufen, wenn das native Herstellen
//           eine Runde fertig hat (Fortschritt GC+0x1000E78 == -1) und alle Zutaten reichen.
//
#include "Cw.h"
#include <string>

namespace BatchActions {
	struct Result { int done = 0; std::string why; };
	// Ware, ueber der gerade die Maus im Laden steht, n-mal kaufen (hoechstens bis 50 Stueck im Inventar).
	Result BuyHovered(cube::GameController* gc, int n);
	// Ware an Zeile/Spalte des Ladens n-mal kaufen.
	Result BuyAt(cube::GameController* gc, int row, int col, int n);
	// Ausgewaehltes Rezept n-mal abschliessen (nachdem das Spiel eine Runde fertig hat).
	Result CraftRepeat(cube::GameController* gc, int n);
	// Wie viel geht hoechstens? (Geld/Tragegrenze bzw. Zutaten/Tragegrenze); -1 = nicht moeglich.
	int MaxBuy(cube::GameController* gc, int row, int col);
	int MaxCraft(cube::GameController* gc);
	// Anzahl eines Gegenstands (gleiche Art/Unterart/Material/Level/Seltenheit) im Inventar des Spielers.
	int CountLike(cube::GameController* gc, const void* item0x118);
}
