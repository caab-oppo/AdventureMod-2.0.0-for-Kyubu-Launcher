#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
#include "Temples.h"
#include "Cw.h"
#include "08_Oberflaeche/Tracking.h"
#include "City.h"
#include "08_Oberflaeche/NativeUi.h"
#include "09_Lab/LabStructure.h"
#include "09_Lab/LabBridge.h"
#include "09_Lab/LabWindow.h"
#include "02_Welt/BiomeMod.h"
#include "07_Netz/Lan.h"
#include "04_Wesen/MobLab.h"
#include <windows.h>
#include <fstream>
#include <iostream>
#include <map>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdlib>

// Herleitung: Temples.h.

namespace Temples {
	static Cw::Sperre g_sperre;

	// ---- Modelle --------------------------------------------------------------------------------
	static const char* kNames[5] = { "Standard", "Dschungel", "Herbst", "Schnee", "Wueste" };
	struct Model { std::string name; Lab::Structure s; LabBridge::PreparedModel* p = nullptr; int ox = 0, oy = 0, oz = 0; };   // Kugel (Modellkoordinaten)
	static std::vector<Model> g_models; static bool g_loaded = false;
	static void LoadModels() {                                                    // unter Lock
		if (g_loaded) return;
		g_loaded = true;
		for (const char* n : kNames) {
			Model m; m.name = n; std::string err;
			std::string p1 = Lab::StructuresDir() + "\\Tempel\\Tempel_" + n + ".cub", p2 = Lab::StructuresDir() + "\\Tempel_" + n + ".cub";
			if (!(Lab::LoadCub(p1, m.s, err) && m.s.Valid()) && !(Lab::LoadCub(p2, m.s, err) && m.s.Valid())) continue;
			if (!m.s.CropToContent()) continue;
			// Kugel: in der Mittelsaeule der zweite zusammenhaengende Abschnitt ueber dem Altar (Luecke dazwischen),
			// sonst die Altaroberkante. (Tempel_Standard: Altar z 0..6, Kugel z 8..16 -> Mitte 12)
			int cx = m.s.sx / 2, cy = m.s.sy / 2, run = 0, r0 = -1, r1 = -1, top = 0;
			for (int z = 0; z < m.s.sz; z++) {
				bool sol = m.s.Solid(cx, cy, z);
				if (sol) { top = z; if (z == 0 || !m.s.Solid(cx, cy, z - 1)) { run++; if (run == 2) r0 = z; } if (run == 2) r1 = z; }
			}
			m.ox = cx; m.oy = cy; m.oz = r0 >= 0 ? (r0 + r1) / 2 : top;
			m.p = LabBridge::Prepare(m.s);
			std::cout << "[Tempel] Kleiner Tempel " << n << " " << m.s.sx << "x" << m.s.sy << "x" << m.s.sz << ", Kugel bei Modellhoehe " << m.oz << "." << std::endl;
			g_models.push_back(std::move(m));
		}
		if (g_models.empty()) std::cout << "[Tempel] Keine kleinen Tempel gefunden (Strukturen\\Tempel_<Art>.cub)." << std::endl;
	}
	int VariantCount() { Cw::Sperre::Halter l(g_sperre); LoadModels(); return (int)g_models.size(); }
	int VariantByName(const char* key) { Cw::Sperre::Halter l(g_sperre); LoadModels(); for (size_t i = 0; i < g_models.size(); i++) if (_stricmp(g_models[i].name.c_str(), key) == 0) return (int)i; return -1; }
	bool ModelSize(int v, int* sx, int* sy, int* sz) { Cw::Sperre::Halter l(g_sperre); LoadModels(); if (v < 0 || v >= (int)g_models.size()) return false; *sx = g_models[v].s.sx; *sy = g_models[v].s.sy; *sz = g_models[v].s.sz; return true; }

