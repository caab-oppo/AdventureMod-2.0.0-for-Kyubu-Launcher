#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
#include "AirshipSpawner.h"
#include "Cw.h"
#include "02_Welt/Wegfinder.h"
#include "Ships.h"
#include <windows.h>
#include <iostream>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cstdint>

// ===================================================================
// AirshipSpawner.cpp -- Piratenschiff, das zwischen Doerfern pendelt.
// Ablauf: EINSTEIGEN (neben Spieler absinken) -> FAHRT (Wegfinder-Route).
//
// WICHTIG (2026-07-24): tree_populate (0x208FF0) crasht in der Alpha IMMER.
// Loesung: Schiff EINMAL einfuegen (Objekt lebt trotz Crash), Objekt-Zeiger
// merken und jede Runde unser 0x78-Paket DIREKT auf das lebende Objekt
// schreiben. Kein g_broken mehr -> die Bewegung laeuft ueber unseren Code.
// ===================================================================

namespace AirshipSpawner {

	static const double kUnitsPerBlock = 65536.0;
	static const int    kNumAirships   = 1;
	static const int    kCrewPerShip   = 5;

	// Flug- und Gelaendekonstanten (Tempo, Hoehen, Gelaendefolge) stehen im SDK (Cw::Schiffe, Cw/Schiffe.h)
	static const double kBoardSideBlocks   = 5.0;   // seitlicher Versatz zum Spieler
	static const DWORD  kBoardHoldMs       = 15000; // Einstiegsfenster

	typedef Cw::Schiffe::Schiffskern Airship;   // 0x78-Kern (SDK)

	static Airship g_airships[kNumAirships];
	static void*   g_shipObj[kNumAirships];   // lebender Objekt-Zeiger in der AirshipMap
	static bool    g_shipReady[kNumAirships];  // schon eingefuegt?
	static bool  g_enabled  = false;
	static bool  g_spawned  = false;
	static bool  g_broken   = false;
	static DWORD g_lastTick = 0;

	// Einstiegs-Phase
	enum ShipPhase { PHASE_BOARDING, PHASE_CRUISING };
	static ShipPhase g_phase = PHASE_BOARDING;
	static int64_t   g_boardX = 0, g_boardY = 0, g_boardZ = 0;
	static DWORD     g_holdStart = 0;
	static double g_avgFrameMs = 30.0;      // geglaettete Framezeit -> Lade-Last
	static double g_throttle   = 1.0;
	static int64_t g_targetZ[kNumAirships];     // geglaettete Zielhoehe
	static int64_t g_rawTargetZ[kNumAirships];  // rohe (sprunghafte) Zielhoehe aus der Abtastung
	static DWORD   g_lastGroundMs = 0;

	static std::vector<Wegfinder::Waypoint> g_flightRoute;
	static Wegfinder::AIState g_shipAI[kNumAirships];

	// --- Bergdorf-Taxi (gerichteter Einzelflug) -------------------------------
	static bool    g_taxiMode   = false;  // laeuft ein Taxi-Flug (DockAt/Depart)?
	static int64_t g_taxiTgtX   = 0, g_taxiTgtY = 0;
	static DWORD   g_boardHoldMs = kBoardHoldMs; // Boarding-Fenster (Piraten-Route)
	static bool    g_noCrew     = false;  // Taxi: keine feindliche Crew
	static bool    g_taxiHasTarget = false; // Ziel gekauft -> Abflug geplant
	static DWORD   g_departAt   = 0;      // Zeitpunkt (GetTickCount) fuer den Abflug
	// Mehrspieler (2026-11-30): Schiffe laufen im Server (Ships.cpp). Dock des letzten DockAt-Aufrufs + Zeit der letzten Anfrage.
	static bool    g_mpHaveDock = false;
	static int64_t g_mpDockX = 0, g_mpDockY = 0;

	struct CrewMember { uint64_t guid; double offX, offY, offZ; };
	static CrewMember g_crew[kNumAirships][kCrewPerShip];
	static int        g_crewCount[kNumAirships];

	static cube::Creature* FindByGuid(cube::GameController* gc, uint64_t guid) {
		if (!gc) return nullptr;
		CW_TRY { auto* m = gc->world.EntitesMap; return m ? m->Find(guid) : nullptr; }
		CW_EXCEPT { return nullptr; }
	}
	static float  D2R(float d) { return d * 0.017453292519943295f; }

