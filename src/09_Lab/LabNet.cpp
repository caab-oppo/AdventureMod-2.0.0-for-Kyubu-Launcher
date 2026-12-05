#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// LabNet.cpp -- LAB-Bauten im Mehrspieler (Beschreibung: LabNet.h)
//
// Paketformate (alle Zahlen little endian, ver = kVer = 1). Rahmen und Kanalnummern: ModNet.h / ModNet.cpp.
//   Strukturdaten ("Blob") = Lauflaengen ueber alle Voxel in der Reihenfolge des .cub (x schnellster, dann y, dann z):
//     je Lauf 4 Byte { u8 n (1..255), u8 r, u8 g, u8 b }; Summe aller n = sx * sy * sz; (0,0,0) = leer.
//     Kennung = FNV-1a 64 ueber { u32 sx, u32 sy, u32 sz, Blob }. Der Empfaenger rechnet sie nach und vertraut ihr nie.
//   Eintrag (24 Byte): u64 id, i32 x, i32 y, i32 z (untere Ecke in Bloecken), u8 rot (0..3), u8 fundament (0/1), u8 markers (0/1), u8 0
//   CH_BUILD_PUT   Client -> Server  36 + len Byte: u32 ver, u64 id, u32 sx, u32 sy, u32 sz, u32 total (Blobgroesse), u32 offset,
//                                    u32 len (1..32768), len Byte Blob ab offset. Stuecke in Reihenfolge, offset = bisher Empfangenes.
//   CH_BUILD_ORDER Client -> Server  28 Byte: u32 ver, Eintrag (24)
//   CH_BUILD_REQ   Client -> Server   4 Byte: u32 ver  (Antwort: CH_BUILD_LIST mit allen Bauten)
//   CH_BUILD_LIST  Server -> Client   8 + 24 * n Byte: u32 ver, u32 n (<= 512), n Eintraege
//   CH_BUILD_GET   Client -> Server  12 Byte: u32 ver, u64 id  (Antwort: CH_BUILD_DATA, Stuecke wie bei PUT)
//   CH_BUILD_DATA  Server -> Client  36 + len Byte: Aufbau wie CH_BUILD_PUT
// Grenzen: Maximalgroesse sx, sy <= 256, sz <= 512, sx*sy*sz <= 2 000 000; Blob <= 4 MiB; Server: <= 512 Bauten, <= 256 Strukturen,
// <= 64 MiB Strukturdaten im Speicher, ein Auftrag je Platz hoechstens alle 400 ms. Koordinaten |x|,|y| < 2^26, z in [-512, 2048].
// Threads: Handler und Takte laufen im Spieltakt (Client) bzw. im Welt-Takt des Servers (Cw::Netz::Pump); kein eigener Thread.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "LabNet.h"
#include "LabBridge.h"
#include "Cw.h"
#include <map>
#include <set>
#include <vector>
#include <cstring>
#include <cstdio>
#include <iostream>
#include <fstream>
#include <algorithm>

namespace LabNet {
	static const uint32_t kVer = 1;
	static const uint32_t kChunk = 32768;
	static const uint32_t kMaxBlob = 4u << 20;
	static const size_t kMaxVoxels = 2000000;
	static const uint32_t kMaxXY = 256, kMaxZ = 512;
	static const uint32_t kMaxBuilds = 512;
	static const uint32_t kMaxListEntries = 512;
	static const size_t kMaxStoreBytes = 64u << 20;
	static const size_t kMaxStoreCount = 256;
	static const uint32_t kFileMagic = 0x31424E41u;               // "ANB1"
	static volatile LONG c_put = 0, c_orders = 0, c_rej = 0, c_stamped = 0, c_get = 0, c_listed = 0, c_dl = 0;

	static bool On() { return Cw::Schalter::Get("netz_lab_bauten", true); }
	static bool SaneCoord(int v) { return v > -(1 << 26) && v < (1 << 26); }
	static bool DimsOk(uint32_t sx, uint32_t sy, uint32_t sz) {
		return sx >= 1 && sy >= 1 && sz >= 1 && sx <= kMaxXY && sy <= kMaxXY && sz <= kMaxZ && (size_t)sx * sy * sz <= kMaxVoxels;
	}
	static std::string KeyOf(uint64_t id) { char b[40]; snprintf(b, sizeof(b), "~net_%016llX", (unsigned long long)id); return b; }

