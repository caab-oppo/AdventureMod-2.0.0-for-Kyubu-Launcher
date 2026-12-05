#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Welt.cpp -- siehe Welt.h.
#include "Welt.h"
#include "Adresse.h"
#include "Hilfen.h"
#include "Seh.h"
#include "Spiel.h"
#include "../Spiel/cwsdk.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include <windows.h>

namespace Cw {
	namespace Welt {
		namespace {
			LPCRITICAL_SECTION WeltCs(void* welt) { return (LPCRITICAL_SECTION)((uint8_t*)welt + kWeltSperre); }
			LPCRITICAL_SECTION BlockCs(void* welt) { return (LPCRITICAL_SECTION)((uint8_t*)welt + kBlockSperre); }
			typedef void (__fastcall* SpDtor_t)(void* sp, void* edx, int flag);
			void ListeLeeren(uint8_t* lst) {
				uint8_t* head = *(uint8_t**)lst; if (!head) return;
				*(uint8_t**)(head + 0) = head; *(uint8_t**)(head + 4) = head; *(uint32_t*)(lst + 4) = 0;
			}
			void VektorLeeren(uint8_t* v) { *(uint8_t**)(v + 4) = *(uint8_t**)v; }
			typedef uint8_t* (__stdcall* ColData_t)(int x, int y, int z, void* zone);   // world_getColumnData
		}

