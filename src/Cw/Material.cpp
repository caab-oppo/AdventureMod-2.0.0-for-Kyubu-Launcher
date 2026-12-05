#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Material.cpp -- natuerliche Oberflaechen (Beschreibung und Regel 15: Material.h). Reine Rechnung.
#include "Material.h"
#include "BauFormel.h"
#include <algorithm>
#include <cmath>

namespace Cw {
namespace Material {
	using Cw::Bauteile::Sicher;
	using Cw::Bauteile::Streuen;
	using Cw::Bauteile::Mischen;

	static uint32_t H(int x, int y, int z, uint32_t s) { return Cw::Bau::Formel::Stadt(x, y, z, s); }
	static float F01(uint32_t h) { return (float)(h & 0xFFFFFF) / 16777215.0f; }
	static int FloorDiv(int a, int b) { int q = a / b; return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q; }
	static float Glatt(float t) { return t * t * (3.0f - 2.0f * t); }

	float Zufall(int x, int y, int z, uint32_t salz) { return F01(H(x, y, z, salz)); }
	float Rauschen(float x, float y, float z, uint32_t salz) {
		const int xi = (int)std::floor(x), yi = (int)std::floor(y), zi = (int)std::floor(z);
		const float fx = Glatt(x - xi), fy = Glatt(y - yi), fz = Glatt(z - zi);
		float v[8];
		for (int i = 0; i < 8; i++) v[i] = Zufall(xi + (i & 1), yi + ((i >> 1) & 1), zi + ((i >> 2) & 1), salz);
		const float a = v[0] + (v[1] - v[0]) * fx, b = v[2] + (v[3] - v[2]) * fx, c = v[4] + (v[5] - v[4]) * fx, d = v[6] + (v[7] - v[6]) * fx;
		const float e = a + (b - a) * fy, f = c + (d - c) * fy;
		return e + (f - e) * fz;
	}
	float Fraktal(float x, float y, float z, uint32_t salz, int oktaven) {
		float sum = 0.0f, amp = 1.0f, norm = 0.0f, fr = 1.0f;
		for (int o = 0; o < oktaven; o++) {
			sum += amp * Rauschen(x * fr + 17.3f * o, y * fr + 5.9f * o, z * fr + 11.1f * o, salz + 101u * (uint32_t)o);
			norm += amp; amp *= 0.5f; fr *= 2.0f;
		}
		return norm > 0.0f ? sum / norm : 0.5f;
	}