	// ---- Strukturdaten ---------------------------------------------------------------------------------------------
	static uint64_t HashBlob(uint32_t sx, uint32_t sy, uint32_t sz, const uint8_t* d, size_t n) {
		uint64_t h = 1469598103934665603ull;
		const uint32_t dims[3] = { sx, sy, sz };
		const uint8_t* p = (const uint8_t*)dims;
		for (size_t i = 0; i < sizeof(dims); i++) { h ^= p[i]; h *= 1099511628211ull; }
		for (size_t i = 0; i < n; i++) { h ^= d[i]; h *= 1099511628211ull; }
		return h;
	}
	static void Encode(const Lab::Structure& s, std::vector<uint8_t>& out) {
		out.clear();
		const size_t n = (size_t)s.sx * s.sy * s.sz;
		size_t i = 0;
		while (i < n) {
			const uint8_t* c = &s.rgb[i * 3]; size_t run = 1;
			while (i + run < n && run < 255 && memcmp(&s.rgb[(i + run) * 3], c, 3) == 0) run++;
			out.push_back((uint8_t)run); out.push_back(c[0]); out.push_back(c[1]); out.push_back(c[2]);
			i += run;
		}
	}
	// Pruefen ohne Speicher: jeder Lauf >= 1, Summe genau sx*sy*sz
	static bool RleValid(const std::vector<uint8_t>& in, size_t voxels) {
		if (in.empty() || (in.size() & 3)) return false;
		size_t sum = 0;
		for (size_t k = 0; k < in.size(); k += 4) { if (in[k] == 0) return false; sum += in[k]; if (sum > voxels) return false; }
		return sum == voxels;
	}
	static bool Decode(const std::vector<uint8_t>& in, uint32_t sx, uint32_t sy, uint32_t sz, Lab::Structure& s) {
		if (!DimsOk(sx, sy, sz) || !RleValid(in, (size_t)sx * sy * sz)) return false;
		s.Create((int)sx, (int)sy, (int)sz);
		size_t pos = 0;
		for (size_t k = 0; k < in.size(); k += 4) {
			const size_t run = in[k];
			for (size_t r = 0; r < run; r++) memcpy(&s.rgb[(pos + r) * 3], &in[k + 1], 3);
			pos += run;
		}
		return true;
	}

	// ---- Paketbau ---------------------------------------------------------------------------------------------------
	struct Entry { uint64_t id = 0; int32_t x = 0, y = 0, z = 0; uint8_t rot = 0, fund = 0, markers = 0; bool applied = false; };
	static bool EntryOk(const Entry& e) {
		return e.id != 0 && SaneCoord(e.x) && SaneCoord(e.y) && e.z >= -512 && e.z <= 2048 && e.rot <= 3 && e.fund <= 1 && e.markers <= 1;
	}
	static void PutEntry(std::string& m, const Entry& e) {
		m.append((const char*)&e.id, 8); m.append((const char*)&e.x, 4); m.append((const char*)&e.y, 4); m.append((const char*)&e.z, 4);
		const uint8_t t[4] = { e.rot, e.fund, e.markers, 0 }; m.append((const char*)t, 4);
	}
	static void GetEntry(const uint8_t* p, Entry& e) {
		memcpy(&e.id, p, 8); memcpy(&e.x, p + 8, 4); memcpy(&e.y, p + 12, 4); memcpy(&e.z, p + 16, 4);
		e.rot = p[20]; e.fund = p[21]; e.markers = p[22]; e.applied = false;
	}
	static void PutChunkHeader(std::string& m, uint64_t id, uint32_t sx, uint32_t sy, uint32_t sz, uint32_t total, uint32_t off, uint32_t len) {
		m.append((const char*)&kVer, 4); m.append((const char*)&id, 8);
		m.append((const char*)&sx, 4); m.append((const char*)&sy, 4); m.append((const char*)&sz, 4);
		m.append((const char*)&total, 4); m.append((const char*)&off, 4); m.append((const char*)&len, 4);
	}
	struct Chunk { uint32_t ver, sx, sy, sz, total, off, len; uint64_t id; };
	// Kopf pruefen: false = Paket verwerfen
	static bool ParseChunk(const uint8_t* d, uint32_t n, Chunk& c) {
		if (n < 36) return false;
		memcpy(&c.ver, d, 4); memcpy(&c.id, d + 4, 8); memcpy(&c.sx, d + 12, 4); memcpy(&c.sy, d + 16, 4); memcpy(&c.sz, d + 20, 4);
		memcpy(&c.total, d + 24, 4); memcpy(&c.off, d + 28, 4); memcpy(&c.len, d + 32, 4);
		return c.ver == kVer && c.id != 0 && DimsOk(c.sx, c.sy, c.sz) && c.total >= 4 && c.total <= kMaxBlob && (c.total & 3) == 0
		    && c.len >= 1 && c.len <= kChunk && c.len == n - 36 && (uint64_t)c.off + c.len <= c.total;
	}
	struct Asm { uint64_t id = 0; uint32_t sx = 0, sy = 0, sz = 0, total = 0; std::vector<uint8_t> buf; };
	// Stueck anhaengen: false = Reihenfolge/Kopf passt nicht (Zusammenbau verwerfen). done = Blob vollstaendig.
	static bool AppendChunk(Asm& a, const Chunk& c, const uint8_t* data, bool* done) {
		*done = false;
		if (c.off == 0) { a = Asm(); a.id = c.id; a.sx = c.sx; a.sy = c.sy; a.sz = c.sz; a.total = c.total; }
		if (a.id != c.id || a.sx != c.sx || a.sy != c.sy || a.sz != c.sz || a.total != c.total || a.buf.size() != c.off) return false;
		a.buf.insert(a.buf.end(), data, data + c.len);
		*done = a.buf.size() == a.total;
		return true;
	}

