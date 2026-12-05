#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Showcase.cpp -- Testwelt 0033 (Beschreibung: Showcase.h)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Showcase.h"
#include "Cw.h"
#include "09_Lab/LabStructure.h"
#include "09_Lab/LabBridge.h"
#include "CityModels.h"
#include "City.h"
#include "Bergdorf.h"
#include "Dungeons.h"
#include "02_Welt/Aether.h"
#include <windows.h>
#include <cstring>
#include <cstdio>
#include <cctype>
#include <vector>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <iostream>

namespace Showcase {
	static const int kFlat = 40;                                   // Grasoberkante
	static const int kSpawnZ = 32800;                              // Weltspawn 8396928 / 256 (x und y)
	static const int kCols = 5;                                    // Plaetze je Reihe

	bool IsShowcase(const void* world) {
		if (!world) return false;
		CW_TRY { return *(const uint32_t*)((const uint8_t*)world + 0x800164) == 33u; } CW_EXCEPT { return false; }
	}

	// ---- Katalog ----------------------------------------------------------------------------------------------------
	enum Kind { K_FILE, K_CITY, K_BERGHAUS, K_DUNGEON, K_VILLAGE, K_PORTAL, K_BRONZE, K_TITAN };
	struct Item { std::string name; int kind; std::string arg; int n; int culture; int zoff; };
	struct Slot { bool big; std::vector<Item> items; };
	static std::vector<Slot>* g_slots = nullptr;
	static Cw::Sperre g_sperre;
	static std::string StadtDir() { return Lab::StructuresDir() + "\\Stadt\\"; }
	static bool FileOk(const std::string& p) { return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
	static const std::vector<Slot>& Slots() {
		Cw::Sperre::Halter halter(g_sperre);
		if (!g_slots) {
			std::vector<Slot>* v = new std::vector<Slot>();
			auto Big = [&](const Item& it) { v->push_back(Slot{ true, { it } }); };
			std::vector<Item> kleine;
			auto Small = [&](const Item& it) { kleine.push_back(it); if (kleine.size() == 4) { v->push_back(Slot{ false, kleine }); kleine.clear(); } };
			auto File = [&](const std::string& name, const std::string& path, int culture, int zoff, bool big) {
				if (!FileOk(path)) return; Item it{ name, K_FILE, path, 0, culture, zoff }; if (big) Big(it); else Small(it);
			};
			Big(Item{ "Bergdorf", K_VILLAGE, "", 0, 0, 0 });
			for (const std::string& d : Dungeons::Names()) Big(Item{ "Dungeon " + d, K_DUNGEON, d, 0, 0, 0 });
			File("Elfen-Mutterbaum", StadtDir() + "elfen-mutterbaum.cub", 1, 0, true);
			File("Zwergenfestung", StadtDir() + "zwergenfestung.cub", 1, 0, true);
			for (int t = 0; t < 3; t++) Big(Item{ std::string("Titanen ") + Aether::ShowcaseTitanName(t), K_TITAN, "", t, 0, 0 });
			for (int i = 1; i <= 4; i++) File("Elfen-Baumhaus " + std::to_string(i), StadtDir() + "elfen-baumhaus-" + std::to_string(i) + ".cub", 1, 0, false);
			for (int i = 1; i <= 4; i++) File("Zwergenhaus " + std::to_string(i), StadtDir() + "zwergenhaus-" + std::to_string(i) + ".cub", 1, 0, false);
			Small(Item{ "Markthuette Elfen", K_CITY, "markt", 0, 1, 0 }); Small(Item{ "Markthuette Zwerge", K_CITY, "markt", 1, 1, 0 });
			Small(Item{ "Alchemie Elfen", K_CITY, "alchemie", 0, 1, 0 }); Small(Item{ "Alchemie Zwerge", K_CITY, "alchemie", 1, 1, 0 });
			File("Tempel Elfen", StadtDir() + "Tempel_Elfen.cub", 1, 0, false);
			File("Tempel Zwerge", StadtDir() + "Tempel_Zwerge.cub", 1, 0, false);
			File("Landeplatz", Lab::StructuresDir() + "\\landingplace.cub", 1, 0, false);
			Small(Item{ "Aether-Portal", K_PORTAL, "", 0, 0, 0 });
			File("Werkstatt Schmiede", StadtDir() + "Werkstatt_Schmiede.cub", 0, -6, false);
			File("Werkstatt Weberei", StadtDir() + "Werkstatt_Weberei.cub", 0, -6, false);
			File("Werkstatt Zimmerei", StadtDir() + "Werkstatt_Zimmerei.cub", 0, -6, false);
			Small(Item{ "Bronze-Dungeon", K_BRONZE, "", 0, 0, 0 });
			for (int i = 0; i < Bergdorf::ModelCount(); i++) { Lab::Structure s; std::string n = Bergdorf::ModelAt(i, s); Small(Item{ "Bergdorf " + n, K_BERGHAUS, "", i, 1, 0 }); }
			static const char* tk[7] = { "Standard", "Dschungel", "Herbst", "Schnee", "Wueste", "Pastell", nullptr };
			for (int i = 0; tk[i]; i++) File(std::string("Kleiner Tempel ") + tk[i], Lab::StructuresDir() + "\\Tempel_" + tk[i] + ".cub", 0, 0, false);
			File("Holztempel klein", Lab::StructuresDir() + "\\Holz_Tempel_Klein.cub", 0, 0, false);
			for (int i = 1; i <= 3; i++) File("Statue Elfen " + std::to_string(i), StadtDir() + "Statue_Elfen_" + std::to_string(i) + ".cub", 1, 0, false);
			for (int i = 1; i <= 3; i++) File("Statue Zwerge " + std::to_string(i), StadtDir() + "Statue_Zwerge_" + std::to_string(i) + ".cub", 1, 0, false);
			static const char* kk[4] = { "Kastanie_1_Bluete", "Kastanie_2_Sommer", "Kastanie_3_Herbst", "Kastanie_4_Edelkastanie" };
			for (int i = 0; i < 4; i++) File(std::string("Kastanie ") + std::to_string(i + 1), StadtDir() + kk[i] + ".cub", 0, 0, false);
			if (!kleine.empty()) v->push_back(Slot{ false, kleine });
			g_slots = v;
			int n = 0; for (const Slot& s : *v) n += (int)s.items.size();
			std::cout << "[Testwelt] Katalog: " << n << " Bauwerke auf " << v->size() << " Plaetzen." << std::endl;
		}
		return *g_slots;
	}
	static bool SlotOf(int zx, int zy, int* k) {
		const int col = zx - (kSpawnZ - 2), row = zy - (kSpawnZ + 1);
		if (col < 0 || col >= kCols || row < 0) return false;
		*k = row * kCols + col; return true;
	}

	// ---- Blockwerte (Cw::Welt) ----
	using Cw::Welt::BlockFarbe;
	static bool FlatSurf(void*, int, int, int* z, uint8_t* t) { *z = kFlat; *t = 4; return true; }

	// ---- Schrift 5 x 7 fuer die Namensschilder ---------------------------------------------------------------------
	static const char* Glyph(char c) {
		switch (c) {
			case 'A': return " ### #   ##   #######   ##   ##   #";
			case 'B': return "#### #   ##   ##### #   ##   ##### ";
			case 'C': return " ### #   ##    #    #    #   # ### ";
			case 'D': return "#### #   ##   ##   ##   ##   ##### ";
			case 'E': return "######    #    #### #    #    #####";
			case 'F': return "######    #    #### #    #    #    ";
			case 'G': return " ### #   ##    # ####   ##   # ####";
			case 'H': return "#   ##   ##   #######   ##   ##   #";
			case 'I': return " ###   #    #    #    #    #   ### ";
			case 'J': return "  ###   #    #    #    # #  #  ##  ";
			case 'K': return "#   ##  # # #  ##   # #  #  # #   #";
			case 'L': return "#    #    #    #    #    #    #####";
			case 'M': return "#   ### ### # ##   ##   ##   ##   #";
			case 'N': return "#   ###  ## # ##  ###   ##   ##   #";
			case 'O': return " ### #   ##   ##   ##   ##   # ### ";
			case 'P': return "#### #   ##   ##### #    #    #    ";
			case 'Q': return " ### #   ##   ##   ## # ##  #  ## #";
			case 'R': return "#### #   ##   ##### # #  #  # #   #";
			case 'S': return " #####    #     ###     #    ##### ";
			case 'T': return "#####  #    #    #    #    #    #  ";
			case 'U': return "#   ##   ##   ##   ##   ##   # ### ";
			case 'V': return "#   ##   ##   ##   ##   # # #   #  ";
			case 'W': return "#   ##   ##   ## # ## # ### ###   #";
			case 'X': return "#   ##   # # #   #   # # #   ##   #";
			case 'Y': return "#   ##   # # #   #    #    #    #  ";
			case 'Z': return "#####    #   #   #   #   #    #####";
			case '0': return " ### #   ##  ### # ###  ##   # ### ";
			case '1': return "  #   ##    #    #    #    #   ### ";
			case '2': return " ### #   #    #   #   #   #   #####";
			case '3': return "####     #    # ###     #    ##### ";
			case '4': return "   #   ##  # # #  # #####   #    # ";
			case '5': return "######    ####     #    ##   # ### ";
			case '6': return " ### #    #    #### #   ##   # ### ";
			case '7': return "#####    #   #   #   #    #    #   ";
			case '8': return " ### #   ##   # ### #   ##   # ### ";
			case '9': return " ### #   ##   # ####    #    # ### ";
			case '-': return "               #####               ";
			case '.': return "                                #  ";
			case ':': return "       #                   #       ";
			case '(': return "   #   #   #    #    #     #     # ";
			case ')': return " #     #     #    #    #   #   #   ";
			case '/': return "    #    #   #   #   #   #    #    ";
			default: return "                                   ";
		}
	}
	static std::string Upper(const std::string& s) {
		std::string o;
		for (char c : s) {
			unsigned char u = (unsigned char)c;
			if (u == 0xE4 || u == 0xC4) o += "AE"; else if (u == 0xF6 || u == 0xD6) o += "OE"; else if (u == 0xFC || u == 0xDC) o += "UE"; else if (u == 0xDF) o += "SS";
			else o += (char)toupper(u);
		}
		return o;
	}
	// Tafel: Zeilen zu hoechstens maxC Zeichen (Umbruch an Leerzeichen), 6 Bloecke je Zeichen, 9 je Zeile, Tiefe 2;
	// Vorderseite y = 0 zeigt nach -y (zum Betrachter, der von Sueden kommt).
	static std::vector<std::string> Wrap(const std::string& t, size_t maxC) {
		std::vector<std::string> out; std::string cur, w;
		auto flush = [&]() { if (!cur.empty()) { out.push_back(cur); cur.clear(); } };
		for (size_t i = 0; i <= t.size(); i++) {
			if (i == t.size() || t[i] == ' ') {
				while (w.size() > maxC) { flush(); out.push_back(w.substr(0, maxC)); w = w.substr(maxC); }
				if (!w.empty()) { if (!cur.empty() && cur.size() + 1 + w.size() > maxC) flush(); if (!cur.empty()) cur += ' '; cur += w; }
				w.clear();
			} else w += t[i];
		}
		flush(); if (out.empty()) out.push_back(" ");
		return out;
	}
	static void MakePlaque(const std::string& text, size_t maxC, Lab::Structure& s) {
		std::vector<std::string> L = Wrap(Upper(text), maxC);
		if (L.size() > 3) L.resize(3);
		size_t mx = 1; for (const std::string& l : L) mx = std::max(mx, l.size());
		const int W = (int)mx * 6 + 5, H = 4 + 9 * (int)L.size();
		s.Create(W, 2, H);
		for (int z = 0; z < H; z++) for (int x = 0; x < W; x++) {
			const bool frame = x == 0 || x == W - 1 || z == 0 || z == H - 1 || z == 1;
			for (int y = 0; y < 2; y++) {
				if (frame) s.Set(x, y, z, 92, 62, 40);
				else s.Set(x, y, z, y == 0 ? 214 : 160, y == 0 ? 208 : 154, y == 0 ? 194 : 144);
			}
		}
		for (size_t li = 0; li < L.size(); li++) {
			const std::string& t = L[li];
			const int xoff = 3 + (int)(mx - t.size()) * 3;                  // mittig
			const int ztop = H - 3 - (int)li * 9;                            // oberste Pixelreihe der Zeile
			for (size_t i = 0; i < t.size(); i++) {
				const char* g = Glyph(t[i]);
				for (int row = 0; row < 7; row++) for (int col = 0; col < 5; col++)
					if (g[row * 5 + col] == '#') s.Set(xoff + (int)i * 6 + col, 0, ztop - row, 40, 34, 30);
			}
		}
	}
	static void PlacePlaque(void* zone, const std::string& text, int cx, int y, bool big) {
		Lab::Structure s; MakePlaque(text, big ? 30 : 16, s);
		const int x0 = cx - s.sx / 2;
		LabBridge::StampInPlace(s, x0, y, kFlat + 1, 0, 1, 0, zone);
		City::PushObject(zone, 0x32, (float)x0 - 1.5f, (float)y + 0.5f, kFlat + 1, 0, 1.0f, 1.0f, 4.0f);
		City::PushObject(zone, 0x32, (float)(x0 + s.sx) + 1.5f, (float)y + 0.5f, kFlat + 1, 0, 1.0f, 1.0f, 4.0f);
	}

	// ---- Zone bauen -----------------------------------------------------------------------------------------------
	typedef std::unordered_map<int, std::vector<std::pair<int, uint32_t>>> VoxMap;
	static void WriteFlat(void* zone, int zx, int zy, const VoxMap& ex) {
		uint8_t* F = Cw::Welt::Felder(zone); if (!F) return;
		std::vector<uint32_t> col; col.reserve(512);
		const int base = kFlat - 8;
		for (int ly = 0; ly < 256; ly++) for (int lx = 0; lx < 256; lx++) {
			const int i = lx + ly * 256;
			int maxZ = kFlat;
			auto it = ex.find(i); if (it != ex.end()) for (const auto& v : it->second) maxZ = std::max(maxZ, v.first);
			col.assign((size_t)(maxZ - base + 1), 0u);
			const uint32_t h = (uint32_t)(lx * 73856093) ^ (uint32_t)(ly * 19349663) ^ (uint32_t)(zx * 83492791) ^ (uint32_t)zy;
			const int d = (int)(h % 9u) - 4;
			for (int z = base; z <= kFlat; z++) {
				uint32_t v;
				if (z == kFlat) v = (lx < 3 || ly < 3) ? BlockFarbe(132 + d, 126 + d, 118 + d, 11) : BlockFarbe(96 + d, 156 + d, 70 + d, 4);
				else if (z >= kFlat - 3) v = BlockFarbe(126 + d, 96 + d, 68 + d, 5);
				else v = BlockFarbe(118 + d, 112 + d, 106 + d, 6);
				col[(size_t)(z - base)] = v;
			}
			if (it != ex.end()) for (const auto& v : it->second) { const int k = v.first - base; if (k > 0 && k < (int)col.size()) col[(size_t)k] = v.second; }
			Cw::Welt::SaeuleSetzen(F + (size_t)i * 0x20, col.data(), (int)col.size(), base, kFlat);
		}
	}
	static volatile LONG c_zones = 0, c_items = 0, c_fail = 0;
	static void StampItem(const void* world, void* zone, int zx, int zy, const Item& it, int cx, int cy, bool big) {
		const int X0 = zx * 256, Y0 = zy * 256;
		bool ok = false; int plaqueY = cy - (big ? 120 : 52);
		switch (it.kind) {
			case K_FILE: case K_CITY: case K_BERGHAUS: {
				Lab::Structure s; std::string err;
				if (it.kind == K_FILE) ok = Lab::LoadCub(it.arg, s, err) && s.Valid();
				else if (it.kind == K_BERGHAUS) { Bergdorf::ModelAt(it.n, s); ok = s.Valid(); }
				else { s = it.arg == "markt" ? CityModels::MarketHut(it.n, 0, 0x33u) : CityModels::AlchemyHouse(it.n, 0x33u); ok = s.Valid(); }
				if (!ok) break;
				const int sx = std::min(s.sx, big ? 250 : 120), sy = std::min(s.sy, big ? 240 : 110);
				const int x0 = cx - sx / 2, y0 = cy - sy / 2 + 4;
				ok = LabBridge::StampInPlace(s, x0, y0, kFlat + 1 + it.zoff, 0, 1, it.culture, zone) > 0;
				plaqueY = std::max(Y0 + 3, y0 - 6);
				break;
			}
			case K_DUNGEON: {
				int a, b, c, d;
				ok = Dungeons::PlaceInZone(world, zone, zx, zy, it.arg, 0x33u, &FlatSurf, 16, &a, &b, &c, &d);
				plaqueY = ok ? std::max(Y0 + 3, b - 8) : Y0 + 6;
				break;
			}
			case K_VILLAGE: ok = Bergdorf::StampForced(world, zone, zx, zy); plaqueY = Y0 + 3; break;
			case K_PORTAL: ok = Aether::StampPortal(zone, cx - 4, cy - 2, kFlat + 1, 0x33u, false); plaqueY = cy - 10; break;
			case K_BRONZE: {
				Lab::Structure d, g; Aether::ShowcaseBronze(d, g);
				const int x0 = cx - d.sx / 2, y0 = cy - d.sy / 2 + 4;
				ok = LabBridge::StampInPlace(d, x0, y0, kFlat + 1, 0, 0, 0, zone) > 0;
				LabBridge::StampInPlaceFlags(g, x0, y0, kFlat + 1, 0, 0, 0, zone, 0x0D);
				plaqueY = y0 - 6; break;
			}
			default: break;
		}
		if (ok) InterlockedIncrement(&c_items); else InterlockedIncrement(&c_fail);
		PlacePlaque(zone, ok ? it.name : it.name + " (fehlt)", cx, std::max(Y0 + 3, plaqueY), big);
	}
	static void ZoneImpl(const void* world, void* zone, int zx, int zy) {
		Cw::Welt::ZoneLeeren(zone);
		VoxMap ex;
		int k = -1; const bool inGrid = SlotOf(zx, zy, &k);
		const std::vector<Slot>& slots = Slots();
		const Slot* slot = inGrid && k < (int)slots.size() ? &slots[(size_t)k] : nullptr;
		// Titanen-Bauten werden als Voxel mit dem Boden geschrieben (Licht als Blocktyp 13 direkt in der Saeule)
		if (slot && slot->big && slot->items[0].kind == K_TITAN) {
			std::vector<int> xs, ys, zs; std::vector<uint32_t> vs;
			Aether::ShowcaseTitan(slot->items[0].n, zx * 256 + 128, zy * 256 + 136, kFlat, xs, ys, zs, vs);
			for (size_t i = 0; i < xs.size(); i++) {
				const int lx = xs[i] - zx * 256, ly = ys[i] - zy * 256;
				if (lx < 0 || ly < 0 || lx > 255 || ly > 255) continue;
				ex[lx + ly * 256].push_back(std::make_pair(zs[i], vs[i]));
			}
		}
		WriteFlat(zone, zx, zy, ex);
		const int X0 = zx * 256, Y0 = zy * 256;
		if (zx == kSpawnZ && zy == kSpawnZ) {                                         // Titeltafel am Weltspawn
			PlacePlaque(zone, "Testwelt 0033", X0 + 128, Y0 + 150, true);
			PlacePlaque(zone, "Alle Bauwerke: Richtung Norden", X0 + 128, Y0 + 176, true);
		}
		if (slot) {
			if (slot->big) {
				const Item& it = slot->items[0];
				if (it.kind == K_TITAN) { InterlockedIncrement(&c_items); PlacePlaque(zone, it.name, X0 + 128, Y0 + 12, true); }
				else StampItem(world, zone, zx, zy, it, X0 + 128, Y0 + 132, true);
			} else {
				static const int qx[4] = { 64, 192, 64, 192 }, qy[4] = { 76, 76, 200, 200 };
				for (size_t i = 0; i < slot->items.size() && i < 4; i++) StampItem(world, zone, zx, zy, slot->items[i], X0 + qx[i], Y0 + qy[i], false);
			}
		}
		InterlockedIncrement(&c_zones);
	}
	static void ZoneSafe(const void* world, void* zone, int zx, int zy) {
		CW_TRY { ZoneImpl(world, zone, zx, zy); } CW_EXCEPT { InterlockedIncrement(&c_fail); }
	}
	void ZoneSEH(const void* world, void* zone, int zx, int zy) { if (world && zone) ZoneSafe(world, zone, zx, zy); }

	std::vector<Entry> List() {
		std::vector<Entry> out;
		const std::vector<Slot>& slots = Slots();
		static const int qx[4] = { 64, 192, 64, 192 }, qy[4] = { 76, 76, 200, 200 };
		for (size_t k = 0; k < slots.size(); k++) {
			const int zx = kSpawnZ - 2 + (int)(k % kCols), zy = kSpawnZ + 1 + (int)(k / kCols);
			for (size_t i = 0; i < slots[k].items.size(); i++) {
				Entry e{ slots[k].items[i].name, zx, zy, zx * 256 + (slots[k].big ? 128 : qx[i]), zy * 256 + (slots[k].big ? 20 : qy[i] - 60) };
				out.push_back(e);
			}
		}
		return out;
	}
	std::string Status() {
		char b[200]; snprintf(b, sizeof(b), "Testwelt 0033: %ld Zonen gebaut, %ld Bauwerke gesetzt, %ld fehlgeschlagen.", c_zones, c_items, c_fail);
		return b;
	}
}