	// ---- Paletten ----
	const Palette kGranit = { { { 104, 100, 96 }, { 118, 113, 107 }, { 132, 126, 118 }, { 144, 138, 128 } }, 4 };
	const Palette kSchiefer = { { { 60, 66, 78 }, { 72, 78, 90 }, { 84, 90, 100 }, { 84, 90, 100 } }, 3 };
	const Palette kSandstein = { { { 186, 168, 132 }, { 198, 180, 142 }, { 210, 192, 154 }, { 210, 192, 154 } }, 3 };
	const Palette kMarmor = { { { 206, 204, 198 }, { 220, 218, 212 }, { 232, 230, 224 }, { 232, 230, 224 } }, 3 };
	const Palette kKalk = { { { 190, 182, 166 }, { 204, 196, 178 }, { 216, 208, 190 }, { 216, 208, 190 } }, 3 };
	const Palette kBasalt = { { { 52, 52, 58 }, { 64, 64, 70 }, { 76, 76, 82 }, { 76, 76, 82 } }, 3 };
	const Palette kErde = { { { 92, 70, 48 }, { 108, 82, 56 }, { 124, 96, 64 }, { 124, 96, 64 } }, 3 };
	const Palette kGras = { { { 86, 116, 56 }, { 100, 132, 62 }, { 116, 146, 70 }, { 116, 146, 70 } }, 3 };
	const Palette kMoos = { { { 70, 104, 58 }, { 82, 120, 64 }, { 96, 136, 72 }, { 96, 136, 72 } }, 3 };
	const Palette kKies = { { { 134, 124, 108 }, { 148, 138, 122 }, { 160, 150, 134 }, { 160, 150, 134 } }, 3 };
	const Palette kSand = { { { 178, 160, 124 }, { 192, 174, 136 }, { 206, 188, 150 }, { 206, 188, 150 } }, 3 };
	const Palette kRuss = { { { 44, 42, 46 }, { 58, 56, 58 }, { 72, 68, 68 }, { 72, 68, 68 } }, 3 };
	const Palette kEiche = { { { 92, 64, 40 }, { 106, 74, 46 }, { 120, 86, 54 }, { 120, 86, 54 } }, 3 };
	const Palette kFichte = { { { 136, 100, 64 }, { 152, 114, 72 }, { 168, 128, 82 }, { 168, 128, 82 } }, 3 };
	const Palette kBrettHell = { { { 150, 112, 72 }, { 164, 124, 80 }, { 178, 136, 92 }, { 178, 136, 92 } }, 3 };
	const Palette kRindeP = { { { 74, 52, 34 }, { 88, 62, 40 }, { 102, 72, 46 }, { 102, 72, 46 } }, 3 };
	const Palette kZiegelrot = { { { 128, 52, 40 }, { 146, 62, 46 }, { 160, 72, 52 }, { 160, 72, 52 } }, 3 };
	const Palette kSchieferdach = { { { 50, 56, 68 }, { 60, 66, 78 }, { 70, 76, 88 }, { 70, 76, 88 } }, 3 };
	const Palette kSchindelP = { { { 96, 68, 46 }, { 110, 80, 54 }, { 124, 90, 60 }, { 124, 90, 60 } }, 3 };
	const Palette kStrohP = { { { 176, 150, 84 }, { 190, 164, 96 }, { 204, 178, 108 }, { 204, 178, 108 } }, 3 };
	const Palette kEisen = { { { 52, 52, 58 }, { 66, 66, 72 }, { 66, 66, 72 }, { 66, 66, 72 } }, 2 };
	const Palette kKupfer = { { { 120, 84, 60 }, { 146, 100, 66 }, { 146, 100, 66 }, { 146, 100, 66 } }, 2 };

	Farbe Aus(const Palette& p, float v) {
		v = std::max(0.0f, std::min(1.0f, v));
		if (p.n <= 1) return Sicher(p.t[0]);
		const float s = v * (float)(p.n - 1);
		const int i = std::min(p.n - 2, (int)std::floor(s));
		return Mischen(p.t[i], p.t[i + 1], s - (float)i);
	}
	Farbe Flecken(int x, int y, int z, uint32_t salz, const Palette& p, float masstab, int fein) {
		const float m = masstab > 0.5f ? masstab : 0.5f;
		float v = Fraktal((float)x / m, (float)y / m, (float)z / m, salz, 3);
		v = std::max(0.0f, std::min(1.0f, (v - 0.5f) * 1.9f + 0.5f));
		return Streuen(Aus(p, v), H(x, y, z, salz + 7u), fein);
	}

	// ---- Mauerwerk ----
	static float Jit(int k, int row, uint32_t salz) { return (Zufall(k, row, 3, salz + 31u) * 2.0f - 1.0f) * 1.2f; }
	float MauerTon(int u, int z, int tiefe, uint32_t salz, int hoehe, bool* fuge) {
		if (hoehe < 1) hoehe = 1;
		const int row = FloorDiv(z, hoehe);
		const int off = (int)(H(row, tiefe, 5, salz) % 9u);
		const int uu = u + off;
		const int k0 = FloorDiv(uu, 4);
		const float b0 = (float)(k0 * 4) + Jit(k0, row, salz), b1 = (float)((k0 + 1) * 4) + Jit(k0 + 1, row, salz);
		const int k = (float)uu < b0 ? k0 - 1 : ((float)uu >= b1 ? k0 + 1 : k0);
		const float start = (float)(k * 4) + Jit(k, row, salz);
		if (fuge) *fuge = ((float)uu < start + 1.0f && (float)uu >= start) || (z - row * hoehe) == 0;
		const float t = 0.6f * Zufall(k, row, tiefe, salz + 3u) + 0.4f * Fraktal((float)u * 0.22f, (float)z * 0.22f, (float)tiefe * 0.4f, salz + 9u, 2);
		return std::max(0.0f, std::min(1.0f, (t - 0.5f) * 1.5f + 0.5f));
	}
	Farbe Mauer(int u, int z, int tiefe, uint32_t salz, const Palette& p, int hoehe) {
		bool fuge = false;
		const float t = MauerTon(u, z, tiefe, salz, hoehe, &fuge);
		Farbe c = Aus(p, t);
		if (fuge) c = Mischen(c, Farbe{ 40, 38, 38 }, 0.09f);               // Fuge nur leicht dunkler: kein starkes Linienmuster
		return Streuen(c, H(u, z, tiefe, salz + 13u), 2);
	}

