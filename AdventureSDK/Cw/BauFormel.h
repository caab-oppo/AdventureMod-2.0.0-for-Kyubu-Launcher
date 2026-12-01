#pragma once
// ============================================================================
// Cw/BauFormel.h -- die Ortsformeln der Bauwerke (Hash- und Rasterfunktionen).
//
// Jede Funktion ist ein WOERTLICHER Nachbau der bisherigen Formel aus dem
// jeweiligen Baustein. Davon haengt ab, dass Staedte, Doerfer, Tempel und
// Dungeons in bestehenden Welten an denselben Stellen stehen. Deshalb gilt:
//   * nichts vereinfachen, nichts zusammenlegen, Reihenfolge der Argumente
//     je Aufrufer beibehalten (die Familien legen den Samen an verschiedene
//     Stellen);
//   * jede Aenderung hier mit Werkzeuge/formeltest.cpp gegen die alten
//     Formeln pruefen.
// Herkunft: Doku/BAU_BESTAND.md, Abschnitt 1.2.
// ============================================================================
#include <cstdint>
#include <string>

namespace Cw {
namespace Bau {
namespace Formel {
	// (A) Murmur-artig ueber vier Woerter; frueher BiomeGen::Hash. Biome, kleine Tempel, Portale, Zonenmodelle,
	// Hangbaeume, Biompflanzen, Biom-Dungeons.
	inline uint32_t Murmur(uint32_t a, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0) {
		uint32_t h = 0x811C9DC5u;
		uint32_t v[4] = { a, b, c, d };
		for (int i = 0; i < 4; i++) {
			uint32_t k = v[i] * 0xCC9E2D51u; k = (k << 15) | (k >> 17); k *= 0x1B873593u;
			h ^= k; h = (h << 13) | (h >> 19); h = h * 5 + 0xE6546B64u;
		}
		h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
		return h;
	}
	// (B) frueher CityModels::Hash. Staedte (Art bei "zufaellig"), Stadtplaene, Bergdorf-Plan (VillageHash).
	inline uint32_t Stadt(int x, int y, int z, uint32_t s) {
		uint32_t h = s ^ (uint32_t)x * 0x8DA6B343u ^ (uint32_t)y * 0xD8163841u ^ (uint32_t)z * 0xCB1AB31Fu;
		h ^= h >> 13; h *= 0x85EBCA6Bu; h ^= h >> 16; h *= 0xC2B2AE35u; h ^= h >> 15;
		return h;
	}
	// (C) frueher Dungeons::Hash. Dungeon-Baukasten.
	inline uint32_t Dungeon(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
		uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu ^ c * 0xC2B2AE35u ^ d * 0x27D4EB2Fu;
		h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15; return h;
	}
	// (D) frueher Aether::H. Himmelswelt (Inseln, Titanen, Statuen).
	inline uint32_t Aether(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
		uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u ^ (c + 0x165667B1u) * 0xC2B2AE3Du ^ d * 0x27D4EB2Fu;
		h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15; return h;
	}
	// (E) frueher MountainVillage::ZoneHash (ohne das Lesen des Samens). Die Produkte rechnet das Original als int
	// (Ueberlauf modulo 2^32); hier gleichwertig ohne Vorzeichen.
	inline uint32_t Raster(uint32_t samen, int zx, int zy) {
		uint32_t h = ((uint32_t)zx * 73856093u) ^ ((uint32_t)zy * 19349663u) ^ (samen * 83492791u);
		h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
		return h;
	}
	// Zahl in [0, 1] aus den unteren 24 Bit (BauMathe::U, Aether::U01).
	inline float U01(uint32_t h) { return (float)(h & 0xFFFFFF) / 16777215.0f; }
	// FNV-1a 32 Bit ueber die Bytes (Dungeon-Salz: Ordnername wie geschrieben; Aether::Fnv).
	inline uint32_t Fnv1a(const std::string& s) { uint32_t h = 2166136261u; for (unsigned char c : s) { h ^= c; h *= 16777619u; } return h; }

	// ---- Bergdorf-Raster (frueher MountainVillage::IsVillageZoneRaw / VillageZoneForCell) ----
	const int kDorfZelle = 44;        // Zonen je Rasterzelle
	const int kDorfVersatz = 2;       // +-2 Zonen Versatz
	inline int Abrunden(int a, int b) { int q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) q--; return q; }
	inline void DorfZone(uint32_t samen, int cgx, int cgy, int* vzx, int* vzy) {
		const uint32_t h = Raster(samen, cgx * 2 + 12345, cgy * 2 - 6789);
		const int jx = (int)(h % (2 * kDorfVersatz + 1)) - kDorfVersatz;
		const int jy = (int)((h >> 8) % (2 * kDorfVersatz + 1)) - kDorfVersatz;
		*vzx = cgx * kDorfZelle + kDorfZelle / 2 + jx;
		*vzy = cgy * kDorfZelle + kDorfZelle / 2 + jy;
	}
	inline bool IstDorfZone(uint32_t samen, int zx, int zy) {
		int vx = 0, vy = 0;
		DorfZone(samen, Abrunden(zx, kDorfZelle), Abrunden(zy, kDorfZelle), &vx, &vy);
		return zx == vx && zy == vy;
	}

	// ---- Raster "eine Zone je G x G Zonen" (kleine Tempel G = 3, Aether-Portale G = 8) ----
	// h = Murmur(gx, gy, salz, samen); gewaehlt ist die Zone (gx*G + h % G, gy*G + (h >> 4) % G).
	inline uint32_t RasterHash(int zx, int zy, int G, uint32_t salz, uint32_t samen, int* gx, int* gy) {
		*gx = Abrunden(zx, G); *gy = Abrunden(zy, G);
		return Murmur((uint32_t)*gx, (uint32_t)*gy, salz, samen);
	}
	inline bool RasterGewaehlt(int zx, int zy, int G, uint32_t h, int gx, int gy) {
		return zx == gx * G + (int)(h % (uint32_t)G) && zy == gy * G + (int)((h >> 4) % (uint32_t)G);
	}
}
}
}
