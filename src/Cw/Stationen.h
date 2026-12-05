#pragma once
// ============================================================================
// Cw/Stationen.h -- native Handwerksstationen als Weltobjekte (Typ 0x47..0x4D und Lagerfeuer 0x41).
//
// Eine Station ist ein natives 0x188-Objekt der Zone (wie Zaeune, Tueren, Marktstaende). Das Spiel sucht Stationen
// im Ortsindex der Zone; ein waehrend der Zonenerzeugung angehaengtes Objekt wird vom nativen Indexaufbau mitgenommen
// (Doku: RE_Objekttypen.md, MARKER_TABELLE.md: 0x47 -> "Requires Furnace", 0x48 -> "Requires Anvil", 0x4C -> "Requires Workbench").
// Alle Stationen oeffnen dasselbe native Herstellfenster; welche Rezepte dort stehen, bestimmt der Stationscode im Rezept
// (Recipes.h: 3 Ofen, 4 Amboss, 5 Spinnrad, 6 Webstuhl, 7 Saege, 8 Werkbank, 9 Lagerfeuer).
// Die Groessen (sx, sy, sz in Bloecken) sind die der nativen Werkstaetten (Strukturen\Stadt\Werkstatt_*.txt, Bergdorf).
// Setze() laeuft im Zonen-Thread (Client und Server); der Rest der Datei ist reine Tabelle (Linux-tauglich).
// ============================================================================
#include <cstdint>

namespace Cw {
namespace Stationen {
	enum Typ : int { LAGERFEUER = 0x41, OFEN = 0x47, AMBOSS = 0x48, SPINNRAD = 0x49, WEBSTUHL = 0x4A, SAEGE = 0x4B, WERKBANK = 0x4C, ANPASSUNGSBANK = 0x4D };
	struct Groesse { float sx, sy, sz; };
	struct Modellstation { int typ, x, y, z; float sx, sy, sz; };   // Lage im Modell (Voxel), Fuss auf Hoehe z

	inline bool Ist(int typ) { return typ == LAGERFEUER || (typ >= OFEN && typ <= ANPASSUNGSBANK); }
	inline const char* Name(int typ) {
		switch (typ) {
			case LAGERFEUER: return "Lagerfeuer"; case OFEN: return "Ofen"; case AMBOSS: return "Amboss"; case SPINNRAD: return "Spinnrad";
			case WEBSTUHL: return "Webstuhl"; case SAEGE: return "Saege"; case WERKBANK: return "Werkbank"; case ANPASSUNGSBANK: return "Anpassungsbank"; default: return "?";
		}
	}
	// Stationscode der Rezepte (0 = keine Herstellstation, z. B. Anpassungsbank)
	inline int Herstellstation(int typ) {
		switch (typ) { case OFEN: return 3; case AMBOSS: return 4; case SPINNRAD: return 5; case WEBSTUHL: return 6; case SAEGE: return 7; case WERKBANK: return 8; case LAGERFEUER: return 9; default: return 0; }
	}
	inline Groesse StandardGroesse(int typ) {
		switch (typ) {
			case OFEN: return { 3.0f, 3.0f, 6.0f };           case AMBOSS: return { 1.5f, 1.0f, 1.0f };
			case SPINNRAD: return { 1.5f, 1.5f, 1.0f };       case WEBSTUHL: return { 1.5f, 1.5f, 3.0f };
			case SAEGE: return { 1.5f, 1.5f, 1.0f };          case WERKBANK: return { 1.8f, 1.8f, 1.2f };
			case ANPASSUNGSBANK: return { 1.8f, 1.8f, 1.2f }; default: return { 2.4f, 2.4f, 0.5f };   // Lagerfeuer
		}
	}
	inline Modellstation Auf(int typ, int x, int y, int z) { const Groesse g = StandardGroesse(typ); return { typ, x, y, z, g.sx, g.sy, g.sz }; }

	// Station an der Weltposition (Mitte wx, wy; Fuss wz = erster Luftblock) in die Zone haengen. orient 0..3. false bei einem Fehler.
	// Nur im Zonen-Thread, waehrend der Erzeugung (vor dem Ortsindex). Absturzsicher.
	bool Setze(void* zone, int typ, float wx, float wy, int wz, int orient, float sx, float sy, float sz);
	inline bool Setze(void* zone, int typ, float wx, float wy, int wz, int orient) { const Groesse g = StandardGroesse(typ); return Setze(zone, typ, wx, wy, wz, orient, g.sx, g.sy, g.sz); }
}
}