	// ---- Fundorte und Funde ------------------------------------------------------------------------
	struct Site { int x, y, z, v; };                                       // Kugel (Welt)
	static std::map<int64_t, Site> g_sites;                                // Schluessel: Kugel x/y
	static uint32_t g_seed = 0; static bool g_foundLoaded = false;
	static std::vector<std::pair<int, int>> g_found;
	static int64_t Key(int x, int y) { return ((int64_t)x << 32) ^ (uint32_t)y; }
	static std::string FoundFile(uint32_t seed) { char b[64]; snprintf(b, sizeof(b), "AdventureMod_tempel_%08X.txt", seed); return b; }
	static void LoadFoundLocked(uint32_t seed) {
		g_found.clear(); g_seed = seed; g_foundLoaded = true;
		std::istringstream f(Cw::Ablage::Txt(FoundFile(seed))); std::string line;
		while (std::getline(f, line)) { int x, y; if (line.empty() || line[0] == '#') continue; if (sscanf_s(line.c_str(), "%d %d", &x, &y) == 2) g_found.push_back({ x, y }); }
	}
	static void SaveFoundLocked() {
		Cw::Ablage::Writer f(FoundFile(g_seed));
		f << "# Gefundene kleine Tempel dieser Welt (Kugel x y)\n";
		for (const auto& p : g_found) f << p.first << " " << p.second << "\n";
	}
	bool Stamp(void* zone, int v, int ox, int oy, int z, uint32_t worldSeed) {
		LabBridge::PreparedModel* p = nullptr; int mx = 0, my = 0, mz = 0;
		{ Cw::Sperre::Halter l(g_sperre); LoadModels(); if (v < 0 || v >= (int)g_models.size()) return false; p = g_models[v].p; mx = g_models[v].ox; my = g_models[v].oy; mz = g_models[v].oz; }
		if (!p || LabBridge::StampPrepared(p, ox, oy, z, 0, 1, 0, zone) <= 0) return false;
		Cw::Sperre::Halter l(g_sperre);
		if (worldSeed != g_seed) { g_sites.clear(); LoadFoundLocked(worldSeed); }
		Site s{ ox + mx, oy + my, z + mz, v };
		g_sites[Key(s.x, s.y)] = s;
		Tracking::Note(Tracking::T_TEMPLE, "Tempel", s.x, s.y, s.z, worldSeed);
		// Natives [R]-Ziel: Runenstein (Typ 0x2D, "[R] Teleport") in der Altarsaeule unter der Kugel (Boden + 1),
		// ohne Partner -> kein nativer Sprung; die Aktion (Fund zaehlen) macht Tick wie bisher.
		City::PushObject(zone, 0x2D, s.x + 0.5f, s.y + 0.5f, z + 1, 0, 1.4f, 1.0f, 1.5f);
		return true;
	}
	// ---- Mehrspieler: gemeinsamer Stand der Tempelfunde (2026-11-16) -------------------------------------------------
	// ENTSCHEIDUNG: "gefunden" gilt im Mehrspieler GEMEINSAM fuer alle Spieler der Welt; der Server fuehrt den Stand.
	// Begruendung (Belege im Bestand):
	//  * Der Fund schaltet nur frei: ab kNeeded Funden oeffnet [R] an der Kugel eines Stadttempels die Zielliste (CityOrb,
	//    Tick) und jede Kugel fuehrt zum Koenig; dazu der Segen (BlessRaw). Es gibt keinen Besitz, der je Spieler getrennt sein muesste.
	//  * Der Server kennt keine dauerhafte Spielerkennung: Cw::Netz::PeerPlayerId ist die Wesen-Id der laufenden Sitzung (ModNet.cpp
	//    Peer), der Platz wird nach 10 s ohne Sendedurchgang verworfen (ModNet.cpp Pump). Der Charaktername (+0x1168) wird nicht
	//    geprueft. Ein Stand je Spieler liesse sich im Server nicht sicher zuordnen.
	//  * Die Datei je Welt haengt am 15-Bit-Wert Welt+0x800188 (GEHIRN 9.12); die Client-Datei einer fremden Server-Welt mit
	//    gleichem Wert wuerde vermischt.
	// Ablauf: Client schickt CH_TEMPLE_REQ (beim Verbinden und alle 5 s, bis ein Stand da ist) -> Server antwortet CH_TEMPLE_STATE.
	// Fund: Client schickt CH_TEMPLE_FIND; der Server prueft, nimmt auf, speichert (AdventureMod_tempel_<Seed>.txt im Serverordner)
	// und sendet den neuen Stand an ALLE (CH_TEMPLE_STATE). Der Client speichert im Mehrspieler nichts in seine eigene Datei.
	// Rueckfall: Schalter "netz_tempelfunde" aus, oder kein Stand vom Server nach dem Verbinden -> alles wie im Einzelspieler (je Spieler).
	// Paketformate (alle Zahlen little endian, ver = kNetVer = 1):
	//   CH_TEMPLE_REQ   Client -> Server  4 Byte:  u32 ver
	//   CH_TEMPLE_FIND  Client -> Server 16 Byte:  u32 ver, i32 x, i32 y, i32 z   (Kugel in Bloecken)
	//   CH_TEMPLE_STATE Server -> Client  8 + 8 * n Byte: u32 ver, u32 n (<= kMaxFinds), n mal { i32 x, i32 y }
	static const uint32_t kNetVer = 1;
	static const uint32_t kMaxFinds = 2048;                                 // Obergrenze der Funde im Netz (Paket hoechstens 16 KB)
	static std::vector<std::pair<int, int>> g_netFound;                    // Client: Stand des Servers (unter Lock)
	static volatile LONG g_netState = 0;                                    // Client: Stand vom Server erhalten
	static bool NetOn() { return Cw::Schalter::Get("netz_tempelfunde", true); }
	// Client: gilt gerade der gemeinsame Stand des Servers?
	static bool SharedActive() { return !Cw::IstServer() && g_netState != 0 && Cw::Netz::ClientLinked() && NetOn(); }
	int Found() { Cw::Sperre::Halter l(g_sperre); return SharedActive() ? (int)g_netFound.size() : (int)g_found.size(); }
	static bool SaneCoord(int v) { return v > -(1 << 26) && v < (1 << 26); }
	static void SendState(int peer) {                                       // Server: peer < 0 = alle
		std::string m;
		{
			Cw::Sperre::Halter l(g_sperre); const uint32_t n = (uint32_t)(std::min)(g_found.size(), (size_t)kMaxFinds);
			m.reserve(8 + 8 * (size_t)n); m.append((const char*)&kNetVer, 4); m.append((const char*)&n, 4);
			for (uint32_t i = 0; i < n; i++) { const int a = g_found[i].first, b = g_found[i].second; m.append((const char*)&a, 4); m.append((const char*)&b, 4); }
		}
		if (peer < 0) Cw::Netz::Broadcast(Cw::Netz::CH_TEMPLE_STATE, m); else Cw::Netz::SendToClient(peer, Cw::Netz::CH_TEMPLE_STATE, m);
	}
	static uint32_t ServerSeedNow() { return Cw::Spiel::ErzeugungsSamen(Cw::Takt::ServerWelt()); }
	static void ServerLoad() {                                              // Server: Datei der Welt laden (Seed aus der Welt des Taktes)
		const uint32_t seed = ServerSeedNow();
		Cw::Sperre::Halter l(g_sperre); if (seed && (!g_foundLoaded || seed != g_seed)) { g_sites.clear(); LoadFoundLocked(seed); }
	}
	static void OnReq(int peer, const uint8_t* d, uint32_t n) {             // Server
		uint32_t ver = 0; if (n >= 4) memcpy(&ver, d, 4);
		if (n != 4 || ver != kNetVer || !NetOn()) return;
		ServerLoad(); SendState(peer);
	}
	// Server: ein gemeldeter Fund ist glaubhaft, wenn die Kugel dem Server bekannt ist (Stamp hat sie in dieser Sitzung gesetzt)
	// oder der meldende Spieler in der Welt des Servers dicht daneben steht (Zone ist im Server dann geladen, der Ort nicht ueberpruefbar).
	static bool Plausible(int peer, int x, int y, int z) {
		{ Cw::Sperre::Halter l(g_sperre); auto it = g_sites.find(Key(x, y)); if (it != g_sites.end() && std::abs(it->second.z - z) <= 8) return true; }
		void* world = Cw::Takt::ServerWelt(); if (!world) return false;
		int64_t px, py, pz;
		if (!MobLab::CreaturePosW(world, (uint64_t)Cw::Netz::PeerPlayerId(peer), &px, &py, &pz)) return false;
		return std::llabs((px >> 16) - x) <= 24 && std::llabs((py >> 16) - y) <= 24 && std::llabs((pz >> 16) - z) <= 24;
	}
	static void OnFind(int peer, const uint8_t* d, uint32_t n) {            // Server
		uint32_t ver = 0; int x = 0, y = 0, z = 0;
		if (n != 16) return;
		memcpy(&ver, d, 4); memcpy(&x, d + 4, 4); memcpy(&y, d + 8, 4); memcpy(&z, d + 12, 4);
		if (ver != kNetVer || !NetOn()) return;
		if (!SaneCoord(x) || !SaneCoord(y) || z < -1024 || z > 4096) { std::cout << "[Tempel] Fund von Platz " << peer << " abgelehnt (Koordinaten)." << std::endl; return; }
		ServerLoad();
		if (!Plausible(peer, x, y, z)) { std::cout << "[Tempel] Fund von Platz " << peer << " bei (" << x << "," << y << "," << z << ") abgelehnt (kein bekannter Tempel, Spieler nicht dort)." << std::endl; SendState(peer); return; }
		bool fresh = false;
		{
			Cw::Sperre::Halter l(g_sperre);
			bool known = false; for (const auto& f : g_found) if (f.first == x && f.second == y) { known = true; break; }
			if (!known && g_found.size() < kMaxFinds && g_seed) { g_found.push_back({ x, y }); SaveFoundLocked(); fresh = true; }
		}
		if (fresh) std::cout << "[Tempel] Fund von Platz " << peer << " bei (" << x << "," << y << "," << z << "): " << Found() << " Funde in dieser Welt." << std::endl;
		SendState(-1);                                                      // auch bei bekanntem Fund: der Melder bekommt den Stand sicher
	}
	static void OnState(int, const uint8_t* d, uint32_t n) {                // Client (Spieltakt)
		uint32_t ver = 0, cnt = 0; if (n >= 8) { memcpy(&ver, d, 4); memcpy(&cnt, d + 4, 4); }
		if (n < 8 || ver != kNetVer || cnt > kMaxFinds || n != 8 + 8 * cnt) return;
		std::vector<std::pair<int, int>> v; v.reserve(cnt);
		for (uint32_t i = 0; i < cnt; i++) { int a, b; memcpy(&a, d + 8 + 8 * i, 4); memcpy(&b, d + 12 + 8 * i, 4); if (SaneCoord(a) && SaneCoord(b)) v.push_back({ a, b }); }
		{ Cw::Sperre::Halter l(g_sperre); g_netFound.swap(v); }
		InterlockedExchange(&g_netState, 1);
	}
	void NetInstall() {
		if (Cw::IstServer()) { Cw::Netz::On(Cw::Netz::CH_TEMPLE_REQ, &OnReq); Cw::Netz::On(Cw::Netz::CH_TEMPLE_FIND, &OnFind); }
		else Cw::Netz::On(Cw::Netz::CH_TEMPLE_STATE, &OnState);
	}
	// Client, Spielthread: Stand beim Verbinden anfordern (neue Verbindung = Stand verwerfen), bis er da ist
	static void NetClientTick() {
		static bool wasLinked = false; static DWORD lastReq = 0;
		const bool linked = Cw::Netz::ClientLinked() && NetOn();
		if (!linked) { if (wasLinked) { InterlockedExchange(&g_netState, 0); Cw::Sperre::Halter l(g_sperre); g_netFound.clear(); } wasLinked = false; return; }
		const DWORD now = GetTickCount();
		if (!wasLinked) { wasLinked = true; InterlockedExchange(&g_netState, 0); lastReq = 0; }
		if (!g_netState && now - lastReq > 5000) { lastReq = now; const uint32_t v = kNetVer; Cw::Netz::SendToServer(Cw::Netz::CH_TEMPLE_REQ, &v, 4); }
	}

