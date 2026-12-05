#pragma once
// ============================================================================
// Cw/Leistung.h -- Messwerte fuer LAB und Protokoll (Herzschlaege, Zaehler,
// Zonenzeiten, Adressraum). Billig und ohne Sperren.
// (Frueher im CrashLogger; Absturzberichte schreibt jetzt kyubu: kyubu\logs\crash-*.txt.)
// ============================================================================
#include <cstdint>
#include <string>
#include <windows.h>

namespace Cw {
namespace Leistung {
	enum HerzschlagId { BEAT_GAME = 0, BEAT_LAB = 1, BEAT_ZONE = 2, BEAT_N = 3 };
	enum ZaehlerId { PC_RIVER_CALLS = 0, PC_RIVER_MISSES = 1, PC_HEIGHT_CALLS = 2, PC_COUNT = 8 };
	void Herzschlag(int welcher);
	void Zaehle(int welcher, long n = 1);
	void ZonenErzeugung(double ms);       // Dauer einer ganzen Zonenerzeugung
	void ZonenSetzen(double ms);          // davon: Mod-Objekte setzen
	void Bericht(const char* text);       // Leistungsbericht (Spielthread, ~1x je Sekunde)
	std::string LetzterBericht();
	std::string Zusammenfassung();        // Zaehler, Zonenzeiten, Herzschlaege

	struct Adressraum {
		unsigned freeMB = 0, largestFreeMB = 0, committedMB = 0, reservedMB = 0, imageMB = 0;
		unsigned limitMB = 0;
		bool ok = false;
	};
	Adressraum FrageAdressraum(HANDLE prozess, uintptr_t maxAddr = 0);
	int ExeHat4GB(const char* exePfad);   // 1 = Large-Address-Aware gesetzt, 0 = nicht, -1 = unlesbar
}
}