	using Fn_ValueAt   = void* (__thiscall*)(void*, const void*);
	using Fn_Subscript = void** (__thiscall*)(void*, const void*);
	using Fn_Ctor      = void* (__thiscall*)(void*);
	using Fn_TreePop   = void* (__thiscall*)(void*, const void*);

	// Einmalig einfuegen. Alte Reihenfolge: erst *slot=obj (Schiff erscheint),
	// dann Kern selbst kopieren, dann tree_populate best-effort (Crash egal).
	// Rueckgabe: obj-Zeiger (oder 0). rc via out.
	static void* InsertShip(void* mapField, const Airship* pkt, int* rcOut) {
		Fn_ValueAt   mapGet = (Fn_ValueAt)  (Cw::AdrOff(0x2F000));
		Fn_Subscript mapSub = nullptr;
		Fn_Ctor      ctor   = nullptr;
		Cw::Schiffe::Verfuegbar(nullptr, (void**)&ctor, (void**)&mapSub);   // Konstruktor 0x466510, map operator[] 0x468AD0
		void* existing = 0;
		CW_TRY {
			void* mapObj = *(void**)mapField;
			uint64_t searchKey = pkt->GUID;
			existing = mapObj ? mapGet(mapObj, &searchKey) : 0;
		} CW_EXCEPT { *rcOut = 3; return 0; }
		if (existing != 0) { *rcOut = 10; return existing; }

		void* obj = 0; void** slot = 0;
		CW_TRY {
			obj = Cw::Spiel::Neu(0xA0);
			if (obj == 0) { *rcOut = 1; return 0; }
			obj = ctor(obj);
			uint64_t searchKey = pkt->GUID;
			slot = mapSub(mapField, &searchKey);
			if (slot == 0) { *rcOut = 2; return 0; }
			*slot = obj;                       // Schiff ist jetzt in der Map (erscheint)
			memcpy(obj, pkt, 0x78);            // Kern selbst setzen (Position/Ziel/GUID)
		} CW_EXCEPT { *rcOut = 3; return obj; }

		// tree_populate nur als Bonus (setzt Render-Zusatzfelder). Crash wird verkraftet.
		uint8_t src[0xA0];
		memset(src, 0, sizeof(src));
		memcpy(src, pkt, 0x78);
		CW_TRY { ((Fn_TreePop)(Cw::AdrOff(0x208FF0)))(obj, src); *rcOut = 0; }
		CW_EXCEPT { *rcOut = 4; }
		return obj;                            // Objekt lebt in JEDEM Fall
	}

	// Unser 0x78-Kern direkt auf das lebende Objekt schreiben (Bewegung -> Render).
	static void PushCore(void* obj, const Airship* pkt) {
		if (!obj) return;
		CW_TRY { memcpy(obj, pkt, 0x78); } CW_EXCEPT {}
	}

