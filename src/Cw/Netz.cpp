#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Netz.cpp -- siehe Netz.h.
#include "Netz.h"
#include "Kern.h"
#include "Takt.h"
#include "Wesen.h"
#include "Schalter.h"
#include "Seh.h"
#include <windows.h>
#include <iostream>
#include <map>
#include <deque>
#include <mutex>
#include <cstring>

namespace Cw {
namespace Netz {
	namespace {
		const char* kKanal = "adventuremod:netz";
		const uint32_t kStueck = 60000;                    // Nutzdaten je kyubu-Nachricht
		struct Kopf { uint16_t chan; uint16_t teil; uint16_t teile; uint16_t frei; uint32_t nachricht; };
		struct Msg { int peer; uint16_t chan; std::vector<uint8_t> data; };
		struct Peer { bool hello = false; int64_t player = 0; DWORD lastSeen = 0; };
		struct Teile { std::vector<uint8_t> d; uint16_t erwartet = 0, da = 0; };

		std::recursive_mutex g_m;
		struct Lock { Lock() { g_m.lock(); } ~Lock() { g_m.unlock(); } };
		std::map<uint16_t, Handler> g_handlers;
		std::deque<Msg> g_in;
		std::map<int, Peer> g_peers;
		std::map<std::pair<int, uint32_t>, Teile> g_teile;
		int g_inst = 0;
		volatile LONG g_linked = 0, g_seed = 0, g_nachricht = 0;
		volatile LONG c_rx = 0, c_tx = 0, c_bad = 0, c_rxCh[64] = {};
		uint32_t (*g_modellSumme)() = nullptr;
		std::string g_build = std::string(__DATE__) + " " + __TIME__;

		void PutU32(std::string& s, uint32_t v) { s.append((const char*)&v, 4); }
		uint32_t GetU32(const uint8_t* d, uint32_t n, uint32_t at) { uint32_t v = 0; if (d && at + 4 <= n) memcpy(&v, d + at, 4); return v; }

		bool SendeRoh(uint32_t conn, uint16_t chan, const void* d, uint32_t n) {
			if (!Bereit() || g_inst != 1) return false;
			const uint32_t id = (uint32_t)InterlockedIncrement(&g_nachricht);
			const uint16_t teile = (uint16_t)(n == 0 ? 1 : (n + kStueck - 1) / kStueck);
			std::vector<uint8_t> buf;
			for (uint16_t t = 0; t < teile; t++) {
				const uint32_t a = t * kStueck, m = (n - a) < kStueck ? (n - a) : kStueck;
				Kopf k = { chan, t, teile, 0, id };
				buf.resize(sizeof(k) + (n ? m : 0));
				memcpy(buf.data(), &k, sizeof(k));
				if (n) memcpy(buf.data() + sizeof(k), (const uint8_t*)d + a, m);
				const KyubuResult r = Api()->channel_send(Mod().handle(), kKanal, conn, buf.data(), (uint32_t)buf.size());
				if (r != KY_OK) return false;
			}
			InterlockedIncrement(&c_tx);
			return true;
		}

		void KYUBU_CALL Empfang(uint32_t conn, const uint8_t* data, uint32_t len, void*) {
			if (!data || len < sizeof(Kopf)) { InterlockedIncrement(&c_bad); return; }
			Kopf k; memcpy(&k, data, sizeof(k));
			const int peer = IstServer() ? (int)conn : -1;
			const uint8_t* p = data + sizeof(k); const uint32_t n = len - (uint32_t)sizeof(k);
			Lock l;
			if (IstServer()) { Peer& pe = g_peers[peer]; pe.lastSeen = GetTickCount(); pe.player = (int64_t)conn - 1; }
			if (k.teile <= 1) {
				g_in.push_back(Msg{ peer, k.chan, std::vector<uint8_t>(p, p + n) });
			} else {
				Teile& t = g_teile[std::make_pair(peer, k.nachricht)];
				if (!t.erwartet) { t.erwartet = k.teile; t.d.resize((size_t)k.teile * kStueck); }
				memcpy(t.d.data() + (size_t)k.teil * kStueck, p, n);
				t.da++;
				if (k.teil == k.teile - 1) t.d.resize((size_t)k.teil * kStueck + n);
				if (t.da >= t.erwartet) {
					g_in.push_back(Msg{ peer, k.chan, std::move(t.d) });
					g_teile.erase(std::make_pair(peer, k.nachricht));
				}
			}
			InterlockedIncrement(&c_rx);
		}

