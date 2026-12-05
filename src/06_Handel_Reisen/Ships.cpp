#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
#include "Ships.h"
#include "Cw.h"
#include "04_Wesen/MobLab.h"
#include "02_Welt/Wegfinder.h"
#include <windows.h>
#include <iostream>
#include <string>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cstdint>

// ===================================================================
// Ships.cpp -- Schiffe im SERVER (Mehrspieler). Siehe Ships.h.
// Server: Registry g_ships, Verhaltensfunktion je Art (Taxi), Eintrag/Aktualisierung in der Luftschiff-Map der Server-Welt
//   (world+0xC), Kanaele CH_SHIP_DOCK / CH_SHIP_DEPART (Anfragen) und CH_SHIP_STATE (Zustand an alle).
// Client: Zustandsliste, Anfragen mit Drossel, Diagnose (kommen Server-Schiffe in gc+0x2F0 an?).
// Server-Handler und OnTick laufen im Server-Hauptthread INNERHALB der Weltsperre (keine eigene Sperre noetig).
// Eintrag wie nativ (Server.exe 0x535892..0x5358E7): new 0xA0, Konstruktor, map operator[], Zeiger, Position nach +0x80, rot nach +0x98.
// ===================================================================

namespace Ships {

	static const double kUnitsPerBlock = 65536.0;
	static const int    kMaxShips      = 8;
	static const uint64_t kGuidBase    = 0x0000050100000000ULL;   // oberes Wort 0x501 (0x500 ist im Client geschuetzt, 0x501 wird normal synchronisiert)
	static const DWORD  kStateEveryMs  = 500;                     // Zustand an alle Clients
	static const DWORD  kStateFreshMs  = 3000;                    // Client: juengerer Zustand gilt als aktuell

	// Flugkonstanten (Tempo, Hoehen, Gelaendefolge) stehen im SDK (Cw::Schiffe, Cw/Schiffe.h)

	// ---- Nutzdaten der Kanaele (gepackt, kleine Endian wie das Spiel) ----
#pragma pack(push, 1)
	struct DockReq   { uint32_t ver; int64_t dockX, dockY, dockZ; };                          // Kanal 28, Positionseinheiten
	struct DepartReq { uint32_t ver; int64_t dockX, dockY, tgtX, tgtY; uint32_t delayMs; };   // Kanal 29, Positionseinheiten
	struct StateHdr  { uint32_t ver; uint32_t count; };                                       // Kanal 30
	struct StateEntry { uint64_t guid; int32_t kind; int32_t phase; int32_t dockX, dockY; int64_t posX, posY, posZ; };   // dockX/Y in Bloecken
#pragma pack(pop)

	static bool LogOk(int& cnt, int mx) { if (cnt >= mx) return false; cnt++; return true; }
	static const char* PhaseName(int p) {
		switch (p) { case PH_APPROACH: return "Anflug"; case PH_DOCKED: return "angedockt"; case PH_WAIT_DEPART: return "wartet auf Abflug"; case PH_CRUISE: return "Fahrt"; }
		return "?";
	}

	// ===================================================================
	// SERVER
	// ===================================================================
	struct Ship {
		uint64_t guid = 0;
		int      kind = KIND_TAXI;
		ShipCore core;
		int      phase = PH_APPROACH;
		int64_t  boardX = 0, boardY = 0, boardZ = 0;   // Anlegepunkt (Positionseinheiten)
		int64_t  dockX = 0, dockY = 0;                 // Dock, dem das Schiff gerade dient (BLOECKE)
		int64_t  tgtX = 0, tgtY = 0;                   // Zieldorf (Positionseinheiten)
		bool     hasTarget = false;                    // Ziel gekauft (auch schon im Anflug moeglich)
		DWORD    departAt = 0;
		Wegfinder::AIState ai;
		std::vector<Wegfinder::Waypoint> route;
		int64_t  targetZ = 0, rawTargetZ = 0;          // geglaettete / rohe Zielhoehe (Terrain-Following)
		DWORD    lastGround = 0;
		DWORD    lastUse = 0;
	};
	static std::vector<Ship> g_ships;
	static uint32_t g_nextIndex = 0;
	static bool g_dirty = false;                       // Zustand sofort senden (Phasenwechsel)
	static bool g_resolved = false, g_disabled = false;