	static void SpawnAround(cube::GameController* gc) {
		uint64_t startGuid = 0x50000000000ULL;
		uint32_t plvl = (uint32_t)Cw::Spiel::SpielerLevel(gc);
		int64_t px = gc->local_player->entity_data.position.X;
		int64_t py = gc->local_player->entity_data.position.Y;
		int64_t pz = gc->local_player->entity_data.position.Z;
		int64_t flightZ = pz + (int64_t)(Cw::Schiffe::kFlughoeheBlk * kUnitsPerBlock);

		g_flightRoute = Wegfinder::GenerateVillageRoute(gc, flightZ, 15000);
		if (g_flightRoute.empty()) return;

		for (int i = 0; i < kNumAirships; i++) {
			Airship a; memset(&a, 0, sizeof(a));
			a.GUID = startGuid + (uint64_t)i;

			g_boardX = px + (int64_t)(kBoardSideBlocks * kUnitsPerBlock);
			g_boardY = py;
			g_boardZ = pz + (int64_t)(Cw::Schiffe::kAndockhoeheBlk * kUnitsPerBlock);
			g_phase  = PHASE_BOARDING;
			g_holdStart = 0;

			a.posX = g_boardX;
			a.posY = g_boardY;
			a.posZ = pz + (int64_t)(Cw::Schiffe::kStarthoeheBlk * kUnitsPerBlock);

			g_shipAI[i] = Wegfinder::AIState{};
			g_shipAI[i].targetWaypointIndex = 0;
			double dxB = (double)(g_flightRoute[0].x - a.posX) / kUnitsPerBlock;
			double dyB = (double)(g_flightRoute[0].y - a.posY) / kUnitsPerBlock;
			g_shipAI[i].heading = std::atan2(dyB, dxB);

			a.velX = a.velY = a.velZ = 0.0f;
			a.rot = (float)(g_shipAI[i].heading * 57.29577951308232) - 90.0f;
			a.pathrot = a.rot;
			a.flight_stage = 3;
			// Ziel = eigene Position -> native Engine steuert NICHT gegen (wir schreiben pos selbst).
			a.stX = a.tgX = a.posX; a.stY = a.tgY = a.posY; a.stZ = a.tgZ = a.posZ;
			g_airships[i] = a;
			g_shipObj[i]  = 0;
			g_shipReady[i] = false;
			g_targetZ[i]  = flightZ;
			g_rawTargetZ[i] = flightZ;

			g_crewCount[i] = 0;
			for (int j = 0; !g_noCrew && j < kCrewPerShip; j++) {
				double ox = (j % 2 == 0) ? -1.8 : 1.8;
				double oy = -3.0 + (double)(j / 2) * 2.5;
				double oz = 1.5;
				Vector3<int64_t> cpos(a.posX + (int64_t)(ox * kUnitsPerBlock),
					a.posY + (int64_t)(oy * kUnitsPerBlock),
					a.posZ + (int64_t)(oz * kUnitsPerBlock));
				cube::Creature* c = cube::util::SpawnMonster(cpos, cube::Creature::Race::Bandit, cube::util::Hostility::Monster, plvl);
				if (c) {
					cube::util::SetAggroRadius(c, cube::util::kNativeAggroRadius);  // nativ 200
					g_crew[i][j].guid = (uint64_t)c->GUID;
					g_crew[i][j].offX = ox; g_crew[i][j].offY = oy; g_crew[i][j].offZ = oz;
					g_crewCount[i]++;
				}
			}
		}
	}

	static void TickAll(cube::GameController* gc, unsigned int dt) {
		// Adaptive Drossel: ruckelt das Spiel (hohe Framezeit = laedt), fliegt das Schiff langsamer.
		g_avgFrameMs = g_avgFrameMs * 0.9 + (double)dt * 0.1;
		g_throttle = 30.0 / g_avgFrameMs;
		if (g_throttle > 1.0) g_throttle = 1.0;
		if (g_throttle < 0.25) g_throttle = 0.25;
		double effSpeed = Cw::Schiffe::kTempoBps * g_throttle;
		double dts = (double)dt / 1000.0;
		for (int i = 0; i < kNumAirships; i++) {
			Airship* a = &g_airships[i];

			if (g_phase == PHASE_BOARDING) {
				// Horizontal zum Dock/Steg EINSCHWENKEN (glatt gleiten + banken), vertikal ans Dock-Level annaehern (SDK).
				bool docked = Cw::Schiffe::Anflug(*a, g_boardX, g_boardY, g_boardZ, dts);
				if (docked) {
					if (g_taxiMode) {
						if (g_taxiHasTarget && GetTickCount() >= g_departAt) {
							g_phase = PHASE_CRUISING;
						}
					} else if (g_holdStart == 0) {
						g_holdStart = GetTickCount();
					} else if (GetTickCount() - g_holdStart > g_boardHoldMs) {
						g_phase = PHASE_CRUISING;
					}
				}
			} else {
				Wegfinder::TickMovement(g_shipAI[i], g_flightRoute,
					a->posX, a->posY, a->posZ,
					a->velX, a->velY, a->velZ, a->rot,
					effSpeed, Cw::Schiffe::kDrehRadProS, dt);
				// Terrain-Following: Rohziel abtasten, dann WEICH annaehern -> kein Huepfen (SDK).
				Cw::Schiffe::Gelaendefolge(&gc->world, *a, g_shipAI[i].heading, g_targetZ[i], g_rawTargetZ[i], g_lastGroundMs, GetTickCount(), dts);
			}
			// Taxi: bei Ankunft am Zieldorf ANLEGEN (sanft absinken + schweben, KEIN Despawn).
			if (g_taxiMode && g_phase == PHASE_CRUISING) {
				// Ziel: der Steg auf der +X-Seite des Zieldorf-Turms (wie beim Start-Dock).
				int64_t sx, sy, dockZ;
				if (Cw::Schiffe::Ankunft(&gc->world, g_taxiTgtX, g_taxiTgtY, *a, &sx, &sy, &dockZ)) {
					g_boardX = sx; g_boardY = sy; g_boardZ = dockZ;
					g_phase = PHASE_BOARDING;      // schwenkt jetzt zum Steg ein (horizontal + absinken)
					g_taxiHasTarget = false; g_departAt = 0; g_holdStart = 0;
					g_flightRoute.clear();
				}
			}
			// Ziel = eigene Position halten -> Engine steuert nicht gegen, WIR bewegen pos.
			Cw::Schiffe::Ruhig(*a);

			// Besatzung auf dem Deck mitfuehren.
			double ch = std::cos(D2R(a->rot + 90.0f)), sh = std::sin(D2R(a->rot + 90.0f));
			for (int j = 0; j < g_crewCount[i]; j++) {
				cube::Creature* c = FindByGuid(gc, g_crew[i][j].guid);
				if (!c) continue;
				double ox = g_crew[i][j].offX, oy = g_crew[i][j].offY;
				int64_t wx = a->posX + (int64_t)((ox * ch - oy * sh) * kUnitsPerBlock);
				int64_t wy = a->posY + (int64_t)((ox * sh + oy * ch) * kUnitsPerBlock);
				int64_t wz = a->posZ + (int64_t)(g_crew[i][j].offZ * kUnitsPerBlock);
				Cw::Wesen::SetzePos(c, wx, wy, wz);
			}
		}
	}

