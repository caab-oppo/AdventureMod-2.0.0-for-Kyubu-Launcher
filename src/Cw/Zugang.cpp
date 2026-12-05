#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Zugang.cpp -- Treppen, Wendeltreppen, Tueren, Fenster und ihre Pruefung (Regeln: Zugang.h). Reine Rechnung.
#include "Zugang.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace Cw {
namespace Zugang {
	using Cw::Bauteile::Teil;
	using Cw::Bauteile::kTuer;
	using Cw::Bauteile::kFenster;
	using Cw::Bauteile::Streuen;
	namespace M = Cw::Material;

	static const int DX[4] = { 1, 0, -1, 0 }, DY[4] = { 0, 1, 0, -1 };
	static const float kPi = 3.14159265358979f, kTau = 6.28318530717959f;
	static void Zelle(int x, int y, int d, int p, int w, int* ox, int* oy) {
		*ox = x + DX[d] * p + (DY[d] != 0 ? 1 : 0) * w; *oy = y + DY[d] * p + (DX[d] != 0 ? 1 : 0) * w;
	}
	static bool Fehl(std::string* f, const char* t) { if (f) *f = t; return false; }
	static void LeereHoch(Raster& r, int x, int y, int zAb, int n) { for (int z = zAb; z < zAb + n; z++) r.Loesche(x, y, z); }
	static Farbe Stein(int x, int y, int z, uint32_t salz) { return M::Mauer(x + y, z, 0, salz, M::kGranit, 2); }
	static Farbe Tritt(int x, int y, int z, uint32_t salz, bool holz, int achse) { return holz ? M::Holz(x, y, z, salz, M::kEiche, achse) : Stein(x, y, z, salz); }
	static void Eintrag(Raster& r, int art, std::initializer_list<int> v) { Teil t; t.art = art; int i = 0; for (int a : v) if (i < 14) t.v[i++] = a; r.teile.push_back(t); }
	static void Boden(Raster& r, int x, int y, int z, uint32_t salz) { if (!r.Fest(x, y, z)) r.Setze(x, y, z, M::Flecken(x, y, z, salz, M::kGranit, 5.0f, 2)); }

	// =========================================================================================================
	// Gerade Treppe
	// =========================================================================================================
	bool Treppe(Raster& r, const TreppeSpec& s, std::string* fehler) {
		if (s.breite < 2) return Fehl(fehler, "Treppe: lichte Breite < 2");
		if (s.tiefe < 1 || s.tiefe > 2) return Fehl(fehler, "Treppe: Stufentiefe muss 1 oder 2 sein");
		if (s.podest < 2) return Fehl(fehler, "Treppe: Podest kuerzer als 2");
		if (s.hoehe < 2) return Fehl(fehler, "Treppe: Hoehe < 2");
		if (s.decke < 1) return Fehl(fehler, "Treppe: Decke < 1");
		const int d = s.richtung & 3, zO = s.zUnten + s.hoehe, pTop = (s.hoehe - 1) * s.tiefe;
		const int zUnten = s.zUnten;
		int cx, cy;
		// Podeste und Flurstreifen: Boden sichern, vier Bloecke frei
		auto Podest = [&](int p0, int p1, int zb) {
			for (int p = p0; p <= p1; p++) for (int w = 0; w < s.breite; w++) {
				Zelle(s.x, s.y, d, p, w, &cx, &cy); Boden(r, cx, cy, zb, s.salz); LeereHoch(r, cx, cy, zb + 1, kFrei);
			}
		};
		Podest(-s.podest - 1, -1, zUnten);                                   // unteres Podest + Flurstreifen dahinter
		Podest(pTop, pTop + s.podest, zO);                                   // oberes Podest + Flurstreifen dahinter
		// Stufen: Kern bis zur Oberkante, darueber vier frei (schneidet bei Bedarf die Decke ueber dem Treppenloch aus)
		for (int k = 1; k <= s.hoehe - 1; k++) for (int t = 0; t < s.tiefe; t++) {
			const int p = (k - 1) * s.tiefe + t;
			for (int w = 0; w < s.breite; w++) {
				Zelle(s.x, s.y, d, p, w, &cx, &cy);
				const int top = zUnten + k;
				for (int z = zUnten; z <= top; z++) r.Setze(cx, cy, z, z == top ? Tritt(cx, cy, z, s.salz, s.holz, (d & 1) ? 0 : 1) : Stein(cx, cy, z, s.salz + 1u));
				LeereHoch(r, cx, cy, top + 1, kFrei);
			}
		}
		// Gelaender am Treppenloch (nur dort, wo die Decke wirklich fehlt): beide Seiten und die Kante vor dem Loch
		if (s.gelaender) {
			const int kMin = std::max(1, s.hoehe - s.decke - 3), p0 = (kMin - 1) * s.tiefe, p1 = pTop - 1;
			const Farbe rail = M::Aus(M::kEiche, 0.2f);
			auto Rail = [&](int p, int w) {
				Zelle(s.x, s.y, d, p, w, &cx, &cy);
				if (r.Fest(cx, cy, zO) && !r.Fest(cx, cy, zO + 1)) r.Setze(cx, cy, zO + 1, Streuen(rail, Cw::Bauteile::Hash(cx, cy, zO, s.salz + 9u), 3));
			};
			for (int p = p0; p <= p1; p++) { Rail(p, -1); Rail(p, s.breite); }
			for (int w = -1; w <= s.breite; w++) Rail(p0 - 1, w);
		}
		Eintrag(r, TREPPE, { s.x, s.y, d, zUnten, s.hoehe, s.breite, s.tiefe, s.podest, s.decke });
		return true;
	}