	static bool ResolveFns() {
		if (g_resolved) return !g_disabled;
		g_resolved = true;
		void *fnNew = nullptr, *fnCtor = nullptr, *fnSub = nullptr;
		if (!Cw::Schiffe::Verfuegbar(&fnNew, &fnCtor, &fnSub)) {
			g_disabled = true;
			std::cout << "[Schiffe] Adresse fehlt (new/ctor/operator[] = " << fnNew << "/" << fnCtor << "/" << fnSub
			          << ") -- Server-Schiffe abgeschaltet." << std::endl;
		}
		return !g_disabled;
	}

	// ---- Verhalten: Taxi (Port von AirshipSpawner::TickAll fuer EIN Schiff im Taxi-Modus) ----
	static void TaxiBehaviour(Ship& s, void* world, double dts, unsigned dtMs) {
		ShipCore& a = s.core;
		const DWORD now = GetTickCount();
		if (s.phase != PH_CRUISE) {
			// Horizontal zum Anlegepunkt einschwenken, vertikal annaehern (gemeinsame Rechnung im SDK).
			const bool docked = Cw::Schiffe::Anflug(a, s.boardX, s.boardY, s.boardZ, dts);
			if (!docked) s.phase = PH_APPROACH;
			else if (s.hasTarget) s.phase = ((int)(now - s.departAt) >= 0) ? PH_CRUISE : PH_WAIT_DEPART;
			else s.phase = PH_DOCKED;
		} else {
			if (s.route.empty()) {
				// Kein Ziel (darf nicht vorkommen): hier anlegen statt ins Leere zu fahren
				s.boardX = a.posX; s.boardY = a.posY; s.boardZ = a.posZ;
				s.hasTarget = false; s.departAt = 0; s.phase = PH_APPROACH;
				return;
			}
			Wegfinder::TickMovement(s.ai, s.route, a.posX, a.posY, a.posZ,
				a.velX, a.velY, a.velZ, a.rot, Cw::Schiffe::kTempoBps, Cw::Schiffe::kDrehRadProS, dtMs);
			// Terrain-Following: Rohziel abtasten, dann WEICH annaehern -> kein Huepfen.
			Cw::Schiffe::Gelaendefolge(world, a, s.ai.heading, s.targetZ, s.rawTargetZ, s.lastGround, now, dts);
			// Ankunft: naeher als 40 Bloecke -> zum Steg auf der +X-Seite des Zielturms einschwenken (kein Despawn)
			int64_t sx, sy, dockZ;
			if (Cw::Schiffe::Ankunft(world, s.tgtX, s.tgtY, a, &sx, &sy, &dockZ)) {
				s.boardX = sx; s.boardY = sy; s.boardZ = dockZ;
				s.dockX = sx / kU; s.dockY = sy / kU;
				s.hasTarget = false; s.departAt = 0;
				s.route.clear();
				s.phase = PH_APPROACH;
			}
		}
		// Kern fuer die native Interpolation ruhig halten: Ziel = eigene Position, WIR bewegen pos
		Cw::Schiffe::Ruhig(a);
	}

	typedef void (*Behaviour)(Ship&, void* world, double dts, unsigned dtMs);
	static const Behaviour kBehaviours[2] = { nullptr, &TaxiBehaviour };   // Index = Kind (KIND_TAXI = 1); weitere Arten hier ergaenzen

	// Schiff an ein Dock setzen (neu oder wiederverwendet). dockXu/Yu/Zu in Positionseinheiten.
	static void PlaceAtDock(Ship& s, int64_t dockXu, int64_t dockYu, int64_t dockZu) {
		ShipCore& a = s.core;
		const uint64_t guid = s.guid;
		a = Cw::Schiffe::AmDock(guid, dockXu, dockYu, dockZu);
		s.boardX = dockXu; s.boardY = dockYu; s.boardZ = dockZu + (int64_t)(Cw::Schiffe::kAndockhoeheBlk * kUnitsPerBlock);
		s.dockX = dockXu / kU; s.dockY = dockYu / kU;
		s.tgtX = 0; s.tgtY = 0; s.hasTarget = false; s.departAt = 0;
		s.ai = Wegfinder::AIState{};
		s.ai.targetWaypointIndex = 0;
		s.ai.heading = 0.0;
		s.route.clear();
		s.targetZ = s.rawTargetZ = dockZu + (int64_t)(Cw::Schiffe::kFlughoeheBlk * kUnitsPerBlock);
		s.lastGround = 0;
		s.lastUse = GetTickCount();
		s.phase = PH_APPROACH;
	}

