#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Werkhoefe.cpp -- siehe Werkhoefe.h. Reine Rechnung: nur Cw/Bauteile.h und Cw/Stationen.h, kein Spielzugriff.
#include "Werkhoefe.h"
#include "Cw/Grossstationen.h"
#include "Cw/Zugang.h"
#include "Cw/Material.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

using namespace Cw::Bauteile;
using Cw::Stationen::Modellstation;

namespace Werkhoefe {
	namespace {
		typedef Cw::Bauteile::Farbe F;
		typedef Cw::Bauteile::Oeffnung O;

		// Farbpalette (alle Kanalwerte abseits der Markerwerte 0/127/255)
		const F kStein{ 128, 124, 118 }, kStein2{ 98, 96, 94 }, kDunkel{ 62, 62, 66 };
		const F kSchiefer{ 68, 74, 86 }, kSchiefer2{ 56, 62, 74 }, kFirst{ 44, 48, 58 };
		const F kPlatte{ 112, 110, 108 }, kPlatte2{ 90, 88, 88 }, kRuss{ 36, 34, 36 }, kKohle{ 30, 30, 34 };
		const F kHolz{ 106, 74, 46 }, kHolz2{ 78, 54, 34 }, kBrett{ 160, 120, 76 }, kBrett2{ 140, 102, 64 };
		const F kRinde{ 96, 68, 44 }, kSchnitt{ 196, 160, 110 };
		const F kMetall{ 150, 155, 165 }, kRost{ 150, 80, 50 }, kTrog{ 52, 74, 110 };
		const F kPutz{ 214, 202, 178 }, kZiegel{ 150, 64, 48 }, kZiegel2{ 128, 52, 40 };

		void Stat(Gebaeude& g, int typ, int x, int y, int z) { g.stationen.push_back(Cw::Stationen::Auf(typ, x, y, z)); g.grossArt.push_back(-1); }
		// Grosse Station (Cw::Grossstationen) in die Halle setzen (2026-12-01, Vorgabe Sim: in den Werkstaetten, nicht im Hof).
		// Das Modell steht mit z 0 auf dem Hallenboden (fz + 1), die Vorderseite (freie Zeilen vor der nativen Station) zeigt
		// nach -y, also zum Tor. Der Bereich darueber wird ausgeraeumt (bei der Weberei oeffnet das die Zwischendecke).
		void GrossEin(Gebaeude& g, int art, int x0, int y0, uint32_t seed) {
			const Cw::Grossstationen::Modell m = Cw::Grossstationen::Bauen(art, seed);
			const int z0 = g.fz + 1;
			Leere(g.r, x0, y0, z0, x0 + m.r.sx - 1, y0 + m.r.sy - 1, z0 + m.r.sz - 1);
			for (int z = 0; z < m.r.sz; z++) for (int y = 0; y < m.r.sy; y++) for (int x = 0; x < m.r.sx; x++) { Farbe c; if (m.r.Lies(x, y, z, &c)) g.r.Setze(x0 + x, y0 + y, z0 + z, c); }
			Modellstation st = m.station; st.x += x0; st.y += y0; st.z += z0;
			g.stationen.push_back(st); g.grossArt.push_back(art);
		}

		// Zugang (Cw/Zugang.h): Fehler beim Bauen werden gemerkt und von der Vorschau/Pruefung gemeldet
		std::vector<std::string>& BauFehler() { static std::vector<std::string> f; return f; }
		void Ok(bool ok, const std::string& was) { if (!ok) BauFehler().push_back(was); }
		// Fenster 2 x 2 (oder breiter/hoeher in Vielfachen von 2) in einer Wand, Bruestung/Sturz aus Rahmenstein
		void Fen(Raster& r, int x, int y, int achse, int dicke, int aussen, int zBoden, int zUnten, int breite, int hoehe, uint32_t salz) {
			Cw::Zugang::FensterSpec f; f.x = x; f.y = y; f.achse = achse; f.dicke = dicke; f.aussen = aussen; f.zBoden = zBoden; f.zUnten = zUnten; f.breite = breite; f.hoehe = hoehe; f.salz = salz;
			std::string e; Ok(Cw::Zugang::Fenster(r, f, &e), "Fenster: " + e);
		}
		void Tue(Raster& r, int x, int y, int achse, int dicke, int aussen, int zBoden, int breite, int hoehe, int art, uint32_t salz) {
			Cw::Zugang::TuerSpec t; t.x = x; t.y = y; t.achse = achse; t.dicke = dicke; t.aussen = aussen; t.zBoden = zBoden; t.breite = breite; t.hoehe = hoehe; t.art = art; t.salz = salz;
			std::string e; Ok(Cw::Zugang::Tuer(r, t, &e), "Tuer: " + e);
		}
		void Trp(Raster& r, int x, int y, int richtung, int zUnten, int hoehe, int breite, int tiefe, uint32_t salz) {
			Cw::Zugang::TreppeSpec t; t.x = x; t.y = y; t.richtung = richtung; t.zUnten = zUnten; t.hoehe = hoehe; t.breite = breite; t.tiefe = tiefe; t.salz = salz;
			std::string e; Ok(Cw::Zugang::Treppe(r, t, &e), "Treppe: " + e);
		}
		// Bodenbelag mit Abnutzung entlang von Wegen (Rechtecke [x0..x1] x [y0..y1], Abfall ueber 'weich' Bloecke)
		struct Weg { int x0, y0, x1, y1; };
		float Abnutz(const std::vector<Weg>& w, int x, int y, float weich) {
			float best = 0.0f;
			for (const Weg& a : w) {
				const float dx = (float)std::max(std::max(a.x0 - x, 0), x - a.x1), dy = (float)std::max(std::max(a.y0 - y, 0), y - a.y1);
				best = std::max(best, 1.0f - std::sqrt(dx * dx + dy * dy) / weich);
			}
			return best;
		}
		void Belag(Raster& r, int x0, int y0, int x1, int y1, int z, const Cw::Material::Pflasterart& art, uint32_t salz, const std::vector<Weg>& w, float moos) {
			for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
				const float a = Abnutz(w, x, y, 5.0f);
				const bool rand = x < x0 + 3 || y < y0 + 3 || x > x1 - 3 || y > y1 - 3;          // Moos und Erde in den Ecken und an den Raendern
				r.Setze(x, y, z, Cw::Material::Pflaster(x, y, salz, art, std::max(0.0f, a), rand ? std::min(1.0f, moos + 0.35f) * (1.0f - a) : moos * (1.0f - a)));
			}
		}