	// =========================================================================================================
	// Wendeltreppe
	// =========================================================================================================
	int WendelStufenProUmlauf(const WendelSpec& s) {
		if (s.tiefe < 1 || s.tiefe > 2 || s.breite < 2.5f || s.rInnen < 0.5f) return 0;
		const float rm = s.rInnen + s.breite * 0.5f;
		const int n = (int)std::lround(kTau * rm / (float)s.tiefe);
		return n >= 7 ? n : 0;
	}
	struct WG { int n; float dth; float rm; };
	static WG Wg(int tiefe, float rInnen, float breite) { WG g; g.rm = rInnen + breite * 0.5f; g.n = std::max(1, (int)std::lround(kTau * g.rm / (float)tiefe)); g.dth = kTau / (float)g.n; (void)rInnen; return g; }
	// Rest (Stufenindex modulo Nrev) der Zelle (dx, dy) relativ zur Saeule; -1 = Saeule, -2 = ausserhalb der Lauflinie
	static int Rest(int dx, int dy, float rInnen, float breite, int dir, float w0, const WG& g) {
		const float d = std::sqrt((float)(dx * dx + dy * dy));
		if (d < rInnen) return -1;
		if (d >= rInnen + breite) return -2;
		float rel = (float)dir * (std::atan2((float)dy, (float)dx) - w0);
		rel = std::fmod(rel, kTau); if (rel < 0.0f) rel += kTau;
		int sidx = (int)std::floor(rel / g.dth + 1e-4f); if (sidx >= g.n) sidx = 0;
		return sidx;
	}
	static bool InMenge(int rest, int von, int bis, int n) {          // rest in {von .. bis} modulo n (von <= bis, ganze Zahlen)
		for (int k = von; k <= bis; k++) if (((k % n) + n) % n == rest) return true;
		return false;
	}
	bool Wendeltreppe(Raster& r, const WendelSpec& s, std::string* fehler) {
		if (s.hoehe < 2) return Fehl(fehler, "Wendeltreppe: Hoehe < 2");
		if (s.podest < 2) return Fehl(fehler, "Wendeltreppe: Podest kuerzer als 2");
		if (s.breite < 2.5f) return Fehl(fehler, "Wendeltreppe: Lauflinie schmaler als 2 Bloecke (breite < 2.5)");
		if (!WendelStufenProUmlauf(s)) return Fehl(fehler, "Wendeltreppe: weniger als 7 Stufen je Umlauf (Radius zu klein)");
		const WG g = Wg(s.tiefe, s.rInnen, s.breite);
		const int zO = s.zUnten + s.hoehe, kMin = std::max(1, s.hoehe - s.decke - 3), R = (int)std::ceil(s.rInnen + s.breite) + 2;
		for (int dy = -R; dy <= R; dy++) for (int dx = -R; dx <= R; dx++) {
			const int x = s.cx + dx, y = s.cy + dy, rest = Rest(dx, dy, s.rInnen, s.breite, s.dir, s.winkel0, g);
			if (rest == -2) continue;
			if (rest == -1) {                                                    // Saeule bis zur Oberkante des oberen Bodens
				for (int z = s.zUnten + 1; z <= zO; z++) r.Setze(x, y, z, M::Mauer(x + y, z, 1, s.salz + 3u, M::kGranit, 2));
				continue;
			}
			for (int k = rest; k <= s.hoehe - 1; k += g.n) {
				if (k < 1) continue;
				const int top = s.zUnten + k;
				r.Setze(x, y, top, Tritt(x, y, top, s.salz, s.holz, 2));
				if (top - 1 > s.zUnten) r.Setze(x, y, top - 1, Tritt(x, y, top - 1, s.salz + 1u, s.holz, 2));
				LeereHoch(r, x, y, top + 1, kFrei);
			}
			if (InMenge(rest, -(s.podest - 1), 0, g.n)) { Boden(r, x, y, s.zUnten, s.salz); LeereHoch(r, x, y, s.zUnten + 1, kFrei); }
			if (InMenge(rest, s.hoehe, s.hoehe + s.podest - 1, g.n)) { Boden(r, x, y, zO, s.salz); LeereHoch(r, x, y, zO + 1, kFrei); }
		}
		if (s.gelaender) {
			const Farbe rail = M::Aus(M::kEiche, 0.2f);
			for (int dy = -R; dy <= R; dy++) for (int dx = -R; dx <= R; dx++) {
				const int x = s.cx + dx, y = s.cy + dy, rest = Rest(dx, dy, s.rInnen, s.breite, s.dir, s.winkel0, g);
				if (rest == -1) continue;
				if (rest >= 0 && (InMenge(rest, kMin, s.hoehe - 1, g.n) || InMenge(rest, s.hoehe, s.hoehe + s.podest - 1, g.n) || InMenge(rest, -(s.podest - 1), 0, g.n))) continue;   // Loch bzw. Podest
				if (!r.Fest(x, y, zO) || r.Fest(x, y, zO + 1)) continue;
				bool nah = false;                                                // Nachbar im Loch?
				for (int q = 0; q < 4 && !nah; q++) {
					const int nx = dx + DX[q], ny = dy + DY[q], rn = Rest(nx, ny, s.rInnen, s.breite, s.dir, s.winkel0, g);
					if (rn >= 0 && InMenge(rn, kMin, s.hoehe - 1, g.n)) nah = true;
				}
				if (nah) r.Setze(x, y, zO + 1, Streuen(rail, Cw::Bauteile::Hash(x, y, zO, s.salz + 9u), 3));
			}
		}
		Eintrag(r, WENDEL, { s.cx, s.cy, s.zUnten, s.hoehe, (int)std::lround(s.rInnen * 100.0f), (int)std::lround(s.breite * 100.0f), s.dir, (int)std::lround(s.winkel0 * 1000.0f), s.tiefe, s.podest, s.decke });
		return true;
	}