	// Naechster Spieler (horizontal, Bloecke) zu einer Position in Positionseinheiten; 1e18 = kein Spieler
	static double NearestPlayerDist(void* world, int64_t xu, int64_t yu) {
		double best = 1e18;
		std::vector<int64_t> ids = Cw::Netz::PlayerIds();
		for (size_t i = 0; i < ids.size(); i++) {
			int64_t px, py, pz;
			if (!MobLab::CreaturePosW(world, (uint64_t)ids[i], &px, &py, &pz)) continue;
			double dx = (double)((px - xu) / kU), dy = (double)((py - yu) / kU);
			double d = std::sqrt(dx * dx + dy * dy);
			if (d < best) best = d;
		}
		return best;
	}

	static bool NearDock(const Ship& s, int64_t bx, int64_t by) { return std::llabs(s.dockX - bx) <= 8 && std::llabs(s.dockY - by) <= 8; }

	static void ServerState(std::string& out) {
		StateHdr h; h.ver = 1; h.count = (uint32_t)g_ships.size();
		out.append((const char*)&h, sizeof(h));
		for (size_t i = 0; i < g_ships.size(); i++) {
			const Ship& s = g_ships[i];
			StateEntry e; e.guid = s.guid; e.kind = s.kind; e.phase = s.phase; e.dockX = (int32_t)s.dockX; e.dockY = (int32_t)s.dockY;
			e.posX = s.core.posX; e.posY = s.core.posY; e.posZ = s.core.posZ;
			out.append((const char*)&e, sizeof(e));
		}
	}
	static void BroadcastState() {
		std::string buf; ServerState(buf);
		Cw::Netz::Broadcast(Cw::Netz::CH_SHIP_STATE, buf.data(), (uint32_t)buf.size());
	}

	static void OnDock(int peer, const uint8_t* d, uint32_t n) {
		(void)peer;
		if (!d || n < sizeof(DockReq)) return;
		DockReq r; memcpy(&r, d, sizeof(r));
		if (r.ver != 1) return;
		void* world = Cw::Takt::ServerWelt();
		if (!world || !ResolveFns()) return;
		const int64_t bx = r.dockX / kU, by = r.dockY / kU;
		static int logDock = 0, logFree = 0;
		// 1) Dient schon ein Schiff diesem Dock? -> nichts tun
		for (size_t i = 0; i < g_ships.size(); i++) {
			const Ship& s = g_ships[i];
			if (NearDock(s, bx, by) && (s.phase == PH_APPROACH || s.phase == PH_DOCKED || s.phase == PH_WAIT_DEPART)) return;
		}
		// 2) Untaetiges Schiff, das mindestens 600 Bloecke von allen Spielern weg ist (das entfernteste), sonst neues, sonst entferntestes untaetiges
		int pick = -1; double pickD = -1.0; int idleFar = -1; double idleFarD = -1.0;
		for (size_t i = 0; i < g_ships.size(); i++) {
			const Ship& s = g_ships[i];
			if (s.phase != PH_DOCKED || s.hasTarget) continue;
			const double dd = NearestPlayerDist(world, s.core.posX, s.core.posY);
			if (dd > 600.0 && dd > pickD) { pick = (int)i; pickD = dd; }
			if (dd > idleFarD) { idleFar = (int)i; idleFarD = dd; }
		}
		bool created = false;
		if (pick < 0) {
			if ((int)g_ships.size() < kMaxShips) {
				Ship ns;
				ns.guid = kGuidBase + (uint64_t)g_nextIndex++;
				ns.kind = KIND_TAXI;
				memset(&ns.core, 0, sizeof(ns.core));
				ns.core.GUID = ns.guid;
				g_ships.push_back(ns);
				pick = (int)g_ships.size() - 1;
				created = true;
			} else if (idleFar >= 0) pick = idleFar;
			else {
				if (LogOk(logFree, 5)) std::cout << "[Schiffe] kein Schiff frei fuer Dock bei Block (" << bx << "," << by << ")." << std::endl;
				return;
			}
		}
		Ship& s = g_ships[pick];
		PlaceAtDock(s, r.dockX, r.dockY, r.dockZ);
		g_dirty = true;
		if (LogOk(logDock, 20)) std::cout << "[Schiffe] Schiff 0x" << std::hex << s.guid << std::dec << (created ? " neu" : " umgesetzt")
		                                  << " am Dock bei Block (" << bx << "," << by << "," << (r.dockZ / kU) << "), " << g_ships.size() << " Schiff(e)." << std::endl;
	}