		// ---- Zonen und Saeulen ----
		cube::Zone* HoleZone(void* welt, int zx, int zy) {
			if (!welt) return nullptr;
			CW_TRY { return ((cube::World*)welt)->GetZone(zx, zy); }
			CW_EXCEPT { return nullptr; }
		}
		uint8_t* Felder(const void* zone) { return LiesZeiger(zone, kZoneFelder); }
		bool SaeuleAn(const void* zone, int x, int y, int* basisZ, int* anzahl) {
			CW_TRY {
				uint8_t* b = *(uint8_t**)((const uint8_t*)zone + kZoneFelder);
				if (!b) return false;
				uint8_t* c = b + ((x & 255) + (y & 255) * 256) * kSaeuleGroesse;
				*basisZ = *(int*)(c + 0x10); *anzahl = *(int*)(c + 0x1C);
				return true;
			} CW_EXCEPT { return false; }
		}
		bool Oberkante(const void* zone, int x, int y, int* h) {
			int basis = 0, n = 0;
			if (!SaeuleAn(zone, x, y, &basis, &n)) return false;
			*h = basis + n;
			return *h > -4096 && *h < 4096;
		}
		bool SaeuleLesen(const uint8_t* feld, int* basisZ, int* anzahl, const uint32_t** bloecke) {
			CW_TRY { *basisZ = *(const int*)(feld + 0x10); *bloecke = *(const uint32_t* const*)(feld + 0x18); *anzahl = *(const int*)(feld + 0x1C); return *anzahl >= 0 && *anzahl < 8192; }
			CW_EXCEPT { return false; }
		}
		bool SaeuleSetzen(uint8_t* feld, const uint32_t* bloecke, int n, int basisZ, int bodenZ) {
			CW_TRY {
				uint32_t* nb = (uint32_t*)Spiel::Neu((size_t)n * 4); if (!nb) return false;
				memcpy(nb, bloecke, (size_t)n * 4);
				void* alt = *(void**)(feld + 0x18);
				*(int*)(feld + 0x10) = basisZ; *(int*)(feld + 0x14) = bodenZ; *(void**)(feld + 0x18) = nb; *(int*)(feld + 0x1C) = n;
				if (alt) Spiel::LoescheFeld(alt);
				return true;
			} CW_EXCEPT { return false; }
		}
		bool KanalSaeule(uint8_t* feld, int zg) {
			int base = 0, n = 0; const uint32_t* bl = nullptr;
			if (!feld || !SaeuleLesen(feld, &base, &n, &bl) || (n > 0 && !bl)) return false;
			const int top = base + n - 1, bett = zg - 3;
			const uint32_t felsBett = BlockFarbe(104, 100, 96, 3), wasser = BlockFarbe(70, 120, 190, 2), unten = BlockFarbe(118, 112, 106, 1);
			std::vector<uint32_t> alt((size_t)std::max(n, 0));
			if (n > 0) {
				volatile bool ok = false;
				CW_TRY { memcpy(alt.data(), bl, (size_t)n * 4); ok = true; } CW_EXCEPT { ok = false; }
				if (!ok) return false;
			}
			auto Alt = [&](int z) -> uint32_t { return (z >= base && z <= top) ? alt[(size_t)(z - base)] : 0u; };
			auto Bauwerk = [&](uint32_t b) { const uint32_t t = b >> 24; return (t & 0x40) != 0 && (t & 0x1F) != 0 && (t & 0x1F) != 2; };
			int oben = zg - 1;                                              // hoechster bleibender Block
			for (int z = top; z >= zg; z--) if (Bauwerk(Alt(z))) { oben = z; break; }
			const int nb = std::min(base, bett);
			std::vector<uint32_t> neu((size_t)(oben - nb + 1), 0u);
			for (int z = nb; z <= oben; z++) {
				const uint32_t a = Alt(z); uint32_t v;
				if (z < bett) v = z < base ? unten : a;                      // unter dem Bett: unveraendert
				else if (z == bett) v = Bauwerk(a) ? a : felsBett;
				else if (z <= zg - 1) v = Bauwerk(a) ? a : wasser;
				else v = Bauwerk(a) ? a : 0u;
				neu[(size_t)(z - nb)] = v;
			}
			return SaeuleSetzen(feld, neu.data(), (int)neu.size(), nb, bett);
		}
		bool WasserFuellen(uint8_t* feld, int zlo, int zhi) {
			int base = 0, n = 0; const uint32_t* bl = nullptr;
			if (!feld || zhi < zlo || !SaeuleLesen(feld, &base, &n, &bl) || (n > 0 && !bl)) return false;
			std::vector<uint32_t> alt((size_t)std::max(n, 0));
			if (n > 0) {
				volatile bool ok = false;
				CW_TRY { memcpy(alt.data(), bl, (size_t)n * 4); ok = true; } CW_EXCEPT { ok = false; }
				if (!ok) return false;
			}
			const int nb = std::min(base, zlo), top = std::max(base + n - 1, zhi);
			const uint32_t wasser = BlockFarbe(70, 120, 190, 2);
			std::vector<uint32_t> neu((size_t)(top - nb + 1), 0u);
			for (int z = nb; z <= top; z++) {
				const uint32_t a = (z >= base && z < base + n) ? alt[(size_t)(z - base)] : 0u;
				neu[(size_t)(z - nb)] = ((a >> 24) & 0x1F) == 0 && z >= zlo && z <= zhi ? wasser : a;
			}
			int boden = *(const int*)(feld + 0x14);
			return SaeuleSetzen(feld, neu.data(), (int)neu.size(), nb, boden);
		}
		uint32_t BlockFarbe(int r, int g, int b, int t) {
			auto c = [](int x) { return (uint32_t)std::max(1, std::min(254, x)); };
			return c(r) | (c(g) << 8) | (c(b) << 16) | ((uint32_t)t << 24);
		}
		int ZoneLeeren(void* zone) {
			uint8_t* z = (uint8_t*)zone;
			int n = 0;
			CW_TRY {
				uint8_t** b = *(uint8_t***)(z + 0x18); uint8_t** e = *(uint8_t***)(z + 0x1C);
				if (b && e >= b && e - b <= 4096) {
					for (uint8_t** p = b; p < e; ++p) if (*p) { ((SpDtor_t)(*(void***)*p)[0])(*p, nullptr, 1); n++; }
					*(uint8_t***)(z + 0x1C) = b;
				}
				*(int*)(z + 0xA0) = 0;
				ListeLeeren(z + 0x04);
				VektorLeeren(z + 0x0C); VektorLeeren(z + 0x24); VektorLeeren(z + 0x30); VektorLeeren(z + 0x3C); VektorLeeren(z + 0x48); VektorLeeren(z + 0x88);
				uint8_t* zellen = *(uint8_t**)(z + 0xAC);
				if (zellen) for (int i = 0; i < 1024; i++) ListeLeeren(zellen + i * 8);
			} CW_EXCEPT { return -2; }
			return n;
		}

		// ---- Oberflaeche aus der Zone ----
		uint8_t* VoxelDaten(void* zone, int x, int y, int z) { return ((ColData_t)(Adr(0x42F7E0)))(x, y, z, zone); }
		bool ZoneOberflaeche(void* zone, int x, int y, int* z, uint8_t* typ, uint8_t* rgb) {
			int oben;
			if (!Oberkante(zone, x, y, &oben)) return false;
			CW_TRY {
				for (int zz = oben - 1; zz > oben - 400; zz--) {
					uint8_t* v = VoxelDaten(zone, x, y, zz);
					if (!v) return false;
					uint8_t t = v[3] & 0x1F;
					if (t == 0) continue;
					if (t == 2) return false;                                   // Wasser
					*z = zz; *typ = t;
					if (rgb) { rgb[0] = v[0]; rgb[1] = v[1]; rgb[2] = v[2]; }
					return true;
				}
			} CW_EXCEPT {}
			return false;
		}