	// =========================================================================================================
	// Tuer / Tor und Fenster
	// =========================================================================================================
	static void WandZelle(int achse, int x, int y, int a, int t, int* ox, int* oy) { if (achse == 0) { *ox = x + a; *oy = y + t; } else { *ox = x + t; *oy = y + a; } }
	// t-Index der Aussenlage
	static int Aussenlage(int dicke, int aussen) { return aussen < 0 ? 0 : dicke - 1; }

	bool Tuer(Raster& r, const TuerSpec& s, std::string* fehler) {
		if (s.achse != 0 && s.achse != 1) return Fehl(fehler, "Tuer: Achse");
		if (s.breite < 1) return Fehl(fehler, "Tuer: Oeffnung schmaler als 1");
		if (s.hoehe < kTuerHoehe) return Fehl(fehler, "Tuer: Oeffnung niedriger als 3");
		if (s.art == NATIV && (s.breite != 2 || s.hoehe != kTuerHoehe)) return Fehl(fehler, "Tuer: natives Tuerobjekt ist 2 breit und 3 hoch");
		if (s.art == BOGEN && s.hoehe - (s.breite + 1) / 2 < kTuerHoehe) return Fehl(fehler, "Tor mit Bogen: gerader Teil niedriger als 3");
		int cx, cy;
		const int zc = s.art == BOGEN ? s.zBoden + s.hoehe - (s.breite + 1) / 2 : s.zBoden + s.hoehe;   // oberste Zeile ohne Bogenform
		const float radius = s.breite * 0.5f;
		for (int t = 0; t < s.dicke; t++) for (int a = 0; a < s.breite; a++) {
			WandZelle(s.achse, s.x, s.y, a, t, &cx, &cy);
			Boden(r, cx, cy, s.zBoden, s.salz);
			for (int z = s.zBoden + 1; z <= s.zBoden + s.hoehe; z++) {
				bool offen = z <= zc;
				if (!offen) { const float ddx = a + 0.5f - radius, ddz = (float)(z - zc) - 0.5f; offen = ddx * ddx + ddz * ddz <= radius * radius; }
				if (offen) r.Loesche(cx, cy, z);
			}
		}
		if (s.art == NATIV) {
			const int t = Aussenlage(s.dicke, s.aussen);
			for (int a = 0; a < s.breite; a++) { WandZelle(s.achse, s.x, s.y, a, t, &cx, &cy); for (int z = s.zBoden + 1; z <= s.zBoden + kTuerHoehe; z++) r.Setze(cx, cy, z, kTuer); }
		}
		// Rahmen: Pfosten beidseits, Sturz darueber
		for (int t = 0; t < s.dicke; t++) for (int a : { -1, s.breite }) {
			WandZelle(s.achse, s.x, s.y, a, t, &cx, &cy);
			for (int z = s.zBoden + 1; z <= s.zBoden + s.hoehe + 1; z++) r.Setze(cx, cy, z, Streuen(s.rahmen, Cw::Bauteile::Hash(cx, cy, z, s.salz + 2u), 3));
		}
		if (s.art != BOGEN) for (int t = 0; t < s.dicke; t++) for (int a = -1; a <= s.breite; a++) {
			WandZelle(s.achse, s.x, s.y, a, t, &cx, &cy);
			r.Setze(cx, cy, s.zBoden + s.hoehe + 1, Streuen(s.rahmen, Cw::Bauteile::Hash(cx, cy, s.zBoden, s.salz + 3u), 3));
		}
		// Raum davor und dahinter: zwei Bloecke tief, vier hoch frei, Boden vorhanden
		for (int side : { -1, 1 }) for (int q = 1; q <= 2; q++) for (int a = 0; a < s.breite; a++) {
			const int t = side < 0 ? -q : s.dicke - 1 + q;
			WandZelle(s.achse, s.x, s.y, a, t, &cx, &cy);
			Boden(r, cx, cy, s.zBoden, s.salz); LeereHoch(r, cx, cy, s.zBoden + 1, kFrei);
		}
		Eintrag(r, TUER, { s.x, s.y, s.achse, s.dicke, s.aussen, s.zBoden, s.breite, s.hoehe, s.art });
		return true;
	}

