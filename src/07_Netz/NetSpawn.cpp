#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// NetSpawn.cpp -- Mod-Wesen im Mehrspieler vom Server (Beschreibung: NetSpawn.h)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "NetSpawn.h"
#include "Cw.h"
#include "04_Wesen/MobLab.h"
#include <cstring>
#include <cstdio>
#include <map>
#include <set>
#include <vector>
#include <iostream>
#include <array>
#include <cmath>

namespace NetSpawn {
	static const uint16_t kChan = Cw::Netz::CH_FIRST_FREE + 0;     // 16: Abbild eines Wesens (Client -> Server)
	static const uint16_t kAck = Cw::Netz::CH_FIRST_FREE + 1;      // 17: Server -> Client: (Kennung, Server-GUID)
	static const uint16_t kSummon = Cw::Netz::CH_FIRST_FREE + 2;   // 18: Client -> Server: Beschwoeren
	static const uint32_t kVer = 2;
	static const int kFrom = 0x10, kTo = 0x1178;                  // EntityData: Position .. Name (nur Werte)
	static const int kLen = kTo - kFrom;
	static const int O_HOS = 0x60, O_RACE = 0x64, O_LEVEL = 0x190, O_OWNER = 0x198, O_AGGRO = 0x1D2C;
	static volatile LONG c_sent = 0, c_made = 0, c_dup = 0, c_fail = 0, c_ack = 0, c_nowld = 0;

	// ---- Zuordnung lokale Kennung -> Server-Wesen (Client, Spielthread + Weltschleife) ----
	static SRWLOCK g_rl = SRWLOCK_INIT;
	static std::map<uint64_t, uint64_t> g_remap;
	static std::map<uint64_t, DWORD> g_pend;
	static void MarkPending(uint64_t tag) { AcquireSRWLockExclusive(&g_rl); g_pend[tag] = GetTickCount(); if (g_pend.size() > 4096) g_pend.clear(); ReleaseSRWLockExclusive(&g_rl); }
	uint64_t Remap(uint64_t guid) {
		if (!guid || Cw::IstServer()) return guid;
		AcquireSRWLockShared(&g_rl); auto it = g_remap.find(guid); const uint64_t r = it == g_remap.end() ? guid : it->second; ReleaseSRWLockShared(&g_rl);
		return r;
	}
	bool Pending(uint64_t tag) {
		AcquireSRWLockShared(&g_rl); auto it = g_pend.find(tag); const bool p = it != g_pend.end() && GetTickCount() - it->second < 5000; ReleaseSRWLockShared(&g_rl);
		return p;
	}
	// Client: Beschworene des Servers (2026-11-17). Der Skill-Platz (Skills.cpp) kann frueher frei werden als das Wesen im Server
	// endet (gestorben, Platz geleert); das Spiel verknuepft in der Client-Welt aber JEDE Kreatur mit Feindlichkeit 5 und Besitzer
	// mit ihrem Besitzer (Haustier-Platz +0x11C8). Deshalb fuehrt der Client hier eine eigene Liste (Auftragskennung, Server-GUID,
	// Ende der Dauer + Nachlauf), unabhaengig von den Plaetzen und vom Remap-Speicher (der bei 8192 Eintraegen geleert wird).
	struct CliSummon { uint64_t tag, guid; DWORD until; };
	static std::vector<CliSummon> g_cs;                              // unter g_rl
	static const DWORD kCliGraceMs = 15000;                          // Nachlauf nach Ablauf der Dauer (Server entlaesst etwas spaeter)
	bool ClientIsSummon(uint64_t guid) {
		if (!guid || Cw::IstServer()) return false;
		bool r = false; const DWORD now = GetTickCount();
		AcquireSRWLockShared(&g_rl);
		for (const CliSummon& s : g_cs) if (s.guid == guid && (int)(now - s.until) < 0) { r = true; break; }
		ReleaseSRWLockShared(&g_rl);
		return r;
	}
	static void OnAck(int, const uint8_t* d, uint32_t n) {
		if (n < 16) return; uint64_t a, b; memcpy(&a, d, 8); memcpy(&b, d + 8, 8);
		InterlockedIncrement(&c_ack);
		AcquireSRWLockExclusive(&g_rl); g_remap[a] = b; g_pend.erase(a); if (g_remap.size() > 8192) g_remap.clear();
		for (CliSummon& s : g_cs) if (s.tag == a) s.guid = b;       // Beschworener: Server-GUID merken
		ReleaseSRWLockExclusive(&g_rl);
	}
	static void Ack(int peer, uint64_t clientTag, uint64_t serverGuid) {
		uint8_t b[16]; memcpy(b, &clientTag, 8); memcpy(b + 8, &serverGuid, 8);
		Cw::Netz::SendToClient(peer, kAck, b, 16);
	}

