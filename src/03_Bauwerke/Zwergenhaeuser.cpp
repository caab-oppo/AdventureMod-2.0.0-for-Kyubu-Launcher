#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Zwergenhaeuser.cpp -- siehe Zwergenhaeuser.h
#include "Zwergenhaeuser.h"
#include "Cw/Zugang.h"
#include "Cw/Material.h"
#include <algorithm>
#include <cmath>

using namespace Cw::Bauteile;
namespace M = Cw::Material;

namespace Zwergenhaeuser {
	namespace {
		typedef Cw::Bauteile::Farbe F;
		typedef Cw::Bauteile::Oeffnung O;
		std::vector<std::string>& Fehler() { static std::vector<std::string> f; return f; }
		void Ok(bool ok, const std::string& was) { if (!ok) Fehler().push_back(was); }
		void Fen(Raster& r, int x, int y, int achse, int aussen, int zBoden, int zUnten, uint32_t s) {
			Cw::Zugang::FensterSpec f; f.x = x; f.y = y; f.achse = achse; f.dicke = 2; f.aussen = aussen; f.zBoden = zBoden; f.zUnten = zUnten; f.breite = 2; f.hoehe = 2; f.salz = s;
			std::string e; Ok(Cw::Zugang::Fenster(r, f, &e), "Fenster: " + e);
		}
		void Tue(Raster& r, int x, int y, int zBoden, uint32_t s) {
			Cw::Zugang::TuerSpec t; t.x = x; t.y = y; t.achse = 0; t.dicke = 2; t.aussen = -1; t.zBoden = zBoden; t.breite = 2; t.hoehe = 3; t.art = Cw::Zugang::NATIV; t.salz = s;
			std::string e; Ok(Cw::Zugang::Tuer(r, t, &e), "Tuer: " + e);
		}
		void Trp(Raster& r, int x, int y, int richtung, int zUnten, int hoehe, int breite, int tiefe, uint32_t s) {
			Cw::Zugang::TreppeSpec t; t.x = x; t.y = y; t.richtung = richtung; t.zUnten = zUnten; t.hoehe = hoehe; t.breite = breite; t.tiefe = tiefe; t.salz = s;
			std::string e; Ok(Cw::Zugang::Treppe(r, t, &e), "Treppe: " + e);
		}
		void Dielen(Raster& r, int x0, int y0, int x1, int y1, int z, uint32_t s) {
			for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) r.Setze(x, y, z, M::Holz(x, y, z, s, M::kBrettHell, 0));
		}
		F Pal(const M::Palette& p, int i) { return p.t[std::min(i, p.n - 1)]; }

		struct Stil { const M::Palette* wand; const M::Palette* dach; F putz, balken; bool fachwerkOben, fachwerkAlles; };
		const M::Palette kPutzGelb = { { { 196, 182, 152 }, { 208, 194, 162 }, { 218, 204, 172 }, { 218, 204, 172 } }, 3 };
		const M::Palette kDachBraun = { { { 92, 66, 48 }, { 106, 76, 54 }, { 120, 86, 60 }, { 120, 86, 60 } }, 3 };
		const Stil kStile[4] = {
			{ &M::kGranit,    &M::kSchieferdach, F{ 204, 192, 168 }, F{ 92, 64, 42 },  true,  false },   // 0: Granit unten, Putz und Balken oben, Schiefer
			{ &M::kSandstein, &M::kZiegelrot,    F{ 210, 192, 154 }, F{ 124, 86, 54 }, false, false },   // 1: Sandstein, rote Ziegel
			{ &M::kGranit,    &kDachBraun,       F{ 200, 186, 156 }, F{ 88, 62, 42 },  true,  true  },   // 2: Sockel aus Stein, darueber Fachwerk, Holzschindeln
			{ &M::kKalk,      &M::kSchieferdach, F{ 214, 208, 192 }, F{ 72, 56, 44 },  true,  false },   // 3: gekalkt, dunkle Balken, Schiefer
		};