	static void OnDepart(int peer, const uint8_t* d, uint32_t n) {
		(void)peer;
		if (!d || n < sizeof(DepartReq)) return;
		DepartReq r; memcpy(&r, d, sizeof(r));
		if (r.ver != 1) return;
		static int logDep = 0, logIgn = 0;
		const int64_t bx = r.dockX / kU, by = r.dockY / kU;
		int idx = -1;
		for (size_t i = 0; i < g_ships.size(); i++) {
			const Ship& s = g_ships[i];
			if (NearDock(s, bx, by) && (s.phase == PH_DOCKED || s.phase == PH_APPROACH) && !s.hasTarget) { idx = (int)i; break; }
		}
		if (idx < 0) {
			if (LogOk(logIgn, 5)) std::cout << "[Schiffe] Abflug ignoriert: kein wartendes Schiff am Dock bei Block (" << bx << "," << by << ")." << std::endl;
			return;
		}
		Ship& s = g_ships[idx];
		s.route.clear();
		Wegfinder::Waypoint wp; wp.x = r.tgtX; wp.y = r.tgtY; wp.z = s.targetZ; wp.waitTimeMs = 0;
		s.route.push_back(wp);
		s.tgtX = r.tgtX; s.tgtY = r.tgtY;
		double dxB = (double)(r.tgtX - s.core.posX) / kUnitsPerBlock;
		double dyB = (double)(r.tgtY - s.core.posY) / kUnitsPerBlock;
		s.ai.heading = std::atan2(dyB, dxB);
		s.ai.targetWaypointIndex = 0;
		s.hasTarget = true;
		s.departAt = GetTickCount() + (DWORD)r.delayMs;
		s.lastUse = GetTickCount();
		if (s.phase == PH_DOCKED) s.phase = PH_WAIT_DEPART;   // im Anflug bleibt PH_APPROACH, nach dem Andocken geht es von selbst weiter
		g_dirty = true;
		if (LogOk(logDep, 20)) std::cout << "[Schiffe] Schiff 0x" << std::hex << s.guid << std::dec << " Abflug in " << (r.delayMs / 1000) << " s zum Dorf bei Block ("
		                                 << (r.tgtX / kU) << "," << (r.tgtY / kU) << ")." << std::endl;
	}

	static void ServerTick(void* world, int dtMsIn) {
		(void)dtMsIn;
		if (!world || g_disabled || g_ships.empty()) return;
		if (!ResolveFns()) return;
		const DWORD now = GetTickCount();
		static DWORD last = 0, lastBc = 0;
		DWORD dt = last ? (now - last) : 0;
		last = now;
		if (dt > 200) dt = 200;
		const double dts = (double)dt / 1000.0;
		static int logPhase = 0, logFail[6] = { 0, 0, 0, 0, 0, 0 }, logIns = 0;
		for (size_t i = 0; i < g_ships.size(); i++) {
			Ship& s = g_ships[i];
			const int oldPhase = s.phase;
			if (dt > 0 && s.kind >= 0 && s.kind < 2 && kBehaviours[s.kind]) kBehaviours[s.kind](s, world, dts, (unsigned)dt);
			if (s.phase != oldPhase) {
				g_dirty = true;
				if (LogOk(logPhase, 60)) std::cout << "[Schiffe] Schiff 0x" << std::hex << s.guid << std::dec << ": " << PhaseName(oldPhase) << " -> " << PhaseName(s.phase)
				                                   << " bei Block (" << (s.core.posX / kU) << "," << (s.core.posY / kU) << "," << (s.core.posZ / kU) << ")." << std::endl;
			}
			const int rc = Cw::Schiffe::Eintragen(world, &s.core);
			if (rc < 0) {
				const int k = -rc;
				if (k >= 1 && k <= 4 && LogOk(logFail[k], 5)) std::cout << "[Schiffe] Eintrag in die Server-Welt fehlgeschlagen, Code " << rc
				                                                       << " (-1 new, -2 Map-Platz, -3 Ausnahme beim Einfuegen, -4 Ausnahme beim Aktualisieren), Schiff 0x"
				                                                       << std::hex << s.guid << std::dec << "." << std::endl;
			} else if (rc == 1 && LogOk(logIns, 5)) {
				std::cout << "[Schiffe] Schiff 0x" << std::hex << s.guid << std::dec << " in die Luftschiff-Map der Server-Welt eingefuegt." << std::endl;
			}
		}
		if (g_dirty || now - lastBc >= kStateEveryMs) { g_dirty = false; lastBc = now; BroadcastState(); }
	}