	// ---- Pflaster (Voronoi) ----
	const Pflasterart kPflasterGrau = { kGranit, { 70, 66, 62 }, { 78, 112, 60 }, 3.6f, 0.55f };
	const Pflasterart kPflasterBraun = { { { { 122, 108, 90 }, { 136, 122, 102 }, { 148, 134, 112 }, { 148, 134, 112 } }, 3 }, { 82, 70, 56 }, { 84, 114, 62 }, 3.4f, 0.6f };
	const Pflasterart kPflasterSchiefer = { kSchiefer, { 40, 42, 48 }, { 70, 100, 62 }, 3.2f, 0.55f };
	const Pflasterart kPflasterSand = { kSandstein, { 140, 124, 96 }, { 96, 124, 66 }, 3.8f, 0.5f };
	const Pflasterart kPflasterMarmor = { kMarmor, { 168, 166, 158 }, { 110, 140, 96 }, 4.6f, 0.45f };
	const Pflasterart kPflasterMoos = { { { { 86, 108, 84 }, { 98, 120, 92 }, { 110, 130, 100 }, { 110, 130, 100 } }, 3 }, { 58, 74, 52 }, { 70, 112, 56 }, 3.4f, 0.6f };
	const Pflasterart kPflasterRuss = { kRuss, { 28, 26, 28 }, { 60, 80, 54 }, 3.0f, 0.55f };
	const Pflasterart kPflasterHell = { { { { 168, 162, 152 }, { 180, 174, 164 }, { 192, 186, 176 }, { 192, 186, 176 } }, 3 }, { 128, 122, 112 }, { 100, 128, 84 }, 3.6f, 0.5f };

	static void Voronoi(float px, float py, float cell, uint32_t salz, float* d1, float* d2, int* ix1, int* iy1) {
		const int ix = (int)std::floor(px / cell), iy = (int)std::floor(py / cell);
		float b1 = 1e9f, b2 = 1e9f; int bx = 0, by = 0;
		for (int oy = -1; oy <= 1; oy++) for (int ox = -1; ox <= 1; ox++) {
			const int cx = ix + ox, cy = iy + oy;
			const float fx = ((float)cx + 0.12f + 0.76f * Zufall(cx, cy, 0, salz)) * cell, fy = ((float)cy + 0.12f + 0.76f * Zufall(cx, cy, 1, salz)) * cell;
			const float d = std::sqrt((px - fx) * (px - fx) + (py - fy) * (py - fy));
			if (d < b1) { b2 = b1; b1 = d; bx = cx; by = cy; } else if (d < b2) b2 = d;
		}
		*d1 = b1; *d2 = b2; *ix1 = bx; *iy1 = by;
	}
	Farbe Pflaster(int x, int y, uint32_t salz, const Pflasterart& a, float abn, float moos) {
		const float px = (float)x + 0.5f, py = (float)y + 0.5f;
		const float region = Rauschen(px * 0.04f, py * 0.04f, 0.0f, salz + 7u);
		const int skala = region < 0.38f ? 0 : (region > 0.64f ? 2 : 1);
		const float cell = a.groesse * (skala == 0 ? 0.72f : (skala == 2 ? 1.35f : 1.0f));
		float d1, d2; int ix, iy;
		Voronoi(px, py, cell, salz + 11u * (uint32_t)(skala + 1), &d1, &d2, &ix, &iy);
		const float rand = d2 - d1;
		const float fb = a.fuge_breite * (1.0f - 0.55f * abn);
		const float m = Fraktal(px * 0.17f, py * 0.17f, 2.0f, salz + 21u, 2);
		const uint32_t hh = H(x, y, 1, salz + 5u);
		if (rand < fb) {                                                     // Fuge: Erde, bei Moos auch gruen
			Farbe c = a.fuge;
			if (moos > 0.0f && m < moos * 0.95f) c = Mischen(c, a.moos, 0.85f);
			return Streuen(c, hh, 3);
		}
		float v = 0.62f * Zufall(ix, iy, skala, salz + 3u) + 0.38f * Fraktal(px * 0.1f, py * 0.1f, 0.0f, salz + 9u, 3);
		v = std::max(0.0f, std::min(1.0f, (v - 0.5f) * 1.6f + 0.5f + 0.2f * abn));
		if (rand < fb + 0.45f) v = std::max(0.0f, v - 0.14f);                // Steinkante leicht dunkler (rund gewoelbter Stein)
		Farbe c = Aus(a.stein, v);
		if (moos > 0.0f && m < moos * 0.30f && rand < fb + 1.3f) c = Mischen(c, a.moos, 0.55f);
		return Streuen(c, hh, 2);
	}

