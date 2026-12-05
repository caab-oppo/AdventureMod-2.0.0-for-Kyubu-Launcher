#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Zwergenbauten.cpp -- siehe Zwergenbauten.h
#include "Zwergenbauten.h"
#include "Cw/Zugang.h"
#include "Cw/Material.h"
#include <algorithm>
#include <cmath>
#include <string>

using namespace Cw::Bauteile;

namespace Zwergenbauten {
	namespace {
		typedef Cw::Bauteile::Farbe F;
		typedef Cw::Bauteile::Oeffnung O;
		const F kStein{ 128, 124, 118 }, kStein2{ 98, 96, 94 }, kDunkel{ 62, 62, 66 }, kSchiefer{ 68, 74, 86 }, kSchiefer2{ 56, 62, 74 }, kFirst{ 44, 48, 58 };
		const F kHolz{ 106, 74, 46 }, kHolz2{ 78, 54, 34 }, kBrett{ 160, 120, 76 }, kBrett2{ 140, 102, 64 }, kRinde{ 96, 68, 44 }, kSchnitt{ 196, 160, 110 };
		const F kRuss{ 36, 34, 36 }, kKohle{ 30, 30, 34 }, kRost{ 150, 80, 50 }, kErde{ 92, 72, 54 }, kMetall{ 150, 155, 165 }, kErz{ 108, 112, 124 };
		const F kSchindel{ 112, 80, 54 }, kSchindel2{ 96, 68, 46 }, kPutz{ 214, 202, 178 };

