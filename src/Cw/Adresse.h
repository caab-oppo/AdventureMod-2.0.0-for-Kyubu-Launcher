#pragma once
// ============================================================================
// Cw/Adresse.h -- Spieladressen fuer Cube.exe und Server.exe.
//
// Alle Adressen im Quelltext sind Cube.exe-Adressen (Ghidra, Basis 0x400000).
// Cw::Adr rechnet sie auf das laufende Programm um:
//   Cube.exe:   Basis + (a - 0x400000)
//   Server.exe: Tabelle AddrMap_Server.inc (Cube -> Server), 0 = fehlt im Server
// Die Tabelle erzeugt Werkzeuge/RE/translate2.py, nichts davon ist von Hand.
// Benannte Stellen von kyubu (symbols/*.toml) holt Cw::Symbol.
// ============================================================================
#include <cstdint>

namespace Cw {
	uint32_t Adr(uint32_t cubeVa);                    // Cube.exe-Adresse -> Laufzeitadresse (0 = im Server nicht vorhanden)
	inline uint32_t AdrOff(uint32_t cubeRva) { return Adr(0x400000u + cubeRva); }   // fuer "imageBase + 0x..."-Stellen
	uint32_t AdrSrv(uint32_t serverVa);               // reine Server.exe-Adresse (nur im Server, sonst 0)
	bool HatAdr(uint32_t cubeVa);                     // gibt es die Adresse im laufenden Programm?
	uint32_t HostAdr(uint32_t laufzeit);              // Laufzeitadresse -> Adresse im Hauptprogramm (Basis 0x400000), 0 = ausserhalb
	uint32_t CubeAdr(uint32_t laufzeit);              // Laufzeitadresse -> Cube.exe-Adresse, 0 = keine
	uint32_t Symbol(const char* name);                // kyubu-Symbol (z. B. "cube::World::update"), 0 = unbekannt/ungeprueft
	int AdrTabelleBelegt();                           // Eintraege mit Server-Gegenstueck
	int AdrTabelleGroesse();

	// Bequemer Zeiger auf ein Feld: Feld<float>(kreatur, 0x16C)
	template <class T> inline T* Feld(const void* basis, uint32_t versatz) { return (T*)((uint8_t*)basis + versatz); }
}
