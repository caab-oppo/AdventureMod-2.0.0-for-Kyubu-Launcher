#pragma once
//
// BatchActions.h -- Mehrfach kaufen / mehrfach herstellen (Bausteine fuer spaeter, 2026-11-10)
// ---------------------------------------------------------------
// Nur Funktionen. Seit 2026-12-01 gibt es zwei Ausloeser fuer das Mehrfach-Herstellen (siehe CraftSeries, Doku\\ZWERGENSTADT.md):
// Strg+Umschalt+H (Spieltakt) und der Chatbefehl /serie [n] (Aliase /batch, /herstellen). Jeder Schritt geht durch die NATIVE Funktion des Spiels (Preis, Geld,
// Tragegrenze 50, Zutaten bleiben Sache des Spiels); nach jedem Schritt wird geprueft, ob genau ein Stueck dazukam
// (und beim Kauf genau der Preis abging) -- sonst Abbruch. Nur Spielthread. Kauf: nur Einzelspieler, nichts in der Hand (offen, Regel 14); Herstellen: auch im Mehrspieler.
// Belege (am eigenen Cube.exe gegengeprueft; Fakten aus CubeWorld-Mods-TR batch_actions SOURCES.md / batch.hpp, GPLv3,
// eigener Code):
//   Kauf:   GameController 0x47B600 thiscall(GC, int Taste), Taste 2 = Kaufzweig. Laden-Widget GC+0x80095C
//           (Zeile/Spalte unter der Maus +0x184/+0x188, Modus +0x1B4 = 0), Ladenware GC+0x800C0C (Seiten wie das
//           Inventar), Rucksack-Widget GC+0x800954 (+0x184/+0x188 = -1 waehrend des Kaufs), GC+0x8008F0 (Ausruestungs-
//           Hinweis aus), Haendler GC+0x8008D8 (+0x140 Rolle 0x80), Haendlerfenster GC+0x8008C4, Geld Kreatur+0x1304.
//   Herstellen: Fortschritt GC+0x1000E78 (-1 = keine Runde), laufende Runde GC+0x1000E7C (Rezept mit Zutatenliste ab +0x11C), gewaehltes
//           Rezept im Widget GC+0x800964 +0x16C. Das Spiel schliesst die Runde selbst mit 0x4709C0 ab, sobald der Fortschritt 1,0
//           erreicht; die Serie startet nur die Runden (siehe BatchActions.cpp). 0x4709C0 wird NICHT mehr selbst aufgerufen.
//
#include "Cw.h"
#include <string>

namespace BatchActions {
	struct Result { int done = 0; std::string why; };
	// Grenze je Gegenstand: 50 (nativ); mit der Zusatzmod UnlimitedItemStacks (g_an[kStapel]) 999 (Obergrenze je Serie).
	int Limit();
	// Ware, ueber der gerade die Maus im Laden steht, n-mal kaufen (hoechstens bis 50 Stueck im Inventar).
	Result BuyHovered(cube::GameController* gc, int n);
	// Ware an Zeile/Spalte des Ladens n-mal kaufen.
	Result BuyAt(cube::GameController* gc, int row, int col, int n);
	// Wie viel geht hoechstens? (Geld/Tragegrenze bzw. Zutaten/Tragegrenze); -1 = nicht moeglich.
	int MaxBuy(cube::GameController* gc, int row, int col);
	int MaxCraft(cube::GameController* gc);
	// Anzahl eines Gegenstands (gleiche Art/Unterart/Material/Level/Seltenheit) im Inventar des Spielers.
	int CountLike(cube::GameController* gc, const void* item0x118);
	// Mehrfach-Herstellen (2026-12-01 neu, Zustandsautomat; Einzelheiten in BatchActions.cpp): CraftSeries nimmt eine Serie von n Runden
	// des im Herstellfenster gewaehlten Rezepts an (n <= 0: so viele wie moeglich) oder lehnt sie mit Grund ab; SeriesTick (je Bild im
	// Spieltakt) startet je Runde den nativen Herstellvorgang, wartet auf sein Ende, prueft den Bestand und startet die naechste Runde.
	// Abbruch bei fehlenden Zutaten, geschlossenem Fenster, Tragegrenze, anderem Rezept, Zeitueberschreitung. Jede Ablehnung und jedes
	// Ergebnis steht als Chatzeile und als Protokollzeile "[Serie] ...". Einzelspieler und Mehrspieler gleich (Begruendung im .cpp).
	void CraftSeries(cube::GameController* gc, int n);
	void SeriesTick(cube::GameController* gc);
	void Hotkey(cube::GameController* gc, const char* quelle);   // Strg+Umschalt+H erkannt (quelle fuers Protokoll): laeuft eine Serie, bricht sie ab; sonst startet sie (n = so viele wie moeglich)
	// Je Bild im Spieltakt (ersetzt den Aufruf von SeriesTick): Tastenmeldung aus dem Hook, Umschalt + native Herstelltaste (startet eine Serie),
	// SeriesTick, Hinweiszeile unten Mitte (Cw::Anzeige, nur bei offenem Herstellfenster) mit Stand "Serie n/m". umschalt = Umschalttaste gehalten.
	void Frame(cube::GameController* gc, bool umschalt);
	bool SeriesActive();
	// Chatbefehle /serie, /batch, /herstellen [n] anmelden (Cw::Befehle). Nur Client.
	bool InstallCommands();
}