	static void Publish(cube::GameController* gc) {
		if (g_broken) return;
		void* mapField = (void*)&gc->world.AirshipMap;
		if (!Cw::Schiffe::MapGueltig(&gc->world)) { g_broken = true; return; }
		if (!Cw::Welt::WeltBetreten(&gc->world)) { g_broken = true; return; }
		for (int i = 0; i < kNumAirships; i++) {
			if (!g_shipReady[i]) {
				int rc = 9;
				g_shipObj[i] = InsertShip(mapField, &g_airships[i], &rc);
				g_shipReady[i] = true;
			}
			// Jede Runde: unser bewegtes Paket direkt aufs lebende Objekt schreiben.
			PushCore(g_shipObj[i], &g_airships[i]);
		}
		Cw::Welt::WeltVerlassen(&gc->world);
	}

	class AirshipMod : public Cw::Baustein {
	public:
		void OnGameTick(cube::GameController* gc) override {
			Ships::ClientTick(gc);                                     // je Frame: Diagnose Server-Schiffe (auch bei abgeschaltetem Labor-Schiff)
			if (Cw::Netz::ClientLinked()) return;                        // Mehrspieler: kein lokales Schiff (laeuft im Server)
			if (!g_enabled || g_broken || !gc || !gc->local_player) return;
			// Beim Laden nicht neu spawnen -- ausser im Taxi-Modus (sonst wuerde der
			// Flug abbrechen und SpawnAround am Spieler eine Piraten-Route starten).
			if (*(uint8_t*)((uint8_t*)gc + 0x800585) != 0) { if (!g_taxiMode) g_spawned = false; return; }
			DWORD now = GetTickCount();
			unsigned int dt = (g_lastTick != 0) ? (unsigned int)(now - g_lastTick) : 50u;
			g_lastTick = now;
			if (dt > 1000) dt = 50;
			if (!g_spawned && !g_taxiMode) {
				int64_t px = gc->local_player->entity_data.position.X;
				int64_t py = gc->local_player->entity_data.position.Y;
				if (px == 0 && py == 0) return;
				SpawnAround(gc);
				g_spawned = true;
			}
			TickAll(gc, dt);
			Publish(gc);
			// (Kein Despawn mehr: das Schiff legt am Zieldorf an und bleibt dort schweben.
			//  Kauft der Spieler dort erneut eine Richtung, fliegt DASSELBE Schiff weiter.)
		}
	};
	static AirshipMod g_mod;