	// ===================================================================
	// CLIENT
	// ===================================================================
	static StateEntry g_cs[kMaxShips];
	static int   g_csCount = 0;
	static DWORD g_csTime = 0;
	static bool  g_csHas = false;
	// Abflug-Verfolgung (ClientShipCruisingFrom)
	static bool     g_depHave = false;
	static int64_t  g_depDockX = 0, g_depDockY = 0;     // Bloecke
	static uint64_t g_depGuid = 0;

	static bool ClientFresh() { return g_csHas && (GetTickCount() - g_csTime) <= kStateFreshMs; }

	static void OnState(int peer, const uint8_t* d, uint32_t n) {
		(void)peer;
		if (!d || n < sizeof(StateHdr)) return;
		StateHdr h; memcpy(&h, d, sizeof(h));
		if (h.ver != 1 || h.count > (uint32_t)kMaxShips) return;
		if (n < sizeof(StateHdr) + (size_t)h.count * sizeof(StateEntry)) return;
		for (uint32_t i = 0; i < h.count; i++) memcpy(&g_cs[i], d + sizeof(StateHdr) + (size_t)i * sizeof(StateEntry), sizeof(StateEntry));
		g_csCount = (int)h.count;
		g_csTime = GetTickCount();
		g_csHas = true;
		// Abgelegtes Schiff merken: das Schiff an unserem Dock, sobald es wartet bzw. faehrt
		if (g_depHave && g_depGuid == 0) {
			for (int i = 0; i < g_csCount; i++) {
				if (std::llabs((int64_t)g_cs[i].dockX - g_depDockX) <= 8 && std::llabs((int64_t)g_cs[i].dockY - g_depDockY) <= 8
					&& (g_cs[i].phase == PH_WAIT_DEPART || g_cs[i].phase == PH_CRUISE)) { g_depGuid = g_cs[i].guid; break; }
			}
		}
	}

	void ClientRequestDock(int64_t dockX, int64_t dockY, int64_t dockZ) {
		if (!Cw::Netz::ClientLinked()) return;
		static bool has = false; static int64_t lx = 0, ly = 0; static DWORD lt = 0; static int logN = 0;
		const DWORD now = GetTickCount();
		if (has && std::llabs(dockX / kU - lx) <= 8 && std::llabs(dockY / kU - ly) <= 8 && (now - lt) < 3000) return;
		has = true; lx = dockX / kU; ly = dockY / kU; lt = now;
		DockReq r; r.ver = 1; r.dockX = dockX; r.dockY = dockY; r.dockZ = dockZ;
		Cw::Netz::SendToServer(Cw::Netz::CH_SHIP_DOCK, &r, (uint32_t)sizeof(r));
		if (LogOk(logN, 10)) std::cout << "[Schiffe] Schiff angefordert am Dock bei Block (" << lx << "," << ly << ")." << std::endl;
	}

	void ClientRequestDepart(int64_t dockX, int64_t dockY, int64_t tgtX, int64_t tgtY, unsigned long delayMs) {
		if (!Cw::Netz::ClientLinked()) return;
		static bool has = false; static int64_t lx = 0, ly = 0; static DWORD lt = 0; static int logN = 0;
		const DWORD now = GetTickCount();
		if (has && std::llabs(dockX / kU - lx) <= 8 && std::llabs(dockY / kU - ly) <= 8 && (now - lt) < 3000) return;   // Taxi ruft das je Frame, bis der Zustand umspringt
		has = true; lx = dockX / kU; ly = dockY / kU; lt = now;
		g_depHave = true; g_depDockX = lx; g_depDockY = ly; g_depGuid = 0;
		DepartReq r; r.ver = 1; r.dockX = dockX; r.dockY = dockY; r.tgtX = tgtX; r.tgtY = tgtY; r.delayMs = (uint32_t)delayMs;
		Cw::Netz::SendToServer(Cw::Netz::CH_SHIP_DEPART, &r, (uint32_t)sizeof(r));
		if (LogOk(logN, 10)) std::cout << "[Schiffe] Abflug beantragt: Dock (" << lx << "," << ly << ") -> Dorf bei Block (" << (tgtX / kU) << "," << (tgtY / kU) << ")." << std::endl;
	}

