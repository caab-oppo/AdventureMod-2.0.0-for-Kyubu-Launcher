#pragma once
//
// ModelIds.h -- feste Modellnummern fuer eigene .cub-Teile (SERVER_PLAN.md Stufe 1, 2026-11-10)
// ---------------------------------------------------------------
// Das Wesen-Update des Spiels uebertraegt nur Modellnummern (Aussehen +0x8C.. int16). Server und alle Clients muessen
// daher fuer dieselbe .cub dieselbe Nummer haben. Bisher vergab MobLab::InjectFile freie Registry-Plaetze in
// Ladereihenfolge -- je Rechner anders. Jetzt: alle .cub unter Strukturen\Mobs (ohne Vorschau-Ordner), Pfad relativ
// zum Spielordner, klein geschrieben, sortiert -> Nummer kBase + Rang. Im Server ohne Grafik (nur die Nummer), im
// Client legt InjectFile das Modell genau dort an. Neue Dateien nach dem Start bekommen keine feste Nummer (Log).
// Hash der Liste geht im Mod-Kanal (HELLO) mit -> Server meldet abweichende Teile-Staende.
//
#include <cstdint>
#include <string>

namespace ModelIds {
	static const int kBase = 0x1000;                    // ueber den nativen 0xA09 Plaetzen; int16 reicht bis 0x7FFF
	void Build();                                       // einmal beim Start (beliebiger Thread, idempotent)
	int Get(const std::string& path);                   // absoluter oder relativer Pfad -> feste Nummer, -1 = keine
	int Count();
	std::string PathOf(int idx);                       // feste Nummer -> Pfad (relativ zum Spielordner), leer = keine
	bool InFixedRange(int idx);
	uint32_t Hash();
	std::string Status();
}