	// ---- Beschwoeren (Stufe 2) ----
	uint64_t RequestSummon(int race, int level, int64_t x, int64_t y, int64_t z, uint64_t owner, uint32_t durationMs) {
		static uint32_t ctr = 0;
		const uint64_t tag = (0xCAFED00Dull << 32) | (uint64_t)(++ctr);
		uint8_t b[4 + 4 + 4 + 24 + 8 + 4 + 8];
		size_t k = 0; auto put = [&](const void* p, size_t n) { memcpy(b + k, p, n); k += n; };
		put(&kVer, 4); put(&race, 4); put(&level, 4); put(&x, 8); put(&y, 8); put(&z, 8); put(&owner, 8); put(&durationMs, 4); put(&tag, 8);
		Cw::Netz::SendToServer(kSummon, b, (uint32_t)k);
		MarkPending(tag);
		{   // Liste der Beschworenen des Clients (ClientIsSummon): Ende wie im Server (dur, 0 = 30 s) plus Nachlauf
			const DWORD now = GetTickCount();
			AcquireSRWLockExclusive(&g_rl);
			for (size_t i = 0; i < g_cs.size(); ) { if ((int)(now - g_cs[i].until) >= 0) g_cs.erase(g_cs.begin() + i); else i++; }
			if (g_cs.size() < 256) g_cs.push_back({ tag, 0, now + (durationMs ? durationMs : 30000) + kCliGraceMs });
			ReleaseSRWLockExclusive(&g_rl);
		}
		return tag;
	}
	// Server: ein Beschworener der Spieler. miss/dead = seit wann (GetTickCount, 0 = nicht) nicht in der Welt gefunden bzw. tot.
	struct SrvSummon { uint64_t guid, owner; DWORD end, miss, dead; };
	static const DWORD kSumMissMs = 5000, kSumDeadMs = 1500;
	static std::vector<SrvSummon> g_sum;                           // Server: nur im Welt-Takt (Hauptthread) und im Weltschritt
	static SRWLOCK g_sl = SRWLOCK_INIT;
	bool ServerIsSummon(uint64_t pet, uint64_t owner) {
		bool r = false; AcquireSRWLockShared(&g_sl);
		for (const SrvSummon& s : g_sum) if (s.guid == pet && (!owner || s.owner == owner)) { r = true; break; }
		ReleaseSRWLockShared(&g_sl); return r;
	}
	static void OnSummon(int peer, const uint8_t* d, uint32_t n) {
		if (n != 56) { InterlockedIncrement(&c_fail); return; }
		uint32_t ver; int race, level; int64_t x, y, z; uint64_t owner, tag; uint32_t dur;
		size_t k = 0; auto get = [&](void* p, size_t m) { memcpy(p, d + k, m); k += m; };
		get(&ver, 4); get(&race, 4); get(&level, 4); get(&x, 8); get(&y, 8); get(&z, 8); get(&owner, 8); get(&dur, 4); get(&tag, 8);
		if (ver != kVer) return;
		void* world = Cw::Takt::ServerWelt(); if (!world) return;
		uint8_t* oc = MobLab::CreatureInWorld(world, owner);
		if (!oc) { owner = (uint64_t)Cw::Netz::PeerPlayerId(peer); oc = MobLab::CreatureInWorld(world, owner); }
		if (!oc) { InterlockedIncrement(&c_fail); std::cout << "[Netz] Beschwoeren fuer Platz " << peer << ": Besitzer " << owner << " nicht in der Welt." << std::endl; return; }
		uint64_t s0 = 0; const bool saved = Cw::Lies(oc + 0x11C8, s0);   // Haustier des Spielers bleibt (GUID = int64 bei +0x11C8, +0x11CC = oberes Wort)
		const uint64_t g = race >= MobLab::kRaceCount ? MobLab::SpawnOwnCompanionAt(nullptr, race, level, x, y, z, owner)
		                                              : MobLab::SpawnCompanionAt(nullptr, race, level, x, y, z, owner, true);
		if (saved) Cw::Schreib(oc + 0x11C8, s0);
		if (g <= 1) { InterlockedIncrement(&c_fail); std::cout << "[Netz] Beschwoeren fuer Platz " << peer << ": Rasse " << race << " NICHT gesetzt." << std::endl; return; }
		AcquireSRWLockExclusive(&g_sl); g_sum.push_back({ g, owner, GetTickCount() + (dur ? dur : 30000), 0, 0 }); ReleaseSRWLockExclusive(&g_sl);
		Ack(peer, tag, g);
		std::cout << "[Netz] Beschwoeren fuer Platz " << peer << ": Rasse " << race << ", Level " << level << ", " << dur / 1000 << " s, Wesen 0x" << std::hex << g << std::dec << "." << std::endl;
	}
	// Zustand eines Beschworenen im Server: Feindlichkeit +0x60, Besitzer +0x198, Leben +0x16C (Offsets wie Skills.cpp PetStateRaw)
	static bool SummonStateRaw(uint8_t* c, int* hos, uint64_t* own, float* hp) {
		CW_TRY { *hos = c[0x60]; *own = *(uint64_t*)(c + 0x198); *hp = *(float*)(c + 0x16C); return true; }
		CW_EXCEPT { return false; }
	}
	// Entlassen wie das Spiel selbst (Cube.exe 0x60EADD..0x60EB0B, Server 0x53489D..0x5348CB): Leben 0, Feindlichkeit 3, +0x6C = 5000,
	// Besitzer 0 -- danach raeumt die Welt die Kreatur nach 1 s weg (kein Wiederbeleben als Haustier, kein Uebernehmen als Haustier).
	static void DismissRaw(uint8_t* c) {
		CW_TRY { *(float*)(c + 0x16C) = 0.0f; c[0x60] = 3; *(uint32_t*)(c + 0x6C) = 5000; *(uint64_t*)(c + 0x198) = 0; }
		CW_EXCEPT {}
	}
	// 2026-11-30: Gespiegelte Wesen (Haendler, Taxi-NPC ...) verschwanden im Server nach kurzer Zeit (Client setzte den Haendler am
	// festen Posten alle ~20 s neu, Server "10 gesetzt, 1 doppelt"). Server.exe entfernt nur bei 3D-Abstand > Radius + 20 (0x534044)
	// oder Leben <= 0 (0x534977). Hier wird jedes gespiegelte Wesen verfolgt und sein Abgang mit dem letzten Zustand gemeldet.
	struct MirTrack { uint64_t guid; DWORD born; int race, hos, act; int64_t x, y, z; float hp, aggro; double d2; };
	static std::vector<MirTrack> g_mir;                               // nur Server-Takt (OnMirror laeuft im Takt, Cw::Netz::Pump)
	static bool MirReadRaw(uint8_t* c, MirTrack* t) {
		CW_TRY { t->x = *(int64_t*)(c + 0x10); t->y = *(int64_t*)(c + 0x18); t->z = *(int64_t*)(c + 0x20); t->hos = c[O_HOS]; t->hp = *(float*)(c + 0x16C); t->aggro = *(float*)(c + O_AGGRO); t->act = *(int*)(c + 0x6C); return true; }
		CW_EXCEPT { return false; }
	}
	static void MirTick(void* world) {
		if (g_mir.empty()) return;
		std::vector<std::array<int64_t, 3>> pl;
		for (int64_t id : Cw::Netz::PlayerIds()) { int64_t x, y, z; if (MobLab::CreaturePosW(world, (uint64_t)id, &x, &y, &z)) pl.push_back({ x >> 16, y >> 16, z >> 16 }); }
		static int goneLog = 0; const DWORD now = GetTickCount();
		for (size_t i = 0; i < g_mir.size(); ) {
			MirTrack& t = g_mir[i];
			uint8_t* c = MobLab::CreatureInWorld(world, t.guid);
			MirTrack s = t;
			if (!c || !MirReadRaw(c, &s)) {
				if (goneLog < 30) { goneLog++;
					std::cout << "[Netz] Gespiegeltes Wesen 0x" << std::hex << t.guid << std::dec << " (Rasse " << t.race << ") nach " << (now - t.born) / 1000.0 << " s nicht mehr in der Welt. Zuletzt bei ("
					          << (t.x >> 16) << "," << (t.y >> 16) << "," << (t.z >> 16) << "), Leben " << t.hp << ", Feindlichkeit " << t.hos << ", +0x6C " << t.act << ", Radius " << t.aggro
					          << ", Abstand zum naechsten Spieler " << (t.d2 < 0 ? -1.0 : std::sqrt(t.d2)) << " Bloecke." << std::endl; }
				g_mir.erase(g_mir.begin() + i); continue;
			}
			double best = -1; for (auto& p : pl) { double dx = (double)((s.x >> 16) - p[0]), dy = (double)((s.y >> 16) - p[1]), dz = (double)((s.z >> 16) - p[2]), d = dx * dx + dy * dy + dz * dz; if (best < 0 || d < best) best = d; }
			s.d2 = best; t = s; i++;
		}
	}