	bool Fenster(Raster& r, const FensterSpec& s, std::string* fehler) {
		if (s.achse != 0 && s.achse != 1) return Fehl(fehler, "Fenster: Achse");
		if (s.zUnten < s.zBoden + 2) return Fehl(fehler, "Fenster: weniger als 1 Block Bruestung ueber dem Boden");
		if (s.breite < 1 || s.hoehe < 1) return Fehl(fehler, "Fenster: Masse");
		if (s.art == MARKER && ((s.breite & 1) || (s.hoehe & 1))) return Fehl(fehler, "Fenster: natives Fenster ist 2 x 2 (Vielfache von 2)");
		int cx, cy;
		const int t0 = Aussenlage(s.dicke, s.aussen);
		for (int t = 0; t < s.dicke; t++) for (int a = 0; a < s.breite; a++) for (int z = s.zUnten; z < s.zUnten + s.hoehe; z++) {
			WandZelle(s.achse, s.x, s.y, a, t, &cx, &cy);
			if (s.art == MARKER && t == t0) r.Setze(cx, cy, z, kFenster); else r.Loesche(cx, cy, z);
		}
		for (int t = 0; t < s.dicke; t++) {
			for (int a = -1; a <= s.breite; a++) {                                // Bruestung (Sims) und Sturz
				WandZelle(s.achse, s.x, s.y, a, t, &cx, &cy);
				r.Setze(cx, cy, s.zUnten - 1, Streuen(s.rahmen, Cw::Bauteile::Hash(cx, cy, s.zUnten, s.salz + 4u), 3));
				r.Setze(cx, cy, s.zUnten + s.hoehe, Streuen(s.rahmen, Cw::Bauteile::Hash(cx, cy, s.zUnten + 1, s.salz + 5u), 3));
			}
			for (int a : { -1, s.breite }) for (int z = s.zUnten; z < s.zUnten + s.hoehe; z++) {   // Pfosten
				WandZelle(s.achse, s.x, s.y, a, t, &cx, &cy);
				r.Setze(cx, cy, z, Streuen(s.rahmen, Cw::Bauteile::Hash(cx, cy, z, s.salz + 6u), 3));
			}
		}
		Eintrag(r, FENSTER, { s.x, s.y, s.achse, s.dicke, s.aussen, s.zBoden, s.breite, s.hoehe, s.zUnten, s.art });
		return true;
	}

	void Zaehle(const Raster& r, int* treppen, int* wendel, int* tueren, int* fenster) {
		int n[4] = {};
		for (const Teil& t : r.teile) if (t.art >= 0 && t.art < 4) n[t.art]++;
		if (treppen) *treppen = n[0];
		if (wendel) *wendel = n[1];
		if (tueren) *tueren = n[2];
		if (fenster) *fenster = n[3];
	}