		// ---- Grundkanaele ----
		void ClientHello() {
			std::string s; PutU32(s, (uint32_t)kProtokoll); PutU32(s, g_modellSumme ? g_modellSumme() : 0); s += g_build;
			SendToServer(CH_HELLO, s);
		}
		void OnHello(int peer, const uint8_t* d, uint32_t n) {
			const uint32_t proto = GetU32(d, n, 0), mh = GetU32(d, n, 4);
			const std::string build = n > 8 ? std::string((const char*)d + 8, n - 8) : std::string();
			int64_t pl = 0;
			{ Lock l; Peer& p = g_peers[peer]; p.hello = true; pl = p.player; }
			const bool sameModels = !g_modellSumme || mh == g_modellSumme();
			std::cout << "[Netz] Verbindung " << peer << " (Wesen " << pl << "): Mod-Kanal verbunden, Client-Build " << build
			          << ", Protokoll " << proto << (proto == (uint32_t)kProtokoll ? "" : " -- WEICHT AB")
			          << (sameModels ? ", Modellteile gleich." : ", Modellteile WEICHEN AB (Strukturen\\Mobs ungleich)!") << std::endl;
			std::string s; PutU32(s, (uint32_t)kProtokoll); PutU32(s, Takt::ServerSamen()); s += g_build;
			SendToClient(peer, CH_WELCOME, s);
			if (!sameModels) SendToClient(peer, CH_TEXT, std::string("Achtung: Deine Mob-Teile (Strukturen\\Mobs) weichen vom Server ab -- eigene Mobs sehen falsch aus."));
		}
		void OnPing(int peer, const uint8_t* d, uint32_t n) { SendToClient(peer, CH_PONG, d, n); }
		void OnWelcome(int, const uint8_t* d, uint32_t n) {
			const bool neu = InterlockedExchange(&g_linked, 1) == 0;
			InterlockedExchange(&g_seed, (LONG)GetU32(d, n, 4));
			if (neu) std::cout << "[Netz] Mod-Server verbunden: Build " << (n > 8 ? std::string((const char*)d + 8, n - 8) : std::string("?"))
			                   << ", Seed " << GetU32(d, n, 4) << "." << std::endl;
		}
		void OnPong(int, const uint8_t*, uint32_t) {}
		void OnText(int, const uint8_t* d, uint32_t n) { std::cout << "[Server] " << std::string((const char*)d, n) << std::endl; }

		void CallSicher(Handler h, int peer, const uint8_t* d, uint32_t n) {
			CW_TRY { h(peer, d, n); } CW_EXCEPT { InterlockedIncrement(&c_bad); }
		}
		void Pump() {
			std::deque<Msg> q;
			{ Lock l; q.swap(g_in); }
			for (const Msg& m : q) {
				if (m.chan < 64) InterlockedIncrement(&c_rxCh[m.chan]);
				Handler h = nullptr;
				{ Lock l; auto it = g_handlers.find(m.chan); if (it != g_handlers.end()) h = it->second; }
				if (h) CallSicher(h, m.peer, m.data.empty() ? nullptr : m.data.data(), (uint32_t)m.data.size());
			}
			if (IstServer()) {                                  // Verbindungen ohne Lebenszeichen seit 15 s: getrennt
				Lock l; const DWORD now = GetTickCount();
				for (auto it = g_peers.begin(); it != g_peers.end();) {
					if (now - it->second.lastSeen > 15000) {
						if (it->second.hello) std::cout << "[Netz] Verbindung " << it->first << ": getrennt." << std::endl;
						it = g_peers.erase(it);
					} else ++it;
				}
			}
		}
		void ServerTakt(void*, int) { Pump(); }
	}

	void On(uint16_t chan, Handler h) { Lock l; g_handlers[chan] = h; }
	void SetzeModellPruefsumme(uint32_t (*fn)()) { g_modellSumme = fn; }
	bool Aktiv() { return g_inst == 1; }

	bool Install() {
		if (g_inst) return g_inst == 1;
		if (!Bereit()) return false;
		const KyubuSide seite = IstServer() ? KY_SIDE_SERVER : KY_SIDE_CLIENT;
		const KyubuResult r = Api()->channel_register(Mod().handle(), kKanal, seite, &Empfang, nullptr);
		g_inst = r == KY_OK ? 1 : -1;
		if (IstServer()) { On(CH_HELLO, &OnHello); On(CH_PING, &OnPing); Takt::ImServerTakt(&ServerTakt); }
		else { On(CH_WELCOME, &OnWelcome); On(CH_PONG, &OnPong); On(CH_TEXT, &OnText); }
		std::cout << "[Netz] Mod-Kanal " << kKanal << ": " << (g_inst == 1 ? "bereit" : "FEHLT") << std::endl;
		return g_inst == 1;
	}

