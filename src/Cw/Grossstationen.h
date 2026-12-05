#pragma once
// ============================================================================
// Cw/Grossstationen.h -- grosse Arbeitsstationen mit Serienherstellung (2026-12-01, Vorgabe Sim)
//
// Vier grosse Verwandte der nativen Stationen: Grosse Saege (Saege), Esse (Ofen), Webeinheit (Webstuhl) und Braueinheit
// (Lagerfeuer = Kochen und Brauen). Jede besteht aus
//   * einem prozeduralen Modell (Cw::Bauteile::Raster, Vorderseite y = 0, unterste Lage z = 0 steht auf dem Boden) und
//   * genau einer nativen Station (Cw::Stationen::Modellstation) in der Mitte des Modells. Diese Station ist das echte
//     Weltobjekt: Mit [R] wird sie wie ihre kleinen Verwandten benutzt, das native Herstellfenster geht auf.
// Wo eine grosse Station in der Welt steht, merkt sich die Laufzeitliste (Melde, beim Bau der Zone, Client und Server).
// BatchActions fragt Finde() bei offenem Herstellfenster: Steht der Spieler an einer grossen Station, wird nach dem ersten
// Herstellen automatisch in Stapeln zu je kStapel Stueck weitergearbeitet, bis [Entf] gedrueckt oder die Station verlassen wird.
// Die Modelle sind reine Rechnung (Linux-tauglich, Vorschau ueber Werkzeuge); nur Melde/Finde sind Laufzeit (threadsicher).
// ============================================================================
#include "Cw/Bauteile.h"
#include "Cw/Stationen.h"
#include <cstdint>

namespace Cw {
namespace Grossstationen {
	enum Art { GROSSE_SAEGE = 0, ESSE = 1, WEBEINHEIT = 2, BRAUEINHEIT = 3, ANZAHL = 4 };
	static const int kStapel = 5;                 // je Durchgang so viele Runden auf einmal
	static const float kReichweite = 9.0f;        // Abstand (Bloecke, waagerecht) Spieler -> Stationsmitte, der als "an der Station" gilt

	struct Modell {
		Cw::Bauteile::Raster r;
		Cw::Stationen::Modellstation station;     // Modellkoordinaten, Fuss z = 0 (erste Lage ueber dem Boden)
	};

	const char* Name(int art);                    // "Grosse Saege", "Esse", "Webeinheit", "Braueinheit"
	int StationTyp(int art);                      // Cw::Stationen::SAEGE, OFEN, WEBSTUHL, LAGERFEUER
	Modell Bauen(int art, uint32_t seed);

	// ---- Laufzeit: wo stehen grosse Stationen? (Weltkoordinaten in Bloecken, z = Fuss) ----
	void Melde(int art, float wx, float wy, int wz);
	// Naechste grosse Station innerhalb kReichweite (waagerecht) und 6 Bloecken Hoehenunterschied; -1 = keine. dist optional.
	int Finde(float wx, float wy, float wz, float* dist = nullptr);
	int Anzahl();                                 // gemeldete Stationen (Protokoll)
}
}