	// =========================================================================================================
	// Pruefung
	// =========================================================================================================
	namespace {
		struct Ctx {
			const VoxelFn& vox; std::vector<std::string>& out; int fehler = 0; int sx, sy, sz;
			void Err(const char* what, const char* fmt, int a = 0, int b = 0, int c = 0, int d = 0) {
				char buf[300]; std::snprintf(buf, sizeof(buf), fmt, a, b, c, d);
				out.push_back(std::string(what) + ": " + buf); fehler++;
			}
			int V(int x, int y, int z) const { return vox(x, y, z); }
			bool Frei(int x, int y, int z) const { const int v = V(x, y, z); return v == 0 || v == 2; }
			bool FreiN(int x, int y, int z, int n) const { for (int i = 0; i < n; i++) if (!Frei(x, y, z + i)) return false; return true; }
			int FreiAb(int x, int y, int z) const { int n = 0; while (n < 12 && Frei(x, y, z + n)) n++; return n; }
			// Standflaeche mit Fuss auf z: fester Boden darunter, vier frei
			bool Steh(int x, int y, int z) const { return V(x, y, z - 1) == 1 && FreiN(x, y, z, kFrei); }
		};
		// Breitensuche der Begehbarkeit: von (sx0, sy0, sz0) nach (tx, ty, tz) (Fusshoehe), innerhalb der Huelle; Schritt 4er-Nachbar, dz -1/0/+1
		bool Begehbar(const Ctx& c, int bx0, int by0, int bx1, int by1, int bz0, int bz1, int ax, int ay, int az, int tx, int ty, int tz) {
			const int W = bx1 - bx0 + 1, D = by1 - by0 + 1, H = bz1 - bz0 + 1;
			if (W <= 0 || D <= 0 || H <= 0) return false;
			std::vector<char> seen((size_t)W * D * H, 0);
			auto Id = [&](int x, int y, int z) { return ((size_t)(z - bz0) * D + (y - by0)) * W + (x - bx0); };
			if (!c.Steh(ax, ay, az)) return false;
			std::vector<int> q; q.push_back(ax); q.push_back(ay); q.push_back(az); seen[Id(ax, ay, az)] = 1;
			for (size_t h = 0; h < q.size(); h += 3) {
				const int x = q[h], y = q[h + 1], z = q[h + 2];
				if (x == tx && y == ty && z == tz) return true;
				for (int k = 0; k < 4; k++) for (int dz = -1; dz <= 1; dz++) {
					const int nx = x + DX[k], ny = y + DY[k], nz = z + dz;
					if (nx < bx0 || ny < by0 || nx > bx1 || ny > by1 || nz < bz0 || nz > bz1 || seen[Id(nx, ny, nz)]) continue;
					if (!c.Steh(nx, ny, nz)) continue;
					seen[Id(nx, ny, nz)] = 1; q.push_back(nx); q.push_back(ny); q.push_back(nz);
				}
			}
			return false;
		}
		// Anschluss an Flur/Boden: der Streifen dahinter (>= 2 Zellen) oder eine Seite ist begehbar
		bool Anschluss(const Ctx& c, int x, int y, int d, int p0, int p1, int breite, int z, bool unten) {
			auto Zl = [&](int p, int w, int* ox, int* oy) { Zelle(x, y, d, p, w, ox, oy); };
			int n = 0, cx, cy;
			const int pFern = unten ? p0 - 1 : p1 + 1;
			for (int w = 0; w < breite; w++) { Zl(pFern, w, &cx, &cy); if (c.Steh(cx, cy, z + 1)) n++; }
			if (n >= 2) return true;
			for (int w : { -1, breite }) { n = 0; for (int p = p0; p <= p1; p++) { Zl(p, w, &cx, &cy); if (c.Steh(cx, cy, z + 1)) n++; } if (n >= 2) return true; }
			return false;
		}

		void PruefeTreppe(Ctx& c, const Teil& t, int nr) {
			const int x = t.v[0], y = t.v[1], d = t.v[2], zU = t.v[3], H = t.v[4], B = t.v[5], T = t.v[6], P = t.v[7], DK = t.v[8], zO = zU + H;
			char nm[80]; std::snprintf(nm, sizeof(nm), "Treppe %d (%d,%d z%d..%d)", nr, x, y, zU, zO);
			if (B < 2) c.Err(nm, "lichte Breite %d < 2", B);
			if (T < 1 || T > 2) c.Err(nm, "Stufentiefe %d (erlaubt 1 oder 2)", T);
			if (P < 2) c.Err(nm, "Podest %d < 2", P);
			if (H < 2 || B < 1 || T < 1) return;
			int bad = 0, cx, cy;
			for (int k = 1; k <= H - 1 && bad < 3; k++) for (int p = (k - 1) * T; p <= k * T - 1 && bad < 3; p++) for (int w = 0; w < B && bad < 3; w++) {
				Zelle(x, y, d, p, w, &cx, &cy);
				const int top = zU + k;
				if (c.V(cx, cy, top) != 1) { c.Err(nm, "Stufe %d bei (%d,%d) fehlt oder ist kein Block", k, cx, cy); bad++; continue; }
				if (c.V(cx, cy, top - 1) != 1 && k > 1) { c.Err(nm, "Stufe %d bei (%d,%d) hat keinen Unterbau", k, cx, cy); bad++; }
				const int fr = c.FreiAb(cx, cy, top + 1);
				if (fr < kFrei) { c.Err(nm, "ueber Stufe %d bei (%d,%d) nur %d Bloecke frei (verlangt 4)", k, cx, cy, fr); bad++; }
			}
			auto Podest = [&](int p0, int p1, int zb, const char* was) {
				int b2 = 0;
				for (int p = p0; p <= p1 && b2 < 2; p++) for (int w = 0; w < B && b2 < 2; w++) {
					Zelle(x, y, d, p, w, &cx, &cy);
					if (c.V(cx, cy, zb) != 1) { c.Err(nm, "Podest bei (%d,%d): kein Boden auf Hoehe %d", cx, cy, zb); b2++; (void)was; continue; }
					const int fr = c.FreiAb(cx, cy, zb + 1);
					if (fr < kFrei) { c.Err(nm, "Podest bei (%d,%d): nur %d Bloecke frei", cx, cy, fr); b2++; }
				}
			};
			Podest(-P, -1, zU, "unteres Podest");
			Podest((H - 1) * T, (H - 1) * T + P - 1, zO, "oberes Podest");
			if (!Anschluss(c, x, y, d, -P, -1, B, zU, true)) c.Err(nm, "unten kein Anschluss an einen Flur (Streifen dahinter oder seitlich nicht begehbar)", 0);
			if (!Anschluss(c, x, y, d, (H - 1) * T, (H - 1) * T + P - 1, B, zO, false)) c.Err(nm, "oben kein Anschluss an einen Flur", 0);
			// Begehbarkeit unten -> oben
			int ax, ay, bx, by;
			Zelle(x, y, d, -1, 0, &ax, &ay); Zelle(x, y, d, (H - 1) * T, 0, &bx, &by);
			int x0 = 1 << 30, y0 = 1 << 30, x1 = -(1 << 30), y1 = -(1 << 30);
			for (int p : { -P - 1, (H - 1) * T + P }) for (int w : { -1, B }) { Zelle(x, y, d, p, w, &cx, &cy); x0 = std::min(x0, cx); y0 = std::min(y0, cy); x1 = std::max(x1, cx); y1 = std::max(y1, cy); }
			if (!Begehbar(c, x0, y0, x1, y1, zU, zO + 2, ax, ay, zU + 1, bx, by, zO + 1)) c.Err(nm, "Weg vom unteren zum oberen Podest nicht begehbar", 0);
			(void)DK;
		}