	void PumpClient() {
		if (IstServer() || g_inst != 1) return;
		static DWORD lastHello = 0, lastPing = 0;
		const DWORD now = GetTickCount();
		if (!IstVerbunden()) {
			if (g_linked) { InterlockedExchange(&g_linked, 0); std::cout << "[Netz] Mod-Server getrennt." << std::endl; }
		} else if (!g_linked) {
			if (now - lastHello > 2000) { lastHello = now; ClientHello(); }
		} else if (now - lastPing > 4000) {
			lastPing = now; std::string p; PutU32(p, now); SendToServer(CH_PING, p);   // Lebenszeichen
		}
		Pump();
	}

	void SendToServer(uint16_t chan, const void* d, uint32_t n) { if (!IstServer()) SendeRoh(KY_CONN_SERVER, chan, d, n); }
	void SendToClient(int peer, uint16_t chan, const void* d, uint32_t n) { if (IstServer() && peer > 0) SendeRoh((uint32_t)peer, chan, d, n); }
	void Broadcast(uint16_t chan, const void* d, uint32_t n) { if (IstServer()) SendeRoh(KY_CONN_ALL_CLIENTS, chan, d, n); }

	bool ClientLinked() { return g_linked != 0; }
	bool LocalWorldEditBlocked() { return !IstServer() && g_linked != 0 && Schalter::Get("netz_lokale_bauten_aus", true); }
	bool BlockLocalEdit(const char* what) {
		if (!LocalWorldEditBlocked()) return false;
		static DWORD last = 0; const DWORD now = GetTickCount();
		if (now - last > 3000) { last = now; std::cout << "[Netz] " << what << ": im Mehrspieler gesperrt (die Welt gehoert dem Server; Schalter netz_lokale_bauten_aus)." << std::endl; }
		return true;
	}
	uint32_t ServerSeed() { return (uint32_t)g_seed; }
	bool PeerLinked(int peer) { Lock l; auto it = g_peers.find(peer); return it != g_peers.end() && it->second.hello; }
	int64_t PeerPlayerId(int peer) { Lock l; auto it = g_peers.find(peer); return it != g_peers.end() ? it->second.player : 0; }
	int PeerOfPlayer(int64_t id) { if (!id) return -1; Lock l; for (auto& p : g_peers) if (p.second.player == id) return p.first; return -1; }
	int PeerCount() { Lock l; int n = 0; for (auto& p : g_peers) if (p.second.hello) n++; return n; }
	std::vector<int64_t> PlayerIds() {
		// Spieler sind im Server die Wesen 1 bis 10 (kyubu docs/sides-and-networking.md), auch ohne HELLO
		std::vector<int64_t> v;
		void* w = Takt::ServerWelt();
		if (w) Wesen::Jedes(w, [&](int64_t id, uint8_t*) { if (id >= 1 && id <= 10) v.push_back(id); });
		else { Lock l; for (auto& p : g_peers) if (p.second.player) v.push_back(p.second.player); }
		return v;
	}
	std::string RxByChannel() {
		std::string r = "Kanal";
		for (int i = 0; i < 64; i++) if (c_rxCh[i] || i == 16) r += " " + std::to_string(i) + ":" + std::to_string((long)c_rxCh[i]);
		return r + ", Fehler " + std::to_string((long)c_bad);
	}
	std::string Status() {
		char b[220];
		if (IstServer()) snprintf(b, sizeof(b), "Mod-Kanal: %s, %d Mod-Spieler, %ld empfangen, %ld gesendet, %ld fehlerhaft.",
		                          g_inst == 1 ? "bereit" : g_inst < 0 ? "FEHLT" : "-", PeerCount(), (long)c_rx, (long)c_tx, (long)c_bad);
		else snprintf(b, sizeof(b), "Mod-Kanal: %s, Server %s, %ld empfangen, %ld gesendet.", g_inst == 1 ? "bereit" : g_inst < 0 ? "FEHLT" : "-",
		              g_linked ? "mit Mod verbunden" : "nicht verbunden", (long)c_rx, (long)c_tx);
		return b;
	}
}
}