	bool ClientShipAt(int64_t dockX, int64_t dockY, int phaseMask) {
		if (!ClientFresh()) return false;
		const int64_t bx = dockX / kU, by = dockY / kU;
		for (int i = 0; i < g_csCount; i++) {
			if (std::llabs((int64_t)g_cs[i].dockX - bx) <= 8 && std::llabs((int64_t)g_cs[i].dockY - by) <= 8
				&& g_cs[i].phase >= 0 && g_cs[i].phase < 31 && ((1 << g_cs[i].phase) & phaseMask)) return true;
		}
		return false;
	}

	bool ClientShipCruisingFrom(int64_t dockX, int64_t dockY) {
		if (!g_depHave || g_depGuid == 0 || !ClientFresh()) return false;
		if (std::llabs(dockX / kU - g_depDockX) > 8 || std::llabs(dockY / kU - g_depDockY) > 8) return false;
		for (int i = 0; i < g_csCount; i++) if (g_cs[i].guid == g_depGuid) return g_cs[i].phase == PH_CRUISE;
		return false;
	}

	// ---- Diagnose: Server-Schiffe (oberes GUID-Wort 0x501) in der Luftschiff-Map des Clients zaehlen ----
	// Karte ablaufen (Cw::Schiffe::Durchlauf). Rueckgabe: Anzahl Schiffe mit oberem Wort 0x501; GUIDs in out (hoechstens maxOut)
	static int WalkClientShips(uint8_t* world, uint64_t* out, int maxOut) {
		int found = 0;
		Cw::Schiffe::Durchlauf(world, [&](uint64_t guid, uint8_t*) {
			if ((uint32_t)(guid >> 32) == 0x501) { if (found < maxOut) out[found] = guid; found++; }
		});
		return found;
	}
	static int ClientCountShips(cube::GameController* gc, uint64_t* out, int maxOut) {
		if (!Cw::Welt::WeltVersuchen(&gc->world)) return -1;
		const int n = WalkClientShips((uint8_t*)&gc->world, out, maxOut);
		Cw::Welt::WeltVerlassen(&gc->world);
		return n;
	}

	void ClientTick(cube::GameController* gc) {
		if (!gc || !Cw::Netz::ClientLinked()) return;
		static DWORD last = 0, missSince = 0; static int logMiss = 0, nSeen = 0; static uint64_t seen[kMaxShips];
		const DWORD now = GetTickCount();
		if (last == 0) { last = now; return; }
		if (now - last < 10000) return;
		uint64_t guids[kMaxShips];
		const int found = ClientCountShips(gc, guids, kMaxShips);
		if (found < 0) return;                                  // Sperre belegt: naechster Frame
		last = now;
		const int shown = found < kMaxShips ? found : kMaxShips;
		for (int i = 0; i < shown; i++) {
			bool known = false;
			for (int j = 0; j < nSeen; j++) if (seen[j] == guids[i]) known = true;
			if (known || nSeen >= kMaxShips) continue;
			seen[nSeen++] = guids[i];
			std::cout << "[Schiffe] Server-Schiff im Client angekommen (GUID 0x" << std::hex << guids[i] << std::dec << ")." << std::endl;
		}
		if (ClientFresh() && g_csCount > 0 && found == 0) {
			if (missSince == 0) missSince = now;
			else if (now - missSince >= 10000 && LogOk(logMiss, 5))
				std::cout << "[Schiffe] Server meldet " << g_csCount << " Schiff(e), im Client sind " << found << " angekommen." << std::endl;
		} else missSince = 0;
	}

	void Install() {
		if (Cw::IstServer()) {
			Cw::Netz::On(Cw::Netz::CH_SHIP_DOCK, &OnDock);
			Cw::Netz::On(Cw::Netz::CH_SHIP_DEPART, &OnDepart);
			Cw::Takt::ImServerTakt(&ServerTick);
			std::cout << "[Schiffe] Bereit (Server: Schiffe laufen im Server)" << std::endl;
		} else {
			Cw::Netz::On(Cw::Netz::CH_SHIP_STATE, &OnState);
			std::cout << "[Schiffe] Bereit (Client)" << std::endl;
		}
	}
}