		struct Spec { int W, D, fl, roof, stil; float lauf; };
		// W, D = Rastermasse (Rand 1 links, rechts und hinten, 2 Vorplatz vorn), fl = Geschosse, roof: 0 First entlang x, 1 First entlang y (Giebel zur Strasse), 2 Pultdach
		const Spec kWohn[WH_ANZ] = {
			{ 13, 12, 1, 0, 0, 1.2f }, { 18, 14, 2, 1, 2, 1.1f }, { 18, 13, 2, 0, 1, 1.3f }, { 12, 15, 1, 1, 3, 1.0f }, { 22, 16, 2, 0, 0, 1.25f },
			{ 14, 12, 1, 2, 1, 1.6f }, { 19, 15, 2, 1, 3, 1.15f }, { 18, 17, 2, 0, 2, 1.2f }, { 24, 18, 2, 1, 1, 1.1f }, { 11, 11, 1, 1, 2, 0.95f } };
		// Terrassenhaeuser: W, D (Haus ohne Vorgarten), fl, roof, stil; Sockel aus kSockel
		const Spec kTerr[TH_ANZ] = { { 15, 12, 1, 0, 0, 1.2f }, { 18, 13, 2, 1, 3, 1.1f }, { 19, 12, 1, 1, 1, 1.15f }, { 16, 13, 1, 0, 2, 1.25f } };
		const int kSockel[TH_ANZ] = { 2, 3, 3, 2 };

