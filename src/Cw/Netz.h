#pragma once
// ============================================================================
// Cw/Netz.h -- Mod-Kanal zwischen Server.exe und Cube.exe (frueher ModNet).
//
// Getragen von kyubus Kanaelen (channel_register/channel_send, Kanal
// "adventuremod:netz"). Voraussetzung im Mehrspieler: Server und Client haben
// kyubu mit demselben AdventureMod (mod.toml: gate = true); fremde Partner
// weist kyubu beim Beitritt ab.
// Nachrichten groesser als 60 KiB werden zerlegt und wieder zusammengesetzt.
// Zugestellt wird im naechsten Takt: im Server im Welt-Takt (Weltsperre
// gehalten), im Client im Spieltakt (PumpClient).
// "peer" ist im Server die kyubu-Verbindung (Spieler-Wesen-Id + 1), im Client -1.
// ============================================================================
#include <cstdint>
#include <string>
#include <vector>

namespace Cw {
namespace Netz {
	static const int kProtokoll = 0x5C;                 // Fassung des Mod-Protokolls (HELLO/WELCOME)
	enum Chan : uint16_t {
		CH_HELLO = 1,          // Client -> Server: u32 Protokoll, u32 Modell-Pruefsumme, Build-Text
		CH_WELCOME = 2,        // Server -> Client: u32 Protokoll, u32 Seed, Build-Text
		CH_PING = 3,           // Client -> Server: u32 Zeit; Server antwortet CH_PONG mit denselben Bytes
		CH_PONG = 4,
		CH_TEXT = 5,           // Server -> Client: Meldung fuer das Log
		CH_FIRST_FREE = 16,    // Bausteine ab hier (NetSpawn 16, 17, 18)
		CH_TEMPLE_REQ = 19, CH_TEMPLE_FIND = 20, CH_TEMPLE_STATE = 21,                       // Temples
		CH_BUILD_PUT = 22, CH_BUILD_ORDER = 23, CH_BUILD_REQ = 24, CH_BUILD_LIST = 25,       // LabNet
		CH_BUILD_GET = 26, CH_BUILD_DATA = 27,
		CH_SHIP_DOCK = 28, CH_SHIP_DEPART = 29, CH_SHIP_STATE = 30,                          // Ships
	};
	typedef void (*Handler)(int peer, const uint8_t* data, uint32_t n);
	void On(uint16_t chan, Handler h);
	bool Install();                                     // einmal beim Start (Client und Server)
	bool Aktiv();                                       // Kanal angemeldet
	void PumpClient();                                  // Client-Spieltakt
	void SetzeModellPruefsumme(uint32_t (*fn)());       // fuer HELLO (ModelIds::Hash)

	void SendToServer(uint16_t chan, const void* d, uint32_t n);
	void SendToClient(int peer, uint16_t chan, const void* d, uint32_t n);
	void Broadcast(uint16_t chan, const void* d, uint32_t n);
	inline void SendToServer(uint16_t c, const std::string& s) { SendToServer(c, s.data(), (uint32_t)s.size()); }
	inline void SendToClient(int p, uint16_t c, const std::string& s) { SendToClient(p, c, s.data(), (uint32_t)s.size()); }
	inline void Broadcast(uint16_t c, const std::string& s) { Broadcast(c, s.data(), (uint32_t)s.size()); }

	bool ClientLinked();                                // Client: WELCOME vom Mod-Server bekommen
	bool LocalWorldEditBlocked();                       // Client verbunden UND Schalter "netz_lokale_bauten_aus" (Vorgabe an)
	bool BlockLocalEdit(const char* what);              // true = gesperrt, Aufrufer bricht ab
	bool PeerLinked(int peer);
	int64_t PeerPlayerId(int peer);
	int PeerOfPlayer(int64_t creatureId);
	int PeerCount();
	std::vector<int64_t> PlayerIds();                   // Server: Wesen-Ids aller verbundenen Spieler
	uint32_t ServerSeed();                              // Client: Seed aus WELCOME (0 = unbekannt)
	std::string Status();
	std::string RxByChannel();
}
}
