#pragma once
//
// Ships.h -- Schiffe im SERVER (Mehrspieler), 2026-11-30
// ---------------------------------------------------------------
// Bisher lebte das Taxi-Luftschiff nur im Client (AirshipSpawner schreibt in gc+0x2F0). Im Mehrspieler baut der Client seine
// Luftschiffliste aber aus den Server-Paketen neu auf -> Client-Schiffe sind unsichtbar fuer andere und werden geloescht.
// Hier laufen die Schiffe im Server: Eintrag in die Luftschiff-Map der Server-Welt (world+0xC, std::map<int64, AirshipObj*>),
// das Spiel schickt sie selbst an alle Clients. Der Client fragt ueber den Mod-Kanal an (Dock/Abflug) und bekommt den Zustand
// zurueck (CH_SHIP_STATE). Weitere Schiffsarten (Piraten-Luftschiff, Seeschiff) bekommen je eine eigene Verhaltensfunktion.
// GUID der Server-Schiffe: 0x0000050100000000 + Index (oberes Wort 0x501; 0x500 ist im Client vor dem Loeschen geschuetzt).
//
#include "Cw.h"
#include <cstdint>

namespace Ships {
	static const int64_t kU = 65536;                    // 1 Block in Positionseinheiten

	// 0x78-Kern des Luftschiffs (liegt im SDK: Cw/Schiffe.h)
	typedef Cw::Schiffe::Schiffskern ShipCore;

	// Schiffsart. Kuenftige Arten (Piraten-Luftschiff, Seeschiff) bekommen je eine eigene Verhaltensfunktion in Ships.cpp.
	enum Kind { KIND_TAXI = 1 };

	// Ablaufstufe (Taxi)
	enum Phase {
		PH_APPROACH = 0,     // fliegt/sinkt zum Anlegepunkt
		PH_DOCKED = 1,       // wartet am Dock, noch kein Ziel
		PH_WAIT_DEPART = 2,  // Ziel gekauft, Abflug bei departAt
		PH_CRUISE = 3        // Fahrt zum Zieldorf
	};

	// Installiert die Kanaele: Server -> Anfragen (28, 29) + Takt; Client -> Zustand (30)
	void Install();

	// ---- Client (nur Mehrspieler, Positionseinheiten 1 Block = 65536) ----
	void ClientRequestDock(int64_t dockX, int64_t dockY, int64_t dockZ);   // hoechstens alle 3 s je Dock
	void ClientRequestDepart(int64_t dockX, int64_t dockY, int64_t tgtX, int64_t tgtY, unsigned long delayMs);
	bool ClientShipAt(int64_t dockX, int64_t dockY, int phaseMask);       // Schiff am Dock (jungen Zustand < 3 s), (1<<phase) & phaseMask
	bool ClientShipCruisingFrom(int64_t dockX, int64_t dockY);            // Schiff, das von diesem Dock abgelegt hat, faehrt
	void ClientTick(cube::GameController* gc);                            // je Frame: Diagnose (kommen Server-Schiffe an?)
}