		Werkhoefe::Gebaeude Haus(const Spec& sp, int sock, uint32_t seed) {
			Werkhoefe::Gebaeude g; Raster& r = g.r;
			const Stil& st = kStile[sp.stil];
			const int W = sp.W, fl = sp.fl, b0 = sock;
			const int run = sock > 0 ? (sock - 1) * 2 : 0;                              // Treppe vom Sockel: Stufentiefe 2
			const int yF = sock > 0 ? 2 + run + 2 + 1 : 2;                              // vorderste Wandzeile
			const int D = yF + (sp.D - 2);
			const int x0 = 1, x1 = W - 2, yB = D - 3;
			const int roofRise = (int)std::ceil(std::max(D, W) * 0.5f / sp.lauf) + 6;
			const int SZ = b0 + 6 * fl + roofRise + 8;
			r.Anlegen(W, D, SZ); g.fz = 0; r.erde = 0;
			const uint32_t s = seed ^ (0x4A11u + (uint32_t)(sp.W * 131 + sp.D * 17 + sock * 7 + sp.stil));
			const int doorX = x0 + (W - 3) / 2;
			const F w0 = Pal(*st.wand, 0), w2 = Pal(*st.wand, 2);
			// Bodenplatte: Pflaster mit leichter Abnutzung und Moos zum Rand
			for (int y = 0; y < D; y++) for (int x = 0; x < W; x++) {
				const float moos = std::max(0.0f, 1.0f - (float)std::min(std::min(x, W - 1 - x), D - 1 - y) / 3.0f) * 0.4f;
				r.Setze(x, y, 0, M::Pflaster(x, y, s, M::kPflasterBraun, 0.2f, moos));
			}
			if (sock > 0) {                                                             // Sockel: Stuetzmauern rundum, Oberflaeche Terrassenpflaster, Vorgarten mit Beeten
				for (int z = 1; z <= sock; z++) for (int y = 2; y <= yB + 1; y++) for (int x = x0; x <= x1; x++) {
					const bool oben = z == sock;
					if (oben) {
						const float moos = std::max(0.0f, 1.0f - (float)std::min(std::min(x - x0, x1 - x), y - 2) / 2.0f) * 0.35f;
						r.Setze(x, y, z, M::Pflaster(x, y, s + 5u, M::kPflasterGrau, 0.25f, moos));
					} else {
						const int u = (y == 2 || y == yB + 1) ? x : y;
						r.Setze(x, y, z, M::Mauer(u, z, (y == 2 || y == yB + 1 || x == x0 || x == x1) ? 0 : 1, s + 7u, *st.wand, 2));
					}
				}
				// Bruestung vorn (ohne Treppenschlitz) und Beete links und rechts der Treppe
				for (int x = x0; x <= x1; x++) if (x < doorX - 1 || x > doorX + 2) r.Setze(x, 2, sock + 1, M::Mauer(x, sock + 1, 0, s + 8u, *st.wand, 2));
				const int by0 = 3, by1 = yF - 2;
				for (int side = 0; side < 2; side++) {
					const int bx0 = side == 0 ? x0 + 1 : doorX + 4, bx1 = side == 0 ? doorX - 3 : x1 - 1;
					if (bx1 - bx0 < 2) continue;
					for (int y = by0; y <= by1; y++) for (int x = bx0; x <= bx1; x++) {
						const bool rand = x == bx0 || x == bx1 || y == by0 || y == by1;
						if (rand) r.Setze(x, y, sock + 1, M::Mauer(x + y, sock + 1, 2, s + 9u, *st.wand, 2));
						else {
							r.Setze(x, y, sock, M::Flecken(x, y, sock, s + 10u, M::kErde, 2.0f, 4));
							const uint32_t h = Hash(x, y, 77, s);
							if (h % 5u < 3u) r.Setze(x, y, sock + 1, M::Flecken(x, y, 1, s + 11u, M::kGras, 1.6f, 6));
							if (h % 9u == 0u) r.Setze(x, y, sock + 2, M::Flecken(x, y, 2, s + 12u, M::kGras, 1.4f, 6));
						}
					}
				}
			}
			if (sock > 0) Trp(r, doorX, 2, 1, 0, sock, 2, 2, s + 35u);                 // Treppe aus der Strasse auf den Sockel (Stufentiefe 2, bis zum Vorgarten)
			// Waende, Geschosse
			std::vector<O> keine;
			for (int f = 0; f < fl; f++) {
				const int zf = b0 + 6 * f, za = zf + 1, ze = zf + 5;
				const bool fach = f > 0 ? st.fachwerkOben : false;
				auto Seite = [&](int ax0, int ay0, int ax1, int ay1, uint32_t k) {
					if (fach) Fachwerk(r, ax0, ay0, ax1, ay1, za, ze, 2, st.putz, st.balken, 5, s + k, keine);
					else if (f == 0 && st.fachwerkAlles) {                            // Sockelmauer 2 Lagen, darueber Fachwerk
						Wand(r, ax0, ay0, ax1, ay1, za, za + 1, 2, w0, w2, 2, s + k, keine);
						Fachwerk(r, ax0, ay0, ax1, ay1, za + 2, ze, 2, st.putz, st.balken, 5, s + k + 50u, keine);
					} else Wand(r, ax0, ay0, ax1, ay1, za, ze, 2, w0, w2, 2, s + k, keine);
				};
				Seite(x0, yF, x1, yF, 1); Seite(x0, yB, x1, yB, 2);
				Seite(x0, yF + 2, x0, yB - 1, 3); Seite(x1 - 1, yF + 2, x1 - 1, yB - 1, 4);
				for (int z : { zf }) if (f > 0) Dielen(r, x0 + 2, yF + 2, x1 - 2, yB - 1, z, s + 20u + (uint32_t)f);
				if (f == 0) Dielen(r, x0 + 2, yF + 2, x1 - 2, yB - 1, zf, s + 19u);
			}
			// Treppe ins Obergeschoss (nur bei genug Breite): entlang der Rueckwand, 2 breit, Stufentiefe 1
			if (fl >= 2 && W >= 18) Trp(r, x0 + 5, yB - 3, 0, b0, 6, 2, 1, s + 30u);
			// Dach
			const int zT = b0 + 6 * fl;
			const F rb = Pal(*st.dach, 1), rc = Pal(*st.dach, 2), rf = Pal(*st.dach, 0);
			int top;
			if (sp.roof == 2) top = Pultdach(r, x0, yF - 1, x1, yB + 1, zT, false, 0, sp.lauf, 2, rb, rc, s + 31u);
			else top = Satteldach(r, x0, yF - 1, x1, yB + 1, zT, sp.roof == 0, 0, sp.lauf, 2, rb, rc, rf, true, st.putz, s + 32u);
			// Schornstein an der Seite (ueber der Traufe, ragt ueber den First)
			{
				const int cx = x1 - 3, cy = yB - 3;
				Schornstein(r, cx, cy, zT + 1, top + 3, 2.4f, 1.9f, 0.9f, Pal(*kStile[sp.stil].wand, 1), F{ 40, 38, 40 }, Pal(*kStile[sp.stil].wand, 2), 2, s + 33u);
			}
			// Tuer, Fenster
			Tue(r, doorX, yF, b0, s + 40u);
			for (int f = 0; f < fl; f++) {
				const int zf = b0 + 6 * f, zU = zf + 3;
				for (int x = x0 + 2; x <= x1 - 3; x += 5) {
					if (f == 0 && std::abs(x - doorX) < 4) continue;
					Fen(r, x, yF, 0, -1, zf, zU, s + 41u);
				}
				for (int x = x0 + 2; x <= x1 - 3; x += 5) Fen(r, x, yB, 0, 1, zf, zU, s + 43u);
				for (int y = yF + 4; y + 1 <= yB - 3; y += 6) { Fen(r, x0, y, 1, -1, zf, zU, s + 44u); Fen(r, x1 - 1, y, 1, 1, zf, zU, s + 45u); }
			}
			// Laterne neben der Tuer
			r.Setze(doorX - 2, yF - 1, b0 + 3, kLaterne);
			g.tuerX = doorX;
			return g;
		}