		std::vector<std::string>& Fehler() { static std::vector<std::string> f; return f; }
		void Ok(bool ok, const std::string& was) { if (!ok) Fehler().push_back(was); }
		void Fen(Raster& r, int x, int y, int achse, int aussen, int zBoden, int zUnten, uint32_t s) {
			Cw::Zugang::FensterSpec f; f.x = x; f.y = y; f.achse = achse; f.dicke = 2; f.aussen = aussen; f.zBoden = zBoden; f.zUnten = zUnten; f.breite = 2; f.hoehe = 2; f.salz = s;
			std::string e; Ok(Cw::Zugang::Fenster(r, f, &e), "Fenster: " + e);
		}
		void Tue(Raster& r, int x, int y, int achse, int aussen, int zBoden, uint32_t s) {
			Cw::Zugang::TuerSpec t; t.x = x; t.y = y; t.achse = achse; t.dicke = 2; t.aussen = aussen; t.zBoden = zBoden; t.breite = 2; t.hoehe = 3; t.art = Cw::Zugang::NATIV; t.salz = s;
			std::string e; Ok(Cw::Zugang::Tuer(r, t, &e), "Tuer: " + e);
		}
		void Trp(Raster& r, int x, int y, int richtung, int zUnten, int hoehe, uint32_t s) {
			Cw::Zugang::TreppeSpec t; t.x = x; t.y = y; t.richtung = richtung; t.zUnten = zUnten; t.hoehe = hoehe; t.breite = 3; t.tiefe = 2; t.salz = s;
			std::string e; Ok(Cw::Zugang::Treppe(r, t, &e), "Treppe: " + e);
		}
		// Bodenbelag: unregelmaessiges Pflaster, ausserhalb des Hauses mit Abnutzung und Moos nahe der Rueckwand
		void Belag(Raster& r, int x0, int y0, int x1, int y1, int z, const Cw::Material::Pflasterart& art, uint32_t s) {
			for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
				const float moos = std::max(0.0f, 1.0f - (float)std::min({ x - x0, x1 - x, y - y0, y1 - y }) / 3.0f) * 0.45f;
				r.Setze(x, y, z, Cw::Material::Pflaster(x, y, s, art, 0.15f, moos));
			}
		}
		void Dielen(Raster& r, int x0, int y0, int x1, int y1, int z, uint32_t s) {
			for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) r.Setze(x, y, z, Cw::Material::Holz(x, y, z, s, Cw::Material::kBrettHell, 0));
		}
		void Glut(Raster& r, int x0, int y0, int x1, int y1, int z, uint32_t s) { for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) r.Setze(x, y, z, kGluten[Hash(x, y, z, s) & 1]); }
		void Fass(Raster& r, int x, int y, int z, uint32_t s) { Zylinder(r, x, y, z, z + 1, 1.5f, kHolz, 0.0f, s, 3); Quader(r, x, y, z, x, y, z, kMetall, s + 1, 2); }
		void Kiste(Raster& r, int x, int y, int z, int b, int t, uint32_t s) { Quader(r, x, y, z, x + b - 1, y + t - 1, z + 1, kBrett2, s, 4); }

		// ---- Kleine Werkstatt: 34 x 34 x 32; unten Werkraum mit Esse, oben Dachboden (Decke z 9) mit Treppe (x 7..24) ----
		Werkhoefe::Gebaeude Werkstatt(uint32_t seed) {
			Werkhoefe::Gebaeude g; Raster& r = g.r; const int W = 34, D = 34; r.Anlegen(W, D, 32); g.fz = 0; g.tuerX = 17; r.erde = 0;
			const uint32_t s = seed ^ 0x57A3u;
			Belag(r, 0, 0, W - 1, D - 1, 0, Cw::Material::kPflasterGrau, s);
			Wand(r, 2, 2, W - 3, 2, 1, 8, 2, kStein, kStein2, 2, s + 1, std::vector<O>());
			Wand(r, 2, D - 4, W - 3, D - 4, 1, 8, 2, kStein, kStein2, 2, s + 2, std::vector<O>());
			Wand(r, 2, 4, 2, D - 5, 1, 8, 2, kStein, kStein2, 2, s + 3, std::vector<O>());
			Wand(r, W - 4, 4, W - 4, D - 5, 1, 8, 2, kStein, kStein2, 2, s + 4, std::vector<O>());
			Dielen(r, 4, 4, W - 5, D - 5, 0, s + 5);
			Dielen(r, 4, 4, W - 5, D - 5, 9, s + 6);                                   // Zwischendecke (Treppenloch schneidet Zugang::Treppe)
			Trp(r, 7, 6, 0, 0, 9, s + 7);
			Fachwerk(r, 2, 2, W - 3, 2, 10, 15, 2, kPutz, kHolz2, 7, s + 8, std::vector<O>());
			Fachwerk(r, 2, D - 4, W - 3, D - 4, 10, 15, 2, kPutz, kHolz2, 7, s + 9, std::vector<O>());
			Fachwerk(r, 2, 4, 2, D - 5, 10, 15, 2, kPutz, kHolz2, 8, s + 10, std::vector<O>());
			Fachwerk(r, W - 4, 4, W - 4, D - 5, 10, 15, 2, kPutz, kHolz2, 8, s + 11, std::vector<O>());
			Satteldach(r, 0, 0, W - 1, D - 1, 16, true, 0, 1.25f, 2, kSchindel, kSchindel2, kHolz2, true, kPutz, s + 12);
			// Esse mit Schornstein an der Rueckwand, Amboss, Werkbank, Fass, Kisten (Stationen gehoeren den Werkhoefen)
			Quader(r, 13, 24, 1, 20, 27, 3, kStein2, s + 13, 4);
			Glut(r, 14, 25, 19, 26, 3, s + 14);
			Quader(r, 14, 25, 4, 19, 27, 9, kStein2, s + 15, 4);
			Schornstein(r, 16, 26, 10, 31, 3.2f, 2.6f, 1.0f, kStein, kRuss, kStein2, 3, s + 16);
			Quader(r, 8, 18, 1, 9, 19, 2, kMetall, s + 17, 5); Quader(r, 8, 18, 1, 9, 19, 1, kHolz2, s + 18, 3);
			Quader(r, 24, 20, 1, 29, 21, 2, kHolz, s + 19, 4);
			Fass(r, 5, 28, 1, s + 20); Fass(r, 8, 28, 1, s + 21); Kiste(r, 26, 27, 1, 2, 2, s + 22); Kiste(r, 28, 24, 1, 2, 2, s + 23);
			Kiste(r, 6, 20, 10, 2, 2, s + 24); Kiste(r, 8, 24, 10, 3, 2, s + 25); Fass(r, 26, 26, 10, s + 26);
			for (int x : { 10, 24 }) { r.Setze(x, 12, 8, kLaterne); }
			r.Setze(10, 12, 15, kLaterne); r.Setze(26, 14, 15, kLaterne);
			// Zugaenge: Tuer vorn, Fenster unten/oben vorn, hinten und an den Seiten
			Tue(r, 16, 2, 0, -1, 0, s + 30);
			for (int x : { 7, 26 }) { Fen(r, x, 2, 0, -1, 0, 3, s + 31); Fen(r, x, D - 4, 0, 1, 0, 3, s + 32); }
			for (int y : { 12, 20 }) { Fen(r, 2, y, 1, -1, 0, 3, s + 33); Fen(r, W - 4, y, 1, 1, 0, 3, s + 34); }
			for (int x : { 8, 16, 24 }) { Fen(r, x, 2, 0, -1, 9, 12, s + 35); Fen(r, x, D - 4, 0, 1, 9, 12, s + 36); }
			for (int y : { 10, 20 }) { Fen(r, 2, y, 1, -1, 9, 12, s + 37); Fen(r, W - 4, y, 1, 1, 9, 12, s + 38); }
			return g;
		}

		// ---- Koehlerei: 32 x 32 x 20; Koehlerhuette (Tuer, Fenster) und rauchender Meiler, Holz- und Kohlevorrat ----
		Werkhoefe::Gebaeude Koehlerei(uint32_t seed) {
			Werkhoefe::Gebaeude g; Raster& r = g.r; const int W = 32, D = 32; r.Anlegen(W, D, 20); g.fz = 0; g.tuerX = 21; r.erde = 0;
			const uint32_t s = seed ^ 0x40E1u;
			Belag(r, 0, 0, W - 1, D - 1, 0, Cw::Material::kPflasterBraun, s);
			for (int y = 0; y < D; y++) for (int x = 0; x < W; x++) if (Cw::Material::Rauschen(x * 0.3f, y * 0.3f, 0.0f, s + 3) > 0.62f) r.Setze(x, y, 0, Cw::Material::Aus(Cw::Material::kRuss, Cw::Material::Rauschen(x * 0.5f, y * 0.5f, 1.0f, s + 4)));
			// Huette 14 x 12: x 14..27, y 2..13
			Wand(r, 14, 2, 27, 2, 1, 6, 2, kBrett, kBrett2, 2, s + 1, std::vector<O>());
			Wand(r, 14, 12, 27, 12, 1, 6, 2, kBrett, kBrett2, 2, s + 2, std::vector<O>());
			Wand(r, 14, 4, 14, 11, 1, 6, 2, kBrett, kBrett2, 2, s + 3, std::vector<O>());
			Wand(r, 26, 4, 26, 11, 1, 6, 2, kBrett, kBrett2, 2, s + 4, std::vector<O>());
			Dielen(r, 16, 4, 25, 11, 0, s + 5);
			Satteldach(r, 13, 1, 28, 13, 7, true, 0, 1.0f, 2, kSchindel, kSchindel2, kHolz2, true, kBrett2, s + 6);
			Schornstein(r, 24, 9, 7, 15, 2.6f, 2.2f, 1.0f, kStein, kRuss, kStein2, 2, s + 7);
			Quader(r, 22, 8, 1, 25, 10, 3, kStein2, s + 8, 4); Quader(r, 16, 8, 1, 18, 10, 2, kHolz, s + 9, 4);
			r.Setze(20, 8, 5, kLaterne);
			Tue(r, 20, 2, 0, -1, 0, s + 10);
			Fen(r, 16, 2, 0, -1, 0, 3, s + 11); Fen(r, 24, 2, 0, -1, 0, 3, s + 12); Fen(r, 14, 7, 1, -1, 0, 3, s + 13); Fen(r, 26, 7, 1, 1, 0, 3, s + 14);
			// Meiler: Erdkuppel ueber Holzstapel, Luftloecher mit Glut, Rauchzug
			Haufen(r, 8, 22, 1, 8.5f, 9, F{ 70, 58, 46 }, s + 15, 8);
			for (int k = 0; k < 7; k++) { const float a = k * 0.9f; const int x = (int)std::lround(8 + std::cos(a) * 6.0f), y = (int)std::lround(22 + std::sin(a) * 6.0f); r.Setze(x, y, 2, kGluten[k & 1]); }
			Zylinder(r, 8, 22, 8, 11, 1.2f, kRuss, 0.0f, s + 16, 3); r.Setze(8, 22, 11, kGluten[0]);
			// Vorraete: Meilerholz, Kohlesaecke, Rundholz
			Holzstapel(r, 18, 18, 1, 10, 3, 4, true, kRinde, kSchnitt, s + 17);
			Holzstapel(r, 20, 24, 1, 8, 3, 3, true, kRinde, kSchnitt, s + 18);
			Kiste(r, 4, 3, 1, 2, 2, s + 19); Quader(r, 8, 3, 1, 10, 4, 2, kKohle, s + 20, 5); Fass(r, 11, 5, 1, s + 21);
			return g;
		}

		// ---- Lagerschuppen: 30 x 22 x 20; Tor (offen), Seitentuer, Fenster, Kisten, Fass, Saecke, Dachlager (Empore z 8) ----
		Werkhoefe::Gebaeude Schuppen(uint32_t seed) {
			Werkhoefe::Gebaeude g; Raster& r = g.r; const int W = 30, D = 22; r.Anlegen(W, D, 20); g.fz = 0; g.tuerX = 15; r.erde = 0;
			const uint32_t s = seed ^ 0x5C0Du;
			Belag(r, 0, 0, W - 1, D - 1, 0, Cw::Material::kPflasterBraun, s);
			Wand(r, 2, 2, W - 3, 2, 1, 7, 2, kBrett, kBrett2, 2, s + 1, std::vector<O>());
			Wand(r, 2, D - 4, W - 3, D - 4, 1, 7, 2, kBrett, kBrett2, 2, s + 2, std::vector<O>());
			Wand(r, 2, 4, 2, D - 5, 1, 7, 2, kBrett, kBrett2, 2, s + 3, std::vector<O>());
			Wand(r, W - 4, 4, W - 4, D - 5, 1, 7, 2, kBrett, kBrett2, 2, s + 4, std::vector<O>());
			for (int x = 2; x <= W - 4; x += 8) { Quader(r, x, 2, 1, x + 1, 3, 7, kHolz2, s + 5, 3); Quader(r, x, D - 4, 1, x + 1, D - 3, 7, kHolz2, s + 6, 3); }
			Dielen(r, 4, 4, W - 5, D - 5, 0, s + 7);
			Satteldach(r, 0, 1, W - 1, D - 1, 8, true, 0, 1.25f, 2, kSchindel, kSchindel2, kHolz2, true, kBrett2, s + 8);
			Kiste(r, 5, 14, 1, 3, 2, s + 9); Kiste(r, 5, 14, 3, 2, 2, s + 10); Kiste(r, 9, 15, 1, 2, 2, s + 11); Kiste(r, 22, 14, 1, 3, 3, s + 12);
			Fass(r, 25, 8, 1, s + 13); Fass(r, 25, 11, 1, s + 14); Fass(r, 22, 8, 1, s + 15);
			Quader(r, 12, 15, 1, 16, 17, 2, F{ 168, 150, 110 }, s + 16, 8);
			Bretterstapel(r, 8, 6, 1, 9, 3, 5, true, kBrett, kHolz2, s + 17);
			r.Setze(14, 12, 7, kLaterne);
			Tue(r, 12, 2, 0, -1, 0, s + 20);
			Tue(r, W - 4, 12, 1, 1, 0, s + 21);
			Fen(r, 6, 2, 0, -1, 0, 3, s + 22); Fen(r, 22, 2, 0, -1, 0, 3, s + 23); Fen(r, 2, 10, 1, -1, 0, 3, s + 24); Fen(r, 8, D - 4, 0, 1, 0, 3, s + 25); Fen(r, 20, D - 4, 0, 1, 0, 3, s + 26);
			return g;
		}

		// ---- Erzhalde: 30 x 26 x 14; zwei Erzhaufen, Loren auf Schienen, Werkzeughuette (Tuer, Fenster) ----
		Werkhoefe::Gebaeude Erzhalde(uint32_t seed) {
			Werkhoefe::Gebaeude g; Raster& r = g.r; const int W = 30, D = 26; r.Anlegen(W, D, 14); g.fz = 0; g.tuerX = 21; r.erde = 0;
			const uint32_t s = seed ^ 0xE12Au;
			Belag(r, 0, 0, W - 1, D - 1, 0, Cw::Material::kPflasterSchiefer, s);
			for (int y = 0; y < D; y++) for (int x = 0; x < W; x++) if (Cw::Material::Rauschen(x * 0.35f, y * 0.35f, 2.0f, s + 3) > 0.58f) r.Setze(x, y, 0, Cw::Material::Aus(Cw::Material::kErde, Cw::Material::Rauschen(x * 0.5f, y * 0.5f, 3.0f, s + 4)));
			Haufen(r, 8, 8, 1, 6.5f, 6, kRost, s + 1, 14); Haufen(r, 18, 6, 1, 5.0f, 5, kErz, s + 2, 12); Haufen(r, 6, 18, 1, 4.0f, 4, kKohle, s + 3, 6);
			// Schienen y 14..15 von x 2 bis 22, Lore darauf
			for (int x = 2; x <= 22; x += 1) { Quader(r, x, 14, 1, x, 14, 1, kMetall, s + 4, 3); Quader(r, x, 17, 1, x, 17, 1, kMetall, s + 4, 3); if (x % 3 == 0) Quader(r, x, 15, 1, x, 16, 1, kHolz2, s + 5, 3); }
			QuaderHohl(r, 10, 14, 2, 15, 17, 4, kHolz, 1, true, false, s + 6, 3); Quader(r, 11, 15, 3, 14, 16, 4, kRost, s + 7, 12);
			// Huette x 18..27, y 14..22 (Eingang vorn y = 14, Vorderseite zeigt zu -y)
			Wand(r, 18, 14, 27, 14, 1, 6, 2, kStein, kStein2, 2, s + 8, std::vector<O>());
			Wand(r, 18, 20, 27, 20, 1, 6, 2, kStein, kStein2, 2, s + 9, std::vector<O>());
			Wand(r, 18, 16, 18, 19, 1, 6, 2, kStein, kStein2, 2, s + 10, std::vector<O>());
			Wand(r, 26, 16, 26, 19, 1, 6, 2, kStein, kStein2, 2, s + 11, std::vector<O>());
			Dielen(r, 20, 16, 25, 19, 0, s + 12);
			Pultdach(r, 17, 13, 28, 21, 7, false, 0, 1.2f, 2, kSchiefer, kSchiefer2, s + 13);
			Quader(r, 21, 18, 1, 23, 19, 2, kHolz, s + 14, 4); r.Setze(22, 17, 5, kLaterne);
			Tue(r, 21, 14, 0, -1, 0, s + 15);
			Fen(r, 25, 14, 0, -1, 0, 3, s + 16); Fen(r, 18, 17, 1, -1, 0, 3, s + 17);
			return g;
		}
	}

	const char* Name(int art) { static const char* n[ANZAHL] = { "Werkstatt", "Koehlerei", "Lagerschuppen", "Erzhalde" }; return (art >= 0 && art < ANZAHL) ? n[art] : "?"; }
	Werkhoefe::Gebaeude Bauen(int art, uint32_t seed) {
		switch (art) { case WERKSTATT: return Werkstatt(seed); case KOEHLEREI: return Koehlerei(seed); case SCHUPPEN: return Schuppen(seed); default: return Erzhalde(seed); }
	}
}
