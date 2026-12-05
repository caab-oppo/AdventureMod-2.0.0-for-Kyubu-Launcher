#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Bauteile.cpp -- Bauteile fuer prozedurale Gebaeude (Beschreibung: Bauteile.h). Reine Rechnung, ohne Spielzugriff.
#include "Bauteile.h"
#include "BauFormel.h"
#include "Material.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Cw {
namespace Bauteile {
	const Farbe kLaterne{ 255, 255, 0 }, kFenster{ 0, 255, 0 }, kTuer{ 255, 0, 0 };
	const Farbe kGluten[2] = { { 247, 101, 29 }, { 255, 163, 41 } };
	const Farbe kWasser{ 70, 120, 190 };

	static const float kPi = 3.14159265358979f, kTau = 6.28318530717959f;

	uint32_t Hash(int x, int y, int z, uint32_t salz) { return Cw::Bau::Formel::Stadt(x, y, z, salz); }
	static bool Stufe(uint8_t v) { return v == 0 || v == 127 || v == 255; }
	Farbe Sicher(Farbe c) {
		if (Stufe(c.r) && Stufe(c.g) && Stufe(c.b)) c.g = (uint8_t)(c.g == 255 ? 254 : (c.g == 0 ? 1 : 126));
		if (!c.r && !c.g && !c.b) c.r = 1;
		return c;
	}
	Farbe Streuen(Farbe c, uint32_t h, int amp) {
		const int d = amp > 0 ? (int)(h % (uint32_t)(2 * amp + 1)) - amp : 0;
		auto cl = [](int v) { return (uint8_t)(v < 1 ? 1 : (v > 254 ? 254 : v)); };
		return Sicher(Farbe{ cl(c.r + d), cl(c.g + d), cl(c.b + d) });
	}
	Farbe Mischen(Farbe a, Farbe b, float t) {
		auto m = [&](int x, int y) { return (uint8_t)std::max(1, std::min(254, (int)std::lround(x + (y - x) * t))); };
		return Sicher(Farbe{ m(a.r, b.r), m(a.g, b.g), m(a.b, b.b) });
	}

	void Raster::Anlegen(int x, int y, int z) { sx = x; sy = y; sz = z; rgb.assign((size_t)x * y * z * 3, 0); }
	void Raster::Setze(int x, int y, int z, Farbe c) {
		if (!Innen(x, y, z)) return;
		const size_t i = Index(x, y, z); rgb[i] = c.r; rgb[i + 1] = c.g; rgb[i + 2] = c.b;
	}
	void Raster::Loesche(int x, int y, int z) {
		if (!Innen(x, y, z)) return;
		const size_t i = Index(x, y, z); rgb[i] = rgb[i + 1] = rgb[i + 2] = 0;
	}
	bool Raster::Fest(int x, int y, int z) const {
		if (!Innen(x, y, z)) return false;
		const size_t i = Index(x, y, z); return (rgb[i] | rgb[i + 1] | rgb[i + 2]) != 0;
	}
	bool Raster::Lies(int x, int y, int z, Farbe* c) const {
		if (!Fest(x, y, z)) return false;
		const size_t i = Index(x, y, z); c->r = rgb[i]; c->g = rgb[i + 1]; c->b = rgb[i + 2]; return true;
	}
	bool Raster::Get(int x, int y, int z, uint8_t& r, uint8_t& g, uint8_t& b) const {
		if (!Fest(x, y, z)) return false;
		const size_t i = Index(x, y, z); r = rgb[i]; g = rgb[i + 1]; b = rgb[i + 2]; return true;
	}
	long Raster::Zaehle() const {
		long n = 0;
		for (size_t i = 0; i + 2 < rgb.size(); i += 3) if (rgb[i] | rgb[i + 1] | rgb[i + 2]) n++;
		return n;
	}