		// ---- Marktstand: 9 x 7 x 9, Vorderseite y = 0 (Kunden), Tuchdach in einer Farbe ----
		Werkhoefe::Gebaeude Stand(int v, uint32_t seed) {
			Werkhoefe::Gebaeude g; Raster& r = g.r; const int W = 9, D = 7; r.Anlegen(W, D, 11); g.fz = -1; g.tuerX = 4;
			const uint32_t s = seed ^ (0x5A4Du + (uint32_t)v * 977u);
			static const M::Palette tuch[3] = { { { { 150, 74, 56 }, { 164, 84, 62 }, { 176, 96, 70 }, { 176, 96, 70 } }, 3 },
			                                    { { { 58, 92, 112 }, { 68, 104, 124 }, { 80, 116, 134 }, { 80, 116, 134 } }, 3 },
			                                    { { { 176, 142, 70 }, { 190, 156, 80 }, { 202, 168, 92 }, { 202, 168, 92 } }, 3 } };
			const F holz = Pal(M::kEiche, 1), holz2 = Pal(M::kEiche, 0), brett = Pal(M::kBrettHell, 1);
			for (int dx : { 0, W - 1 }) for (int dy : { 0, D - 1 }) Quader(r, dx, dy, 0, dx, dy, 5, holz2, s + 1u, 3);           // vier Pfosten
			Quader(r, 1, 1, 0, W - 2, 1, 0, holz, s + 2u, 4);                                                                    // Theke: vorn nur 1 Block hoch (Vorgabe Sim)
			Quader(r, 1, D - 2, 0, W - 2, D - 2, 3, holz2, s + 4u, 4);                                                           // Regalwand hinten
			// Tuchdach (steigt nach hinten), Vorderkante hoeher als ein Kopf
			Pultdach(r, 0, 0, W - 1, D - 1, 5, false, 0, 1.6f, 1, Pal(tuch[v % 3], 0), Pal(tuch[v % 3], 2), s + 5u);
			// Waren auf der Theke: Kisten und Koerbe in gedaempften Farben, kein Muster
			static const F ware[6] = { { 168, 62, 48 }, { 196, 140, 60 }, { 112, 138, 66 }, { 186, 160, 110 }, { 126, 86, 62 }, { 150, 150, 142 } };
			for (int x = 1; x <= W - 2; x++) {                                                                                   // Waren im Regal hinten (vorn bleibt die Theke 1 hoch)
				const uint32_t h = Hash(x, 1, 3, s);
				if (h % 4u == 0u) continue;
				r.Setze(x, D - 3, 1 + (int)(h % 2u), Streuen(ware[h % 6u], h >> 4, 8));
			}
			for (int x = 2; x <= W - 3; x += 2) { const uint32_t h = Hash(x, 5, 4, s); r.Setze(x, D - 3, 4, Streuen(ware[h % 6u], h >> 5, 8)); }
			Zylinder(r, 1, 3, 0, 1, 1.3f, holz, 0.0f, s + 6u, 3);                                                                // Fass
			Quader(r, W - 3, 3, 0, W - 2, 4, 1, brett, s + 7u, 5);                                                              // Kisten
			r.Setze(4, 3, 4, kLaterne);
			return g;
		}