	// =====================================================================================================================
	// Server
	// =====================================================================================================================
	struct Blob { uint32_t sx = 0, sy = 0, sz = 0; std::vector<uint8_t> rle; };
	struct ZState { int zx = 0, zy = 0; void* zone = nullptr; DWORD since = 0; bool done = false; };
	struct Build { Entry e; std::vector<ZState> zs; };
	static std::map<uint64_t, Blob> g_blobs; static size_t g_blobBytes = 0;
	static std::map<int, Asm> g_asm;                                       // Zusammenbau je Platz
	static std::map<int, DWORD> g_lastOrder;
	static std::vector<Build> g_builds;
	static uint32_t g_loadedSeed = 0;

	static std::string BlobPath(uint64_t id) { char b[64]; snprintf(b, sizeof(b), "%016llX.nb", (unsigned long long)id); return Cw::DatenOrdner() + "Netz\\" + b; }
	static std::string BuildFile(uint32_t seed) { char b[64]; snprintf(b, sizeof(b), "AdventureMod_netbauten_%08X.txt", seed); return b; }
	static bool SaveBlob(uint64_t id, const Blob& b) {
		Lab::EnsureDir(Cw::DatenOrdner() + "Netz");
		std::ofstream f(BlobPath(id), std::ios::binary | std::ios::trunc); if (!f) return false;
		const uint32_t len = (uint32_t)b.rle.size();
		f.write((const char*)&kFileMagic, 4); f.write((const char*)&b.sx, 4); f.write((const char*)&b.sy, 4); f.write((const char*)&b.sz, 4); f.write((const char*)&len, 4);
		f.write((const char*)b.rle.data(), (std::streamsize)len);
		return (bool)f;
	}
	static bool LoadBlobFile(uint64_t id, Blob& out) {
		std::ifstream f(BlobPath(id), std::ios::binary); if (!f) return false;
		uint32_t m = 0, len = 0;
		f.read((char*)&m, 4); f.read((char*)&out.sx, 4); f.read((char*)&out.sy, 4); f.read((char*)&out.sz, 4); f.read((char*)&len, 4);
		if (!f || m != kFileMagic || !DimsOk(out.sx, out.sy, out.sz) || len < 4 || len > kMaxBlob || (len & 3)) return false;
		out.rle.resize(len); f.read((char*)out.rle.data(), (std::streamsize)len);
		return (bool)f && HashBlob(out.sx, out.sy, out.sz, out.rle.data(), out.rle.size()) == id && RleValid(out.rle, (size_t)out.sx * out.sy * out.sz);
	}
	static Blob* GetBlob(uint64_t id) {
		auto it = g_blobs.find(id); if (it != g_blobs.end()) return &it->second;
		Blob b; if (!LoadBlobFile(id, b)) return nullptr;
		if (g_blobBytes + b.rle.size() > kMaxStoreBytes || g_blobs.size() >= kMaxStoreCount) return nullptr;
		g_blobBytes += b.rle.size();
		return &(g_blobs[id] = std::move(b));
	}
	static void MakeZones(Build& b, const Blob& bl) {
		const int w = (b.e.rot & 1) ? (int)bl.sy : (int)bl.sx, d = (b.e.rot & 1) ? (int)bl.sx : (int)bl.sy;
		const int x0 = b.e.x >> 8, x1 = (b.e.x + w - 1) >> 8, y0 = b.e.y >> 8, y1 = (b.e.y + d - 1) >> 8;       // >> 8 = Division durch 256, abgerundet
		b.zs.clear();
		for (int zx = x0; zx <= x1; zx++) for (int zy = y0; zy <= y1; zy++) { ZState z; z.zx = zx; z.zy = zy; b.zs.push_back(z); }
	}
	static void LoadBuilds(uint32_t seed) {
		g_builds.clear();
		std::istringstream f(Cw::Ablage::Txt(BuildFile(seed))); std::string line; int bad = 0;
		while (std::getline(f, line)) {
			if (line.empty() || line[0] == '#') continue;
			unsigned long long id = 0; int x, y, z, rot, fund, mk;
			if (sscanf_s(line.c_str(), "%llx %d %d %d %d %d %d", &id, &x, &y, &z, &rot, &fund, &mk) != 7) continue;
			Build b; b.e.id = id; b.e.x = x; b.e.y = y; b.e.z = z; b.e.rot = (uint8_t)rot; b.e.fund = (uint8_t)fund; b.e.markers = (uint8_t)mk;
			Blob* bl = EntryOk(b.e) ? GetBlob(id) : nullptr;
			if (!bl) { bad++; continue; }
			if (g_builds.size() >= kMaxBuilds) break;
			MakeZones(b, *bl); g_builds.push_back(b);
		}
		std::cout << "[LabNet] Welt " << std::hex << seed << std::dec << ": " << g_builds.size() << " Bauten geladen" << (bad ? ", " : "") << (bad ? std::to_string(bad) : std::string())
		          << (bad ? " ohne gueltige Strukturdatei uebersprungen." : ".") << std::endl;
	}
	static bool ServerReady() {
		void* world = Cw::Takt::ServerWelt(); if (!world) return false;
		const uint32_t seed = Cw::Spiel::ErzeugungsSamen(world); if (!seed) return false;      // Erzeugungssamen 0 (1 : 32768): Datei je Welt nicht moeglich
		if (seed != g_loadedSeed) { g_loadedSeed = seed; LoadBuilds(seed); }
		return true;
	}
	static void Reject(int peer, const char* why) {
		InterlockedIncrement(&c_rej);
		std::cout << "[LabNet] Platz " << peer << ": Bauauftrag abgelehnt (" << why << ")." << std::endl;
		Cw::Netz::SendToClient(peer, Cw::Netz::CH_TEXT, std::string("Bauauftrag abgelehnt: ") + why);
	}
	static void OnPut(int peer, const uint8_t* d, uint32_t n) {
		if (!On()) return;
		Chunk c;
		if (!ParseChunk(d, n, c)) { g_asm.erase(peer); return; }
		if (g_blobs.count(c.id)) return;                                      // schon da: Stuecke verwerfen
		if (g_asm.size() >= 64 && !g_asm.count(peer)) g_asm.clear();
		bool done = false;
		if (!AppendChunk(g_asm[peer], c, d + 36, &done)) { g_asm.erase(peer); return; }
		if (!done) return;
		Asm a = std::move(g_asm[peer]); g_asm.erase(peer);
		if (HashBlob(a.sx, a.sy, a.sz, a.buf.data(), a.buf.size()) != a.id) { Reject(peer, "Pruefsumme der Struktur stimmt nicht"); return; }
		if (!RleValid(a.buf, (size_t)a.sx * a.sy * a.sz)) { Reject(peer, "Strukturdaten ungueltig"); return; }
		if (g_blobBytes + a.buf.size() > kMaxStoreBytes || g_blobs.size() >= kMaxStoreCount) { Reject(peer, "Speicher fuer Strukturen im Server voll"); return; }
		Blob b; b.sx = a.sx; b.sy = a.sy; b.sz = a.sz; b.rle = std::move(a.buf);
		if (!SaveBlob(a.id, b)) std::cout << "[LabNet] Struktur " << KeyOf(a.id) << " konnte nicht gespeichert werden (nur bis zum Neustart des Servers)." << std::endl;
		g_blobBytes += b.rle.size();
		std::cout << "[LabNet] Struktur " << a.sx << "x" << a.sy << "x" << a.sz << " von Platz " << peer << " empfangen (" << b.rle.size() << " Byte)." << std::endl;
		g_blobs[a.id] = std::move(b);
		InterlockedIncrement(&c_put);
	}
	static void SendList(int peer, const Build* one) {                        // peer < 0 = alle; one = nur dieser Bau, sonst alle Bauten
		std::string m; uint32_t cnt = one ? 1u : (uint32_t)(std::min)(g_builds.size(), (size_t)kMaxListEntries);
		m.append((const char*)&kVer, 4); m.append((const char*)&cnt, 4);
		if (one) PutEntry(m, one->e); else for (uint32_t i = 0; i < cnt; i++) PutEntry(m, g_builds[i].e);
		if (peer < 0) Cw::Netz::Broadcast(Cw::Netz::CH_BUILD_LIST, m); else Cw::Netz::SendToClient(peer, Cw::Netz::CH_BUILD_LIST, m);
	}
	static void OnOrder(int peer, const uint8_t* d, uint32_t n) {
		if (!On() || n != 28) return;
		uint32_t ver; memcpy(&ver, d, 4); if (ver != kVer) return;
		Entry e; GetEntry(d + 4, e);
		const DWORD now = GetTickCount();
		{ DWORD& l = g_lastOrder[peer]; if (l && now - l < 400) { Reject(peer, "zu schnell hintereinander"); return; } l = now; }
		if (!ServerReady()) { Reject(peer, "Welt des Servers noch nicht bereit"); return; }
		if (!EntryOk(e)) { Reject(peer, "Ort oder Drehung ungueltig"); return; }
		Blob* bl = GetBlob(e.id);
		if (!bl) { Reject(peer, "Struktur dem Server unbekannt (Hochladen fehlt)"); return; }
		for (const Build& q : g_builds) if (q.e.id == e.id && q.e.x == e.x && q.e.y == e.y && q.e.z == e.z && q.e.rot == e.rot) { SendList(peer, &q); return; }   // doppelt
		if (g_builds.size() >= kMaxBuilds) { Reject(peer, "zu viele Bauten in dieser Welt"); return; }
		Build b; b.e = e; MakeZones(b, *bl); g_builds.push_back(b);
		{
			char line[120]; snprintf(line, sizeof(line), "%016llX %d %d %d %d %d %d", (unsigned long long)e.id, (int)e.x, (int)e.y, (int)e.z, (int)e.rot, (int)e.fund, (int)e.markers);
			Cw::Ablage::Writer f(BuildFile(g_loadedSeed), true); f << line << "\n";
		}
		InterlockedIncrement(&c_orders);
		std::cout << "[LabNet] Bau von Platz " << peer << ": " << bl->sx << "x" << bl->sy << "x" << bl->sz << " bei (" << e.x << "," << e.y << "," << e.z << "), Drehung "
		          << (int)e.rot << " -- " << g_builds.size() << " Bauten in dieser Welt." << std::endl;
		SendList(-1, &g_builds.back());                                       // an ALLE (auch den Auftraggeber); der Server stempelt im Takt
	}
	static void OnReq(int peer, const uint8_t* d, uint32_t n) {
		uint32_t ver = 0; if (n == 4) memcpy(&ver, d, 4);
		if (n != 4 || ver != kVer || !On() || !ServerReady()) return;
		SendList(peer, nullptr);
	}
	static void OnGet(int peer, const uint8_t* d, uint32_t n) {
		if (!On() || n != 12) return;
		uint32_t ver; uint64_t id; memcpy(&ver, d, 4); memcpy(&id, d + 4, 8);
		if (ver != kVer) return;
		Blob* b = GetBlob(id); if (!b) return;
		const uint32_t total = (uint32_t)b->rle.size();
		for (uint32_t off = 0; off < total; off += kChunk) {
			const uint32_t len = (std::min)(kChunk, total - off);
			std::string m; m.reserve(36 + len);
			PutChunkHeader(m, id, b->sx, b->sy, b->sz, total, off, len);
			m.append((const char*)b->rle.data() + off, len);
			Cw::Netz::SendToClient(peer, Cw::Netz::CH_BUILD_DATA, m);
		}
		InterlockedIncrement(&c_get);
	}
	// Welt-Takt: Bauten in die Zonen des Servers stempeln. Eine Zone gilt erst als bereit, wenn sie 3 s lang unter demselben Zeiger
	// zu finden war (Zonenerzeugung laeuft noch? -- der Server hat keinen "Zone fertig"-Ereignis wie OnZoneGenerated im Client);
	// wird sie entladen und neu geladen (neuer Zeiger), wird neu gestempelt. Hoechstens 2 Stempel je Durchgang, ein Durchgang je Sekunde.
	static void ServerTick(void* world, int) {
		static DWORD last = 0; const DWORD now = GetTickCount();
		if (now - last < 1000 || !world || !On()) return;
		last = now;
		if (!ServerReady()) return;
		int stamped = 0;
		for (Build& b : g_builds) for (ZState& z : b.zs) {
			void* zone = LabBridge::ZoneAtWorld(world, z.zx, z.zy);
			if (!zone) { z.zone = nullptr; z.done = false; continue; }
			if (zone != z.zone) { z.zone = zone; z.since = now; z.done = false; }
			if (z.done || now - z.since < 3000 || stamped >= 2) continue;
			z.done = true; stamped++;
			Blob* bl = GetBlob(b.e.id); Lab::Structure s;
			if (!bl || !Decode(bl->rle, bl->sx, bl->sy, bl->sz, s)) continue;
			const int ok = LabBridge::StampIntoZone(s, b.e.x, b.e.y, b.e.z, b.e.rot, b.e.fund, zone);
			if (ok > 0) InterlockedIncrement(&c_stamped);
			static int logged = 0;
			if (logged++ < 40) std::cout << "[LabNet] Bau bei (" << b.e.x << "," << b.e.y << "," << b.e.z << ") in Zone (" << z.zx << "," << z.zy << ") gestempelt: " << (ok > 0 ? "ja" : "NEIN") << "." << std::endl;
		}
	}