	void ServerTick(void* world, int) {                           // Dauer um / tot / weg -> aus der Liste; das Spiel entlaesst es dann
		const DWORD now = GetTickCount();
		MirTick(world);
		static DWORD lastLog = 0;
		if (now - lastLog > 60000) {                                  // Lebenszeichen: findet der Server die Spieler?
			lastLog = now; int found = 0; const std::vector<int64_t> ids = Cw::Netz::PlayerIds();
			for (int64_t id : ids) if (MobLab::CreatureInWorld(world, (uint64_t)id)) found++;
			if (!ids.empty()) std::cout << "[Netz] Spieler: " << ids.size() << " verbunden, " << found << " in der Welt gefunden; "
			                            << c_made << " Mod-Wesen gesetzt, " << c_nowld << " ohne Welt, " << c_dup << " doppelt, " << c_fail << " Fehler, " << g_sum.size() << " Beschworene; Empfang: " << Cw::Netz::RxByChannel() << "." << std::endl;
		}
		// Beschworene (2026-11-17): Die Liste g_sum schuetzt sie vor dem Entlassen und vor dem Haustier-Platz (Skills.cpp, Hoehlen).
		// Frueher fiel ein Eintrag schon beim ersten Fehlgriff der Suche heraus und am Ende der Dauer nur aus der Liste -- das Wesen
		// (Feindlichkeit 5, Besitzer) blieb dann bis zum naechsten Weltschritt ungeschuetzt und konnte als Haustier uebernommen werden;
		// ein getoeteter Beschworener wurde nach 20 s vom Spiel als "Haustier" wiederbelebt. Jetzt: Eintrag bleibt, bis die Dauer um
		// ist, das Wesen 5 s lang nicht gefunden wird, tot ist (1,5 s) oder vom Spiel umgestellt wurde. Bei Dauer um und Tod wird das
		// Wesen hier selbst entlassen (DismissRaw), auch wenn der Besitzer nicht mehr in der Welt ist (dann tut es das Spiel nie).
		struct Gone { uint64_t guid; int why; };                      // 1 Dauer um, 2 tot, 3 nicht gefunden, 4 vom Spiel umgestellt
		Gone gone[16]; int ng = 0;
		AcquireSRWLockExclusive(&g_sl);
		for (size_t i = 0; i < g_sum.size(); ) {
			SrvSummon& s = g_sum[i];
			if (ng >= 16) break;                                      // Rest im naechsten Takt
			int why = 0;
			uint8_t* c = MobLab::CreatureInWorld(world, s.guid);
			if ((int)(now - s.end) >= 0) why = 1;
			else if (!c) { if (!s.miss) s.miss = now | 1; else if ((int)(now - s.miss) >= (int)kSumMissMs) why = 3; }
			else {
				s.miss = 0;
				int hos = -1; uint64_t own = 0; float hp = 1.0f;
				if (SummonStateRaw(c, &hos, &own, &hp)) {
					if (hos != 5) why = 4;
					else if (hp <= 0.0f) { if (!s.dead) s.dead = now | 1; else if ((int)(now - s.dead) >= (int)kSumDeadMs) why = 2; }
					else s.dead = 0;
				}
			}
			if (!why) { i++; continue; }
			gone[ng].guid = s.guid; gone[ng].why = why; ng++;
			g_sum.erase(g_sum.begin() + i);
		}
		ReleaseSRWLockExclusive(&g_sl);
		for (int k = 0; k < ng; k++) {
			uint8_t* c = gone[k].why == 3 ? nullptr : MobLab::CreatureInWorld(world, gone[k].guid);
			int hos = -1; uint64_t own = 0; float hp = 0;
			const bool dismiss = c && (gone[k].why == 1 || gone[k].why == 2) && SummonStateRaw(c, &hos, &own, &hp) && hos == 5;
			if (dismiss) DismissRaw(c);
			static const char* kWhy[5] = { "", "Dauer um", "tot", "nicht mehr in der Welt gefunden", "vom Spiel umgestellt" };
			std::cout << "[Netz] Beschworener 0x" << std::hex << gone[k].guid << std::dec << ": " << kWhy[gone[k].why] << (dismiss ? ", entlassen." : ", aus der Liste genommen.") << std::endl;
		}
	}

