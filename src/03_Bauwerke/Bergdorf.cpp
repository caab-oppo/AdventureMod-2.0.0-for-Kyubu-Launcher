#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Bergdorf.cpp -- Bergdorf mit der Zone (Beschreibung: Bergdorf.h)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Bergdorf.h"
#include "MountainVillage.h"
#include "CityModels.h"
#include "City.h"
#include "09_Lab/LabBridge.h"
#include "09_Lab/LabStructure.h"
#include "06_Handel_Reisen/AirshipTaxi.h"
#include "06_Handel_Reisen/WanderingMerchant.h"
#include "04_Wesen/MobLab.h"
#include "Cw.h"
#include "08_Oberflaeche/Tracking.h"
#include "02_Welt/SeedScout.h"
#include "Dungeons.h"
#include <windows.h>
#include "Cw/Material.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <climits>
#include <iostream>
#include <sstream>
#include <memory>

namespace Bergdorf {
	using CityModels::C3;
	using CityModels::Hash;
	using CityModels::Vary;

	// ---- Masse ------------------------------------------------------------------------------------------------------
	static const int kR = 92;            // Terrasse (Radius um die Zonenmitte)
	static const int kRT = 118;          // Terrasse inkl. Werkstatt-Ring (2026-11-10); der Dorfplan innen bleibt bei kR
	static const int kBlend = 8;         // Uebergang aussen (kRT + Blend = 126 < 128: alles in EINER Zone)
	static const float kRingRoad0 = 93.5f, kRingRoad1 = 96.5f;   // Ringweg (3 breit) direkt ausserhalb des Dorfs
	static const int kPlaza = 20;        // Dorfplatz
	static const int kStreetHalf = 2;    // Gassen 5 breit
	// Landeturm (2026-11-09, 2. Fassung): hoher runder Steinturm im (u, v)-Rahmen (u = nach aussen), Wendeltreppe wie im
	// Elfen-Mutterbaum (offener Schacht mit Lichtkette, Stufen vom Schachtrand bis an die Innenwand), oben drei
	// ueberdachte Landebuchten (+u, +v, -v) mit Holzdach. Tuer zur Dorfmitte (-u).
	static const int kTowerU = 46;       // Turmmitte (u), v = 0
	static const float kTowerR = 12.0f;  // Aussenradius
	static const float kTowerRi = 9.5f;  // Innenwand (Stufen reichen bis hier)
	static const float kShaftR = 3.5f;   // offener Schacht in der Mitte
	static const int kTowerH = 42;       // Dach/Plattform oben (ueber dem Dorf): drei Umlaeufe zu kStairP
	static const int kStairP = 14;       // Steigung je Umlauf (innen 1 Block je ~2 Felder, 12 Bloecke Kopfhoehe)
	static const int kBayHalf = 5;       // Landebucht 11 breit
	static const int kBayEnd = 30;       // Bucht reicht vom Turmrand bis 30 Bloecke von der Turmmitte
	static const int kPlatMid = kTowerU; // Taxi-Ziel (Turmmitte)
	static const int kPlatH = kTowerH;   // Standflaeche oben
	static const int kMaxHouses = 14;

	enum Cell : uint8_t { C_FREE = 0, C_STREET, C_PLAZA, C_HOUSE, C_PLAT, C_STAIR, C_PATH, C_WELL, C_STALL, C_TREE, C_LAMP, C_RING, C_OUT = 255 };   // C_RING: freie Flaeche im Werkstatt-Ring
	enum { T_AIR = 0, T_SOLID = 1, T_WATER = 2, T_GRASS = 4, T_GROUND = 5, T_BUILD = 6, T_TREE = 7, T_LEAVES = 8, T_SAND = 9, T_SNOW = 10, T_ROAD = 11, T_LIGHT = 13 };

	static Cw::Sperre g_sperre;

	using Cw::Welt::BlockFarbe;
	static uint32_t BkV(int r, int g, int b, int t, uint32_t h, int a) {
		int d = (int)(h % (uint32_t)(2 * a + 1)) - a;
		return BlockFarbe(r + d, g + d, b + d, t);
	}
	static float Smooth(float t) { t = std::max(0.0f, std::min(1.0f, t)); return t * t * (3.0f - 2.0f * t); }

	// ---- Rohzugriffe (SEH, keine Objekte mit Destruktor) ------------------------------------------------------------
	static bool CopyColRaw(const uint32_t* src, int n, uint32_t* dst) { CW_TRY { memcpy(dst, src, (size_t)n * 4); return true; } CW_EXCEPT { return false; } }
	static volatile LONG c_allocFail = 0;
	static bool PutColumnRaw(uint8_t* field, const uint32_t* blocks, int n, int baseZ, int groundZ) {
		if (Cw::Welt::SaeuleSetzen(field, blocks, n, baseZ, groundZ)) return true;
		InterlockedIncrement(&c_allocFail); return false;
	}
	// Native Bauwerke in der Zone? (+0x3C Gebaeude, +0x0C Objekte zu 0x188 Byte)
	static bool NativeContentRaw(void* zone, int* buildings, int* objects) {
		CW_TRY {
			uint8_t* z = (uint8_t*)zone;
			uint8_t* b0 = *(uint8_t**)(z + 0x3C); uint8_t* b1 = *(uint8_t**)(z + 0x40);
			uint8_t* o0 = *(uint8_t**)(z + 0x0C); uint8_t* o1 = *(uint8_t**)(z + 0x10);
			*buildings = (b0 && b1 > b0) ? 1 : 0;
			*objects = (o0 && o1 > o0) ? (int)((o1 - o0) / 0x188) : 0;
			return true;
		} CW_EXCEPT { return false; }
	}
	// Native Pflanzen (Liste Zone+4, Knoten: +0 next, +4 prev, +8 Eintrag 0x40): im Dorf auf die neue Oberflaeche setzen
	// oder (auf Gassen/unter Haeusern) vergraben.
	static int FixPlantsRaw(void* zone, int x0, int y0, const int* T, const uint8_t* mask) {
		int n = 0;
		CW_TRY {
			uint8_t* head = *(uint8_t**)((uint8_t*)zone + 4); if (!head) return 0;
			int guard = 0;
			for (uint8_t* nd = *(uint8_t**)head; nd && nd != head && guard < 200000; nd = *(uint8_t**)nd, guard++) {
				uint8_t* rec = nd + 8;
				int x = (int)(*(int64_t*)(rec + 0x08) >> 16) - x0, y = (int)(*(int64_t*)(rec + 0x10) >> 16) - y0;
				if (x < 0 || y < 0 || x > 255 || y > 255) continue;
				const int i = x + y * 256;
				if (T[i] == INT_MIN) continue;
				const bool keep = mask[i] == C_FREE || mask[i] == C_OUT || mask[i] == C_RING;
				*(int64_t*)(rec + 0x18) = (int64_t)(keep ? T[i] + 1 : T[i] - 40) << 16;
				n++;
			}
		} CW_EXCEPT {}
		return n;
	}
	typedef void* (__fastcall* PropInit_t)(void* rec, void* edx);
	typedef void  (__fastcall* PropPush_t)(void* list, void* edx, const void* rec);
	static bool PushPlantRaw(void* zone, int type, int x, int y, int z, float scale, float rotDeg) {
		CW_TRY {
			alignas(8) uint8_t rec[0x40]; memset(rec, 0, sizeof(rec));
			((PropInit_t)Cw::Adr(0x58E9F0))(rec, nullptr);
			*(int*)(rec + 0x00) = type;
			*(int64_t*)(rec + 0x08) = ((int64_t)x << 16) + 0x8000;
			*(int64_t*)(rec + 0x10) = ((int64_t)y << 16) + 0x8000;
			*(int64_t*)(rec + 0x18) = (int64_t)z << 16;
			*(float*)(rec + 0x20) = scale;
			*(float*)(rec + 0x24) = rotDeg;
			*(int*)(rec + 0x38) = 4;
			((PropPush_t)Cw::Adr(0x4862E0))((uint8_t*)zone + 4, nullptr, rec);
			return true;
		} CW_EXCEPT { return false; }
	}

	// ---- Hauser (Lab::Structure, Vorderseite bei y = 0) ---------------------------------------------------------------
	enum HouseKind { H_HOME = 0, H_INN, H_SMITH, H_SHOP, H_WEAVER, H_CARPENTER };
	// Objekt in Modellkoordinaten (Mitte). lo = Ausrichtung relativ zum Haus (Objektdrehung lo * 90 Grad gegen den
	// Uhrzeigersinn, GameControllerRender.cpp:2642 rotateZ(rotation * 90); das Haus dreht je Stufe 90 Grad im
	// Uhrzeigersinn -> Welt = (lo - rot) & 3). lo < 0: alte Regel (rot & 1).
	struct ModelPt { float x, y; int type; float sx, sy, sz; int lo = -1; };
	struct HouseModel { Lab::Structure s; int doorX = 0; std::vector<ModelPt> objs; bool vendor = false; int vx = 0, vy = 0; };