	// =====================================================================================================================
	// Client (nur Spielthread)
	// =====================================================================================================================
	static std::vector<Entry> g_list;
	static std::set<uint64_t> g_srvHas;                                        // Kennungen, die der Server sicher hat (er hat sie gemeldet)
	static std::map<uint64_t, int> g_fail;
	static uint64_t g_getId = 0; static DWORD g_getAt = 0; static Asm g_dl;
	static bool g_wasLinked = false, g_gotList = false, g_warned = false; static DWORD g_linkedAt = 0, g_lastReq = 0;

	static void ApplyKnown() {
		for (Entry& e : g_list) {
			if (e.applied) continue;
			const std::string key = KeyOf(e.id);
			if (!LabBridge::NetStructureKnown(key)) continue;
			LabBridge::Placement p; p.name = key; p.x = e.x; p.y = e.y; p.z = e.z; p.rot = e.rot; p.typ = 0; p.fundament = e.fund; p.markers = e.markers;
			LabBridge::AddNetPlacement(p);
			e.applied = true;
		}
	}
	static void OnList(int, const uint8_t* d, uint32_t n) {
		uint32_t ver = 0, cnt = 0; if (n >= 8) { memcpy(&ver, d, 4); memcpy(&cnt, d + 4, 4); }
		if (n < 8 || ver != kVer || cnt > kMaxListEntries || n != 8 + 24 * cnt) return;
		g_gotList = true;
		for (uint32_t i = 0; i < cnt; i++) {
			Entry e; GetEntry(d + 8 + 24 * i, e);
			if (!EntryOk(e)) continue;
			g_srvHas.insert(e.id);
			bool dup = false; for (const Entry& q : g_list) if (q.id == e.id && q.x == e.x && q.y == e.y && q.z == e.z && q.rot == e.rot) { dup = true; break; }
			if (!dup && g_list.size() < kMaxBuilds) { g_list.push_back(e); InterlockedIncrement(&c_listed); }
		}
		ApplyKnown();
	}
	static void OnData(int, const uint8_t* d, uint32_t n) {
		Chunk c;
		if (!ParseChunk(d, n, c) || !g_getId || c.id != g_getId) return;
		bool done = false;
		if (!AppendChunk(g_dl, c, d + 36, &done)) return;                     // Reihenfolge gestoert: Zeitablauf holt neu
		if (!done) return;
		const uint64_t id = g_getId; g_getId = 0;
		Lab::Structure s;
		if (HashBlob(g_dl.sx, g_dl.sy, g_dl.sz, g_dl.buf.data(), g_dl.buf.size()) != id || !Decode(g_dl.buf, g_dl.sx, g_dl.sy, g_dl.sz, s)) { g_fail[id]++; std::cout << "[LabNet] Strukturdaten " << KeyOf(id) << " fehlerhaft." << std::endl; return; }
		s.name = KeyOf(id); s.typ = 0;
		if (!LabBridge::AddNetStructure(s.name, s)) { g_fail[id] = 99; std::cout << "[LabNet] Struktur " << s.name << ": Speicher fuer Server-Strukturen voll." << std::endl; return; }
		InterlockedIncrement(&c_dl);
		ApplyKnown();
	}
	void ClientTick(cube::GameController* gc) {
		if (Cw::IstServer() || !gc) return;
		const bool linked = Cw::Netz::ClientLinked() && On();
		const DWORD now = GetTickCount();
		if (!linked) {
			if (g_wasLinked) {                                                  // getrennt: Bauten dieses Servers vergessen (Bloecke bleiben bis zum Neuladen der Zone)
				g_list.clear(); g_srvHas.clear(); g_fail.clear(); g_getId = 0; g_gotList = false; g_warned = false;
				LabBridge::ClearNetPlacements();
			}
			g_wasLinked = false; return;
		}
		if (!g_wasLinked) { g_wasLinked = true; g_linkedAt = now; g_lastReq = 0; }
		if (!g_gotList && now - g_lastReq > 5000) { g_lastReq = now; const uint32_t v = kVer; Cw::Netz::SendToServer(Cw::Netz::CH_BUILD_REQ, &v, 4); }
		if (!g_gotList && !g_warned && now - g_linkedAt > 15000) { g_warned = true; std::cout << "[LabNet] Der Server antwortet nicht auf die Bauliste (Schalter netz_lab_bauten im Server aus?)." << std::endl; }
		if (g_getId && now - g_getAt > 15000) { g_fail[g_getId]++; g_getId = 0; }   // Antwort blieb aus
		if (!g_getId) {                                                         // genau eine Anforderung zugleich (Warteschlangen des Kanals sind begrenzt)
			for (const Entry& e : g_list) {
				if (e.applied || g_fail[e.id] >= 3 || LabBridge::NetStructureKnown(KeyOf(e.id))) continue;
				g_getId = e.id; g_getAt = now; g_dl = Asm();
				uint8_t b[12]; memcpy(b, &kVer, 4); memcpy(b + 4, &e.id, 8);
				Cw::Netz::SendToServer(Cw::Netz::CH_BUILD_GET, b, 12);
				break;
			}
		}
	}
	bool TryOrder(const Lab::Structure& s, int x, int y, int z, int rot, int typ, int fundament, bool markers, std::string& report) {
		if (Cw::IstServer() || !Cw::Netz::ClientLinked() || !On()) return false;
		if (typ != 0) { std::cout << "[LabNet] typ " << typ << ": im Mehrspieler setzt der Server nur typ 0 (Markerlogik aus)." << std::endl; return false; }
		if (!g_gotList) { std::cout << "[LabNet] Der Server hat noch nicht geantwortet (Bauliste fehlt) -- Auftrag nicht geschickt." << std::endl; return false; }
		if (!s.Valid() || !DimsOk((uint32_t)s.sx, (uint32_t)s.sy, (uint32_t)s.sz)) { std::cout << "[LabNet] Struktur " << s.sx << "x" << s.sy << "x" << s.sz << " ist fuer den Server zu gross (hoechstens 256 x 256 x 512, 2 Mio. Voxel)." << std::endl; return false; }
		Entry e; e.x = x; e.y = y; e.z = z; e.rot = (uint8_t)(rot & 3); e.fund = fundament ? 1 : 0; e.markers = markers ? 1 : 0;
		std::vector<uint8_t> rle; Encode(s, rle);
		if (rle.size() > kMaxBlob) { std::cout << "[LabNet] Struktur zu unruhig kodiert (" << rle.size() << " Byte, hoechstens " << kMaxBlob << ")." << std::endl; return false; }
		e.id = HashBlob((uint32_t)s.sx, (uint32_t)s.sy, (uint32_t)s.sz, rle.data(), rle.size());
		if (!EntryOk(e)) { std::cout << "[LabNet] Ort (" << x << "," << y << "," << z << ") ausserhalb des erlaubten Bereichs." << std::endl; return false; }
		const std::string key = KeyOf(e.id);
		Lab::Structure copy = s; copy.name = key; copy.typ = 0; copy.fundament = e.fund;
		if (!LabBridge::AddNetStructure(key, copy)) { std::cout << "[LabNet] Speicher fuer Server-Strukturen im Client voll." << std::endl; return false; }
		if (!g_srvHas.count(e.id)) {                                            // Strukturdaten hochladen, bis der Server den Bau meldet
			const uint32_t total = (uint32_t)rle.size();
			for (uint32_t off = 0; off < total; off += kChunk) {
				const uint32_t len = (std::min)(kChunk, total - off);
				std::string m; m.reserve(36 + len);
				PutChunkHeader(m, e.id, (uint32_t)s.sx, (uint32_t)s.sy, (uint32_t)s.sz, total, off, len);
				m.append((const char*)rle.data() + off, len);
				Cw::Netz::SendToServer(Cw::Netz::CH_BUILD_PUT, m);
			}
		}
		std::string o; o.append((const char*)&kVer, 4); PutEntry(o, e);
		Cw::Netz::SendToServer(Cw::Netz::CH_BUILD_ORDER, o);
		report = "'" + s.name + "' " + std::to_string(s.sx) + "x" + std::to_string(s.sy) + "x" + std::to_string(s.sz) + " bei (" + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(z) +
		         ") als Auftrag an den Server geschickt (" + std::to_string(rle.size()) + " Byte); er setzt den Bau und meldet ihn allen Spielern.";
		return true;
	}