	// ---- Client ----
	struct Cand { uint64_t guid; uint8_t* c; };
	static int ListLocalRaw(uint8_t* world, Cand* out, int maxOut) {
		int n = 0;
		Cw::Wesen::Durchlauf(world, [&](int64_t id, uint8_t* c) {
			const uint64_t g = (uint64_t)id;
			if (c && (g >> 32) == 0xCAFECAFEull && *(uint64_t*)(c + O_OWNER) == 0 && n < maxOut) out[n++] = { g, c };
			return true;
		});
		return n;
	}
	static bool CopyRaw(uint8_t* c, uint8_t* buf, float* aggro) {
		CW_TRY { memcpy(buf, c + kFrom, kLen); *aggro = *(float*)(c + O_AGGRO); return true; } CW_EXCEPT { return false; }
	}
	// 2026-11-17: Das Spiel loescht lokale Wesen, die der Server nicht kennt, mit dem naechsten Entitaeten-Paket
	// (PacketEntitiesEnd, Cube.exe 0x46BE25..0x46BF05) -- binnen etwa einem Server-Takt. Ein 250-ms-Abtasten sah sie fast nie
	// (Log: 1 Erfolg bei ~40 Haendler-Spawns). Darum jetzt jedes Bild (Schalter netz_spiegel_250ms=1: altes Verhalten) und
	// MirrorNow() direkt nach dem Setzen (Haendler, Stadt-Haendler).
	static std::set<uint64_t> g_done;
	static int g_lastRace = -1;
	static int PendingStale() {                                       // gesendet, aber seit > 5 s ohne Antwort
		int k = 0; const DWORD now = GetTickCount();
		AcquireSRWLockShared(&g_rl); for (auto& kv : g_pend) if (now - kv.second > 5000) k++; ReleaseSRWLockShared(&g_rl);
		return k;
	}
	static void MirrorScan(cube::GameController* gc) {
		Cand cs[32]; const int n = ListLocalRaw((uint8_t*)&gc->world, cs, 32);
		for (int i = 0; i < n; i++) {
			if (g_done.count(cs[i].guid)) continue;
			std::string msg(4 + 4 + 8 + kLen, '\0'); float ag = 0;
			if (!CopyRaw(cs[i].c, (uint8_t*)&msg[16], &ag)) continue;
			memcpy(&msg[0], &kVer, 4); memcpy(&msg[4], &ag, 4); memcpy(&msg[8], &cs[i].guid, 8);
			MarkPending(cs[i].guid);
			{
				int rc = 0; memcpy(&rc, &msg[16 + (O_RACE - kFrom)], 4); const int hs = (unsigned char)msg[16 + (O_HOS - kFrom)];
				g_lastRace = rc;
				static int logged = 0;
				if (logged < 20) { logged++; std::cout << "[Netz] Spiegel gesendet " << logged << ": Kennung " << std::hex << cs[i].guid << std::dec << ", Rasse " << rc << ", Feindlichkeit " << hs << ", " << msg.size() << " Bytes." << std::endl; }
			}
			Cw::Netz::SendToServer(kChan, msg);
			InterlockedIncrement(&c_sent);
			g_done.insert(cs[i].guid);
			MobLab::SinkCreature(gc, cs[i].guid);                     // lokale Kopie weg -- das Wesen kommt vom Server
		}
		if (g_done.size() > 4096) g_done.clear();
	}
	void MirrorNow(cube::GameController* gc) {
		if (!gc || Cw::IstServer() || !Cw::Netz::ClientLinked()) return;
		MirrorScan(gc);
	}
	void ClientTick(cube::GameController* gc) {
		if (!gc || !Cw::Netz::ClientLinked()) { if (!g_done.empty()) g_done.clear(); return; }
		static DWORD last = 0, lastLog = 0; static LONG sent0 = 0, ack0 = 0; const DWORD now = GetTickCount();
		static int slow = -1; if (slow < 0) slow = Cw::Schalter::Get("netz_spiegel_250ms", false) ? 1 : 0;
		if (now - lastLog > 60000) {                                  // Lebenszeichen je Minute
			if (lastLog) std::cout << "[Netz] Spiegel: " << (c_sent - sent0) << " Wesen geschickt, " << (c_ack - ack0) << " Antworten bestaetigt (gesamt "
			                       << c_sent << " / " << c_ack << ")." << std::endl;
			if (lastLog) { const int st = PendingStale(); if (st > 0) std::cout << "[Netz] Spiegel: " << st << " Wesen ohne Antwort vom Server (z. B. Rasse " << g_lastRace << ")." << std::endl; }
			lastLog = now; sent0 = c_sent; ack0 = c_ack;
		}
		if (slow && now - last < 250) return; last = now;
		MirrorScan(gc);
	}