	// Berghaus: Steinsockel / Putz unten, Holz oben, Balkon mit Blumen vorn, Satteldach mit Ueberstand, Schornstein.
	static void BuildChalet(HouseModel& hm, uint32_t sd, int W, int D, int floors, bool inn) {
		const int yard = 2, x0 = 1, x1 = W, y0 = yard, y1 = yard + D - 1;
		const int fh = 6, top = fh * floors, roofH = (D + 3) / 2 + 1;   // Geschoss 6 hoch (5 frei)
		const int SX = W + 2, SY = yard + D + 1, SZ = top + roofH + 6;
		Lab::Structure& st = hm.s; st.Create(SX, SY, SZ); st.name = inn ? "bergdorf-gasthaus" : "bergdorf-haus"; st.origin = "mod: bergdorf";
		auto P = [&](int x, int y, int z, C3 c) { if (st.In(x, y, z)) st.Set(x, y, z, c.r, c.g, c.b); };
		auto E = [&](int x, int y, int z) { if (st.In(x, y, z)) st.Clear(x, y, z); };
		const bool plaster = (sd >> 3) % 3 == 0;
		const int roofKind = (int)((sd >> 6) % 3);
		const C3 stone{ 150, 146, 138 }, stone2{ 128, 124, 118 }, plast{ 226, 220, 204 }, quoin{ 108, 104, 98 };
		const C3 wood{ 122, 82, 50 }, wood2{ 104, 70, 42 }, beam{ 78, 52, 32 }, plank{ 142, 104, 66 };
		const C3 roofA = roofKind == 0 ? C3{ 96, 62, 40 } : roofKind == 1 ? C3{ 78, 84, 98 } : C3{ 150, 70, 52 };
		const C3 roofB = roofKind == 0 ? C3{ 84, 54, 34 } : roofKind == 1 ? C3{ 66, 72, 86 } : C3{ 132, 60, 44 };
		const C3 ridge{ 58, 44, 34 }, pave{ 140, 134, 126 }, pave2{ 120, 116, 108 }, chim{ 112, 104, 100 };
		const C3 flowers[3] = { { 214, 44, 60 }, { 236, 96, 176 }, { 246, 210, 60 } }, leaf{ 60, 128, 52 };
		auto Wall = [&](int x, int y, int z) -> C3 {
			const bool corner = (x == x0 || x == x1) && (y == y0 || y == y1);
			if (z <= fh) {
				if (corner) return Vary(Cw::Material::Fleck(x, y, z, 0xB101u, 0.8f) ? quoin : stone2, Hash(x, y, z, sd), 3);
				if (plaster) return z == 1 ? Vary(stone2, Hash(x, y, z, sd + 1), 4) : Vary(plast, Hash(x, y, z, sd + 1), 3);
				return Vary(Cw::Material::Fleck(x, y, z, 0xB102u, 0.6f) ? stone : stone2, Hash(x, y, z, sd + 1), 5);
			}
			const int zz = (z - 1) % fh;
			if (corner || zz == 0 || zz == fh - 1) return beam;
			return Vary(Cw::Material::Fleck(x, y, z, 40604) ? wood : wood2, Hash(x, y, z, sd + 2), 3);
		};
		// Boden, Vorplatz
		for (int y = 0; y < y0; y++) for (int x = 0; x < SX; x++) P(x, y, 0, Vary(Cw::Material::Fleck(x, y, 0, 40607) ? pave : pave2, Hash(x, y, 0, sd + 3), 3));
		for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) P(x, y, 0, (x == x0 || x == x1 || y == y0 || y == y1) ? Vary(stone2, Hash(x, y, 0, sd + 4), 3) : Vary(plank, Hash(x, y, 0, sd + 4), 4));
		// Waende + Decken
		for (int z = 1; z <= top; z++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
			const bool edge = x == x0 || x == x1 || y == y0 || y == y1;
			if (edge) P(x, y, z, Wall(x, y, z));
			else if (z % fh == 0) P(x, y, z, Vary(plank, Hash(x, y, z, sd + 5), 4));
		}
		// Treppe innen (Geschoss f -> f+1) an der Rueckwand, Loch in der Decke
		for (int f = 0; f + 1 < floors; f++) {
			const int yS = y1 - 3;                                                // Treppe 3 breit
			for (int s = 0; s < fh; s++) {
				const int x = x1 - 2 - s, z = f * fh + 1 + s;
				for (int yy = yS; yy <= yS + 2; yy++) { P(x, yy, z, Vary(plank, Hash(x, yy, z, sd + 6), 4)); if (s >= 1) E(x, yy, (f + 1) * fh); }
			}
		}
		// Tuer (2 x 3) mit Rahmen, Laternen daneben
		const int dx0 = x0 + (W - 2) / 2;
		hm.doorX = dx0;
		for (int z = 1; z <= 3; z++) { P(dx0, y0, z, CityModels::kDoor); P(dx0 + 1, y0, z, CityModels::kDoor); P(dx0 - 1, y0, z, beam); P(dx0 + 2, y0, z, beam); }
		for (int x = dx0 - 1; x <= dx0 + 2; x++) P(x, y0, 4, beam);
		P(dx0 - 2, y0 - 1, 4, beam); P(dx0 - 2, y0 - 1, 3, CityModels::kLantern);
		P(dx0 + 3, y0 - 1, 4, beam); P(dx0 + 3, y0 - 1, 3, CityModels::kLantern);
		// Fenster je Geschoss
		for (int f = 0; f < floors; f++) {
			const int zw = f * fh + 2;
			std::vector<int> xs;
			if (W >= 12) { xs.push_back(x0 + 2); xs.push_back(x1 - 3); } else xs.push_back(x0 + 2);
			if (f > 0 && W >= 15) xs.push_back(dx0);
			if (W >= 18) { xs.push_back(x0 + 6); xs.push_back(x1 - 7); }
			for (int x : xs) for (int dz = 0; dz <= 1; dz++) for (int ox = 0; ox <= 1; ox++) {
				if (f == 0 && x + ox >= dx0 - 1 && x + ox <= dx0 + 2) continue;      // nicht in die Tuer
				P(x + ox, y0, zw + dz, CityModels::kWindow); P(x + ox, y1, zw + dz, CityModels::kWindow);
			}
			for (int dz = 0; dz <= 1; dz++) for (int oy = 0; oy <= 1; oy++) {
				P(x0, y0 + D / 2 - 1 + oy, zw + dz, CityModels::kWindow); P(x1, y0 + D / 2 - 1 + oy, zw + dz, CityModels::kWindow);
			}
			P(x0 + W / 2 + (f % 2 ? -2 : 1), y0 + D / 2, f * fh + fh - 1, CityModels::kLantern);   // Deckenlaterne
		}
		// Moebel
		P(x0 + W / 2 + 1, y0 + D / 2, 1, CityModels::kTable);
		P(x0 + 4, y1 - 1, 1, CityModels::kShelf);
		if (inn) { P(x0 + 3, y0 + 3, 1, CityModels::kTable); P(x1 - 3, y0 + 3, 1, CityModels::kTable); P(x0 + 3, y1 - 4, 1, CityModels::kTable); P(x0 + W / 2 - 4, y0 + 4, 1, CityModels::kTable); P(x0 + W / 2 + 4, y0 + 4, 1, CityModels::kTable); }
		P(x0 + 2, y0 + 2, floors > 1 ? fh + 1 : 1, CityModels::kBed);
		if (inn && floors > 1) { P(x1 - 3, y0 + 2, fh + 1, CityModels::kBed); P(x0 + W / 2, y0 + 2, fh + 1, CityModels::kBed); }
		// Balkon vorn (ab 2 Geschossen) mit Blumen auf dem Gelaender
		if (floors > 1) {
			const int yb = y0 - 1, z = fh;
			for (int x = x0; x <= x1; x++) {
				P(x, yb, z, Vary(plank, Hash(x, yb, z, sd + 9), 4));
				P(x, yb, z + 1, (x - x0) % 3 == 0 ? beam : wood2);
				if ((x - x0) % 2 == 1) P(x, yb, z + 2, (Hash(x, 0, 7, sd) & 3) == 0 ? leaf : flowers[Hash(x, 1, 7, sd) % 3]);
			}
			for (int zz = 1; zz < z; zz++) { P(x0, yb, zz, beam); P(x1, yb, zz, beam); }
			for (int dz = 0; dz <= 2; dz++) { E(dx0, y0, fh + 1 + dz); E(dx0 + 1, y0, fh + 1 + dz); }   // Balkontuer (offen)
		}
		// Satteldach, First entlang x, Ueberstand 1 an allen Seiten, Giebel aus Holz
		for (int k = 0; k <= roofH; k++) {
			const int z = top + 1 + k, ya = y0 - 1 + k, yb = y1 + 1 - k;
			if (ya > yb) break;
			for (int x = 0; x < SX; x++) {
				const bool cap = ya >= yb - 1;
				for (int y : { ya, yb }) P(x, y, z, Vary(cap ? ridge : (Cw::Material::Fleck(x, y, z, 0xB103u, 0.5f) ? roofA : roofB), Hash(x, y, z, sd + 7), 4));
				if ((x == x0 || x == x1) && ya + 1 <= yb - 1) for (int y = ya + 1; y <= yb - 1; y++) P(x, y, z, Vary(Cw::Material::Fleck(x, y, z, 40670) ? wood : wood2, Hash(x, y, z, sd + 8), 3));
			}
			if (k == roofH / 2 && ya + 1 <= yb - 1) { P(x0, y0 + D / 2, z, CityModels::kWindow); P(x1, y0 + D / 2, z, CityModels::kWindow); }
		}
		// Schornstein
		const int cx = x0 + 1, cy = y1 - 2;
		for (int z = 1; z <= top + roofH + 2; z++) for (int ox = 0; ox <= 1; ox++) for (int oy = 0; oy <= 1; oy++) {
			const bool inside = z <= top && !(cx + ox == x0 || cy + oy == y1);
			if (inside && z % fh != 0) continue;
			P(cx + ox, cy + oy, z, Vary(chim, Hash(cx + ox, cy + oy, z, sd + 10), 4));
		}
		for (int ox = -1; ox <= 2; ox++) for (int oy = -1; oy <= 2; oy++) P(cx + ox, cy + oy, top + roofH + 3, quoin);
	}
	// Schmiede: offener Schuppen (Rueckwand + Seiten aus Stein, vorn zwei Pfosten), grosse Esse; Stationen als Objekte.
	static void BuildSmithy(HouseModel& hm, uint32_t sd) {
		const int W = 20, D = 14, yard = 2, x0 = 1, x1 = W, y0 = yard, y1 = yard + D - 1, top = 7, roofH = (D + 3) / 2 + 1;
		const int SX = W + 2, SY = yard + D + 1, SZ = top + roofH + 8;
		Lab::Structure& st = hm.s; st.Create(SX, SY, SZ); st.name = "bergdorf-schmiede"; st.origin = "mod: bergdorf";
		auto P = [&](int x, int y, int z, C3 c) { if (st.In(x, y, z)) st.Set(x, y, z, c.r, c.g, c.b); };
		const C3 stone{ 116, 112, 106 }, stone2{ 96, 92, 88 }, beam{ 78, 52, 32 }, roofA{ 70, 74, 84 }, roofB{ 60, 64, 74 }, coal{ 44, 40, 38 }, pave{ 126, 120, 112 }, ember{ 230, 120, 40 };
		for (int y = 0; y < SY; y++) for (int x = 0; x < SX; x++) if (y <= y1) P(x, y, 0, Vary(Cw::Material::Fleck(x, y, 0, 40690) ? pave : stone2, Hash(x, y, 0, sd), 4));
		for (int z = 1; z <= top; z++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
			const bool back = y == y1, side = x == x0 || x == x1;
			if (back || (side && z <= 3) || (side && y == y0)) P(x, y, z, Vary(Cw::Material::Fleck(x, y, z, 0xB10Bu, 0.5f) ? stone : stone2, Hash(x, y, z, sd + 1), 4));
			if (z == top && (y == y0 || side)) P(x, y, z, beam);
		}
		P(x0 + W / 2, y0, 1, beam); for (int z = 1; z < top; z++) P(x0 + W / 2, y0, z, beam);      // Mittelpfosten vorn
		P(x0 + W / 2, y0 - 1, 4, beam); P(x0 + W / 2, y0 - 1, 3, CityModels::kLantern);
		P(x1 - 1, y1 - 1, top - 1, CityModels::kLantern); P(x0 + 1, y0 + 1, top - 1, CityModels::kLantern);
		// Esse (3 x 3) hinten links, Glut obenauf
		for (int z = 1; z <= top + roofH + 4; z++) for (int ox = 0; ox < 3; ox++) for (int oy = 0; oy < 3; oy++) P(x0 + 1 + ox, y1 - 3 + oy, z, Vary(z <= 2 ? coal : stone2, Hash(ox, oy, z, sd + 2), 4));
		P(x0 + 2, y1 - 4, 2, ember);
		for (int k = 0; k <= roofH; k++) {
			const int z = top + 1 + k, ya = y0 - 1 + k, yb = y1 + 1 - k; if (ya > yb) break;
			for (int x = 0; x < SX; x++) for (int y : { ya, yb }) P(x, y, z, Vary(Cw::Material::Fleck(x, y, z, 0xB104u, 0.5f) ? roofA : roofB, Hash(x, y, z, sd + 3), 4));
			for (int y = ya + 1; y <= yb - 1; y++) { P(x0, y, z, stone2); P(x1, y, z, stone2); }
		}
		hm.doorX = x0 + W / 2 - 1;
		// 2026-11-10: Ofen und Anpassungsbank vom Eingang gesehen 90 Grad gegen den Uhrzeigersinn gedreht (lo = 1; im Spiel
		// gemessen am Dorf der Welt 49040, Schmiede rot 3: vorher Welt-Ausrichtung 1, jetzt 2). Ofen 3 breit wie nativ
		// (Strukturen\Stadt\Werkstatt_Schmiede.txt: 3,3,6; Bildgroesse = size[0] / Modellbreite), Bank 1.8 wie nativ.
		hm.objs.push_back({ (float)(x0 + 5) + 0.5f, (float)(y1 - 2) + 0.5f, 0x47, 3.0f, 3.0f, 6.0f, 1 });  // Esse (Ofen)
		hm.objs.push_back({ (float)(x0 + W / 2) + 0.5f, (float)(y0 + D / 2), 0x48, 1.5f, 1.0f, 1.0f });  // Amboss
		hm.objs.push_back({ (float)(x1 - 2) + 0.5f, (float)(y1 - 1) + 0.5f, 0x4D, 1.8f, 1.8f, 1.2f, 1 });  // Anpassungsbank
		hm.objs.push_back({ (float)(x1 - 2) + 0.5f, (float)(y0 + 2) + 0.5f, 0x18, 1.0f, 1.0f, 1.0f });  // Loeschfass
	}
	// Werkstaetten im Ring (2026-11-10): offene Halle 16 x 10 (Vorderseite y = 0 offen, Pfosten), Steinsockel, Rueckwand und
	// Seiten halbhoch aus Holz, Satteldach aus Holz, Laternen. Weberei: Spinnrad 0x49 + Webstuhl 0x4A, Stoffballen und
	// Garnrollen; Zimmerei: Saege 0x4B + Werkbank 0x4C, Holzstapel und Bretter. Stationsgroessen wie nativ
	// (Strukturen\Stadt\Werkstatt_Weberei.txt / _Zimmerei.txt).
	static void BuildWorkshop(HouseModel& hm, uint32_t sd, bool weaver) {
		const int W = 16, D = 10, yard = 2, x0 = 1, x1 = W, y0 = yard, y1 = yard + D - 1, top = 6, roofH = (D + 3) / 2 + 1;
		const int SX = W + 2, SY = yard + D + 1, SZ = top + roofH + 3;
		Lab::Structure& st = hm.s; st.Create(SX, SY, SZ); st.name = weaver ? "bergdorf-weberei" : "bergdorf-zimmerei"; st.origin = "mod: bergdorf";
		auto P = [&](int x, int y, int z, C3 c) { if (st.In(x, y, z)) st.Set(x, y, z, c.r, c.g, c.b); };
		const C3 stone{ 140, 134, 126 }, stone2{ 118, 114, 108 }, beam{ 78, 52, 32 }, wood{ 132, 92, 56 }, wood2{ 112, 78, 48 }, plank{ 150, 112, 72 };
		const C3 roofA = weaver ? C3{ 150, 70, 52 } : C3{ 96, 62, 40 }, roofB = weaver ? C3{ 132, 60, 44 } : C3{ 84, 54, 34 };
		for (int y = 0; y < SY; y++) for (int x = 0; x < SX; x++) if (y <= y1) P(x, y, 0, y < y0 ? Vary(Cw::Material::Fleck(x, y, 0, 40727) ? stone : stone2, Hash(x, y, 0, sd), 3) : Vary(plank, Hash(x, y, 0, sd + 1), 4));
		for (int z = 1; z <= top; z++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
			const bool back = y == y1, side = x == x0 || x == x1, post = (x == x0 || x == x1 || (x - x0) % 5 == 0) && y == y0;
			if (post) { P(x, y, z, beam); continue; }
			if (z == top && (y == y0 || side || back)) { P(x, y, z, beam); continue; }
			if (back || (side && z <= 3)) P(x, y, z, z == 1 ? Vary(stone2, Hash(x, y, z, sd + 2), 3) : Vary(Cw::Material::Fleck(x, y, z, 40732) ? wood : wood2, Hash(x, y, z, sd + 2), 3));
		}
		P(x0 + 1, y0, top - 1, CityModels::kLantern); P(x1 - 1, y0, top - 1, CityModels::kLantern); P(x0 + W / 2, y1 - 1, top - 1, CityModels::kLantern);
		for (int k = 0; k <= roofH; k++) {
			const int z = top + 1 + k, ya = y0 - 1 + k, yb = y1 + 1 - k; if (ya > yb) break;
			for (int x = 0; x < SX; x++) for (int y : { ya, yb }) P(x, y, z, Vary(ya >= yb - 1 ? C3{ 58, 44, 34 } : (Cw::Material::Fleck(x, y, z, 0xB105u, 0.5f) ? roofA : roofB), Hash(x, y, z, sd + 3), 4));
			for (int y = ya + 1; y <= yb - 1; y++) { P(x0, y, z, wood2); P(x1, y, z, wood2); }
		}
		if (weaver) {
			static const C3 cloth[5] = { { 196, 52, 60 }, { 60, 96, 186 }, { 222, 190, 70 }, { 70, 150, 84 }, { 236, 232, 220 } };
			for (int k = 0; k < 5; k++) for (int z = 1; z <= 2; z++) for (int x = 0; x < 2; x++) P(x1 - 2 - x, y0 + 2 + k, z, cloth[(k + z) % 5]);   // Stoffballen
			for (int k = 0; k < 4; k++) P(x0 + 2 + k * 2, y1 - 1, 1, cloth[k]);                                                           // Garnrollen
			hm.objs.push_back({ (float)(x0 + 4) + 0.5f, (float)(y0 + 4) + 0.5f, 0x49, 1.5f, 1.5f, 1.0f, 0 });   // Spinnrad
			hm.objs.push_back({ (float)(x0 + 9) + 0.5f, (float)(y0 + 5) + 0.5f, 0x4A, 1.5f, 1.5f, 3.0f, 0 });   // Webstuhl
		} else {
			const C3 log{ 110, 76, 46 }, ring{ 186, 150, 104 };
			for (int k = 0; k < 3; k++) for (int z = 1; z <= 3 - k; z++) for (int x = 0; x < 5; x++) P(x1 - 1 - x, y0 + 2 + k, z, (x == 0 || x == 4) ? ring : log);   // Holzstapel
			for (int z = 1; z <= 2; z++) for (int x = 0; x < 4; x++) P(x0 + 2 + x, y1 - 1, z, Vary(plank, Hash(x, z, 9, sd), 5));                          // Bretter
			hm.objs.push_back({ (float)(x0 + 4) + 0.5f, (float)(y0 + 4) + 0.5f, 0x4B, 1.5f, 1.5f, 1.0f, 0 });   // Saege
			hm.objs.push_back({ (float)(x0 + 9) + 0.5f, (float)(y0 + 5) + 0.5f, 0x4C, 1.8f, 1.8f, 1.2f, 0 });   // Werkbank
		}
		hm.doorX = x0 + W / 2 - 1;
	}
	static void MakeHouse(HouseModel& hm, int kind, uint32_t sd) {
		hm = HouseModel();
		switch (kind) {
			case H_INN:   BuildChalet(hm, sd, 27, 18, 2, true); break;
			case H_SMITH: BuildSmithy(hm, sd); break;
			case H_WEAVER: hm = HouseModel(); BuildWorkshop(hm, sd, true); break;
			case H_CARPENTER: hm = HouseModel(); BuildWorkshop(hm, sd, false); break;
			case H_SHOP: {
				hm.s = CityModels::MarketHut(1, (int)(sd % 4), sd);
				const CityModels::HutInfo hi = CityModels::MarketHutInfo();
				hm.vendor = true; hm.vx = hi.vx; hm.vy = hi.vy; hm.doorX = hi.w / 2 - 1;
				break;
			}
			default: {
				const int W = 16 + (int)(sd % 7), D = 12 + (int)((sd >> 4) % 5), floors = ((sd >> 8) % 4) ? 2 : 1;   // 16..22 x 12..16
				BuildChalet(hm, sd, W, D, floors, false);
			}
		}
	}
	// Modellpunkt -> Welt (gleiche Drehung wie placeStructure / City::ModelToWorld)
	static void ModelToWorld(int rot, int bx, int by, int msx, int msy, float mx, float my, float* wx, float* wy) {
		switch (rot & 3) {
			case 0: *wx = bx + mx; *wy = by + my; break;
			case 1: *wx = bx + my; *wy = by + (msx - mx); break;
			case 2: *wx = bx + (msx - mx); *wy = by + (msy - my); break;
			default: *wx = bx + (msy - my); *wy = by + mx; break;
		}
	}
	static int RotFacing(int fx, int fy) { return std::abs(fx) > std::abs(fy) ? (fx > 0 ? 3 : 1) : (fy > 0 ? 2 : 0); }

	// ---- Dorfplan (nur aus dem Seed; Gelaende spielt keine Rolle) ------------------------------------------------------
	struct HouseP { int kind, rot, bx, by, msx, msy; uint32_t seed; int doorX, doorY; };   // bx/by: untere Ecke (lokal)
	struct ObjP { int type; float x, y; int dz, orient; float sx, sy, sz; };                // lokal, dz ueber dem Deck
	struct Plan {
		uint32_t h = 0; int pdir = 0, ux = 1, uy = 0, vx = 0, vy = 1;
		std::vector<uint8_t> mask;                       // 256 x 256 (Index x + y * 256)
		std::vector<HouseP> houses;
		std::vector<ObjP> objs;
		std::vector<std::pair<int, int>> trees;          // Tannen (lokal)
		int npcX = 0, npcY = 0, dockX = 0, dockY = 0;    // Taxi (lokal)
	};
	static uint32_t VillageHash(uint32_t seed, int zx, int zy) { return Hash(zx, zy, 0xB3D0F, seed ^ 0x5EEDB3u); }
	static void UV(const Plan& p, int u, int v, int* x, int* y) { *x = 128 + u * p.ux + v * p.vx; *y = 128 + u * p.uy + v * p.vy; }
	static void Orient(Plan& p, int pdir) {
		static const int U[4][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
		p.pdir = pdir & 3; p.ux = U[p.pdir][0]; p.uy = U[p.pdir][1]; p.vx = -p.uy; p.vy = p.ux;
	}
	static inline int D2(int x, int y) { const int dx = x - 128, dy = y - 128; return dx * dx + dy * dy; }
	static bool RectFree(const Plan& p, int x0, int y0, int x1, int y1, int margin) {
		for (int y = y0 - margin; y <= y1 + margin; y++) for (int x = x0 - margin; x <= x1 + margin; x++) {
			if (x < 0 || y < 0 || x > 255 || y > 255) return false;
			if (p.mask[x + y * 256] != C_FREE) return false;
		}
		return true;
	}
	static void MarkRect(Plan& p, int x0, int y0, int x1, int y1, uint8_t c, bool onlyFree) {
		for (int y = std::max(0, y0); y <= std::min(255, y1); y++) for (int x = std::max(0, x0); x <= std::min(255, x1); x++) {
			uint8_t& m = p.mask[x + y * 256];
			if (!onlyFree || m == C_FREE) m = c;
		}
	}
	static void MakePlan(uint32_t h, Plan& p) {
		p.h = h; Orient(p, (int)(h % 4u));
		p.mask.assign(65536, C_FREE);
		for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) if (D2(x, y) > kR * kR) p.mask[x + y * 256] = C_OUT;
		// Platz + Brunnen
		for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) if (D2(x, y) <= kPlaza * kPlaza) p.mask[x + y * 256] = C_PLAZA;
		MarkRect(p, 125, 125, 131, 131, C_WELL, false);
		// Plattform + Treppe (+ Podest)
		for (int u = kTowerU - 14; u <= kTowerU + 14; u++) for (int v = -14; v <= 14; v++) {          // Turmfuss + Vorplatz
			const float du = (float)(u - kTowerU), dv = (float)v;
			if (du * du + dv * dv > (kTowerR + 2.0f) * (kTowerR + 2.0f)) continue;
			int x, y; UV(p, u, v, &x, &y); p.mask[x + y * 256] = C_PLAT;
		}
		// Gassen in alle vier Richtungen bis an den Rand (unter Treppe/Plattform hindurch)
		for (int d = 0; d < 4; d++) {
			static const int U[4][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
			for (int r = kPlaza - 2; r <= kR; r++) for (int w = -kStreetHalf; w <= kStreetHalf; w++) {
				const int x = 128 + U[d][0] * r + (-U[d][1]) * w, y = 128 + U[d][1] * r + U[d][0] * w;
				if (x < 0 || y < 0 || x > 255 || y > 255 || D2(x, y) > kR * kR) continue;
				uint8_t& m = p.mask[x + y * 256];
				if (m == C_FREE || m == C_OUT) m = C_STREET;
			}
		}
		// Marktstaende am Platzrand (Diagonalen, nicht in die Gassen)
		for (int k = 0; k < 4; k++) {
			const float a = 0.785398f + k * 1.570796f, rr = kPlaza - 5.0f;
			const float sx = 128.0f + std::cos(a) * rr, sy = 128.0f + std::sin(a) * rr;
			if (k < 3) {
				const int ori = std::fabs(std::cos(a)) > std::fabs(std::sin(a)) ? 1 : 0;
				p.objs.push_back({ 0x15 + k, sx, sy, 1, ori & 1, 3.5f, 2.0f, 3.0f });
			} else p.objs.push_back({ 0x18, sx, sy, 1, 0, 1.0f, 1.0f, 1.0f });
			MarkRect(p, (int)sx - 2, (int)sy - 2, (int)sx + 2, (int)sy + 2, C_STALL, false);
		}
		// Haeuser: Gasthaus, Schmiede, Laden, dann Berghaeuser
		int tries = 0, nh = 0;
		while (nh < kMaxHouses && tries < 420) {
			const uint32_t hk = Hash(tries, 17, 0x4A05E, h); tries++;
			const int kind = nh == 0 ? H_INN : nh == 1 ? H_SMITH : nh == 2 ? H_SHOP : H_HOME;
			const uint32_t sd = Hash(nh, tries, 0xD0F, h);
			HouseModel hm; MakeHouse(hm, kind, sd);
			const int msx = hm.s.sx, msy = hm.s.sy;
			const float a = (float)(hk % 3600u) * 0.0017453f;
			const int rmin = kind == H_INN ? kPlaza + 9 : kPlaza + 6;
			const float r = (float)(rmin + (int)((hk >> 12) % (uint32_t)std::max(1, kR - 12 - rmin)));
			const int cx = 128 + (int)std::lround(std::cos(a) * r), cy = 128 + (int)std::lround(std::sin(a) * r);
			const int rot = RotFacing(128 - cx, 128 - cy);
			const int fw = (rot & 1) ? msy : msx, fd = (rot & 1) ? msx : msy;
			const int bx = cx - fw / 2, by = cy - fd / 2;
			bool inside = true;
			for (int cxn : { bx - 1, bx + fw }) for (int cyn : { by - 1, by + fd }) if (D2(cxn, cyn) > (kR - 3) * (kR - 3)) inside = false;
			if (!inside || !RectFree(p, bx, by, bx + fw - 1, by + fd - 1, 3)) continue;
			MarkRect(p, bx - 1, by - 1, bx + fw, by + fd, C_HOUSE, false);
			// Tuerpunkt vor dem Haus (Modell y = -1 = eine Reihe vor dem Vorplatz)
			float dwx, dwy; ModelToWorld(rot, bx, by, msx - 1, msy - 1, (float)hm.doorX + 0.5f, -1.0f, &dwx, &dwy);
			HouseP hp{ kind, rot, bx, by, msx, msy, sd, (int)std::floor(dwx), (int)std::floor(dwy) };
			p.houses.push_back(hp); nh++;
			// Weg von der Tuer zur naechsten Gasse / zum Platz (3 breit)
			static const int F[4][2] = { { 0, -1 }, { -1, 0 }, { 0, 1 }, { 1, 0 } };   // Blickrichtung je Drehung
			const int fx = F[rot][0], fy = F[rot][1];
			int x = hp.doorX, y = hp.doorY;
			for (int s = 0; s < 60; s++, x += fx, y += fy) {
				if (x < 1 || y < 1 || x > 254 || y > 254) break;
				const uint8_t m = p.mask[x + y * 256];
				if (m == C_STREET || m == C_PLAZA || m == C_PATH) break;
				if (m == C_OUT || m == C_PLAT || m == C_STAIR || m == C_WELL || m == C_STALL || (m == C_HOUSE && s > 2)) break;
				for (int w = -1; w <= 1; w++) { uint8_t& mm = p.mask[(x + fy * w) + (y + fx * w) * 256]; if (mm == C_FREE || (mm == C_HOUSE && s <= 2)) mm = C_PATH; }
			}
			// Fass/Kisten neben der Tuer, Objekte der Schmiede
			{
				float ox, oy; ModelToWorld(rot, bx, by, msx - 1, msy - 1, (float)hm.doorX - 2.5f, 0.5f, &ox, &oy);
				p.objs.push_back({ (sd & 1) ? 0x18 : 0x19, ox, oy, 2, 0, 1.0f, 1.0f, 1.0f });
			}
			for (const ModelPt& o : hm.objs) {
				float ox, oy; ModelToWorld(rot, bx, by, msx - 1, msy - 1, o.x - 0.5f, o.y - 0.5f, &ox, &oy);
				p.objs.push_back({ o.type, ox + 0.5f, oy + 0.5f, 2, o.lo < 0 ? (rot & 1) : ((o.lo - rot) & 3), o.sx, o.sy, o.sz });   // Boden des Hauses = Deck + 1
			}
		}
		// Strassenlaternen (natives Objekt 0x32) entlang der Gassen und um den Platz
		for (int d = 0; d < 4; d++) {
			static const int U[4][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
			for (int r = kPlaza + 4; r <= kR - 4; r += 12) for (int side = -1; side <= 1; side += 2) {
				const int w = side * (kStreetHalf + 1);
				const int x = 128 + U[d][0] * r + (-U[d][1]) * w, y = 128 + U[d][1] * r + U[d][0] * w;
				if (x < 0 || y < 0 || x > 255 || y > 255) continue;
				uint8_t& m = p.mask[x + y * 256];
				if (m != C_FREE && m != C_PATH) continue;
				if (((r / 12) + (side > 0 ? 1 : 0)) % 2) continue;                           // abwechselnd links/rechts
				m = C_LAMP; p.objs.push_back({ 0x32, x + 0.5f, y + 0.5f, 1, 0, 1.0f, 1.0f, 4.0f });
			}
		}
		for (int k = 0; k < 8; k++) {
			const float a = 0.3927f + k * 0.785398f, rr = kPlaza + 1.5f;
			const int x = 128 + (int)std::lround(std::cos(a) * rr), y = 128 + (int)std::lround(std::sin(a) * rr);
			uint8_t& m = p.mask[x + y * 256];
			if (m != C_FREE && m != C_PLAZA) continue;
			m = C_LAMP; p.objs.push_back({ 0x32, x + 0.5f, y + 0.5f, 1, 0, 1.0f, 1.0f, 4.0f });
		}
		// Tannen auf freien Flaechen
		for (int k = 0, n = 0; k < 160 && n < 14; k++) {
			const uint32_t hk = Hash(k, 3, 0x7A22E, h);
			const int x = 20 + (int)(hk % 216u), y = 20 + (int)((hk >> 8) % 216u);
			if (D2(x, y) > (kR - 5) * (kR - 5) || D2(x, y) < (kPlaza + 8) * (kPlaza + 8)) continue;
			if (!RectFree(p, x - 3, y - 3, x + 3, y + 3, 1)) continue;
			MarkRect(p, x - 3, y - 3, x + 3, y + 3, C_TREE, false);
			p.trees.push_back(std::make_pair(x, y)); n++;
		}
		// ---- Werkstatt-Ring (2026-11-10): ausserhalb des Dorfs (kR .. kRT), der Plan innen bleibt unveraendert ----------
		for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) {
			const int d2 = D2(x, y); uint8_t& m = p.mask[x + y * 256];
			if (m != C_OUT || d2 > kRT * kRT) continue;
			const float d = std::sqrt((float)d2);
			m = (d >= kRingRoad0 && d < kRingRoad1) ? C_PATH : C_RING;              // Ringweg 3 breit
		}
		for (int d = 0; d < 4; d++) {                                                // Gassen bis an den Ringrand verlaengern
			static const int U[4][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
			for (int r = kR - 2; r <= kRT; r++) for (int w = -kStreetHalf; w <= kStreetHalf; w++) {
				const int x = 128 + U[d][0] * r + (-U[d][1]) * w, y = 128 + U[d][1] * r + U[d][0] * w;
				if (x < 0 || y < 0 || x > 255 || y > 255 || D2(x, y) > kRT * kRT) continue;
				uint8_t& m = p.mask[x + y * 256]; if (m == C_RING || m == C_PATH) m = C_STREET;
			}
		}
		{
			const float a0 = (float)(Hash(5, 9, 0x41E6, h) % 3600u) * 0.0017453f;
			for (int wk = 0; wk < 2; wk++) {
				const int kind = wk == 0 ? H_WEAVER : H_CARPENTER;
				const uint32_t sd = Hash(wk, 3, 0x0E8E, h);
				HouseModel hm; MakeHouse(hm, kind, sd);
				const int msx = hm.s.sx, msy = hm.s.sy;
				bool placed = false;
				for (int t = 0; t < 72 * 4 && !placed; t++) {
					const int ti = t / 4;                                             // Winkel um a0, je vier Abstaende nach aussen
					const float a = a0 + wk * 3.14159265f + ((ti & 1) ? 1.0f : -1.0f) * (float)((ti + 1) / 2) * 0.05f;
					const float rc = kRingRoad1 + 2.0f + (float)(t % 4) + msy * 0.5f;
					const int cx = 128 + (int)std::lround(std::cos(a) * rc), cy = 128 + (int)std::lround(std::sin(a) * rc);
					const int rot = RotFacing(128 - cx, 128 - cy);
					const int fw = (rot & 1) ? msy : msx, fd = (rot & 1) ? msx : msy;
					const int bx = cx - fw / 2, by = cy - fd / 2;
					bool ok = true;
					for (int y = by - 1; y <= by + fd && ok; y++) for (int x = bx - 1; x <= bx + fw && ok; x++) {
						if (x < 0 || y < 0 || x > 255 || y > 255 || D2(x, y) > (kRT - 2) * (kRT - 2)) { ok = false; break; }
						const uint8_t m = p.mask[x + y * 256]; if (m != C_RING) ok = false;
					}
					if (!ok) continue;
					MarkRect(p, bx - 1, by - 1, bx + fw, by + fd, C_HOUSE, false);
					float dwx, dwy; ModelToWorld(rot, bx, by, msx - 1, msy - 1, (float)hm.doorX + 0.5f, -1.0f, &dwx, &dwy);
					HouseP hp{ kind, rot, bx, by, msx, msy, sd, (int)std::floor(dwx), (int)std::floor(dwy) };
					p.houses.push_back(hp);
					static const int F[4][2] = { { 0, -1 }, { -1, 0 }, { 0, 1 }, { 1, 0 } };
					int x = hp.doorX, y = hp.doorY;
					for (int s = 0; s < 20; s++, x += F[rot][0], y += F[rot][1]) {   // Weg zum Ringweg
						if (x < 1 || y < 1 || x > 254 || y > 254) break;
						const uint8_t m = p.mask[x + y * 256]; if (m == C_PATH || m == C_STREET) break;
						for (int w = -1; w <= 1; w++) { uint8_t& mm = p.mask[(x + F[rot][1] * w) + (y + F[rot][0] * w) * 256]; if (mm == C_RING || (mm == C_HOUSE && s <= 2)) mm = C_PATH; }
					}
					for (const ModelPt& o : hm.objs) {
						float ox, oy; ModelToWorld(rot, bx, by, msx - 1, msy - 1, o.x - 0.5f, o.y - 0.5f, &ox, &oy);
						p.objs.push_back({ o.type, ox + 0.5f, oy + 0.5f, 2, o.lo < 0 ? (rot & 1) : ((o.lo - rot) & 3), o.sx, o.sy, o.sz });
					}
					placed = true;
				}
			}
		}
		// Taxi: NPC auf dem Podest neben der Treppe, Anlegepunkt aussen vor dem Deck
		UV(p, kTowerU + (int)kTowerR + 4, 3, &p.npcX, &p.npcY);                 // in der Bucht +u, unter dem Dach
		UV(p, kTowerU + kBayEnd + 18, 0, &p.dockX, &p.dockY);                    // vor der offenen Spitze der Bucht
	}

	// ---- Zusatzvoxel ueber der Terrasse (Plattform, Treppe, Brunnen, Bruestung, Tannen) --------------------------------
	struct Vox { int16_t z; uint32_t v; };
	typedef std::unordered_map<int, std::vector<Vox>> VoxMap;
	static inline void Add(VoxMap& ex, int x, int y, int z, uint32_t v) { if (x < 0 || y < 0 || x > 255 || y > 255) return; ex[x + y * 256].push_back({ (int16_t)z, v }); }
	static void AddFeatures(const Plan& p, int deck, const int* T, VoxMap& ex) {
		const uint32_t h = p.h;
		auto AddUV = [&](int u, int v, int z, uint32_t c) { int x, y; UV(p, u, v, &x, &y); Add(ex, x, y, z, c); };
		// ---- Landeturm ----
		const int TZ = deck + kTowerH;                                         // Oberkante der Plattform oben
		const float twoPi = 6.2831853f;
		auto TurnPos = [&](float du, float dv) -> float {                      // 0..1 ab der Tuer (-u), gegen den Uhrzeigersinn
			float a = std::atan2(dv, -du); if (a < 0) a += twoPi; return a / twoPi;
		};
		// Stufenhoehen in einer Saeule (Turnpos t): deck + 1 + floor(t * P) + k * P (k = 0, 1, ...)
		auto StepTop = [&](float t, int k) { return deck + 1 + (int)std::floor(t * kStairP) + k * kStairP; };
		const int turns = kTowerH / kStairP;                                   // 3
		for (int u = kTowerU - 13; u <= kTowerU + 13; u++) for (int v = -13; v <= 13; v++) {
			const float du = (float)(u - kTowerU), dv = (float)v, r = std::sqrt(du * du + dv * dv);
			if (r > kTowerR) continue;
			const float t = TurnPos(du, dv);
			const uint32_t hc = Hash(u, v, 41, h);
			int x, y; UV(p, u, v, &x, &y);
			const int base = T[x + y * 256] == INT_MIN ? deck : T[x + y * 256];
			if (r >= kTowerRi) {                                               // Wand, Sockel bis auf den Boden
				const bool door = du < 0 && std::fabs(dv) <= 1.5f;                // Tuer 3 breit, 5 hoch
				for (int z = base + 1; z <= TZ; z++) {
					if (door && z <= deck + 5) continue;
					const int zz = z - deck;
					// Fensterschlitze: 8 Richtungen, je Umlauf versetzt, 1 breit 3 hoch
					const float a8 = t * 8.0f; const int sec = (int)std::floor(a8 + 0.5f) & 7;
					const bool slit = std::fabs(a8 - std::floor(a8 + 0.5f)) < 0.05f && zz > 6 && ((zz + sec * 5) % 14) < 3 && !door && z < TZ - 1;
					if (slit) continue;
					uint32_t c;
					if (z == TZ || zz % 14 == 0) c = BkV(104, 100, 96, T_BUILD, Hash(x, y, z, h), 3);              // Gurtband
					else if (r < kTowerRi + 0.9f && ((int)std::floor(t * 12.0f + 0.5f) % 2 == 0) && std::fabs(t * 12.0f - std::floor(t * 12.0f + 0.5f)) < 0.04f
					         && ((zz - (int)std::floor(t * kStairP)) % kStairP) == 4) c = BlockFarbe(254, 222, 150, T_LIGHT);   // Wandleuchte ueber der Stufe
					else c = Cw::Material::Fleck((int)(t * 40.0f), (int)(r * 2.0f), zz, 0xB106u, 0.5f) ? BkV(150, 146, 138, T_BUILD, Hash(x, y, z, h), 5) : BkV(132, 128, 122, T_BUILD, Hash(x, y, z, h), 5);
					if (door && z == deck + 6) c = BlockFarbe(84, 56, 36, T_BUILD);                                          // Sturz
					Add(ex, x, y, z, c);
				}
				// Zinnenkranz oben (Luecken an den Buchten)
				const bool bayGap = (du > 0 && std::fabs(dv) <= kBayHalf) || (std::fabs(du) <= kBayHalf && std::fabs(dv) > 0);
				if (!bayGap || r < kTowerR - 1.0f) {
					Add(ex, x, y, TZ + 1, BkV(140, 136, 128, T_BUILD, hc, 3));
					if (((int)(t * 48.0f)) % 2 == 0 && !bayGap) Add(ex, x, y, TZ + 2, BkV(122, 118, 112, T_BUILD, hc, 3));
				}
				continue;
			}
			// Innen: Boden des Turms (Pflaster), Stufen 2 dick vom Schachtrand bis an die Wand, Schacht offen
			Add(ex, x, y, deck, BkV(124, 118, 110, T_ROAD, hc, 5));
			if (r >= kShaftR) {
				for (int k = 0; k < turns; k++) {
					const int z = StepTop(t, k);
					if (z >= TZ) break;
					const bool rim = r < kShaftR + 1.0f;
					Add(ex, x, y, z, rim ? BkV(108, 104, 98, T_BUILD, hc, 3) : (Cw::Material::Fleck((int)std::floor(t * kStairP), x, y, 0xB107u, 0.7f) ? BkV(146, 106, 66, T_BUILD, hc, 4) : BkV(128, 92, 58, T_BUILD, hc, 4)));
					if (z - 1 > deck) Add(ex, x, y, z - 1, BlockFarbe(96, 66, 42, T_BUILD));
					if (rim) Add(ex, x, y, z + 1, BlockFarbe(108, 104, 98, T_BUILD));   // Bruestung am Schacht (1 hoch)
				}
			}
			// Plattform oben: geschlossen ausser ueber den letzten Stufen (Ausstieg), Landekreis
			const int lastTop = StepTop(t, turns - 1);
			// Ausstieg: ueber jeder Stufe 4 Bloecke frei (2026-11-10). Plattform = TZ und TZ - 1 -> offen ueber allen Stufen
			// mit Oberkante >= TZ - 6 (Stufe z braucht z+1..z+4 frei, also z + 4 <= TZ - 2).
			const bool exitHole = r >= kShaftR && lastTop >= TZ - 6 && lastTop < TZ;
			if (!exitHole) {
				const uint32_t c = (r < 3.0f) ? BkV(214, 172, 64, T_BUILD, hc, 4) : (r < 4.0f ? BlockFarbe(236, 232, 222, T_BUILD) : BkV(150, 146, 138, T_BUILD, hc, 4));
				Add(ex, x, y, TZ, c); Add(ex, x, y, TZ - 1, BlockFarbe(96, 66, 42, T_BUILD));
				if (r >= kShaftR && lastTop == TZ - 7) Add(ex, x, y, TZ + 1, BlockFarbe(78, 52, 32, T_BUILD));   // Gelaender an der tiefen Kante des Ausstiegs
			}
		}
		// Lichtkette im Schacht (wie das Laternenrund im Mutterbaum): Holzkette mit Lichtbloecken
		{
			int x, y; UV(p, kTowerU, 0, &x, &y);
			for (int z = deck + 4; z < TZ - 1; z++) Add(ex, x, y, z, ((z - deck) % 6 == 0) ? BlockFarbe(254, 226, 150, T_LIGHT) : BlockFarbe(70, 56, 44, T_BUILD));
		}
		// Landebuchten +u, +v, -v: Bohlendeck 11 breit, Gelaender, Holzdach (Giebel ueber der Breite), Lichter, Streben
		static const int BD[3][2] = { { 1, 0 }, { 0, 1 }, { 0, -1 } };
		for (int b = 0; b < 3; b++) {
			const int bu = BD[b][0], bv = BD[b][1];                             // Richtung im (u, v)-Rahmen
			const int r0 = (int)kTowerR - 1;
			for (int L = r0; L <= kBayEnd; L++) for (int w = -kBayHalf; w <= kBayHalf; w++) {
				const int u = kTowerU + bu * L + (-bv) * w, v = bv * L + bu * w;
				const uint32_t hb = Hash(u, v, 77 + b, h);
				const bool edge = std::abs(w) == kBayHalf, tip = L == kBayEnd;
				// Deck
				AddUV(u, v, TZ, Cw::Material::Fleck(u, v, TZ, 0xB108u, 0.6f) ? BkV(146, 106, 66, T_BUILD, hb, 4) : BkV(128, 92, 58, T_BUILD, hb, 4));
				AddUV(u, v, TZ - 1, (L % 4 == 0 || edge) ? BlockFarbe(84, 56, 36, T_BUILD) : BlockFarbe(104, 72, 46, T_BUILD));
				if (L <= kTowerR) continue;
				// Gelaender an den Seiten (Spitze offen fuer das Luftschiff)
				if (edge && !tip) { if (L % 4 == 0) AddUV(u, v, TZ + 1, BlockFarbe(78, 52, 32, T_BUILD)); AddUV(u, v, TZ + 2, BlockFarbe(104, 72, 46, T_BUILD)); }
				// Pfosten bis unter das Dach
				const bool post = edge && (L % 6 == 0 || tip || L == (int)kTowerR + 1);
				const int roofZ = TZ + 7 + (kBayHalf - std::abs(w));                 // Giebel: Traufe TZ+7, First TZ+12
				if (post) for (int z = TZ + 1; z < roofZ; z++) AddUV(u, v, z, BlockFarbe(78, 52, 32, T_BUILD));
				// Dach (Schindeln, Ueberstand 1 an den Seiten), Firstbalken, Lichter unter dem First
				AddUV(u, v, roofZ, Cw::Material::Fleck(u, v, roofZ, 0xB109u, 0.5f) ? BkV(96, 62, 40, T_BUILD, hb, 4) : BkV(84, 54, 34, T_BUILD, hb, 4));
				if (edge) { const int ou = u + (-bv) * (w > 0 ? 1 : -1), ov = v + bu * (w > 0 ? 1 : -1); AddUV(ou, ov, roofZ - 1, BkV(84, 54, 34, T_BUILD, hb, 4)); }
				if (w == 0) { AddUV(u, v, roofZ + 1, BlockFarbe(58, 44, 34, T_BUILD)); if (L % 5 == 0) AddUV(u, v, roofZ - 1, BlockFarbe(254, 226, 150, T_LIGHT)); }
				if (tip && std::abs(w) <= 1) AddUV(u, v, TZ + 1, BlockFarbe(250, 160, 60, T_LIGHT));    // Leitlicht an der Spitze
			}
			// Streben unter der Bucht: von der Turmwand schraeg zum Deck
			for (int w : { -kBayHalf + 1, kBayHalf - 1 }) for (int k = 0; k <= 12; k++) {
				const int L = (int)kTowerR + k, z = TZ - 14 + k;
				const int u = kTowerU + bu * L + (-bv) * w, v = bv * L + bu * w;
				AddUV(u, v, z, BlockFarbe(84, 56, 36, T_BUILD)); AddUV(u, v, z + 1, BlockFarbe(84, 56, 36, T_BUILD));
			}
		}
		// Brunnen (7 x 7): Ring aus Stein, Wasser, vier Pfosten, Holzdach mit Licht
		for (int y = 125; y <= 131; y++) for (int x = 125; x <= 131; x++) {
			const bool ring = x == 125 || x == 131 || y == 125 || y == 131;
			if (ring) { Add(ex, x, y, deck + 1, BkV(150, 146, 138, T_BUILD, Hash(x, y, 1, h), 4)); Add(ex, x, y, deck + 2, BlockFarbe(118, 114, 108, T_BUILD)); }
			if ((x == 125 || x == 131) && (y == 125 || y == 131)) for (int z = deck + 3; z <= deck + 6; z++) Add(ex, x, y, z, BlockFarbe(78, 52, 32, T_BUILD));
			Add(ex, x, y, deck + 7, Cw::Material::Fleck(x, y, 0, 41096) ? BlockFarbe(96, 62, 40, T_BUILD) : BlockFarbe(84, 54, 34, T_BUILD));
		}
		for (int y = 126; y <= 130; y++) for (int x = 126; x <= 130; x++) Add(ex, x, y, deck + 8, BlockFarbe(84, 54, 34, T_BUILD));
		Add(ex, 128, 128, deck + 9, BlockFarbe(60, 44, 34, T_BUILD));
		Add(ex, 128, 128, deck + 6, BlockFarbe(254, 226, 150, T_LIGHT));
		// Tannen
		for (size_t i = 0; i < p.trees.size(); i++) {
			const int tx = p.trees[i].first, ty = p.trees[i].second;
			const uint32_t ht = Hash(tx, ty, 77, h);
			const int H = 9 + (int)(ht % 6u), z0 = deck + 1;
			for (int z = z0; z < z0 + H; z++) Add(ex, tx, ty, z, BlockFarbe(92, 64, 40, T_TREE));
			for (int z = z0 + 3; z <= z0 + H + 1; z++) {
				const float t = (float)(z - z0 - 3) / (float)(H - 1), rr = 3.6f * (1.0f - t) + 0.6f;
				const int ri = (int)std::ceil(rr);
				for (int dy = -ri; dy <= ri; dy++) for (int dx = -ri; dx <= ri; dx++) {
					if (dx == 0 && dy == 0 && z < z0 + H) continue;
					if (dx * dx + dy * dy > rr * rr) continue;
					const uint32_t hv = Hash(tx + dx, ty + dy, z, ht);
					Add(ex, tx + dx, ty + dy, z, (hv & 7) == 0 ? BlockFarbe(240, 244, 250, T_LEAVES) : BkV(46, 92, 58, T_LEAVES, hv, 6));
				}
			}
		}
	}

	// ---- Gelaende ---------------------------------------------------------------------------------------------------
	struct Surface { int top = INT_MIN; int type = 0; uint32_t color = 0; bool water = false; };
	static bool ReadSurface(const uint8_t* field, std::vector<uint32_t>& tmp, Surface& s) {
		int base, n; const uint32_t* bl;
		if (!Cw::Welt::SaeuleLesen(field, &base, &n, &bl) || !bl || n <= 0) return false;
		tmp.resize((size_t)n);
		if (!CopyColRaw(bl, n, tmp.data())) return false;
		for (int k = n - 1; k >= 0; k--) {
			const int t = (int)((tmp[(size_t)k] >> 24) & 0x1F);
			if (t == T_AIR || t == T_TREE || t == T_LEAVES) continue;
			s.top = base + k; s.type = t; s.color = tmp[(size_t)k] & 0xFFFFFF; s.water = t == T_WATER;
			return true;
		}
		s.top = base - 1; s.type = T_SOLID; return true;
	}

	// ---- Register der gebauten Doerfer (Spielthread: Taxi, Bewohner, Haendler) ----------------------------------------
	struct Village {
		uint32_t seed; int cx, cy, deck, npcX, npcY, npcZ, dockX, dockY, dockZ, platX, platY;
		std::vector<std::pair<int, int>> doors;
		bool residents = false; DWORD lastSpawn = 0;
		std::vector<uint64_t> guids;
	};
	static std::vector<Village> g_villages;               // unter Lock
	static volatile LONG c_stamped = 0, c_skipOcean = 0, c_skipNative = 0, c_skipWater = 0, c_skipCity = 0, c_cols = 0, c_houses = 0, c_objs = 0, c_fail = 0;
	static volatile LONG c_plants = 0, c_scrub = 0, c_residents = 0;
	static std::string g_last;

	bool Built(int cx, int cy) {
		Cw::Sperre::Halter l(g_sperre);
		for (const Village& v : g_villages) if (std::abs(v.cx - cx) < 200 && std::abs(v.cy - cy) < 200) return true;
		return false;
	}
	void PlatformCenter(const void* world, int vzx, int vzy, int* x, int* y) {
		Plan p; Orient(p, (int)(VillageHash(Cw::Spiel::ErzeugungsSamen(world), vzx, vzy) % 4u));
		int lx, ly; UV(p, kPlatMid, 0, &lx, &ly);
		*x = vzx * 256 + lx; *y = vzy * 256 + ly;
	}

	// ---- Zonen-Thread ----------------------------------------------------------------------------------------------
	static void StampImpl(const void* world, void* zone, int zx, int zy, bool forced) {
		const uint32_t seed = Cw::Spiel::ErzeugungsSamen(world);
		const int X0 = zx * 256, Y0 = zy * 256, cx = X0 + 128, cy = Y0 + 128;
		// Ozean (Region ohne Land) -- ungecachte Rechnung, der Zonen-Thread darf den Cache nicht anfassen
		if (!forced) {
			if (SeedScout::region_site_calc(seed, cx / 0x4000, cy / 0x4000).elev < 1) { InterlockedIncrement(&c_skipOcean); return; }
			{ City::Site cs[2]; if (City::ZonePlans(zx, zy, cs, 2) > 0) { InterlockedIncrement(&c_skipCity); return; } }
			int nb = 0, no = 0;
			if (!NativeContentRaw(zone, &nb, &no) || nb > 0 || no > 8) { InterlockedIncrement(&c_skipNative); return; }
		}
		uint8_t* F = Cw::Welt::Felder(zone); if (!F) return;
		// Gelaende lesen
		std::vector<Surface> S(65536);
		std::vector<uint32_t> tmp; tmp.reserve(1024);
		const int RB = kRT + kBlend;
		for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) {
			if (D2(x, y) > (RB + 2) * (RB + 2)) continue;
			ReadSurface(F + (size_t)(x + y * 256) * 0x20, tmp, S[(size_t)(x + y * 256)]);
		}
		// Deckhoehe = Median der Oberflaeche in der Terrasse; Bodenart = haeufigste (Gras/Sand/Schnee)
		std::vector<int> hs; hs.reserve(3000);
		int water = 0, samples = 0, nGrass = 0, nSand = 0, nSnow = 0;
		uint64_t cg[3] = { 0, 0, 0 }, cs3[3] = { 0, 0, 0 }, cn[3] = { 0, 0, 0 };
		for (int y = 128 - kR; y <= 128 + kR; y += 3) for (int x = 128 - kR; x <= 128 + kR; x += 3) {
			if (D2(x, y) > kR * kR) continue;
			const Surface& s = S[(size_t)(x + y * 256)]; if (s.top == INT_MIN) continue;
			samples++;
			if (s.water) { water++; continue; }
			hs.push_back(s.top);
			uint64_t* acc = s.type == T_GRASS ? cg : s.type == T_SAND ? cs3 : s.type == T_SNOW ? cn : nullptr;
			if (acc) { acc[0] += s.color & 255; acc[1] += (s.color >> 8) & 255; acc[2] += (s.color >> 16) & 255; (s.type == T_GRASS ? nGrass : s.type == T_SAND ? nSand : nSnow)++; }
		}
		if (samples < 100 || water * 5 > samples || hs.size() < 100) { InterlockedIncrement(&c_skipWater); return; }
		std::nth_element(hs.begin(), hs.begin() + hs.size() / 2, hs.end());
		const int deck = hs[hs.size() / 2];
		if (deck < 6) { InterlockedIncrement(&c_skipWater); return; }
		int gType = T_GRASS; uint64_t* gAcc = cg; int gN = nGrass;
		if (nSnow > nGrass && nSnow >= nSand) { gType = T_SNOW; gAcc = cn; gN = nSnow; }
		else if (nSand > nGrass && nSand > nSnow) { gType = T_SAND; gAcc = cs3; gN = nSand; }
		int gr = 92, gg = 150, gb = 64;
		if (gN > 0) { gr = (int)(gAcc[0] / gN); gg = (int)(gAcc[1] / gN); gb = (int)(gAcc[2] / gN); }

		std::unique_ptr<Plan> plan(new Plan());
		const uint32_t h = VillageHash(seed, zx, zy);
		MakePlan(h, *plan);
		Plan& p = *plan;
		// Zielhoehen
		std::vector<int> T(65536, INT_MIN);
		std::vector<uint8_t> wall(65536, 0);
		for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) {
			const int i = x + y * 256, d2 = D2(x, y);
			if (d2 > RB * RB) continue;
			const Surface& s = S[(size_t)i]; if (s.top == INT_MIN) continue;
			const float d = std::sqrt((float)d2);
			if (d <= kRT) {
				T[i] = deck;
				if (d >= kRT - 2.0f && s.top < deck - 2) wall[i] = 1;            // Stuetzmauer: aussen tiefer
			} else {
				const int o = s.top;
				if (o >= deck) T[i] = deck + (int)std::lround((o - deck) * Smooth((d - kRT) / (float)kBlend));   // Hang abtragen
				else T[i] = o;                                                                                 // tiefer: Mauer, nichts aufschuetten
			}
		}
		VoxMap ex; ex.reserve(8192);
		AddFeatures(p, deck, T.data(), ex);
		// Saeulen schreiben
		std::vector<uint32_t> col; col.reserve(1024);
		int written = 0;
		for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) {
			const int i = x + y * 256;
			if (T[i] == INT_MIN) continue;
			const Surface& s = S[(size_t)i];
			uint8_t* fld = F + (size_t)i * 0x20;
			int base, n; const uint32_t* bl;
			if (!Cw::Welt::SaeuleLesen(fld, &base, &n, &bl)) continue;
			tmp.resize((size_t)std::max(1, n));
			if (n > 0 && (!bl || !CopyColRaw(bl, n, tmp.data()))) continue;
			const int Ti = T[i];
			const bool inside = p.mask[(size_t)i] != C_OUT;
			// unveraendert lassen: Wasser im Uebergang, Uebergang ohne Abtrag und ohne Baeume darueber
			if (!inside && s.water) continue;
			if (!inside && Ti == s.top) {
				bool any = false;
				for (int k = Ti - base + 1; k < n && !any; k++) if (k >= 0 && ((tmp[(size_t)k] >> 24) & 0x1F) != 0) any = true;
				if (!any) continue;
			}
			int maxZ = Ti;
			auto it = ex.find(i);
			if (it != ex.end()) for (const Vox& v : it->second) maxZ = std::max(maxZ, (int)v.z);
			const int nbase = std::min(base, Ti - 6);
			const int N = maxZ - nbase + 1;
			col.assign((size_t)N, 0u);
			// Steilheit (fuer Fels statt Gras am Hang)
			int steep = 0;
			if (!inside) {
				static const int NB[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
				for (const auto& nb4 : NB) {
					const int xx = x + nb4[0], yy = y + nb4[1]; if (xx < 0 || yy < 0 || xx > 255 || yy > 255) continue;
					const int j = xx + yy * 256; const int tj = T[j] != INT_MIN ? T[j] : S[(size_t)j].top;
					if (tj != INT_MIN) steep = std::max(steep, std::abs(tj - Ti));
				}
			}
			const uint8_t m = p.mask[(size_t)i];
			for (int z = nbase; z <= Ti; z++) {
				const int k = z - base;
				const uint32_t hv = Hash(X0 + x, Y0 + y, z, h);
				uint32_t v;
				if (z == Ti) {
					if (wall[i]) v = BkV(150, 146, 138, T_BUILD, hv, 4);
					else if (m == C_STREET || m == C_PATH || m == C_LAMP) v = (Cw::Material::Rauschen(x * 0.3f, y * 0.3f, 0.0f, 0x5A11u) > 0.5f) ? BkV(132, 126, 118, T_ROAD, hv, 6) : BkV(112, 108, 102, T_ROAD, hv, 6);
					else if (m == C_PLAZA || m == C_STALL || m == C_WELL) {
						const int rr = (int)std::sqrt((float)D2(x, y));
						(void)rr; v = (Cw::Material::Fleck(x, y, 0, 41272) ? BkV(178, 170, 154, T_ROAD, hv, 4) : BkV(164, 156, 142, T_ROAD, hv, 4));
						if (m == C_WELL && x >= 126 && x <= 130 && y >= 126 && y <= 130) v = BlockFarbe(70, 120, 190, T_WATER);
					}
					else if (m == C_PLAT || m == C_STAIR) v = BkV(124, 118, 110, T_ROAD, hv, 7);
					else if (m == C_HOUSE) v = BkV(120, 116, 110, T_BUILD, hv, 4);
					else if (!inside && steep >= 3) v = BkV(124, 120, 114, T_SOLID, hv, 6);
					else v = BkV(gr, gg, gb, gType, hv, 6);
				}
				else if (wall[i]) v = Cw::Material::Fleck(x, y, z, 0xB10Au, 0.5f) ? BkV(140, 136, 128, T_BUILD, hv, 4) : BkV(122, 118, 112, T_BUILD, hv, 4);
				else if (k >= 0 && k < n && z <= s.top - 0 && z < Ti - 3) {
					const uint32_t ob = tmp[(size_t)k]; const int t = (int)((ob >> 24) & 0x1F);
					v = (t == T_AIR || t == T_WATER || t == T_TREE || t == T_LEAVES) ? BkV(118, 112, 106, T_SOLID, hv, 5) : (ob & ~(0x80u << 24));
				}
				else if (z >= Ti - 3) v = (!inside && steep >= 3) ? BkV(116, 112, 106, T_SOLID, hv, 5) : BkV(126, 96, 68, T_GROUND, hv, 6);
				else v = BkV(118, 112, 106, T_SOLID, hv, 5);
				col[(size_t)(z - nbase)] = v;
			}
			// Bruestung auf der Stuetzmauer (Luecken an den Gassen)
			if (wall[i] && m != C_STREET) {
				col.resize((size_t)std::max<int>((int)col.size(), Ti + 2 - nbase + 1), 0u);
				col[(size_t)(Ti + 1 - nbase)] = BkV(140, 136, 128, T_BUILD, Hash(x, y, 1, h), 3);
				if (((x + y) % 4) < 2) col[(size_t)(Ti + 2 - nbase)] = BkV(122, 118, 112, T_BUILD, Hash(x, y, 2, h), 3);
			}
			if (it != ex.end()) for (const Vox& v : it->second) {
				const int kz = v.z - nbase; if (kz < 0) continue;
				if (kz >= (int)col.size()) col.resize((size_t)kz + 1, 0u);
				if ((v.v >> 24) == T_WATER || (col[(size_t)kz] >> 24) == 0 || v.z > Ti) col[(size_t)kz] = v.v;
			}
			if (PutColumnRaw(fld, col.data(), (int)col.size(), nbase, Ti)) written++;
		}
		InterlockedExchangeAdd(&c_cols, written);
		// Haeuser (Kultur 1: Marker -> native Tueren, Fenster, Laternen, Betten, Tische, Regale)
		int okH = 0;
		static thread_local HouseModel* hmBuf = nullptr;
		if (!hmBuf) hmBuf = new HouseModel();
		for (const HouseP& hp : p.houses) {
			MakeHouse(*hmBuf, hp.kind, hp.seed);
			if (LabBridge::StampInPlace(hmBuf->s, X0 + hp.bx, Y0 + hp.by, deck + 1, hp.rot, 1, 1, zone) > 0) okH++; else InterlockedIncrement(&c_fail);
			if (hp.kind == H_SHOP && hmBuf->vendor) {
				float vx, vy; ModelToWorld(hp.rot, hp.bx, hp.by, hp.msx - 1, hp.msy - 1, (float)hmBuf->vx, (float)hmBuf->vy, &vx, &vy);
				City::AddExternalPost(0, X0 + (int)vx, Y0 + (int)vy, deck + 2, 0x80 + (int)(hp.seed % 5u));
			}
		}
		InterlockedExchangeAdd(&c_houses, okH);
		// Objekte
		int okO = 0;
		for (const ObjP& o : p.objs) if (City::PushObject(zone, o.type, X0 + o.x, Y0 + o.y, deck + o.dz, o.orient, o.sx, o.sy, o.sz)) okO++; else InterlockedIncrement(&c_fail);
		{   // Taxi-Haendler steht auf dem Deck: Laterne daneben
			int lx, ly; UV(p, kTowerU + (int)kTowerR + 3, -4, &lx, &ly);
			if (City::PushObject(zone, 0x32, X0 + lx + 0.5f, Y0 + ly + 0.5f, deck + kPlatH + 1, 0, 1.0f, 1.0f, 4.0f)) okO++;
		}
		InterlockedExchangeAdd(&c_objs, okO);
		// Pflanzen: vorhandene auf die neue Oberflaeche, dazu Blumen und Gras auf freien Flaechen
		FixPlantsRaw(zone, X0, Y0, T.data(), p.mask.data());
		int np = 0;
		for (int y = 128 - kR; y <= 128 + kR; y++) for (int x = 128 - kR; x <= 128 + kR; x++) {
			const int i = x + y * 256;
			if (p.mask[(size_t)i] != C_FREE || D2(x, y) > (kR - 3) * (kR - 3)) continue;
			const uint32_t hp = Hash(X0 + x, Y0 + y, 0x9147, h) % 1000u;
			if (hp >= 45u) continue;
			static const int kGrass[3] = { 2, 3, 4 }, kFlower[5] = { 0, 1, 20, 21, 11 };
			const int type = hp < 26u ? kGrass[hp % 3u] : kFlower[hp % 5u];
			const float scale = (hp < 26u ? 0.075f : 0.10f) * (0.9f + (hp % 5u) * 0.05f);   // wie nativ: Gras 0.075, Blumen 0.1
			if (PushPlantRaw(zone, type, X0 + x, Y0 + y, deck + 1, scale, (float)(hp * 37u % 360u))) np++;
		}
		InterlockedExchangeAdd(&c_plants, np);
		// Keine feindlichen Spawns im Dorf
		InterlockedExchangeAdd(&c_scrub, City::ScrubCircle(zone, (float)cx, (float)cy, (float)(kRT + 12)));
		City::AddGuardCircle(cx, cy, (float)(kRT + 16));
		// Bewohner als native Spawn-Datensaetze (2026-11-10): werden im Spiel UND im Server zu Kreaturen wie native
		// Dorfbewohner (Feindlichkeit 3 = ansprechbar, Rasse Mensch/Zwerg im Wechsel, Leine 30 Bloecke um die Tuer)
		{
			static const int kRaces[4] = { 2, 3, 9, 10 };
			int k = 0;
			for (const HouseP& hp : p.houses) {
				if (hp.kind != H_HOME && hp.kind != H_INN) continue;
				if (Dungeons::AddSpawn(zone, zx, zy, kRaces[k % 4], 3, 1, X0 + hp.doorX, Y0 + hp.doorY, deck + 1, 30.0f)) InterlockedIncrement(&c_residents);
				if (++k >= 10) break;
			}
		}
		// Register
		Village v;
		v.seed = seed; v.cx = cx; v.cy = cy; v.deck = deck;
		v.npcX = X0 + p.npcX; v.npcY = Y0 + p.npcY; v.npcZ = deck + kPlatH + 1;
		v.dockX = X0 + p.dockX; v.dockY = Y0 + p.dockY; v.dockZ = deck + kPlatH + 1;
		int px, py; UV(p, kPlatMid, 0, &px, &py); v.platX = X0 + px; v.platY = Y0 + py;
		for (const HouseP& hp : p.houses) if (hp.kind == H_HOME || hp.kind == H_INN) v.doors.push_back(std::make_pair(X0 + hp.doorX, Y0 + hp.doorY));
		bool known = false;
		{
			Cw::Sperre::Halter l(g_sperre);
			for (const Village& q : g_villages) if (q.seed == seed && q.cx == cx && q.cy == cy) known = true;
			if (!known) g_villages.push_back(v);
			std::ostringstream o; o << "Bergdorf (" << cx << ", " << cy << ") Deck " << deck << ": " << okH << "/" << p.houses.size() << " Haeuser, " << okO << " Objekte, " << written << " Saeulen";
			g_last = o.str();
		}
		InterlockedIncrement(&c_stamped);
		Tracking::Note(Tracking::T_VILLAGE, "Bergdorf", cx, cy, deck, seed);
		if (!known) std::cout << "[Bergdorf] " << g_last << std::endl;
	}
	static void StampSEH(const void* world, void* zone, int zx, int zy, bool forced, bool* ok) {
		CW_TRY { StampImpl(world, zone, zx, zy, forced); *ok = true; } CW_EXCEPT { InterlockedIncrement(&c_fail); *ok = false; }
	}
	bool StampForced(const void* world, void* zone, int zx, int zy) {               // Testwelt: ohne Raster/Meer/Orts-Pruefung
		if (!world || !zone) return false;
		const LONG before = c_stamped; bool ok = false; StampSEH(world, zone, zx, zy, true, &ok);
		return ok && c_stamped != before;
	}
	int ModelCount() { return 6; }
	std::string ModelAt(int i, Lab::Structure& out) {
		static const int kinds[6] = { H_HOME, H_HOME, H_INN, H_SMITH, H_WEAVER, H_CARPENTER };
		static const char* names[6] = { "Berghaus", "Berghaus (gross)", "Gasthaus", "Dorfschmiede", "Weberei", "Zimmerei" };
		if (i < 0 || i >= 6) return std::string();
		HouseModel hm; MakeHouse(hm, kinds[i], i == 1 ? 0x12345u : 0x9876u);
		out = hm.s; return names[i];
	}
	bool ZoneStamp(const void* world, void* zone, int zx, int zy, bool allowed) {
		if (!world || !zone || !allowed) return false;
		if (!Cw::Schalter::Get("bergdorf", true)) return false;
		cube::GameController* gc = (cube::GameController*)((uint8_t*)world - 0x2E4);   // nur fuer den Rasterhash (liest World+0x800188)
		if (!MountainVillage::IsVillageSiteZone(gc, zx, zy)) return false;
		const LONG before = c_stamped;
		bool ok = false; StampSEH(world, zone, zx, zy, false, &ok);
		return ok && c_stamped != before;
	}

	// ---- Spielthread ---------------------------------------------------------------------------------------------------
	void Tick(cube::GameController* gc) {
		if (!gc || !gc->local_player) return;
		static DWORD last = 0; const DWORD now = GetTickCount();
		if (now - last < 1000) return;
		last = now;
		AdventureMod::TrackResult me = AdventureMod::TrackPlayer(gc); if (!me.found) return;
		const int64_t px = me.pos.blockX, py = me.pos.blockY;
		const uint32_t seed = Cw::Spiel::ErzeugungsSamenGc(gc);
		{
			Cw::Sperre::Halter l(g_sperre);                                                              // Weltwechsel: Doerfer anderer Welten vergessen
			g_villages.erase(std::remove_if(g_villages.begin(), g_villages.end(), [&](const Village& q) { return q.seed != seed; }), g_villages.end());
		}
		std::vector<Village> work;
		{ Cw::Sperre::Halter l(g_sperre); work = g_villages; }
		for (size_t i = 0; i < work.size(); i++) {
			Village& v = work[i];
			const long long dx = v.cx - px, dy = v.cy - py, d2 = dx * dx + dy * dy;
			bool res = v.residents; DWORD ls = v.lastSpawn;
			// Taxi-Posten: jede Sekunde melden -- doppelte ignoriert AirshipTaxi, nach einem Neuladen (Posten geleert) kommt er wieder
			if (d2 < 6000LL * 6000LL) AirshipTaxi::AddLandingPost(gc, v.cx, v.cy, v.npcX, v.npcY, v.npcZ, v.dockX, v.dockY, v.dockZ, 2);
			// Eigener Haendler (WanderingMerchant, voller Katalog) auf dem Dorfplatz: fester Posten, jede Sekunde gemeldet
			// (doppelte ignoriert WanderingMerchant). Gesetzt und nach Tod/Neuladen neu gesetzt wird er dort im Tick.
			if (d2 < 6000LL * 6000LL) {
				const int64_t U = 65536;
				AdventureMod::SpawnMerchantAt(gc, Vector3<int64_t>((int64_t)v.cx * U, (int64_t)(v.cy - kPlaza + 4) * U, (int64_t)(v.deck + 2) * U));
			}
			if (d2 < 150LL * 150LL && LabBridge::ZoneAt(gc, v.cx >> 8, v.cy >> 8)) {
				// Bewohner: einmal je Sitzung, erneut, wenn keiner mehr da ist (z. B. vom Spiel entlassen)
				int alive = 0;
				for (uint64_t g : v.guids) { int64_t x, y, z; if (MobLab::CreaturePos(gc, g, &x, &y, &z)) alive++; }
				if (false && (!res || alive == 0) && now - ls > 60000) {           // 2026-11-10: Bewohner kommen als Spawn-Datensaetze mit der Zone
					const int64_t U = 65536;
					static const cube::Creature::Race kRace[4] = { cube::Creature::Race::HumanMale, cube::Creature::Race::HumanFemale, cube::Creature::Race::DwarfMale, cube::Creature::Race::DwarfFemale };
					std::vector<uint64_t> gs;
					const size_t nRes = std::min<size_t>(8, v.doors.size());
					for (size_t k = 0; k < nRes; k++) {
						Vector3<int64_t> pos((int64_t)v.doors[k].first * U, (int64_t)v.doors[k].second * U, (int64_t)(v.deck + 2) * U);
						cube::Creature* c = cube::util::SpawnMonster(pos, kRace[k % 4], cube::util::Hostility::Talkable, 250);
						if (!c) continue;
						cube::util::SetAggroRadius(c, cube::util::kNativeAggroRadius);
						cube::util::AttachRandomWalk(c, pos.X, pos.Y);
						gs.push_back((uint64_t)c->GUID);
						InterlockedIncrement(&c_residents);
					}
					res = true; ls = now;
					Cw::Sperre::Halter l(g_sperre);
					for (Village& q : g_villages) if (q.cx == v.cx && q.cy == v.cy) { q.guids = gs; }
				}
			}
			Cw::Sperre::Halter l(g_sperre);
			for (Village& q : g_villages) if (q.cx == v.cx && q.cy == v.cy) { q.residents = res; q.lastSpawn = ls; }
		}
	}

	std::string Status() {
		std::ostringstream o;
		size_t n; std::string last;
		{ Cw::Sperre::Halter l(g_sperre); n = g_villages.size(); last = g_last; }
		o << "Bergdorf (mit der Zone): " << c_stamped << " gestempelt, " << n << " bekannt; " << c_houses << " Haeuser, " << c_objs << " Objekte, "
		  << c_cols << " Saeulen, " << c_plants << " Pflanzen, " << c_residents << " Bewohner, " << c_scrub << " Feind-Spawns entfernt. Ausgelassen: "
		  << c_skipOcean << " Meer, " << c_skipWater << " Wasser, " << c_skipNative << " native Orte, " << c_skipCity << " Stadt. Fehler " << c_fail << ", Speicher " << c_allocFail << ".";
		if (!last.empty()) o << "\r\nZuletzt: " << last;
		return o.str();
	}
}