	bool IsEnabled() { return g_enabled; }

	void Toggle() {
		if (Cw::Netz::ClientLinked()) { std::cout << "[Airship] Labor-Schiff (STRG+8) nur im Einzelspieler" << std::endl; return; }
		g_enabled = !g_enabled;
		g_spawned = false; g_broken = false; g_lastTick = 0;
		g_phase = PHASE_BOARDING; g_holdStart = 0;
		g_flightRoute.clear();
		for (int i = 0; i < kNumAirships; i++) {
			g_shipAI[i] = Wegfinder::AIState{}; g_crewCount[i] = 0;
			g_shipObj[i] = 0; g_shipReady[i] = false;
		}
	}

	// Mehrspieler: Zustand kommt vom Server (Ships::Client*), Bezug = Dock des letzten DockAt-Aufrufs.
	bool IsBusy() {
		// Mehrspieler: immer "frei" -- sonst blockierte ein Schiff am letzten Dock (Dorf A) die Anforderung am naechsten Posten (Dorf B).
		// Ships::ClientRequestDock drosselt auf eine Anfrage je 3 s und Dock; der Server uebergeht Docks, denen schon ein Schiff dient.
		if (Cw::Netz::ClientLinked()) return false;
		return g_enabled && g_taxiMode;
	}
	bool IsDocked() {
		if (Cw::Netz::ClientLinked()) return g_mpHaveDock && Ships::ClientShipAt(g_mpDockX, g_mpDockY, (1 << 0) | (1 << 1));   // Anflug oder angedockt: der Server nimmt den Abflug in beiden an
		return g_enabled && g_taxiMode && !g_taxiHasTarget;
	}
	bool IsCruising() {
		if (Cw::Netz::ClientLinked()) return g_mpHaveDock && Ships::ClientShipCruisingFrom(g_mpDockX, g_mpDockY);
		return g_enabled && g_taxiMode && g_phase == PHASE_CRUISING;
	}

	// Phase 1: Schiff erscheint am Turm und schwebt (beim Ansprechen des NPC).
	// Alle Koordinaten in POSITIONSEINHEITEN (1 Block = 65536). dockZ = Deckhoehe.
	void DockAt(cube::GameController* gc, int64_t dockX, int64_t dockY, int64_t dockZ) {
		if (Cw::Netz::ClientLinked()) {   // Mehrspieler: Anfrage an den Server (Drossel 3 s in Ships), kein lokales Schiff
			g_mpHaveDock = true; g_mpDockX = dockX; g_mpDockY = dockY;
			Ships::ClientRequestDock(dockX, dockY, dockZ);
			return;
		}
		if (!gc || !gc->local_player) return;
		if (g_enabled && g_taxiMode) return; // schon ein Schiff aktiv

		g_enabled = true; g_broken = false; g_lastTick = 0;
		g_phase = PHASE_BOARDING; g_holdStart = 0;
		g_taxiMode = true; g_noCrew = true;
		g_taxiHasTarget = false; g_departAt = 0;
		g_taxiTgtX = 0; g_taxiTgtY = 0;
		g_flightRoute.clear();

		int i = 0;
		Airship a = Cw::Schiffe::AmDock(0x50000000000ULL + (uint64_t)i, dockX, dockY, dockZ);
		g_boardX = dockX;
		g_boardY = dockY;
		g_boardZ = dockZ + (int64_t)(Cw::Schiffe::kAndockhoeheBlk * kUnitsPerBlock);

		g_shipAI[i] = Wegfinder::AIState{};
		g_shipAI[i].targetWaypointIndex = 0;
		g_shipAI[i].heading = 0.0;
		g_airships[i] = a;
		g_shipObj[i] = 0;
		g_shipReady[i] = false;
		g_targetZ[i] = dockZ + (int64_t)(Cw::Schiffe::kFlughoeheBlk * kUnitsPerBlock);
		g_rawTargetZ[i] = g_targetZ[i];
		g_crewCount[i] = 0;
		g_spawned = true; // OnGameTick ueberspringt SpawnAround
	}