	// ---- Server ----
	struct Made { uint64_t guid; };
	static std::map<uint64_t, Made> g_made;                       // Rasse + Zelle -> Server-Wesen
	static void Put(uint8_t* c, const uint8_t* d, float aggro) {
		const uint64_t keepGuid = *(uint64_t*)(c + 0x08);
		memcpy(c + kFrom, d, kLen);
		*(uint64_t*)(c + 0x08) = keepGuid;
		*(uint64_t*)(c + O_OWNER) = 0;
		if (aggro > 0.0f && aggro < 100000.0f) *(float*)(c + O_AGGRO) = aggro;
	}
	static bool PutSEH(uint8_t* c, const uint8_t* d, float aggro) { CW_TRY { Put(c, d, aggro); return true; } CW_EXCEPT { return false; } }
	static void OnMirror(int peer, const uint8_t* d, uint32_t n) {
		uint32_t ver = 0; if (n >= 4) memcpy(&ver, d, 4);
		{ static int rcv = 0; if (rcv < 10) { rcv++; std::cout << "[Netz] Spiegel-Eingang " << rcv << ": Platz " << peer << ", n " << n << ", Version " << ver << "." << std::endl; } }
		if (ver != kVer || n != (uint32_t)(16 + kLen)) {
			InterlockedIncrement(&c_fail); static DWORD lv = 0; const DWORD t = GetTickCount();
			if (t - lv > 10000) { lv = t; std::cout << "[Netz] Wesen von Platz " << peer << " verworfen: Version " << ver << " (erwartet " << kVer << "), Groesse " << n << " (erwartet " << 16 + kLen << ")." << std::endl; }
			return;
		}
		void* world = Cw::Takt::ServerWelt();
		if (!world) { InterlockedIncrement(&c_nowld); static DWORD lw = 0; const DWORD t = GetTickCount(); if (t - lw > 10000) { lw = t; std::cout << "[Netz] Wesen von Platz " << peer << " verworfen: Server-Welt noch nicht da." << std::endl; } return; }
		float aggro; memcpy(&aggro, d + 4, 4);
		uint64_t cg; memcpy(&cg, d + 8, 8);
		const uint8_t* e = d + 16;                                    // e[k] = Kreatur + kFrom + k
		int64_t x, y, z; memcpy(&x, e + (0x10 - kFrom), 8); memcpy(&y, e + (0x18 - kFrom), 8); memcpy(&z, e + (0x20 - kFrom), 8);
		const uint8_t hos = e[O_HOS - kFrom]; int race, level; memcpy(&race, e + (O_RACE - kFrom), 4); memcpy(&level, e + (O_LEVEL - kFrom), 4);
		const uint64_t key = ((uint64_t)(uint32_t)race << 48) ^ ((uint64_t)((x >> 18) & 0xFFFF) << 32) ^ ((uint64_t)((y >> 18) & 0xFFFF) << 16) ^ (uint64_t)((z >> 18) & 0xFFFF);
		auto it = g_made.find(key);
		if (it != g_made.end() && MobLab::CreatureInWorld(world, it->second.guid)) { InterlockedIncrement(&c_dup); Ack(peer, cg, it->second.guid); return; }
		// 2026-11-30: Freundliche Wesen (Haendler, Bewohner) bleiben im Server, auch wenn der Spieler hoch im Mutterbaum steht: Server.exe
		// entfernt Wesen ab 3D-Abstand Radius + 20 (0x534044); Wege liegen ~150 Bloecke unter dem Thronsaal.
		if (hos == 3 && !(aggro >= 600.0f)) aggro = 600.0f;
		Vector3<int64_t> pos(x, y, z);
		cube::Creature* c = cube::util::SpawnCreature(pos, (cube::Creature::Race)race, (uint32_t)hos, (uint32_t)(level > 0 ? level : 1), 0);
		if (!c || !PutSEH((uint8_t*)c, e, aggro)) { InterlockedIncrement(&c_fail); std::cout << "[Netz] Wesen von Platz " << peer << " (Rasse " << race << ") NICHT gesetzt." << std::endl; return; }
		if (hos == 1 || hos == 2 || hos == 5) cube::util::AttachRandomWalk(c, x, y);   // wie MobLab::SpawnOne (wilde Wesen wandern)
		uint64_t g = 0; memcpy(&g, (uint8_t*)c + 0x08, 8);
		g_made[key] = { g };
		if (g_mir.size() < 64) { MirTrack t{}; t.guid = g; t.born = GetTickCount(); t.race = race; t.hos = hos; t.x = x; t.y = y; t.z = z; t.hp = 1; t.aggro = aggro; t.d2 = -1; MirReadRaw((uint8_t*)c, &t); g_mir.push_back(t); }
		Ack(peer, cg, g);
		InterlockedIncrement(&c_made);
		static int logged = 0;
		if (logged++ < 40) std::cout << "[Netz] Wesen von Platz " << peer << ": Rasse " << race << ", Feindlichkeit " << (int)hos << ", Level " << level
		                             << " bei (" << (x >> 16) << "," << (y >> 16) << "," << (z >> 16) << ") gesetzt." << std::endl;
		if (g_made.size() > 2048) for (auto i = g_made.begin(); i != g_made.end();) { if (!MobLab::CreatureInWorld(world, i->second.guid)) i = g_made.erase(i); else ++i; }
	}

	void Install() {
		if (Cw::IstServer()) { Cw::Netz::On(kChan, &OnMirror); Cw::Netz::On(kSummon, &OnSummon); Cw::Takt::ImServerTakt(&ServerTick); }
		else Cw::Netz::On(kAck, &OnAck);
	}
	std::string Status() {
		char b[200];
		if (Cw::IstServer()) snprintf(b, sizeof(b), "Mod-Wesen vom Client: %ld gesetzt, %ld doppelt, %ld fehlerhaft.", c_made, c_dup, c_fail);
		else snprintf(b, sizeof(b), "Mod-Wesen an den Server: %ld geschickt.", c_sent);
		return b;
	}
}