	// ---- Holz ----
	Farbe Holz(int x, int y, int z, uint32_t salz, const Palette& p, int achse) {
		const int c = achse == 0 ? y : (achse == 1 ? x : x + y), l = achse == 0 ? x : (achse == 1 ? y : z);
		const int k0 = FloorDiv(c, 3);
		const float b0 = (float)(k0 * 3) + (Zufall(k0, 1, 4, salz) * 2.0f - 1.0f) * 0.6f, b1 = (float)((k0 + 1) * 3) + (Zufall(k0 + 1, 1, 4, salz) * 2.0f - 1.0f) * 0.6f;
		const int k = (float)c < b0 ? k0 - 1 : ((float)c >= b1 ? k0 + 1 : k0);
		const float start = (float)(k * 3) + (Zufall(k, 1, 4, salz) * 2.0f - 1.0f) * 0.6f;
		const float len = 6.0f + 4.0f * Zufall(k, 2, 4, salz), off = Zufall(k, 3, 4, salz) * 11.0f;
		const int seg = (int)std::floor(((float)l + off) / len);
		float v = 0.5f * Zufall(k, 5, 4, salz + 1u) + 0.25f * Zufall(k, seg, 6, salz + 2u) + 0.25f * Rauschen((float)l * 0.13f, (float)c * 0.9f, (float)z * 0.3f, salz + 3u);
		v = std::max(0.0f, std::min(1.0f, (v - 0.5f) * 1.5f + 0.5f));
		if ((float)c < start + 1.0f && achse != 2) v = std::max(0.0f, v - 0.10f);
		return Streuen(Aus(p, v), H(x, y, z, salz + 4u), 2);
	}

	Farbe Boden(int x, int y, uint32_t salz, float gras, float kies) {
		const float n1 = Fraktal((float)x / 11.0f, (float)y / 11.0f, 0.0f, salz + 1u, 3), n2 = Fraktal((float)x / 5.0f + 31.0f, (float)y / 5.0f, 0.0f, salz + 2u, 3);
		const uint32_t hh = H(x, y, 9, salz + 3u);
		if (n1 < gras) return Streuen(Aus(kGras, n2), hh, 3);
		if (n2 < kies) return Streuen(Aus(kKies, n1), hh, 3);
		return Streuen(Aus(kErde, n2), hh, 3);
	}

	Farbe Dach(int x, int y, int z, int reihe, int pos, uint32_t salz, const Palette& p) {
		const float shift = Zufall(reihe, 0, 7, salz) * 2.0f;
		const int tile = (int)std::floor(((float)pos + shift) / 2.0f);
		float v = 0.55f * Zufall(tile, reihe, 8, salz + 1u) + 0.45f * Fraktal((float)x * 0.15f, (float)y * 0.15f, (float)z * 0.15f, salz + 2u, 2);
		v = std::max(0.0f, std::min(1.0f, (v - 0.5f) * 1.6f + 0.5f));
		return Streuen(Aus(p, v), H(x, y, z, salz + 3u), 2);
	}
}
}