	// Phase 2: Ziel setzen + nach delayMs ablegen (beim Kauf einer Richtung).
	void Depart(cube::GameController* gc, int64_t tgtX, int64_t tgtY, unsigned long delayMs) {
		if (Cw::Netz::ClientLinked()) {   // Mehrspieler: Abflug beim Server beantragen (Dock des letzten DockAt)
			if (g_mpHaveDock) { Ships::ClientRequestDepart(g_mpDockX, g_mpDockY, tgtX, tgtY, delayMs); }
			return;
		}
		if (!g_enabled || !g_taxiMode) return;
		if (g_taxiHasTarget) return; // schon ein Ziel gesetzt
		int64_t flightZ = g_targetZ[0];
		g_flightRoute.clear();
		Wegfinder::Waypoint wp; wp.x = tgtX; wp.y = tgtY; wp.z = flightZ; wp.waitTimeMs = 0;
		g_flightRoute.push_back(wp);
		g_taxiTgtX = tgtX; g_taxiTgtY = tgtY;

		int i = 0;
		double dxB = (double)(tgtX - g_airships[i].posX) / kUnitsPerBlock;
		double dyB = (double)(tgtY - g_airships[i].posY) / kUnitsPerBlock;
		g_shipAI[i].heading = std::atan2(dyB, dxB);
		g_shipAI[i].targetWaypointIndex = 0;

		g_taxiHasTarget = true;
		g_departAt = GetTickCount() + (DWORD)delayMs;
	}

	// Convenience: andocken + sofort Ziel setzen (Test/Einzelaufruf).
	void LaunchTo(cube::GameController* gc,
		int64_t dockX, int64_t dockY, int64_t dockZ,
		int64_t tgtX, int64_t tgtY, unsigned long boardHoldMs) {
		DockAt(gc, dockX, dockY, dockZ);
		Depart(gc, tgtX, tgtY, boardHoldMs);
	}

	// 2026-11-30 Mehrspieler: Das Luftschiff-Paket des Servers (Cube.exe 0x46C07A..0x46C21D) setzt die GUID ALLER Schiffe in
	// gc+0x2F0 auf 0 (0x46C099), traegt die Schiffe des Pakets ein und LOESCHT jedes, dessen GUID danach 0 ist (Speicher frei).
	// Unser Taxi-/Labor-Schiff (GUID 0x00000500'xxxxxxxx) verschwand dadurch sofort, und PushCore schrieb weiter in den
	// freigegebenen Speicher. Hoehle: Schiffe mit oberem GUID-Wort 0x500 behalten ihre GUID und bleiben stehen.
	// Andere Spieler sehen das Schiff weiterhin nicht (der Server kennt es nicht, MEHRSPIELER_STAND.md).
	static void InstallKeepOwnShips() {
		static bool done = false; if (done || Cw::IstServer()) return; done = true;
		static const uint8_t orig[13] = { 0xC7, 0x00, 0, 0, 0, 0, 0xC7, 0x40, 0x04, 0, 0, 0, 0 };   // mov [eax],0 ; mov [eax+4],0
		uint8_t* site = (uint8_t*)(uintptr_t)Cw::Adr(0x46C099);
		uint8_t* c = Cw::Hook::Cave(64); if (!c) return;
		Cw::Hook::Emit e(c);
		e.B(0x81).B(0x78).B(0x04).U32(0x500);                          // cmp dword ptr [eax+4], 0x500
		e.B(0x74).B(13);                                               // je +13 -> eigene GUID behalten
		e.Raw(orig, 13);                                               // sonst wie das Original: GUID = 0
		e.Jmp(Cw::Adr(0x46C0A6));
		const bool ok = Cw::Hook::JmpPtr("AirshipSpawner", "Luftschiff-Paket 0x46C099: eigene Schiffe (GUID 0x500..) nicht loeschen", site, orig, 13, c);
		std::cout << "[Airship] Mehrspieler: eigene Luftschiffe " << (ok ? "bleiben beim Server-Paket erhalten (Hoehle an 0x46C099)." : "NICHT geschuetzt (Bytes an 0x46C099 weichen ab).") << std::endl;
	}

	void RegisterWithFramework() {
		InstallKeepOwnShips();
		Cw::Anmelden(&g_mod);
	}
}