		void PruefeWendel(Ctx& c, const Teil& t, int nr) {
			WendelSpec s; s.cx = t.v[0]; s.cy = t.v[1]; s.zUnten = t.v[2]; s.hoehe = t.v[3]; s.rInnen = t.v[4] / 100.0f; s.breite = t.v[5] / 100.0f; s.dir = t.v[6]; s.winkel0 = t.v[7] / 1000.0f; s.tiefe = t.v[8]; s.podest = t.v[9]; s.decke = t.v[10];
			char nm[80]; std::snprintf(nm, sizeof(nm), "Wendeltreppe %d (%d,%d z%d..%d)", nr, s.cx, s.cy, s.zUnten, s.zUnten + s.hoehe);
			if (!WendelStufenProUmlauf(s)) { c.Err(nm, "Angaben unzulaessig (Breite >= 2.5, Stufentiefe 1..2, mindestens 7 Stufen je Umlauf)", 0); return; }
			const WG g = Wg(s.tiefe, s.rInnen, s.breite);
			const int zO = s.zUnten + s.hoehe, kMin = std::max(1, s.hoehe - s.decke - 3), R = (int)std::ceil(s.rInnen + s.breite) + 2;
			int bad = 0;
			for (int dy = -R; dy <= R && bad < 3; dy++) for (int dx = -R; dx <= R && bad < 3; dx++) {
				const int x = s.cx + dx, y = s.cy + dy, rest = Rest(dx, dy, s.rInnen, s.breite, s.dir, s.winkel0, g);
				if (rest < 0) continue;
				for (int k = rest; k <= s.hoehe - 1 && bad < 3; k += g.n) {
					if (k < 1) continue;
					const int top = s.zUnten + k;
					if (c.V(x, y, top) != 1) { c.Err(nm, "Stufe %d bei (%d,%d) fehlt", k, x, y); bad++; continue; }
					const int fr = c.FreiAb(x, y, top + 1);
					if (fr < kFrei) { c.Err(nm, "ueber Stufe %d bei (%d,%d) nur %d Bloecke frei", k, x, y, fr); bad++; }
				}
				if (InMenge(rest, -(s.podest - 1), 0, g.n) && bad < 3) {
					if (c.V(x, y, s.zUnten) != 1 || c.FreiAb(x, y, s.zUnten + 1) < kFrei) { c.Err(nm, "unteres Podest bei (%d,%d): Boden fehlt oder weniger als 4 frei", x, y); bad++; }
				}
				if (InMenge(rest, s.hoehe, s.hoehe + s.podest - 1, g.n) && bad < 3) {
					if (c.V(x, y, zO) != 1 || c.FreiAb(x, y, zO + 1) < kFrei) { c.Err(nm, "oberes Podest bei (%d,%d): Boden fehlt oder weniger als 4 frei", x, y); bad++; }
				}
			}
			// Lauflinie mindestens 2 breit: Strahl durch die Mitte jeder Stufe trifft mindestens 2 verschiedene Zellen auf Stufenhoehe
			for (int k = 1; k <= s.hoehe - 1 && bad < 3; k++) {
				const float a = s.winkel0 + (float)s.dir * ((float)(k % g.n) + 0.5f) * g.dth;
				std::set<std::pair<int, int>> zl;
				for (float rr = s.rInnen + 0.3f; rr < s.rInnen + s.breite - 0.3f; rr += 0.4f) {
					const int x = s.cx + (int)std::lround(std::cos(a) * rr), y = s.cy + (int)std::lround(std::sin(a) * rr);
					for (int kk = k - 1; kk <= k + 1; kk++)                  // Zellmitte kann zur Nachbarstufe gehoeren
						if (kk >= 0 && kk <= s.hoehe - 1 && c.V(x, y, s.zUnten + kk) == 1 && c.FreiAb(x, y, s.zUnten + kk + 1) >= kFrei) { zl.insert({ x, y }); break; }
				}
				if (zl.size() < 2) { c.Err(nm, "Stufe %d: Lauflinie schmaler als 2 Zellen", k, 0); bad++; }
			}
			// Begehbarkeit: Zelle der Mitte der unteren / oberen Podeststufe
			auto Mitte = [&](int krest, int* ox, int* oy) {
				float best = 1e9f; *ox = s.cx; *oy = s.cy;
				for (int dy = -R; dy <= R; dy++) for (int dx = -R; dx <= R; dx++) {
					if (Rest(dx, dy, s.rInnen, s.breite, s.dir, s.winkel0, g) != ((krest % g.n) + g.n) % g.n) continue;
					const float e = std::fabs(std::sqrt((float)(dx * dx + dy * dy)) - g.rm);
					if (e < best) { best = e; *ox = s.cx + dx; *oy = s.cy + dy; }
				}
			};
			int ax, ay, bx, by; Mitte(0, &ax, &ay); Mitte(s.hoehe, &bx, &by);
			if (!Begehbar(c, s.cx - R, s.cy - R, s.cx + R, s.cy + R, s.zUnten, zO + 2, ax, ay, s.zUnten + 1, bx, by, zO + 1)) c.Err(nm, "Weg vom unteren zum oberen Podest nicht begehbar", 0);
			(void)kMin;
		}