		// Glut: Lichtbloecke (City::IsGlowColor) im Wechsel mit Kohle
		void Glut(Raster& r, int x0, int y0, int x1, int y1, int z, uint32_t salz) {
			for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
				const uint32_t h = Hash(x, y, z, salz) % 7;
				r.Setze(x, y, z, h < 3 ? kGluten[0] : (h < 5 ? kGluten[1] : kKohle));
			}
		}
		// Kreisscheibe (Rund-Fuellung) in einer Lage
		void Scheibe(Raster& r, float cx, float cy, float rad, int z, F c, uint32_t salz, int streu) {
			for (int y = (int)std::floor(cy - rad) - 1; y <= (int)std::ceil(cy + rad) + 1; y++)
				for (int x = (int)std::floor(cx - rad) - 1; x <= (int)std::ceil(cx + rad) + 1; x++) {
					const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
					if (dx * dx + dy * dy <= rad * rad) r.Setze(x, y, z, Streuen(c, Hash(x, y, z, salz), streu));
				}
		}
	}

	const char* Name(int art) {
		switch (art) { case SCHMIEDE: return "Grosse Schmiede"; case SAEGEWERK: return "Saegewerk am Muehlbach"; case WEBEREI: return "Weberei"; default: return "?"; }
	}
	const char* HofName(int h) {
		switch (h) {
			case KOHLEBUNKER: return "Kohlebunker"; case ERZLAGER: return "Erzlager"; case HOLZLAGER: return "Holzlager";
			case BRETTERLAGER: return "Bretterlager"; case TROCKENGESTELL: return "Trockengestell"; case FAERBEBOTTICHE: return "Faerbebottiche"; default: return "?";
		}
	}
	int Anzahl(const Gebaeude& g, int typ) { int n = 0; for (const Modellstation& s : g.stationen) if (s.typ == typ) n++; return n; }

	// =============================================================================================================
	// Grosse Schmiede: Esshalle, 96 x 62 x 60. Vorderseite (y = 0) mit Saeulengang, hinten die Oefen mit Kaminwaenden und
	// Rauchfaengen, in der Mitte die Gemeinschaftsesse mit hohem Schornstein. Seitlich zwei Emporen (Lager, Werkzeug) mit
	// Treppen (Cw::Zugang), Seitentueren, Hintertuer und Fenster (natives Fensterobjekt). Boden: russiges Pflaster mit Abnutzung
	// auf dem Mittelgang und vor den Oefen, Moos und Erde in den Ecken des Vorplatzes.
	// =============================================================================================================
	Gebaeude Schmiede(uint32_t seed) {
		Gebaeude g; Raster& r = g.r; const int W = 96, D = 62;
		r.Anlegen(W, D, 60); g.fz = 0; g.tuerX = W / 2; r.erde = 0;
		const uint32_t s = seed ^ 0x5C41D0u;
		const int hx = 47, hy = 32;                                                  // Mitte der Gemeinschaftsesse

		// Boden: Vorplatz (grau, mit Moos) und Halle (russig); Abnutzung auf Mittelgang, vor Oefen und Ambossen
		const std::vector<Weg> wege = { { hx - 3, 0, hx + 3, 40 }, { 6, 10, W - 7, 14 }, { 6, 42, W - 7, 50 }, { 4, 0, 6, 9 }, { W - 7, 0, W - 5, 9 } };
		Belag(r, 0, 0, W - 1, 9, 0, Cw::Material::kPflasterGrau, s, wege, 0.25f);
		Belag(r, 0, 10, W - 1, D - 1, 0, Cw::Material::kPflasterRuss, s + 1, wege, 0.10f);

		// Waende: Seiten und Rueckwand aus Stein (Mauerwerk), Fenster als natives Fensterobjekt
		Wand(r, 2, 8, 2, 59, 1, 16, 2, kStein, kStein2, 2, s + 3, std::vector<O>());
		Wand(r, W - 4, 8, W - 4, 59, 1, 16, 2, kStein, kStein2, 2, s + 4, std::vector<O>());
		Wand(r, 2, 58, W - 3, 58, 1, 16, 2, kStein, kStein2, 2, s + 5, std::vector<O>());

		// Saeulengang an der Vorderseite
		for (int k = 0; k < 8; k++) Pfeiler(r, 4 + 12 * k, 8, 1, 14, 2, kStein, kStein2, s + 10 + k);
		Quader(r, 2, 8, 15, W - 3, 9, 16, kHolz2, s + 6, 3);

		// Dach: flaches Schieferdach mit steinernen Giebeln
		Satteldach(r, 0, 6, W - 1, D - 1, 17, true, 0, 2.0f, 2, kSchiefer, kSchiefer2, kFirst, true, kStein, s + 7);

		// Querbalken mit Laternen
		for (int x = 6; x < W - 4; x += 12) {
			if (std::abs(x - hx) < 10 || (x >= 19 && x <= 33)) continue;      // Mitte frei (Gemeinschaftsesse), ebenso ueber der grossen Esse
			Quader(r, x, 10, 15, x + 1, 57, 16, kHolz2, s + 8, 3);
			for (int y = 20; y <= 48; y += 14) r.Setze(x, y, 14, kLaterne);
		}

		// Gemeinschaftsesse: Feuergrube, Rauchfang auf vier Pfeilern, Schornstein
		QuaderHohl(r, hx - 5, hy - 5, 1, hx + 5, hy + 5, 2, kStein2, 2, false, false, s + 20, 3);
		Glut(r, hx - 3, hy - 3, hx + 3, hy + 3, 1, s + 21);
		for (int i = 0; i < 6; i++) r.Setze(hx - 2 + (int)(Hash(i, 1, 2, s) % 5), hy - 2 + (int)(Hash(i, 3, 4, s) % 5), 2, kGluten[i & 1]);
		const int px[2] = { hx - 8, hx + 7 }, py[2] = { hy - 8, hy + 7 };
		for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) Pfeiler(r, px[a], py[b], 1, 14, 2, kStein, kStein2, s + 22);
		for (int z = 15; z <= 23; z++) {
			const float h = 8.0f - (float)(z - 15) * 3.0f / 8.0f;
			QuaderHohl(r, (int)std::lround(hx + 0.5f - h), (int)std::lround(hy + 0.5f - h), z, (int)std::lround(hx + 0.5f + h) - 1, (int)std::lround(hy + 0.5f + h) - 1, z, z == 15 ? kHolz2 : kStein2, 1, false, false, s + 23, 4);
		}
		for (int z = 17; z <= 44; z++) for (int y = hy - 4; y <= hy + 5; y++) for (int x = hx - 4; x <= hx + 5; x++) {
			const float dx = x + 0.5f - hx - 0.5f, dy = y + 0.5f - hy - 0.5f;
			if (dx * dx + dy * dy <= 3.3f * 3.3f) r.Loesche(x, y, z);
		}
		Schornstein(r, hx, hy, 24, 58, 5.6f, 3.8f, 1.7f, kStein, kRuss, kStein2, 6, s + 24);

		// Oefen an der Rueckwand: je ein Kaminzug mit Schornstein ueber dem Dach
		for (int i = 0; i < 8; i++) {
			const int x = 8 + 11 * i;
			Quader(r, x - 2, 56, 1, x + 3, 57, 15, kStein2, s + 30 + i, 4);
			Quader(r, x - 2, 56, 8, x + 3, 57, 8, kDunkel, s + 31, 2);               // Rauchfang-Kante
			Schornstein(r, x, 57, 17, 30, 2.9f, 2.3f, 1.0f, kStein, kRuss, kStein2, 3, s + 40 + i);
			Stat(g, Cw::Stationen::OFEN, x, 54, 1);
			// Kohlekasten neben dem Ofen
			QuaderHohl(r, x + 4, 55, 1, x + 7, 57, 3, kHolz2, 1, false, false, s + 50, 3);
			Quader(r, x + 5, 56, 1, x + 6, 56, 2, kKohle, s + 51, 4);
			// Amboss mit Loeschtrog
			Stat(g, Cw::Stationen::AMBOSS, x, 45, 1);
			QuaderHohl(r, x + 3, 44, 1, x + 6, 46, 2, kHolz, 1, false, false, s + 52, 3);
			Quader(r, x + 4, 45, 1, x + 5, 45, 1, kTrog, s + 53, 3);
			// Anpassungsbank vorn (versetzt zum Saeulenraster)
			Stat(g, Cw::Stationen::ANPASSUNGSBANK, 10 + 10 * i, 13, 1);
		}

		// Emporen links und rechts (Oberkante z 8, 5 breit, y 28..44), Treppe davor (y 14..27), Stuetzen, Gelaender, Lagergut
		for (int seite = 0; seite < 2; seite++) {
			const int x0 = seite == 0 ? 4 : W - 9, x1 = x0 + 4;                      // Empore x0..x1
			Quader(r, x0, 28, 8, x1, 44, 8, kBrett2, s + 60 + seite, 4);
			for (int y = 30; y <= 44; y += 7) for (int x : { x0 + (seite == 0 ? 0 : 4) }) Quader(r, x, y, 1, x, y, 7, kHolz2, s + 62, 3);
			for (int y = 28; y <= 44; y++) Quader(r, seite == 0 ? x1 : x0, y, 9, seite == 0 ? x1 : x0, y, 9, kHolz2, s + 64, 3);   // Bruestung zur Halle
			Trp(r, x0 + 1, 14, 1, 0, 8, 3, 2, s + 66 + (uint32_t)seite);
			Holzstapel(r, x0 + (seite == 0 ? 0 : 1), 38, 9, 6, 1, 2, false, kRinde, kSchnitt, s + 68);                       // Kohle- und Holzvorrat oben
			Quader(r, x0 + 1, 31, 9, x0 + 2, 32, 10, kHolz, s + 69, 4); Quader(r, x0 + 1, 35, 9, x0 + 2, 35, 9, kHolz, s + 70, 4);   // Kisten
			for (int y = 30; y <= 42; y += 6) { for (int z = 11; z <= 13; z++) Quader(r, seite == 0 ? 3 : W - 4, y, z, seite == 0 ? 3 : W - 4, y + 1, z, (z == 12) ? kMetall : kRost, s + 71, 8); }   // Werkzeug an der Wand
			r.Setze(seite == 0 ? x0 + 2 : x0 + 2, 36, 13, kLaterne);
		}
		// Fenster: oben in den Seitenwaenden und der Rueckwand (natives Fensterobjekt), Eingaenge: zwei Seitentueren, Hintertuer
		for (int y = 18; y <= 52; y += 12) {
			if (y > 24 && y < 48) { Fen(r, 2, y, 1, 2, -1, 0, 10, 2, 2, s + 80); Fen(r, W - 4, y, 1, 2, 1, 0, 10, 2, 2, s + 81); }
		}
		for (int x = 12; x <= W - 14; x += 14) if (std::abs(x - hx) > 8) Fen(r, x, 58, 0, 2, 1, 0, 9, 2, 2, s + 82);
		// (2026-12-01) kleine Tuer entfernt: grosse Werkstaetten nur mit den grossen Toren (Vorgabe Sim) -- Tue(r, 2, 48, 1, 2, -1, 0, 2, 3, Cw::Zugang::NATIV, s + 83);
		// (2026-12-01) kleine Tuer entfernt: grosse Werkstaetten nur mit den grossen Toren (Vorgabe Sim) -- Tue(r, W - 4, 48, 1, 2, 1, 0, 2, 3, Cw::Zugang::NATIV, s + 8
		// (2026-12-01) kleine Tuer entfernt: grosse Werkstaetten nur mit den grossen Toren (Vorgabe Sim) -- Tue(r, hx - 8 + 22, 58, 0, 2, 1, 0, 2, 3, Cw::Zugang::NATIV,

		// Vorplatz: zwei Feuerschalen und Laternen am Saeulengang
		for (int i = 0; i < 2; i++) {
			const int bx = i == 0 ? 12 : W - 13;
			Zylinder(r, bx, 3, 1, 3, 1.6f, kStein2, 0.0f, s + 70);
			Zylinder(r, bx, 3, 4, 4, 1.8f, kDunkel, 0.0f, s + 71);
			r.Setze(bx, 3, 5, kGluten[0]); r.Setze(bx + 1, 3, 5, kGluten[1]); r.Setze(bx, 4, 5, kGluten[1]);
		}
		for (int k = 0; k < 8; k++) r.Setze(4 + 12 * k, 7, 13, kLaterne);
		GrossEin(g, Cw::Grossstationen::ESSE, 20, 24, seed);                        // grosse Esse links neben der Gemeinschaftsesse
		return g;
	}

	// =============================================================================================================
	// Saegewerk am Muehlbach: 84 x 64 x 38. Rinne y 8..16 (kanalY = 12, Halbbreite 4) auf der ganzen Breite, Wasserrad
	// (statisch) bei x = 22, Holzhalle nordlich der Rinne, Steg bei x 55..61. Der Boden liegt auf fz = 3 (Wasserspiegel 2 unter
	// dem Boden). Hinten ein Dachboden (Empore z fz+8) mit Treppe, Tor zum Steg, Seitentueren, Fenster.
	// =============================================================================================================
	Gebaeude Saegewerk(uint32_t seed) {
		Gebaeude g; Raster& r = g.r; const int W = 84, D = 64, fz = 3;
		r.Anlegen(W, D, 38); g.fz = fz; g.tuerX = 58; g.kanalY = 12; g.kanalHalb = 4; g.radX = 22; g.brueckeX0 = 55; g.brueckeX1 = 61; r.erde = fz;
		const uint32_t s = seed ^ 0x5A6E01u;

		// Boden: Hof suedlich des Baches aus Saegemehl, Erde und Pflaster, Halle aus Dielen
		const std::vector<Weg> hofWege = { { 55, 0, 61, 6 }, { 0, 0, W - 1, 1 } };
		Belag(r, 0, 0, W - 1, 6, fz, Cw::Material::kPflasterBraun, s, hofWege, 0.35f);
		for (int y = 18; y <= D - 1; y++) for (int x = 0; x <= W - 1; x++) r.Setze(x, y, fz, Cw::Material::Holz(x, y, fz, s + 1, Cw::Material::kBrettHell, 0));
		// Steg ueber den Bach (Bretter, Gelaender), Weg zum Tor
		// Steg: siehe Ende der Funktion (Bogenbruecke aus dem SDK, 2026-12-01)

		// Halle: Holzwaende mit Pfosten, Tor zum Steg, Fenster
		Wand(r, 2, 18, W - 3, 18, fz + 1, fz + 14, 2, kBrett, kBrett2, 2, s + 10, std::vector<O>());
		Wand(r, 2, 20, 2, D - 3, fz + 1, fz + 14, 2, kBrett, kBrett2, 2, s + 11, std::vector<O>());
		Wand(r, W - 4, 20, W - 4, D - 3, fz + 1, fz + 14, 2, kBrett, kBrett2, 2, s + 12, std::vector<O>());
		Wand(r, 2, D - 4, W - 3, D - 4, fz + 1, fz + 14, 2, kBrett, kBrett2, 2, s + 13, std::vector<O>());
		for (int x = 2; x <= W - 4; x += 10) { Quader(r, x, 18, fz + 1, x + 1, 19, fz + 14, kHolz2, s + 14, 3); Quader(r, x, D - 4, fz + 1, x + 1, D - 3, fz + 14, kHolz2, s + 15, 3); }
		for (int y = 20; y <= D - 4; y += 10) { Quader(r, 2, y, fz + 1, 3, y + 1, fz + 14, kHolz2, s + 16, 3); Quader(r, W - 4, y, fz + 1, W - 3, y + 1, fz + 14, kHolz2, s + 17, 3); }

		// Dach (Holzschindeln), First entlang x
		const F schind{ 112, 80, 54 }, schind2{ 96, 68, 46 };
		Satteldach(r, 0, 17, W - 1, D - 1, fz + 15, true, 0, 1.5f, 2, schind, schind2, kHolz2, true, kBrett2, s + 18);
		// Querbalken mit Laternen
		for (int x = 10; x < W - 6; x += 12) { Quader(r, x, 20, fz + 14, x + 1, D - 5, fz + 14, kHolz2, s + 19, 3); for (int y = 28; y <= 52; y += 12) r.Setze(x, y, fz + 13, kLaterne); }

		// Wasserrad: Achse y 6..26 durch die Vorderwand, Mitte x = 22, z = fz + 9; Schaufeln tauchen ins Wasser
		const RadFarben rf{ kHolz, kHolz2, kBrett2, kStein2, kDunkel };
		Quader(r, 19, 3, fz, 25, 6, fz + 13, kStein, s + 20, 4);                      // Lagerpfeiler suedlich des Baches
		Quader(r, 19, 3, fz + 14, 25, 6, fz + 14, kStein2, s + 21, 2);
		Rad(r, true, g.radX, 9, 7, fz + 9, 7.5f, 8, 16, 6, 26, rf, s + 22);
		// Zahnrad im Inneren und Kurbelstange zum Saegegatter
		Rad(r, true, g.radX, 22, 2, fz + 9, 3.5f, 0, 10, 20, 24, rf, s + 23);
		Balken(r, g.radX, 24, fz + 9, 38, 36, fz + 4, 1, kHolz2);
		// Saegegatter: zwei Pfosten, Rahmen, Klinge, Stamm auf Schlitten
		Quader(r, 32, 32, fz + 1, 33, 33, fz + 11, kHolz, s + 24, 3); Quader(r, 42, 32, fz + 1, 43, 33, fz + 11, kHolz, s + 25, 3);
		Quader(r, 32, 32, fz + 11, 43, 33, fz + 12, kHolz2, s + 26, 3);
		Quader(r, 37, 32, fz + 3, 38, 33, fz + 10, kMetall, s + 27, 6);
		Quader(r, 34, 24, fz + 1, 35, 56, fz + 1, kHolz2, s + 28, 3); Quader(r, 40, 24, fz + 1, 41, 56, fz + 1, kHolz2, s + 29, 3);
		Quader(r, 35, 26, fz + 2, 40, 48, fz + 4, kRinde, s + 30, 6);
		// Bretterstapel an der Westwand, Rundholz an der Ostwand
		Bretterstapel(r, 4, 26, fz + 1, 14, 5, 10, false, kBrett, kHolz2, s + 31);
		Bretterstapel(r, 4, 42, fz + 1, 12, 5, 10, false, kBrett2, kHolz2, s + 32);
		Holzstapel(r, 75, 24, fz + 1, 14, 3, 5, false, kRinde, kSchnitt, s + 33);
		Holzstapel(r, 75, 40, fz + 1, 14, 3, 5, false, kRinde, kSchnitt, s + 34);

		// Dachboden hinten (Oberkante fz + 8, y 54..60, x 4..78), Treppe (x 14..16) von y 40, Stuetzen, Gelaender, Vorrat
		Quader(r, 4, 54, fz + 8, 78, 60, fz + 8, kBrett2, s + 35, 4);
		for (int x = 6; x <= 76; x += 10) { Quader(r, x, 55, fz + 1, x, 55, fz + 7, kHolz2, s + 36, 3); if (x > 18) Quader(r, x, 59, fz + 1, x, 59, fz + 7, kHolz2, s + 37, 3); }
		for (int x = 4; x <= 78; x++) if (x < 13 || x > 17) Quader(r, x, 54, fz + 9, x, 54, fz + 9, kHolz2, s + 38, 3);    // Gelaender zur Halle
		Trp(r, 14, 40, 1, fz, 8, 3, 2, s + 39);
		Bretterstapel(r, 20, 57, fz + 9, 14, 3, 4, true, kBrett, kHolz2, s + 41);
		Holzstapel(r, 44, 57, fz + 9, 16, 2, 2, true, kRinde, kSchnitt, s + 42);
		Quader(r, 64, 57, fz + 9, 66, 59, fz + 10, kHolz, s + 43, 4); Quader(r, 69, 57, fz + 9, 70, 58, fz + 9, kHolz, s + 44, 4);
		r.Setze(30, 56, fz + 14, kLaterne);

		// Stationen: acht Saegen (zwei Reihen), acht Werkbaenke an der Rueckwand (unter dem Dachboden)
		for (int i = 0; i < 4; i++) { Stat(g, Cw::Stationen::SAEGE, 48 + 8 * i, 44, fz + 1); Stat(g, Cw::Stationen::SAEGE, 48 + 8 * i, 51, fz + 1); }
		const int wb[8] = { 8, 16, 24, 46, 54, 62, 70, 78 };
		for (int i = 0; i < 8; i++) Stat(g, Cw::Stationen::WERKBANK, wb[i], 57, fz + 1);
		GrossEin(g, Cw::Grossstationen::GROSSE_SAEGE, 62, 26, seed);                // grosse Saege rechts vom Tor, vor den Saegereihen
		// Hofplatz: Pfosten am Bachufer
		for (int x = 4; x < W; x += 16) if (x < 14 || x > 30) { Quader(r, x, 5, fz + 1, x, 5, fz + 3, kHolz2, s + 40, 3); r.Setze(x, 5, fz + 4, kLaterne); }

		// Zugaenge: Tor zum Steg (7 breit, Bogen), Seitentueren, Fenster (nativ)
		Tue(r, 55, 18, 0, 2, -1, fz, 7, 10, Cw::Zugang::BOGEN, s + 50);   // grosses Bogentor zum Steg
		// (2026-12-01) kleine Tuer entfernt: grosse Werkstaetten nur mit den grossen Toren (Vorgabe Sim) -- Tue(r, 2, 36, 1, 2, -1, fz, 2, 3, Cw::Zugang::NATIV, s + 51)
		// (2026-12-01) kleine Tuer entfernt: grosse Werkstaetten nur mit den grossen Toren (Vorgabe Sim) -- Tue(r, W - 4, 32, 1, 2, 1, fz, 2, 3, Cw::Zugang::NATIV, s + 
		for (int p = 8; p <= 36; p += 12) if (p + 3 < 20 || p > 30) Fen(r, 2 + p, 18, 0, 2, -1, fz, fz + 6, 2, 2, s + 53);
		Fen(r, 72, 18, 0, 2, -1, fz, fz + 6, 2, 2, s + 54);
		for (int y = 26; y <= 50; y += 12) { Fen(r, 2, y, 1, 2, -1, fz, fz + 6, 2, 2, s + 55); if (y != 32 && y != 38) Fen(r, W - 4, y, 1, 2, 1, fz, fz + 6, 2, 2, s + 56); }
		for (int x = 12; x <= 72; x += 20) Fen(r, x, D - 4, 0, 2, 1, fz, fz + 6, 2, 2, s + 57);
		// (2026-12-01) Bogenbruecke aus dem SDK statt des Bretterstegs (Vorgabe Sim). Ein Bogen braucht mindestens 22 Zellen Laenge
		// (Cw::Bauteile::BrueckeStichMax, Stich >= 2); vor der Halle sind nur 18 frei. Deshalb wird das ganze Raster um kVor Zeilen nach
		// vorn verlaengert (alle Voxel, Stationen, Zugangsteile und die Rinne wandern um kVor nach +y), dann liegt die Bruecke entlang y
		// von y = 18 + kVor - L bis zum Tor (y = 17 + kVor), die Fahrbahn auf x = brueckeX0..brueckeX1, z 0 der Bruecke = Hofboden fz.
		{
			const int kVor = 10, L = 23, B = g.brueckeX1 - g.brueckeX0 + 3;      // Fahrbahn = y 3..breite (breite - 2 Zellen) = Torbreite 7
			Raster n; n.Anlegen(r.sx, r.sy + kVor, r.sz); n.erde = r.erde;
			for (int z = 0; z < r.sz; z++) for (int y = 0; y < r.sy; y++) for (int x = 0; x < r.sx; x++) { Farbe c; if (r.Lies(x, y, z, &c)) n.Setze(x, y + kVor, z, c); }
			n.teile = r.teile; for (Cw::Bauteile::Teil& t : n.teile) t.v[1] += kVor;
			for (Modellstation& st : g.stationen) st.y += kVor;
			g.kanalY += kVor;
			Raster br; Cw::Bauteile::BrueckenInfo bi;
			const int stich = std::min(3, Cw::Bauteile::BrueckeStichMax(L));
			if (stich >= 2 && Cw::Bauteile::Bogenbruecke(br, L, B, stich, Cw::Bauteile::kBrueckeGranit, true, s + 2, &bi)) {
				const int y0 = 18 + kVor - L, xOff = g.brueckeX0 - bi.fahrY0;
				for (int z = 0; z < br.sz; z++) for (int by = 0; by < br.sy; by++) for (int bx = 0; bx < br.sx; bx++) {
					Farbe c; if (!br.Lies(bx, by, z, &c)) continue;
					n.Setze(xOff + by, y0 + bx, fz + z, c);
				}
			} else Ok(false, "Bogenbruecke im Saegewerk nicht moeglich");
			r = std::move(n);
		}
		return g;
	}

	// =============================================================================================================
	// Weberei: 88 x 58 x 44. Steinernes Erdgeschoss mit Torbogen, Fachwerk-Obergeschoss, steiles Ziegeldach, Treppe in das
	// Obergeschoss, Seitentueren, Fenster (natives Fensterobjekt).
	// =============================================================================================================
	Gebaeude Weberei(uint32_t seed) {
		Gebaeude g; Raster& r = g.r; const int W = 88, D = 58;
		r.Anlegen(W, D, 44); g.fz = 0; g.tuerX = 44; r.erde = 0;
		const uint32_t s = seed ^ 0x3EBE71u;
		const F wollA{ 190, 60, 52 }, wollB{ 70, 110, 170 }, wollC{ 224, 196, 88 }, wollD{ 90, 150, 92 }, wollE{ 232, 226, 214 };
		const F ballen[5] = { wollA, wollB, wollC, wollD, wollE };

		const std::vector<Weg> wege = { { 38, 0, 50, D - 1 }, { 6, 22, W - 7, 26 }, { 6, 36, W - 7, 40 } };
		Belag(r, 0, 0, W - 1, D - 1, 0, Cw::Material::kPflasterHell, s, wege, 0.20f);

		// Erdgeschoss: Stein, Torboegen vorn und hinten
		Wand(r, 2, 2, W - 3, 2, 1, 8, 2, kStein, kStein2, 2, s + 2, std::vector<O>());
		Wand(r, 2, D - 4, W - 3, D - 4, 1, 8, 2, kStein, kStein2, 2, s + 3, std::vector<O>());
		Wand(r, 2, 4, 2, D - 5, 1, 8, 2, kStein, kStein2, 2, s + 4, std::vector<O>());
		Wand(r, W - 4, 4, W - 4, D - 5, 1, 8, 2, kStein, kStein2, 2, s + 5, std::vector<O>());

		// Zwischendecke (Oberkante z 9), Treppe an der Ostseite (x 76..78) von y 8 aus
		for (int y = 2; y <= D - 3; y++) for (int x = 2; x <= W - 3; x++) r.Setze(x, y, 9, Cw::Material::Holz(x, y, 9, s + 6, Cw::Material::kBrettHell, 0));
		Trp(r, 76, 8, 1, 0, 9, 3, 2, s + 7);

		// Obergeschoss: Fachwerk
		Fachwerk(r, 2, 2, W - 3, 2, 10, 17, 2, kPutz, kHolz2, 7, s + 8, std::vector<O>());
		Fachwerk(r, 2, D - 4, W - 3, D - 4, 10, 17, 2, kPutz, kHolz2, 7, s + 9, std::vector<O>());
		Fachwerk(r, 2, 4, 2, D - 5, 10, 17, 2, kPutz, kHolz2, 8, s + 10, std::vector<O>());
		Fachwerk(r, W - 4, 4, W - 4, D - 5, 10, 17, 2, kPutz, kHolz2, 8, s + 11, std::vector<O>());

		// Dach: steil, rotes Ziegeldach; Schornstein
		Satteldach(r, 0, 0, W - 1, D - 1, 18, true, 0, 1.25f, 2, kZiegel, kZiegel2, kHolz2, true, kPutz, s + 12);
		Schornstein(r, 66, 44, 20, 38, 3.2f, 2.8f, 1.1f, kStein, kRuss, kStein2, 3, s + 13);

		// Erdgeschoss innen: Webstuehle (zwei Reihen), Spinnraeder an der Rueckwand, Ballenregale an den Seiten
		const int wx[4] = { 14, 32, 50, 68 };
		for (int i = 0; i < 4; i++) { Stat(g, Cw::Stationen::WEBSTUHL, wx[i], 24, 1); Stat(g, Cw::Stationen::WEBSTUHL, wx[i], 38, 1); }
		for (int i = 0; i < 8; i++) Stat(g, Cw::Stationen::SPINNRAD, 8 + 10 * i, 50, 1);
		GrossEin(g, Cw::Grossstationen::BRAUEINHEIT, 22, 9, seed);                  // vorn links und rechts des Mittelgangs, ueber zwei Geschosse
		GrossEin(g, Cw::Grossstationen::WEBEINHEIT, 55, 10, seed);
		Ballenregal(r, 4, 8, 1, 14, 2, 4, false, ballen, 5, kHolz2, s + 14);
		Ballenregal(r, 4, 30, 1, 14, 2, 4, false, ballen, 5, kHolz2, s + 15);
		Ballenregal(r, W - 6, 20, 1, 14, 2, 4, false, ballen, 5, kHolz2, s + 16);
		// Obergeschoss: Stofflager
		Ballenregal(r, 4, 8, 10, 20, 2, 4, false, ballen, 5, kHolz2, s + 17);
		Ballenregal(r, W - 6, 30, 10, 20, 2, 4, false, ballen, 5, kHolz2, s + 18);
		Ballenregal(r, 20, 6, 10, 36, 2, 3, true, ballen, 5, kHolz2, s + 19);
		Ballenregal(r, 20, D - 8, 10, 36, 2, 3, true, ballen, 5, kHolz2, s + 20);
		// Laternen
		for (int x = 10; x < W - 8; x += 16) for (int y = 14; y <= 46; y += 16) { r.Setze(x, y, 8, kLaterne); r.Setze(x, y, 16, kLaterne); }

		// Zugaenge: Torbogen vorn und hinten (8 breit, 8 hoch), Seitentueren, Fenster unten und oben
		Tue(r, 40, 2, 0, 2, -1, 0, 8, 8, Cw::Zugang::BOGEN, s + 30);
		Tue(r, 40, D - 4, 0, 2, 1, 0, 8, 8, Cw::Zugang::BOGEN, s + 31);
		// (2026-12-01) kleine Tuer entfernt: grosse Werkstaetten nur mit den grossen Toren (Vorgabe Sim) -- Tue(r, 2, 29, 1, 2, -1, 0, 2, 3, Cw::Zugang::NATIV, s + 32);
		// (2026-12-01) kleine Tuer entfernt: grosse Werkstaetten nur mit den grossen Toren (Vorgabe Sim) -- Tue(r, W - 4, 29, 1, 2, 1, 0, 2, 3, Cw::Zugang::NATIV, s + 3
		for (int p = 6; p <= 70; p += 10) if (p + 3 < 37 || p > 52) { Fen(r, 2 + p, 2, 0, 2, -1, 0, 3, 2, 2, s + 34); Fen(r, 2 + p, D - 4, 0, 2, 1, 0, 3, 2, 2, s + 35); }
		for (int p = 8; p <= 44; p += 9) if (4 + p < 27 || 4 + p > 31) { Fen(r, 2, 4 + p, 1, 2, -1, 0, 3, 2, 2, s + 36); Fen(r, W - 4, 4 + p, 1, 2, 1, 0, 3, 2, 2, s + 37); }
		for (int p = 5; p <= 75; p += 7) { Fen(r, 2 + p, 2, 0, 2, -1, 9, 12, 2, 2, s + 38); Fen(r, 2 + p, D - 4, 0, 2, 1, 9, 12, 2, 2, s + 39); }
		for (int p = 6; p <= 46; p += 8) { Fen(r, 2, 4 + p, 1, 2, -1, 9, 12, 2, 2, s + 40); Fen(r, W - 4, 4 + p, 1, 2, 1, 9, 12, 2, 2, s + 41); }
		return g;
	}

	// =============================================================================================================
	// Kleinteile fuer den Hof (fz = -1: die unterste Lage steht direkt auf dem Boden)
	// =============================================================================================================
	Gebaeude Hof(int h, uint32_t seed) {
		Gebaeude g; Raster& r = g.r; g.fz = -1;
		const uint32_t s = seed ^ (0x40F0u + (uint32_t)h * 977u);
		switch (h) {
			case KOHLEBUNKER:
				r.Anlegen(16, 10, 8);
				QuaderHohl(r, 0, 0, 0, 15, 9, 3, kHolz2, 1, true, false, s, 3);
				Haufen(r, 8, 5, 1, 6.0f, 6, kKohle, s + 1, 6);
				Quader(r, 1, 0, 0, 1, 0, 4, kHolz, s + 2, 3); Quader(r, 14, 9, 0, 14, 9, 4, kHolz, s + 3, 3);
				break;
			case ERZLAGER:
				r.Anlegen(18, 12, 8);
				Haufen(r, 5, 6, 0, 4.6f, 5, kRost, s, 14); Haufen(r, 12, 5, 0, 4.0f, 4, F{ 108, 112, 124 }, s + 1, 12);
				Quader(r, 8, 9, 0, 14, 10, 1, kHolz2, s + 2, 3);                    // Karrenbahn
				Quader(r, 9, 8, 1, 13, 10, 2, kHolz, s + 3, 3);
				break;
			case HOLZLAGER:
				r.Anlegen(20, 12, 8);
				Holzstapel(r, 0, 0, 0, 18, 4, 4, true, kRinde, kSchnitt, s);
				Holzstapel(r, 1, 9, 0, 17, 3, 3, true, kRinde, kSchnitt, s + 1);
				Quader(r, 0, 5, 0, 1, 7, 2, kHolz2, s + 2, 3);
				break;
			case BRETTERLAGER:
				r.Anlegen(18, 10, 12);
				Bretterstapel(r, 1, 1, 0, 14, 6, 9, true, kBrett, kHolz2, s);
				for (int x = 0; x < 18; x += 17) for (int y = 0; y < 10; y += 9) Quader(r, x, y, 0, x, y, 10, kHolz2, s + 1, 3);
				Pultdach(r, 0, 0, 17, 9, 10, false, 0, 3.0f, 1, kHolz, kHolz2, s + 2);
				break;
			case TROCKENGESTELL: {
				r.Anlegen(24, 4, 12);
				for (int x = 0; x < 24; x += 7) Quader(r, x, 1, 0, x, 1, 10, kHolz2, s, 3);
				Quader(r, 0, 1, 10, 23, 1, 10, kHolz, s + 1, 3);
				const F tuch[4] = { F{ 190, 60, 52 }, F{ 70, 110, 170 }, F{ 224, 196, 88 }, F{ 90, 150, 92 } };
				for (int x = 1; x < 23; x++) if ((x % 7) != 0) for (int z = 4; z <= 9; z++) r.Setze(x, 2, z, Streuen(tuch[((x - 1) / 7) & 3], Hash(x, 2, z, s + 2), 6));
				break;
			}
			default:  // FAERBEBOTTICHE: drei Bottiche mit Farbe (keine Wasserfarbe)
				r.Anlegen(18, 8, 6);
				{
					const F farbe[3] = { F{ 176, 44, 64 }, F{ 52, 72, 150 }, F{ 214, 170, 50 } };
					for (int i = 0; i < 3; i++) {
						Zylinder(r, 3 + 6 * i, 4, 0, 2, 2.9f, kHolz, 1.0f, s + (uint32_t)i, 3);
						Scheibe(r, 3 + 6 * i + 0.5f, 4.5f, 1.9f, 2, farbe[i], s + 9 + (uint32_t)i, 6);
					}
					Quader(r, 0, 0, 0, 17, 0, 0, kHolz2, s + 20, 3);
				}
				break;
		}
		return g;
	}

	Gebaeude Bauen(int art, uint32_t seed) {
		switch (art) { case SCHMIEDE: return Schmiede(seed); case SAEGEWERK: return Saegewerk(seed); default: return Weberei(seed); }
	}
}