	void Install() {
		if (Cw::IstServer()) {
			Cw::Netz::On(Cw::Netz::CH_BUILD_PUT, &OnPut); Cw::Netz::On(Cw::Netz::CH_BUILD_ORDER, &OnOrder);
			Cw::Netz::On(Cw::Netz::CH_BUILD_REQ, &OnReq); Cw::Netz::On(Cw::Netz::CH_BUILD_GET, &OnGet);
			Cw::Takt::ImServerTakt(&ServerTick);
		} else {
			Cw::Netz::On(Cw::Netz::CH_BUILD_LIST, &OnList); Cw::Netz::On(Cw::Netz::CH_BUILD_DATA, &OnData);
		}
	}
	std::string Status() {
		char b[300];
		if (Cw::IstServer()) snprintf(b, sizeof(b), "LAB-Bauten im Server: %d Bauten, %d Strukturen (%d Byte), %ld Auftraege, %ld abgelehnt, %ld Stempel, %ld Datenabrufe.",
		                               (int)g_builds.size(), (int)g_blobs.size(), (int)g_blobBytes, c_orders, c_rej, c_stamped, c_get);
		else snprintf(b, sizeof(b), "LAB-Bauten vom Server: %d bekannt, %d gestempelt/vorgemerkt, %ld Strukturen geladen, Liste %s.",
		               (int)g_list.size(), LabBridge::NetPlacementCount(), c_dl, g_gotList ? "da" : "fehlt");
		return b;
	}
}