		void PruefeTuer(Ctx& c, const Teil& t, int nr) {
			const int x = t.v[0], y = t.v[1], achse = t.v[2], dicke = t.v[3], aussen = t.v[4], zB = t.v[5], B = t.v[6], H = t.v[7], art = t.v[8];
			char nm[80]; std::snprintf(nm, sizeof(nm), "%s %d (%d,%d z%d)", art == NATIV ? "Tuer" : "Tor", nr, x, y, zB);
			if (B < 1) c.Err(nm, "Oeffnung schmaler als 1", 0);
			if (H < kTuerHoehe) c.Err(nm, "Oeffnung %d hoch (verlangt >= 3)", H);
			if (art == NATIV && (B != 2 || H != 3)) c.Err(nm, "natives Tuerobjekt verlangt 2 x 3 (hier %d x %d)", B, H);
			int cx, cy, bad = 0;
			const int zc = art == BOGEN ? zB + H - (B + 1) / 2 : zB + H, t0 = Aussenlage(dicke, aussen);
			for (int tt = 0; tt < dicke && bad < 3; tt++) for (int a = 0; a < B && bad < 3; a++) {
				WandZelle(achse, x, y, a, tt, &cx, &cy);
				if (c.V(cx, cy, zB) != 1) { c.Err(nm, "Boden unter der Oeffnung bei (%d,%d) fehlt", cx, cy); bad++; }
				for (int z = zB + 1; z <= std::min(zc, zB + H) && bad < 3; z++) {
					const int v = c.V(cx, cy, z);
					const bool marker = art == NATIV && tt == t0 && z <= zB + kTuerHoehe;
					if (marker ? v != 2 : v != 0) { c.Err(nm, marker ? "Tuermarker fehlt bei (%d,%d)" : "Oeffnung bei (%d,%d) ist nicht frei", cx, cy); bad++; break; }
				}
				if (art != BOGEN && c.V(cx, cy, zB + H + 1) != 1 && bad < 3) { c.Err(nm, "kein Sturz ueber (%d,%d)", cx, cy); bad++; }
			}
			for (int side : { -1, 1 }) for (int q = 1; q <= 2 && bad < 6; q++) for (int a = 0; a < B; a++) {
				const int tt = side < 0 ? -q : dicke - 1 + q;
				WandZelle(achse, x, y, a, tt, &cx, &cy);
				bool ok = false;
				for (int L = zB - 1; L <= zB + 1 && !ok; L++) ok = c.V(cx, cy, L) == 1 && c.FreiN(cx, cy, L + 1, kFrei);
				if (!ok) { c.Err(nm, side < 0 ? "vor der Oeffnung bei (%d,%d): kein ebener Boden (Stufe <= 1) mit 4 frei" : "hinter der Oeffnung bei (%d,%d): kein ebener Boden (Stufe <= 1) mit 4 frei", cx, cy); bad++; break; }
			}
		}