		// ---- Bloecke der Welt ----
		bool BlockLesen(void* welt, int x, int y, int z, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& t) {
			CW_TRY {
				BlockColor* c = ((cube::World*)welt)->GetBlock(x, y, z, (cube::Zone*)nullptr);
				if (!c || c->Type == 0) return false;
				r = c->Red; g = c->Green; b = c->Blue; t = c->Type;
				return true;
			} CW_EXCEPT { return false; }
		}
		bool BlockSetzen(void* welt, int x, int y, int z, uint8_t r, uint8_t g, uint8_t b, uint8_t t) {
			CW_TRY { BlockColor col(r, g, b, t); ((cube::World*)welt)->SetBlock(x, y, z, &col, (cube::Zone*)nullptr); return true; }
			CW_EXCEPT { return false; }
		}
		int ObersterBlock(void* welt, int x, int y, int zOben, int zUnten, int schritt, int keiner, int typMaske) {
			CW_TRY {
				for (int z = zOben; z >= zUnten; z -= schritt) {
					BlockColor* c = ((cube::World*)welt)->GetBlock(x, y, z, (cube::Zone*)nullptr);
					if (c && (c->Type & typMaske) != 0) return z;
				}
			} CW_EXCEPT {}
			return keiner;
		}

		// ---- Chunks ----
		int ChunksNeuMeshen(cube::GameController* gc, int cxLo, int cxHi, int cyLo, int cyHi) {
			CW_TRY {
				uint32_t n = gc->chunk_count_to_be_sqaured;
				if (n == 0 || n > 128) return 0;
				cube::Chunk* ch = gc->chunks;
				if (!ch) return 0;
				int treffer = 0;
				for (uint32_t i = 0; i < n * n; i++) {
					uint8_t* c = (uint8_t*)&ch[i];
					int cx = *(int*)(c + 0x18), cy = *(int*)(c + 0x1C);
					if (cx >= cxLo && cx <= cxHi && cy >= cyLo && cy <= cyHi) { ch[i].needs_update = 1; treffer++; }
				}
				return treffer;
			} CW_EXCEPT { return 0; }
		}

		// ---- Weltsperren ----
		void WeltSperren(void* welt) { CW_TRY { EnterCriticalSection(WeltCs(welt)); } CW_EXCEPT {} }
		void WeltFreigeben(void* welt) { CW_TRY { LeaveCriticalSection(WeltCs(welt)); } CW_EXCEPT {} }
		void BlockSperren(void* welt) { CW_TRY { EnterCriticalSection(BlockCs(welt)); } CW_EXCEPT {} }
		void BlockFreigeben(void* welt) { CW_TRY { LeaveCriticalSection(BlockCs(welt)); } CW_EXCEPT {} }
		void BeideSperren(void* welt) { CW_TRY { EnterCriticalSection(WeltCs(welt)); EnterCriticalSection(BlockCs(welt)); } CW_EXCEPT {} }
		void BeideFreigeben(void* welt) { CW_TRY { LeaveCriticalSection(BlockCs(welt)); LeaveCriticalSection(WeltCs(welt)); } CW_EXCEPT {} }
		bool WeltBetreten(void* welt) { CW_TRY { EnterCriticalSection(WeltCs(welt)); return true; } CW_EXCEPT { return false; } }
		bool WeltVersuchen(void* welt) { CW_TRY { return TryEnterCriticalSection(WeltCs(welt)) != 0; } CW_EXCEPT { return false; } }
		void WeltVerlassen(void* welt) { CW_TRY { LeaveCriticalSection(WeltCs(welt)); } CW_EXCEPT {} }

		// ---- Lage und Richtung ----
		void ModellZuWelt(int rot, int sx, int sy, int mx, int my, int ox, int oy, int* wx, int* wy) {
			switch (rot & 3) {
				case 0: *wx = ox + mx; *wy = oy + my; break;
				case 1: *wx = ox + my; *wy = oy + (sx - mx) - 1; break;
				case 2: *wx = ox + (sx - mx) - 1; *wy = oy + (sy - my) - 1; break;
				default: *wx = ox + (sy - my) - 1; *wy = oy + mx; break;
			}
		}
		const char* Himmelsrichtung(int dx, int dy, bool kurz) {
			double a = std::atan2((double)dy, (double)dx) * 180.0 / 3.14159265;   // +X = Ost, +Y = Nord
			static const char* lang[8] = { "Ost", "Nordost", "Nord", "Nordwest", "West", "Suedwest", "Sued", "Suedost" };
			static const char* kurzf[8] = { "O", "NO", "N", "NW", "W", "SW", "S", "SO" };
			const int i = (int)std::floor((a + 22.5 + 360.0) / 45.0) % 8;
			return kurz ? kurzf[i] : lang[i];
		}
	}
}