	// ---- Spielthread -------------------------------------------------------------------------------
	typedef void* (__fastcall* WAssign_t)(void* str, void* edx, const wchar_t* s);
	typedef void  (__fastcall* WFree_t)(void* str, void* edx);
	typedef void  (__fastcall* ChatPrint_t)(void* chat, void* edx, void* wstr, void* color);
	static bool BlessRaw(cube::GameController* gc) {
		return Cw::Wesen::LebenManaVoll(Cw::Spiel::Spieler(gc));
	}
	static bool Focus() {
		HWND fg = GetForegroundWindow(); DWORD pid = 0; if (!fg) return false;
		GetWindowThreadProcessId(fg, &pid);
		return pid == GetCurrentProcessId() && !LabWindow::IsForeground() && NativeUi::PlayInputCached();   // nur im Spiel (kein Chat/Menue)
	}
	static std::map<int, bool> g_down;
	static bool Pressed(int vk, bool focus) { bool d = focus && (GetAsyncKeyState(vk) & 0x8000) != 0; bool& w = g_down[vk]; bool e = d && !w; w = d; return e; }

	// Zielliste (eigene Biome)
	static bool g_listOpen = false, g_listShownHidden = true; static int g_sel = 0; static DWORD g_until = 0;
	static std::vector<std::string> g_dest; static std::vector<int> g_destIdx;
	bool ListOpen() { return g_listOpen; }
	static void OpenList(cube::GameController* gc) {
		g_dest.clear(); g_destIdx.clear();
		g_dest.push_back("Hochelfenkoenig"); g_destIdx.push_back(-1);                 // 2026-10-29: immer zuerst
		std::vector<BiomeGen::BiomeDef> defs = BiomeMod::GetDefinitions();
		for (size_t i = 0; i < defs.size(); i++) if (defs[i].enabled) { g_dest.push_back(defs[i].name); g_destIdx.push_back((int)i); }

		g_listOpen = true; g_sel = (std::min)(g_sel, (int)g_dest.size() - 1); g_until = GetTickCount() + 20000;
		Cw::Spiel::ChatText(gc, "Die Kugel oeffnet die Wege der Tempel: 6 = naechstes Ziel, P = teleportieren.", 1.0f, 0.85f, 0.45f);
	}
	void CityOrb(cube::GameController* gc) {
		int n = Found();
		if (n < kNeeded) { Cw::Spiel::ChatText(gc, "Die Kugel ruht. Finde kleine Tempel und beruehre ihre Kugeln: " + std::to_string(n) + " von " + std::to_string(kNeeded) + ".", 1.0f, 0.85f, 0.45f); return; }
		OpenList(gc);
	}
	void Tick(cube::GameController* gc) {
		if (!gc || !gc->local_player) return;
		NetClientTick();                                                            // Mehrspieler: gemeinsamen Stand anfordern
		int px, py, pz; if (!Cw::Spiel::SpielerBlock(gc, &px, &py, &pz)) return;
		uint32_t seed = Cw::Spiel::ErzeugungsSamenGc(gc);
		Lan::SetWorldSeed(seed);
		{ Cw::Sperre::Halter l(g_sperre); if (seed && (!g_foundLoaded || seed != g_seed)) { g_sites.clear(); LoadFoundLocked(seed); } }
		bool focus = Focus();
		DWORD now = GetTickCount();
		if (g_listOpen) {                                                          // 2026-10-29: Fenster im Spielstil statt D3DX-Text
			std::vector<std::string> rows = g_dest;
			NativeUi::ShowList(gc, "Tempelkugel", rows, g_sel, "6 = naechstes Ziel      P = teleportieren");
		}
		else if (!g_listShownHidden) { NativeUi::HideList(gc); g_listShownHidden = true; }
		if (g_listOpen) {
			g_listShownHidden = false;
			if ((int)(now - g_until) >= 0) g_listOpen = false;
			else if (Pressed('6', focus)) { g_sel = (g_sel + 1) % (int)g_dest.size(); g_until = now + 20000; }
			else if (Pressed('P', focus) && g_sel < (int)g_destIdx.size()) {
				if (g_destIdx[g_sel] < 0) { std::string r; City::VisitKing(gc, r); Cw::Spiel::ChatText(gc, r, 1.0f, 0.85f, 0.45f); }
				else {
					std::string r = BiomeMod::TeleportToNearest(gc, g_destIdx[g_sel]);
					Cw::Spiel::ChatText(gc, "Teleport nach " + g_dest[g_sel] + ": " + r, 1.0f, 0.85f, 0.45f);
				}
				g_listOpen = false;
			}
		}
		if (!Pressed('R', focus)) return;
		// kleiner Tempel in Reichweite?
		Site hit{}; bool any = false;
		{
			Cw::Sperre::Halter l(g_sperre);
			for (const auto& kv : g_sites) {
				const Site& s = kv.second;
				if (std::abs(s.x - px) <= 6 && std::abs(s.y - py) <= 6 && std::abs(s.z - pz) <= 8) { hit = s; any = true; break; }
			}
		}
		if (!any) return;
		static DWORD lastBless = 0;
		bool fresh = false, report = false; int n = 0;
		const bool shared = SharedActive();                                        // Mehrspieler: Stand des Servers (siehe oben)
		{
			Cw::Sperre::Halter l(g_sperre);
			std::vector<std::pair<int, int>>& lst = shared ? g_netFound : g_found;
			bool known = false; for (const auto& f : lst) if (f.first == hit.x && f.second == hit.y) known = true;
			if (!known && (!shared || lst.size() < kMaxFinds)) {
				lst.push_back({ hit.x, hit.y }); fresh = true;
				if (shared) report = true; else SaveFoundLocked();                // gemeinsam: der Server speichert, nicht diese Datei
			}
			n = (int)lst.size();
		}
		if (report) { uint8_t b[16]; const int fx = hit.x, fy = hit.y, fz = hit.z; memcpy(b, &kNetVer, 4); memcpy(b + 4, &fx, 4); memcpy(b + 8, &fy, 4); memcpy(b + 12, &fz, 4); Cw::Netz::SendToServer(Cw::Netz::CH_TEMPLE_FIND, b, 16); }
		if (n >= kNeeded) {                                                       // 2026-10-29: ab dem 25. Tempel bringt JEDE Kugel zum Koenig
			if (fresh) Cw::Spiel::ChatText(gc, "Tempel gefunden! " + std::to_string(n) + " von " + std::to_string(kNeeded) + ".", 1.0f, 0.85f, 0.45f);
			BlessRaw(gc); lastBless = now;
			std::string r; City::VisitKing(gc, r); Cw::Spiel::ChatText(gc, r, 1.0f, 0.85f, 0.45f);
			return;
		}
		if (fresh) {
			BlessRaw(gc); lastBless = now;
			Cw::Spiel::ChatText(gc, "Tempel gefunden! " + std::to_string(n) + " von " + std::to_string(kNeeded) +
			         (n >= kNeeded ? " -- die Kugeln der Stadttempel bringen dich jetzt in die Biome." : "."), 1.0f, 0.85f, 0.45f);

		} else {
			if (now - lastBless >= 60000 && BlessRaw(gc)) { lastBless = now; Cw::Spiel::ChatText(gc, "Die Kugel segnet dich (" + std::to_string(n) + "/" + std::to_string(kNeeded) + " Tempel).", 1.0f, 0.85f, 0.45f); }
			else Cw::Spiel::ChatText(gc, "Diesen Tempel kennst du schon (" + std::to_string(n) + "/" + std::to_string(kNeeded) + ").", 1.0f, 0.85f, 0.45f);
		}
	}
	std::string Status() {
		Cw::Sperre::Halter l(g_sperre); LoadModels();
		std::string r = "Kleine Tempel: " + std::to_string(g_models.size()) + " Modelle, " + std::to_string(g_sites.size()) + " in geladenen Zonen gesetzt, " +
		                std::to_string(g_found.size()) + " von " + std::to_string(kNeeded) + " gefunden.";
		int px = 0; (void)px;
		return r;
	}
}