		void PruefeFenster(Ctx& c, const std::vector<Teil>& teile, const Teil& t, int nr) {
			const int x = t.v[0], y = t.v[1], achse = t.v[2], dicke = t.v[3], aussen = t.v[4], zB = t.v[5], B = t.v[6], H = t.v[7], zU = t.v[8], art = t.v[9];
			char nm[80]; std::snprintf(nm, sizeof(nm), "Fenster %d (%d,%d z%d)", nr, x, y, zU);
			if (zU <= zB) c.Err(nm, "Unterkante unter oder auf Bodenhoehe", 0);
			else if (zU < zB + 2) c.Err(nm, "weniger als 1 Block Bruestung", 0);
			int cx, cy, bad = 0; const int t0 = Aussenlage(dicke, aussen);
			for (int tt = 0; tt < dicke && bad < 3; tt++) for (int a = 0; a < B && bad < 3; a++) {
				WandZelle(achse, x, y, a, tt, &cx, &cy);
				if (c.V(cx, cy, zU - 1) != 1) { c.Err(nm, "keine Bruestung unter (%d,%d)", cx, cy); bad++; }
				if (c.V(cx, cy, zU + H) != 1) { c.Err(nm, "kein Sturz ueber (%d,%d)", cx, cy); bad++; }
				for (int z = zU; z < zU + H && bad < 3; z++) {
					const int v = c.V(cx, cy, z);
					const int want = (art == MARKER && tt == t0) ? 3 : 0;
					if (v != want) { c.Err(nm, want == 3 ? "Fenstermarker fehlt bei (%d,%d)" : "Oeffnung bei (%d,%d) nicht frei", cx, cy); bad++; break; }
				}
			}
			// nie in einer Treppe
			int ti = 0;
			for (const Teil& o : teile) {
				ti++;
				if (o.art == TREPPE) {
					const int tx = o.v[0], ty = o.v[1], d = o.v[2], zUn = o.v[3], HH = o.v[4], BB = o.v[5], TT = o.v[6], PP = o.v[7];
					for (int tt = 0; tt < dicke; tt++) for (int a = 0; a < B; a++) {
						WandZelle(achse, x, y, a, tt, &cx, &cy);
						for (int p = -PP - 1; p <= (HH - 1) * TT + PP; p++) for (int w = -1; w <= BB; w++) {
							int sx2, sy2; Zelle(tx, ty, d, p, w, &sx2, &sy2);
							if (sx2 == cx && sy2 == cy && zU + H - 1 >= zUn + 1 && zU <= zUn + HH + kFrei) { c.Err(nm, "liegt im Bereich einer Treppe (%d,%d)", cx, cy); return; }
						}
					}
				} else if (o.art == WENDEL) {
					const float rr = o.v[4] / 100.0f + o.v[5] / 100.0f + 0.5f;
					for (int a = 0; a < B; a++) for (int tt = 0; tt < dicke; tt++) {
						WandZelle(achse, x, y, a, tt, &cx, &cy);
						const float dx = (float)(cx - o.v[0]), dy = (float)(cy - o.v[1]);
						if (dx * dx + dy * dy <= rr * rr && zU + H - 1 >= o.v[2] + 1 && zU <= o.v[2] + o.v[3] + kFrei) { c.Err(nm, "liegt im Bereich einer Wendeltreppe (%d,%d)", cx, cy); return; }
					}
				}
			}
			(void)nr;
		}
	}

	int PruefeGitter(const VoxelFn& voxel, int sx, int sy, int sz, const std::vector<Teil>& teile, std::vector<std::string>& fehler) {
		Ctx c{ voxel, fehler, 0, sx, sy, sz };
		int nT = 0, nW = 0, nD = 0, nF = 0;
		for (const Teil& t : teile) {
			switch (t.art) {
				case TREPPE: PruefeTreppe(c, t, ++nT); break;
				case WENDEL: PruefeWendel(c, t, ++nW); break;
				case TUER: PruefeTuer(c, t, ++nD); break;
				case FENSTER: PruefeFenster(c, teile, t, ++nF); break;
				default: break;
			}
		}
		return c.fehler;
	}
	int Pruefe(const Raster& r, std::vector<std::string>& fehler) {
		const int sx = r.sx, sy = r.sy, sz = r.sz, erde = r.erde;
		return PruefeGitter([&r, sx, sy, sz, erde](int x, int y, int z) -> int {
			if (x < 0 || y < 0 || z < 0 || x >= sx || y >= sy || z >= sz) return z <= erde ? 1 : 0;
			const size_t i = r.Index(x, y, z); const uint8_t R = r.rgb[i], G = r.rgb[i + 1], B = r.rgb[i + 2];
			if (!(R | G | B)) return 0;
			if (R == 255 && G == 0 && B == 0) return 2;
			if (R == 0 && G == 255 && B == 0) return 3;
			return 1;
		}, sx, sy, sz, r.teile, fehler);
	}
}
}
