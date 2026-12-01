// formeltest.cpp -- prueft Cw/BauFormel.h gegen die ALTEN Formeln (woertliche Kopien aus dem Stand vor Cw::Bau).
// Bau: g++ -std=c++20 -O2 -I AdventureSDK Werkzeuge/formeltest.cpp -o /tmp/formeltest && /tmp/formeltest
#include "Cw/BauFormel.h"
#include <cstdio>
#include <cstdint>
#include <random>
namespace Alt {
	uint32_t BiomeGenHash(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
		uint32_t h = 0x811C9DC5u; uint32_t v[4] = { a, b, c, d };
		for (int i = 0; i < 4; i++) { uint32_t k = v[i] * 0xCC9E2D51u; k = (k << 15) | (k >> 17); k *= 0x1B873593u; h ^= k; h = (h << 13) | (h >> 19); h = h * 5 + 0xE6546B64u; }
		h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16; return h;
	}
	uint32_t CityHash(int x, int y, int z, uint32_t s) {
		uint32_t h = s ^ (uint32_t)x * 0x8DA6B343u ^ (uint32_t)y * 0xD8163841u ^ (uint32_t)z * 0xCB1AB31Fu;
		h ^= h >> 13; h *= 0x85EBCA6Bu; h ^= h >> 16; h *= 0xC2B2AE35u; h ^= h >> 15; return h;
	}
	uint32_t DungeonHash(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
		uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu ^ c * 0xC2B2AE35u ^ d * 0x27D4EB2Fu;
		h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15; return h;
	}
	uint32_t AetherH(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
		uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u ^ (c + 0x165667B1u) * 0xC2B2AE3Du ^ d * 0x27D4EB2Fu;
		h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15; return h;
	}
	uint32_t ZoneHash(uint32_t seed, int zx, int zy) {   // MSVC: int-Produkt modulo 2^32
		uint32_t h = (uint32_t)(int32_t)((int64_t)zx * 73856093) ^ (uint32_t)(int32_t)((int64_t)zy * 19349663) ^ (seed * 83492791u);
		h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return h;
	}
	int FloorDiv(int a, int b) { int q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) q--; return q; }
	bool IsVillageZoneRaw(uint32_t seed, int zx, int zy) {
		int cgx = FloorDiv(zx, 44), cgy = FloorDiv(zy, 44);
		uint32_t h = ZoneHash(seed, cgx * 2 + 12345, cgy * 2 - 6789);
		int jx = (int)(h % 5) - 2, jy = (int)((h >> 8) % 5) - 2;
		return zx == cgx * 44 + 22 + jx && zy == cgy * 44 + 22 + jy;
	}
	bool Raster(int zx, int zy, int G, uint32_t salz, uint32_t seed) {
		const int gx = zx >= 0 ? zx / G : -((-zx + G - 1) / G), gy = zy >= 0 ? zy / G : -((-zy + G - 1) / G);
		const uint32_t h = BiomeGenHash((uint32_t)gx, (uint32_t)gy, salz, seed);
		return zx == gx * G + (int)(h % G) && zy == gy * G + (int)((h >> 4) % G);
	}
}
int main() {
	std::mt19937 r(12345); long n = 0, f = 0;
	auto R = [&]() { return (uint32_t)r(); };
	for (int i = 0; i < 2000000; i++) {
		uint32_t a = R(), b = R(), c = R(), d = R(); int x = (int)R(), y = (int)R(), z = (int)R();
		n += 5;
		f += Alt::BiomeGenHash(a, b, c, d) != Cw::Bau::Formel::Murmur(a, b, c, d);
		f += Alt::CityHash(x, y, z, a) != Cw::Bau::Formel::Stadt(x, y, z, a);
		f += Alt::DungeonHash(a, b, c, d) != Cw::Bau::Formel::Dungeon(a, b, c, d);
		f += Alt::AetherH(a, b, c, d) != Cw::Bau::Formel::Aether(a, b, c, d);
		f += Alt::ZoneHash(a & 0x7FFF, x, y) != Cw::Bau::Formel::Raster(a & 0x7FFF, x, y);
	}
	for (uint32_t seed = 0; seed < 32768; seed += 97)
		for (int zx = 32000; zx < 33600; zx += 7) for (int zy = 32700; zy < 32900; zy += 3) {
			n += 3;
			f += Alt::IsVillageZoneRaw(seed, zx, zy) != Cw::Bau::Formel::IstDorfZone(seed, zx, zy);
			int gx, gy; uint32_t h = Cw::Bau::Formel::RasterHash(zx, zy, 3, 0x7E3B1E5u, seed, &gx, &gy);
			f += Alt::Raster(zx, zy, 3, 0x7E3B1E5u, seed) != Cw::Bau::Formel::RasterGewaehlt(zx, zy, 3, h, gx, gy);
			h = Cw::Bau::Formel::RasterHash(-zx, zy, 8, 0xAE7B0E1u, seed, &gx, &gy);
			f += Alt::Raster(-zx, zy, 8, 0xAE7B0E1u, seed) != Cw::Bau::Formel::RasterGewaehlt(-zx, zy, 8, h, gx, gy);
		}
	printf("Formeltest: %ld Vergleiche, %ld Abweichungen\n", n, f);
	return f ? 1 : 0;
}