	// ---- Grundkoerper ----
	void Quader(Raster& r, int x0, int y0, int z0, int x1, int y1, int z1, Farbe c, uint32_t salz, int streuung) {
		if (x0 > x1) std::swap(x0, x1);
		if (y0 > y1) std::swap(y0, y1);
		if (z0 > z1) std::swap(z0, z1);
		for (int z = z0; z <= z1; z++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++)
			r.Setze(x, y, z, streuung > 0 ? Streuen(c, Hash(x, y, z, salz), streuung) : Sicher(c));
	}
	void QuaderHohl(Raster& r, int x0, int y0, int z0, int x1, int y1, int z1, Farbe c, int w, bool boden, bool deckel, uint32_t salz, int streuung) {
		for (int z = z0; z <= z1; z++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
			const bool rand = x < x0 + w || x > x1 - w || y < y0 + w || y > y1 - w;
			const bool bd = (boden && z < z0 + w) || (deckel && z > z1 - w);
			if (rand || bd) r.Setze(x, y, z, streuung > 0 ? Streuen(c, Hash(x, y, z, salz), streuung) : Sicher(c));
		}
	}
	void Leere(Raster& r, int x0, int y0, int z0, int x1, int y1, int z1) {
		for (int z = z0; z <= z1; z++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) r.Loesche(x, y, z);
	}
	void Pflaster(Raster& r, int x0, int y0, int x1, int y1, int z, Farbe a, Farbe b, int k, uint32_t salz, int streuung) {
		// zwei nahe Toene a, b -> Palette; Fuge = dunklere Fassung von a. Keine Schachbrettlogik: Voronoi-Steine (Material.h).
		Cw::Material::Pflasterart art;
		art.stein.t[0] = a; art.stein.t[1] = Mischen(a, b, 0.5f); art.stein.t[2] = b; art.stein.t[3] = b; art.stein.n = 3;
		art.fuge = Mischen(a, Farbe{ 30, 28, 28 }, 0.45f); art.moos = Farbe{ 80, 112, 60 };
		art.groesse = std::max(2.4f, (float)k * 1.05f); art.fuge_breite = 0.55f;
		(void)streuung;
		Boden(r, x0, y0, x1, y1, z, art, salz, 0.0f, 0.0f);
	}
	void Boden(Raster& r, int x0, int y0, int x1, int y1, int z, const Cw::Material::Pflasterart& art, uint32_t salz, float abnutzung, float moos) {
		for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) r.Setze(x, y, z, Cw::Material::Pflaster(x, y, salz, art, abnutzung, moos));
	}
	void Zylinder(Raster& r, int cx, int cy, int z0, int z1, float radius, Farbe c, float wand, uint32_t salz, int streuung) {
		const int e = (int)std::ceil(radius) + 1;
		for (int z = z0; z <= z1; z++) for (int dy = -e; dy <= e; dy++) for (int dx = -e; dx <= e; dx++) {
			const float d = std::sqrt((float)(dx * dx + dy * dy));
			if (d > radius) continue;
			if (wand > 0.0f && d < radius - wand) continue;
			r.Setze(cx + dx, cy + dy, z, streuung > 0 ? Streuen(c, Hash(cx + dx, cy + dy, z, salz), streuung) : Sicher(c));
		}
	}
	void Schornstein(Raster& r, int cx, int cy, int z0, int z1, float rUnten, float rOben, float wand, Farbe stein, Farbe russ, Farbe kranz, int russHoehe, uint32_t salz) {
		const int n = std::max(1, z1 - z0);
		const int e = (int)std::ceil(std::max(rUnten, rOben)) + 2;
		for (int z = z0; z <= z1; z++) {
			const float t = (float)(z - z0) / (float)n, rr = rUnten + (rOben - rUnten) * t;
			const bool top = z == z1, dunkel = z > z1 - russHoehe;
			const float rk = top ? rr + 1.2f : rr;
			for (int dy = -e; dy <= e; dy++) for (int dx = -e; dx <= e; dx++) {
				const float d = std::sqrt((float)(dx * dx + dy * dy));
				if (d > rk) continue;
				if (wand > 0.0f && d < rr - wand) continue;
				Farbe c = top && d > rr - 0.2f ? kranz : (dunkel ? russ : stein);
				if (!top && !dunkel) {                                           // Mauerverband: unregelmaessige Steine um den Umfang (kein Wechselmuster)
					const int u = (int)std::floor((std::atan2((float)dy, (float)dx) + kPi) * (rr + 1.0f));
					c = Mischen(stein, russ, 0.30f * Cw::Material::MauerTon(u, z, 0, salz, 2, nullptr));
				}
				r.Setze(cx + dx, cy + dy, z, Streuen(c, Hash(cx + dx, cy + dy, z, salz), 3));
			}
		}
	}
	void Haufen(Raster& r, int cx, int cy, int z0, float radius, int hoehe, Farbe c, uint32_t salz, int streuung) {
		const int e = (int)std::ceil(radius) + 1;
		for (int z = 0; z < hoehe; z++) {
			const float rr = radius * (1.0f - (float)z / (float)hoehe);
			for (int dy = -e; dy <= e; dy++) for (int dx = -e; dx <= e; dx++) {
				const float d = std::sqrt((float)(dx * dx + dy * dy));
				if (d > rr) continue;
				if (Hash(cx + dx, cy + dy, z0 + z, salz) % 9u == 0 && z > 0 && d > rr - 1.0f) continue;   // lockere Kante
				r.Setze(cx + dx, cy + dy, z0 + z, Streuen(c, Hash(cx + dx, cy + dy, z0 + z, salz + 5), streuung));
			}
		}
	}
	void Balken(Raster& r, int x0, int y0, int z0, int x1, int y1, int z1, int dicke, Farbe c) {
		const int dx = x1 - x0, dy = y1 - y0, dz = z1 - z0;
		const int n = std::max(std::abs(dx), std::max(std::abs(dy), std::abs(dz)));
		const int lo = -((dicke - 1) / 2), hi = lo + dicke - 1;
		for (int i = 0; i <= std::max(n, 1); i++) {
			const float t = n ? (float)i / (float)n : 0.0f;
			const int px = x0 + (int)std::lround(dx * t), py = y0 + (int)std::lround(dy * t), pz = z0 + (int)std::lround(dz * t);
			for (int az = lo; az <= hi; az++) for (int ay = lo; ay <= hi; ay++) for (int ax = lo; ax <= hi; ax++) r.Setze(px + ax, py + ay, pz + az, Sicher(c));
		}
	}

	// ---- Waende ----
	// liegt (pos, z) in einer Oeffnung? 1 = Loch, 2 = Glas
	static int InOeffnung(const std::vector<Oeffnung>& offen, int pos, int z, Farbe* glas) {
		for (const Oeffnung& o : offen) {
			if (pos < o.pos || pos >= o.pos + o.breite || z < o.zUnten || z >= o.zUnten + o.hoehe) continue;
			if (o.art == BOGENTOR) {
				const float zc = (float)(o.zUnten + o.hoehe) - o.breite * 0.5f;
				if ((float)z + 0.5f > zc) {
					const float dx = (float)pos + 0.5f - ((float)o.pos + o.breite * 0.5f), dz = (float)z + 0.5f - zc;
					if (dx * dx + dz * dz > (o.breite * 0.5f) * (o.breite * 0.5f)) continue;
				}
			}
			if (o.art == FENSTER && o.glasAn) { *glas = o.glas; return 2; }
			return 1;
		}
		return 0;
	}
	void Wand(Raster& r, int x0, int y0, int x1, int y1, int z0, int z1, int dicke, Farbe c, Farbe c2, int musterHoehe, uint32_t salz, const std::vector<Oeffnung>& offen, int streuung) {
		const bool alongX = y0 == y1;
		const int n = alongX ? x1 - x0 : y1 - y0;
		if (musterHoehe < 1) musterHoehe = 1;
		for (int p = 0; p <= n; p++) for (int t = 0; t < dicke; t++) for (int z = z0; z <= z1; z++) {
			const int x = alongX ? x0 + p : x0 + t, y = alongX ? y0 + t : y0 + p;
			Farbe glas{ 0, 0, 0 };
			const int o = InOeffnung(offen, p, z, &glas);
			if (o == 1) continue;
			if (o == 2) { r.Setze(x, y, z, glas); continue; }                       // Glas / Marker unveraendert
			bool fuge = false;                                                       // Mauerwerk: unregelmaessige Steine, Ton zwischen c und c2
			const float ton = Cw::Material::MauerTon(p, z - z0, t, salz, musterHoehe, &fuge);
			Farbe col = (c.r == c2.r && c.g == c2.g && c.b == c2.b) ? c : Mischen(c, c2, ton);
			if (fuge) col = Mischen(col, Farbe{ 30, 28, 28 }, 0.07f);
			r.Setze(x, y, z, Streuen(col, Hash(x, y, z, salz), streuung > 3 ? 3 : streuung));
		}
	}
	void Fachwerk(Raster& r, int x0, int y0, int x1, int y1, int z0, int z1, int dicke, Farbe putz, Farbe balken, int pfosten, uint32_t salz, const std::vector<Oeffnung>& offen) {
		const bool alongX = y0 == y1;
		const int n = alongX ? x1 - x0 : y1 - y0, mid = (z0 + z1) / 2;
		if (pfosten < 3) pfosten = 3;
		for (int p = 0; p <= n; p++) for (int t = 0; t < dicke; t++) for (int z = z0; z <= z1; z++) {
			const int x = alongX ? x0 + p : x0 + t, y = alongX ? y0 + t : y0 + p;
			Farbe glas{ 0, 0, 0 };
			const int o = InOeffnung(offen, p, z, &glas);
			if (o == 1) continue;
			bool bk = z == z0 || z == z1 || z == mid || p == 0 || p == n || p % pfosten == 0;
			const int bay = p / pfosten, u = p - bay * pfosten;
			if (!bk && u > 0) {                                                  // Streben: unten ansteigend, oben fallend
				if (z < mid) { const int want = (int)std::lround((float)u * (float)(mid - z0) / (float)pfosten); bk = (z - z0) == want; }
				else { const int want = (int)std::lround((float)(pfosten - u) * (float)(z1 - mid) / (float)pfosten); bk = (z - mid) == want; }
			}
			if (o == 2) { r.Setze(x, y, z, glas); continue; }
			r.Setze(x, y, z, Streuen(bk ? balken : putz, Hash(x, y, z, salz), bk ? 3 : 4));
		}
	}
	void Pfeiler(Raster& r, int x, int y, int z0, int z1, int k, Farbe c, Farbe zier, uint32_t salz) {
		Quader(r, x, y, z0, x + k - 1, y + k - 1, z1, c, salz, 4);
		Quader(r, x - 1, y - 1, z0, x + k, y + k, z0, zier, salz + 1, 2);
		Quader(r, x - 1, y - 1, z1, x + k, y + k, z1, zier, salz + 2, 2);
	}

	// ---- Daecher ----
	int Satteldach(Raster& r, int x0, int y0, int x1, int y1, int zTrauf, bool firstX, int ueberstand, float lauf, int dicke, Farbe a, Farbe b, Farbe first, bool giebelAn, Farbe giebel, uint32_t salz) {
		const int a0 = firstX ? y0 : x0, a1 = firstX ? y1 : x1;          // Querachse (die Neigung laeuft darueber)
		const int l0 = firstX ? x0 : y0, l1 = firstX ? x1 : y1;          // Laengsachse (First)
		const int lo = a0 - ueberstand, hi = a1 + ueberstand;
		int ridge = zTrauf;
		for (int q = lo; q <= hi; q++) {
			const int dist = std::min(q - lo, hi - q), h = zTrauf + (int)std::floor((float)dist / lauf);
			ridge = std::max(ridge, h);
			const bool isFirst = dist == (hi - lo) / 2;
			for (int l = l0 - ueberstand; l <= l1 + ueberstand; l++) {
				for (int k = 0; k < dicke; k++) {
					const int z = h - k;
					if (z < zTrauf) break;
					const int x = firstX ? l : q, y = firstX ? q : l;
					Farbe c = (k == 0 && isFirst) ? first : Mischen(a, b, Cw::Material::Zufall((l + 1) >> 1, dist, 3, salz) * 0.6f + 0.4f * Cw::Material::Fraktal(x * 0.17f, y * 0.17f, z * 0.17f, salz + 5u, 2));
					r.Setze(x, y, z, Streuen(c, Hash(x, y, z, salz), 2));
				}
			}
		}
		if (giebelAn) {
			for (int q = a0; q <= a1; q++) {
				const int dist = std::min(q - lo, hi - q), h = zTrauf + (int)std::floor((float)dist / lauf);
				for (int z = zTrauf; z <= h - dicke; z++) for (int l : { l0, l1 }) {
					const int x = firstX ? l : q, y = firstX ? q : l;
					r.Setze(x, y, z, Streuen(giebel, Hash(x, y, z, salz + 3), 4));
				}
			}
		}
		return ridge;
	}
	int Pultdach(Raster& r, int x0, int y0, int x1, int y1, int zTrauf, bool steigtX, int ueberstand, float lauf, int dicke, Farbe a, Farbe b, uint32_t salz) {
		const int a0 = steigtX ? x0 : y0, a1 = steigtX ? x1 : y1, l0 = steigtX ? y0 : x0, l1 = steigtX ? y1 : x1;
		const int lo = a0 - ueberstand, hi = a1 + ueberstand;
		int top = zTrauf;
		for (int q = lo; q <= hi; q++) {
			const int h = zTrauf + (int)std::floor((float)(q - lo) / lauf);
			top = std::max(top, h);
			for (int l = l0 - ueberstand; l <= l1 + ueberstand; l++) for (int k = 0; k < dicke; k++) {
				const int z = h - k; if (z < zTrauf) break;
				const int x = steigtX ? q : l, y = steigtX ? l : q;
				r.Setze(x, y, z, Streuen(Mischen(a, b, Cw::Material::Zufall((l + 1) >> 1, q - lo, 3, salz) * 0.6f + 0.4f * Cw::Material::Fraktal(x * 0.17f, y * 0.17f, z * 0.17f, salz + 5u, 2)), Hash(x, y, z, salz), 2));
			}
		}
		return top;
	}

	// ---- Rad ----
	void Rad(Raster& r, bool achseY, int mLage, int fest0, int breite, int z, float radius, int speichen, int schaufeln, int achsVon, int achsBis, const RadFarben& f, uint32_t salz) {
		auto Put = [&](int u, int a, int v, Farbe c) { if (achseY) r.Setze(u, a, v, c); else r.Setze(a, u, v, c); };
		const int ext = (int)std::ceil(radius) + 4;
		for (int du = -ext; du <= ext; du++) for (int dv = -ext; dv <= ext; dv++) {
			const float px = (float)du, py = (float)dv, d = std::sqrt(px * px + py * py), ang = std::atan2(py, px);
			const bool rim = d <= radius && d >= radius - 2.0f, hub = d <= 3.2f;
			bool spoke = false, pad = false;
			if (speichen > 0 && d > 3.0f && d < radius - 1.5f) {
				const float st = kTau / (float)speichen, k = ang / st, off = (k - std::round(k)) * st * d;
				spoke = std::fabs(off) <= 0.8f;
			}
			if (schaufeln > 0 && d > radius - 1.0f && d <= radius + 3.2f) {
				const float st = kTau / (float)schaufeln, k = (ang + 0.5f * st * 0.0f) / st, off = (k - std::round(k)) * st * d;
				pad = std::fabs(off) <= 0.9f;
			}
			if (!(rim || hub || spoke || pad)) continue;
			for (int a = 0; a < breite; a++) {
				const bool side = a < 2 || a >= breite - 2;
				Farbe c{ 0, 0, 0 }; bool set = false;
				if (hub) { if (a >= 1 && a < breite - 1) { c = f.nabe; set = true; } }
				else if (rim && side) { c = f.felge; set = true; }
				else if (pad) { c = f.schaufel; set = true; }
				else if (spoke && (side || a == breite / 2)) { c = f.speiche; set = true; }
				if (set) Put(mLage + du, fest0 + a, z + dv, Streuen(c, Hash(mLage + du, fest0 + a, z + dv, salz), 4));
			}
		}
		for (int a = achsVon; a <= achsBis; a++) for (int dv = -1; dv <= 1; dv++) for (int du = -1; du <= 1; du++) {
			if (du * du + dv * dv > 2) continue;
			Put(mLage + du, a, z + dv, Streuen(f.achse, Hash(a, du, dv, salz + 9), 3));
		}
	}

	// ---- Stapel ----
	void Holzstapel(Raster& r, int x0, int y0, int z0, int laenge, int breite, int lagen, bool laengsX, Farbe rinde, Farbe schnitt, uint32_t salz) {
		for (int l = 0; l < lagen; l++) for (int b = 0; b < breite; b++) {
			const int off = (l & 1) ? 1 : 0;                       // versetzt wie echte Stapel
			for (int t = 0; t < laenge; t++) for (int zz = 0; zz < 2; zz++) for (int q = 0; q < 2; q++) {
				const int x = laengsX ? x0 + t : x0 + (b * 2 + q + off), y = laengsX ? y0 + (b * 2 + q + off) : y0 + t, z = z0 + l * 2 + zz;
				const bool stirn = t == 0 || t == laenge - 1;
				const int bx = laengsX ? y : x;
				Farbe c = stirn ? Mischen(schnitt, rinde, 0.35f * Cw::Material::Zufall(bx >> 1, z >> 1, t == 0 ? 1 : 2, salz)) : Mischen(rinde, Farbe{ 40, 28, 18 }, 0.30f * Cw::Material::Zufall(bx >> 1, z >> 1, 3, salz));
				r.Setze(x, y, z, Streuen(c, Hash(x, y, z, salz), 4));
			}
		}
	}
	void Bretterstapel(Raster& r, int x0, int y0, int z0, int laenge, int breite, int hoehe, bool laengsX, Farbe brett, Farbe latte, uint32_t salz) {
		for (int z = 0; z < hoehe; z++) for (int b = 0; b < breite; b++) for (int t = 0; t < laenge; t++) {
			const int x = laengsX ? x0 + t : x0 + b, y = laengsX ? y0 + b : y0 + t;
			const bool lat = (z % 4) == 3 && ((t + (int)(Hash(b, z, 1, salz) % 3u)) % 7) < 2;
			Farbe c = lat ? latte : Mischen(brett, Farbe{ 120, 90, 60 }, 0.35f * Cw::Material::Zufall(b, z, 5, salz));
			r.Setze(x, y, z0 + z, Streuen(c, Hash(x, y, z0 + z, salz), 4));
		}
	}
	void Ballenregal(Raster& r, int x0, int y0, int z0, int laenge, int tiefe, int faecher, bool laengsX, const Farbe* ballen, int nBallen, Farbe holz, uint32_t salz) {
		for (int f = 0; f <= faecher; f++) for (int t = 0; t < laenge; t++) for (int b = 0; b < tiefe; b++) {
			const int x = laengsX ? x0 + t : x0 + b, y = laengsX ? y0 + b : y0 + t;
			r.Setze(x, y, z0 + f * 4, Streuen(holz, Hash(x, y, f, salz), 4));
		}
		for (int f = 0; f < faecher; f++) for (int t = 0; t < laenge; t++) for (int b = 0; b < tiefe; b++) {
			const bool post = t == 0 || t == laenge - 1;
			for (int z = 1; z <= 3; z++) {
				const int x = laengsX ? x0 + t : x0 + b, y = laengsX ? y0 + b : y0 + t;
				if (post) { r.Setze(x, y, z0 + f * 4 + z, Streuen(holz, Hash(x, y, z, salz + 1), 4)); continue; }
				if (b == 0 && z == 3 && (t % 3) == 0) continue;                     // Luecken im Stapel
				const int ball = (int)(Hash(t / 3, f, b / 2, salz + 7u) % (uint32_t)nBallen);
				r.Setze(x, y, z0 + f * 4 + z, Streuen(ballen[ball], Hash(x, y, z, salz + 2), 5));
			}
		}
	}

	// ---- Bogenbruecke ----
	static const Cw::Material::Palette kBogenGranit = { { { 134, 128, 118 }, { 148, 142, 130 }, { 160, 154, 142 }, { 160, 154, 142 } }, 3 };
	static const Cw::Material::Palette kBogenSand = { { { 190, 172, 136 }, { 204, 186, 148 }, { 216, 198, 160 }, { 216, 198, 160 } }, 3 };
	const BrueckenArt kBrueckeGranit = { &Cw::Material::kGranit, &kBogenGranit, &Cw::Material::kPflasterGrau, Farbe{ 150, 144, 134 } };
	const BrueckenArt kBrueckeSandstein = { &Cw::Material::kSandstein, &kBogenSand, &Cw::Material::kPflasterSand, Farbe{ 214, 196, 158 } };
	static const int kRampe = 4;                       // Zellen je Ende, in denen die Fahrbahn von z 0 auf z 2 steigt
	static const float kMaxSteigung = 0.72f;

	int BrueckeStichMax(int laenge) {
		const float A = (float)(laenge - 1) * 0.5f - (float)kRampe;
		if (A < 4.0f) return 0;
		const float R = A * std::sqrt(1.0f + 1.0f / (kMaxSteigung * kMaxSteigung));          // Steigung am Kaempfer = A / sqrt(R^2 - A^2) <= kMaxSteigung
		return (int)std::floor(R - std::sqrt(R * R - A * A));
	}
	bool Bogenbruecke(Raster& r, int laenge, int breite, int stich, const BrueckenArt& art, bool gelaender, uint32_t salz, BrueckenInfo* info) {
		const int smax = BrueckeStichMax(laenge);
		if (smax < 2 || breite < 3) return false;
		stich = std::max(2, std::min(stich, smax));
		const float A = (float)(laenge - 1) * 0.5f - (float)kRampe, c = (float)(laenge - 1) * 0.5f;
		const float R = (A * A + (float)stich * (float)stich) / (2.0f * (float)stich);
		const int oy = gelaender ? 2 : 0, SY = breite + 2 * oy;                      // Fahrbahn y = oy + 1 .. oy + breite - 2 (mit Bruestung) bzw. oy .. oy + breite - 1
		const int fy0 = gelaender ? oy + 1 : oy, fy1 = gelaender ? oy + breite - 2 : oy + breite - 1;
		std::vector<int> zd((size_t)laenge); std::vector<float> zu((size_t)laenge);
		int dmax = 0;
		for (int x = 0; x < laenge; x++) {
			const int e = std::min(x, laenge - 1 - x); const float t = (float)x - c;
			float u = 0.0f;
			if (e >= kRampe) u = std::max(0.0f, std::sqrt(std::max(0.0f, R * R - t * t)) - (R - (float)stich));
			zu[(size_t)x] = u;
			zd[(size_t)x] = e < kRampe ? (e < 2 ? 0 : 1) : (int)std::lround(u + 2.0f);
			dmax = std::max(dmax, zd[(size_t)x]);
		}
		const int SZ = dmax + 7;
		r.Anlegen(laenge, SY, SZ);
		const Cw::Material::Palette& pm = *art.mauer; const Cw::Material::Palette& pb = *art.bogen;
		for (int x = 0; x < laenge; x++) {
			const int e = std::min(x, laenge - 1 - x); const float t = (float)x - c; const float u = zu[(size_t)x];
			const int zlow = e < kRampe ? 0 : std::max(0, (int)std::ceil(u - 0.5f));
			const int top = zd[(size_t)x];
			const int arc = (int)std::lround(std::atan2(t, std::sqrt(std::max(1.0f, R * R - t * t))) * R);       // Lage entlang des Bogens (fuer die Steinverteilung)
			for (int y = fy0 - (gelaender ? 1 : 0); y <= fy1 + (gelaender ? 1 : 0); y++) {
				const bool rand = gelaender && (y == fy0 - 1 || y == fy1 + 1);
				for (int z = zlow; z <= top; z++) {
					Farbe col;
					if (z == top && !rand) col = Cw::Material::Pflaster(x, y, salz + 3u, *art.belag, 0.35f + 0.45f * (1.0f - std::fabs((float)(y - fy0) - (float)(fy1 - fy0) * 0.5f) / std::max(1.0f, (float)(fy1 - fy0) * 0.5f)), 0.0f);
					else if (e >= kRampe && (float)z + 0.5f - u < 1.8f) col = Cw::Material::Mauer(arc, z, y - oy, salz + 7u, pb, 2);    // Bogenring aus hellerem Ton
					else col = Cw::Material::Mauer(x, z, y - oy, salz + 1u, pm, 2);
					r.Setze(x, y, z, col);
				}
				if (rand) {                                                           // Bruestung: 2 Lagen, Deckplatte
					r.Setze(x, y, top + 1, Cw::Material::Mauer(x, top + 1, y - oy, salz + 11u, pm, 2));
					r.Setze(x, y, top + 2, Streuen(art.deckel, Hash(x, y, top, salz + 12u), 4));
				}
			}
			if (gelaender && e >= kRampe - 1 && e <= kRampe + 1) {                  // Pfeiler (Widerlager) aussen an beiden Seiten, mit Deckel
				for (int side = 0; side < 2; side++) for (int dy = 0; dy < 2; dy++) {
					const int y = side == 0 ? oy - 2 + dy : oy + breite + dy;
					for (int z = 0; z <= top + 2; z++) r.Setze(x, y, z, z == top + 2 ? Streuen(art.deckel, Hash(x, y, z, salz + 14u), 4) : Cw::Material::Mauer(x, z, y - oy + 5, salz + 13u, pm, 2));
				}
			}
		}
		int lampen = 0;
		if (gelaender) {                                                              // Pfosten mit Laterne an den vier Ecken der Bruecke
			for (int x : { 1, laenge - 2 }) for (int y : { fy0 - 1, fy1 + 1 }) {
				const int top = zd[(size_t)x];
				r.Setze(x, y, top + 3, Streuen(art.deckel, Hash(x, y, top, salz + 15u), 4));
				r.Setze(x, y, top + 4, Streuen(art.deckel, Hash(x, y, top, salz + 16u), 4));
				r.Setze(x, y, top + 5, kLaterne); lampen++;
			}
		}
		if (info) {
			info->laenge = laenge; info->breite = breite; info->stich = stich; info->fahrY0 = fy0; info->fahrY1 = fy1; info->hoehe = SZ; info->deckMax = dmax;
			info->radius = R; info->deck = zd; info->lampen = lampen;
		}
		return true;
	}
	int PruefeBruecke(const Raster& r, const BrueckenInfo& info, std::vector<std::string>& fehler) {
		int n = 0;
		auto Err = [&](const std::string& s) { n++; if (fehler.size() < 40) fehler.push_back(s); };
		const int L = info.laenge;
		std::vector<std::vector<int>> top((size_t)L, std::vector<int>((size_t)(info.fahrY1 - info.fahrY0 + 1), -999));
		for (int x = 0; x < L; x++) for (int y = info.fahrY0; y <= info.fahrY1; y++) {
			int zt = -999;
			for (int z = r.sz - 1; z >= 0; z--) if (r.Fest(x, y, z)) { zt = z; break; }
			// Stehflaeche: oberste feste Zelle der Fahrbahn; darueber 4 Zellen frei (Laternenpfosten stehen nur in der Bruestungslinie)
			if (zt < 0) { Err("Fahrbahn fehlt bei x " + std::to_string(x) + " y " + std::to_string(y)); continue; }
			for (int k = 1; k <= 4; k++) if (r.Fest(x, y, zt + k)) { Err("Fahrbahn nicht 4 frei bei x " + std::to_string(x) + " y " + std::to_string(y)); break; }
			top[(size_t)x][(size_t)(y - info.fahrY0)] = zt;
		}
		for (int x = 0; x < L; x++) for (int y = info.fahrY0; y <= info.fahrY1; y++) {
			const int a = top[(size_t)x][(size_t)(y - info.fahrY0)]; if (a < 0) continue;
			for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) {
				const int nx = x + dx, ny = y + dy; if ((!dx && !dy) || nx < 0 || nx >= L || ny < info.fahrY0 || ny > info.fahrY1) continue;
				const int b = top[(size_t)nx][(size_t)(ny - info.fahrY0)]; if (b < 0) continue;
				if (std::abs(a - b) > 1) { Err("Stufe > 1 bei x " + std::to_string(x) + " y " + std::to_string(y)); break; }
			}
		}
		for (int y = info.fahrY0; y <= info.fahrY1; y++) {
			if (top[0][(size_t)(y - info.fahrY0)] != 0 || top[(size_t)(L - 1)][(size_t)(y - info.fahrY0)] != 0) { Err("Ende nicht auf Strassenhoehe y " + std::to_string(y)); break; }
		}
		return n;
	}

	bool SchreibeCub(const Raster& r, const char* pfad) {
		FILE* f = std::fopen(pfad, "wb");
		if (!f) return false;
		const int32_t d[3] = { r.sx, r.sy, r.sz };
		std::fwrite(d, 4, 3, f);
		std::fwrite(r.rgb.data(), 1, r.rgb.size(), f);
		std::fclose(f);
		return true;
	}
}
}