		// ---- Brunnen: Becken (Innenradius ri), Rand 2 dick, Stufen 2 breit; Mittelsaeule mit zweiter Schale ----
		struct BrSpec { int ri; float saeule, schale; };
		const BrSpec kBr[BR_ANZ] = { { 7, 1.6f, 3.4f }, { 5, 1.4f, 3.0f }, { 4, 1.2f, 2.6f } };
		Werkhoefe::Gebaeude Brunnen(int v, uint32_t seed) {
			Werkhoefe::Gebaeude g; Raster& r = g.r; const BrSpec& b = kBr[v];
			const int Rr = b.ri + 4, W = 2 * Rr + 1, c = Rr; r.Anlegen(W, W, 13); g.fz = 0; g.tuerX = c; r.erde = 0;
			const uint32_t s = seed ^ (0xB12Eu + (uint32_t)v * 311u);
			const M::Palette& pm = M::kGranit;
			for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) {
				const float d = std::sqrt((float)((x - c) * (x - c) + (y - c) * (y - c)));
				if (d > (float)Rr + 0.5f) continue;
				const int u = (int)std::lround(std::atan2((float)(y - c), (float)(x - c)) * (d + 1.0f));
				r.Setze(x, y, 0, M::Pflaster(x, y, s, M::kPflasterGrau, 0.3f, 0.1f));                                           // Boden (auch Beckenboden)
				if (d > (float)b.ri + 2.0f) { if (d <= (float)b.ri + 4.0f - 1.0f + 0.5f) r.Setze(x, y, 1, M::Mauer(u, 1, 2, s + 1u, pm, 2)); }   // unterste Stufe
				else if (d > (float)b.ri) {                                                                                       // Rand: 3 Lagen, Deckplatte heller
					for (int z = 1; z <= 2; z++) r.Setze(x, y, z, M::Mauer(u, z, (d > (float)b.ri + 1.0f) ? 0 : 1, s + 2u, pm, 2));
					r.Setze(x, y, 3, Streuen(F{ 150, 144, 134 }, Hash(x, y, 3, s + 3u), 4));
				}
				if (d <= b.saeule) for (int z = 1; z <= 5; z++) r.Setze(x, y, z, M::Mauer(u, z, 3, s + 4u, pm, 2));            // Mittelsaeule
				if (d <= b.schale) {                                                                                              // zweite Schale
					r.Setze(x, y, 6, M::Mauer(u, 6, 4, s + 5u, pm, 2));
					if (d > b.schale - 0.9f) { r.Setze(x, y, 7, M::Mauer(u, 7, 5, s + 6u, pm, 2)); }
				}
				if (d <= 0.8f) for (int z = 7; z <= 9; z++) r.Setze(x, y, z, M::Mauer(u, z, 6, s + 7u, pm, 2));                 // Kopf der Saeule (Wasserspeier)
			}
			return g;
		}
	}

	std::vector<Wasser> BrunnenWasser(int art) {
		std::vector<Wasser> w; if (art < BR0 || art >= BR0 + BR_ANZ) return w;
		const BrSpec& b = kBr[art - BR0]; const int c = b.ri + 4;
		for (int y = 0; y < 2 * c + 1; y++) for (int x = 0; x < 2 * c + 1; x++) {
			const float d = std::sqrt((float)((x - c) * (x - c) + (y - c) * (y - c)));
			if (d <= (float)b.ri - 0.5f && d > b.saeule + 0.4f) { w.push_back({ x, y, 1 }); w.push_back({ x, y, 2 }); }       // Becken: zwei Lagen, 1 Block unter dem Rand
			if (d <= b.schale - 1.2f && d > 1.0f) w.push_back({ x, y, 7 });                                                  // obere Schale: eine Lage
		}
		return w;
	}
	const char* Name(int art) {
		static const char* n[ANZAHL] = { "Wohnhaus 1", "Wohnhaus 2", "Wohnhaus 3", "Wohnhaus 4", "Wohnhaus 5", "Wohnhaus 6", "Wohnhaus 7", "Wohnhaus 8", "Wohnhaus 9", "Wohnhaus 10",
			"Terrassenhaus 1", "Terrassenhaus 2", "Terrassenhaus 3", "Terrassenhaus 4", "Marktstand 1", "Marktstand 2", "Marktstand 3", "Brunnen gross", "Brunnen mittel", "Brunnen klein" };
		return (art >= 0 && art < ANZAHL) ? n[art] : "?";
	}
	Werkhoefe::Gebaeude Bauen(int art, uint32_t seed) {
		Fehler().clear();
		if (art < WH0 + WH_ANZ) return Haus(kWohn[art - WH0], 0, seed);
		if (art < TH0 + TH_ANZ) return Haus(kTerr[art - TH0], kSockel[art - TH0], seed);
		if (art < MS0 + MS_ANZ) return Stand(art - MS0, seed);
		return Brunnen(art - BR0, seed);
	}
	int Pruefe(int art, uint32_t seed, std::vector<std::string>& fehler) {
		Werkhoefe::Gebaeude g = Bauen(art, seed);
		int n = 0;
		for (const std::string& e : Fehler()) { fehler.push_back(std::string(Name(art)) + ": " + e); n++; }
		n += Cw::Zugang::Pruefe(g.r, fehler);
		return n;
	}
}
