#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Grossstationen.cpp -- siehe Grossstationen.h. Modelle: reine Rechnung (Cw::Bauteile). Laufzeitliste: threadsicher.
#include "Cw/Grossstationen.h"
#include <cmath>
#include <mutex>
#include <vector>

namespace Cw {
namespace Grossstationen {
	using namespace Cw::Bauteile;

	namespace {
		const Farbe kHolz{ 112, 78, 50 }, kHolzD{ 84, 58, 38 }, kHolzH{ 150, 112, 72 };
		const Farbe kStein{ 112, 108, 102 }, kSteinD{ 84, 80, 76 }, kSteinH{ 140, 134, 124 };
		const Farbe kEisen{ 96, 98, 104 }, kStahl{ 168, 172, 178 }, kRuss{ 44, 40, 38 };
		const Farbe kKupfer{ 176, 104, 60 }, kKupferD{ 138, 78, 44 }, kLeder{ 104, 66, 40 };
		const Farbe kGarn{ 214, 204, 180 }, kTuch{ 132, 70, 58 }, kTuch2{ 70, 96, 118 };
		const Farbe kRinde{ 92, 66, 44 }, kSchnitt{ 196, 162, 112 };

		// Pfosten von z0 bis z1 mit Kantenlaenge 1 (leicht gestreut)
		void Pfosten(Raster& r, int x, int y, int z0, int z1, Farbe c, uint32_t s) { Quader(r, x, y, z0, x, y, z1, c, s, 4); }

		// ---- Grosse Saege: Bockgestell mit grossem Kreissaegeblatt hinter der nativen Saege, Stammauflage, Holzstapel ----
		Modell Saege(uint32_t seed) {
			Modell m; Raster& r = m.r; const int W = 13, D = 9; r.Anlegen(W, D, 10);
			const uint32_t s = seed ^ 0x6A5E01u;
			const int mx = W / 2, my = 3;                                     // native Saege (vorn frei: y 0..2)
			// Gestell: vier Pfosten, zwei Laengsholme oben, Querholm hinten
			for (int x : { 2, W - 3 }) for (int y : { 2, 6 }) Pfosten(r, x, y, 0, 6, kHolzD, s + 1);
			Quader(r, 2, 2, 7, W - 3, 2, 7, kHolz, s + 2, 4); Quader(r, 2, 6, 7, W - 3, 6, 7, kHolz, s + 3, 4);
			Quader(r, 2, 3, 7, 2, 5, 7, kHolz, s + 4, 4); Quader(r, W - 3, 3, 7, W - 3, 5, 7, kHolz, s + 5, 4);
			// Kreissaegeblatt (senkrecht, in der x-z-Ebene bei y = 6), Mitte ueber der Achse, Zaehne dunkler
			const float bz = 4.0f, br = 3.2f;
			for (int z = 0; z <= 8; z++) for (int x = 0; x < W; x++) {
				const float d = std::hypot((float)x - mx, (float)z - bz);
				if (d > br) continue;
				const uint32_t h = Hash(x, 6, z, s + 6);
				r.Setze(x, 7, z, d < 0.8f ? kEisen : (d > br - 0.7f ? Streuen(kEisen, h, 6) : Streuen(kStahl, h, 8)));
			}
			Quader(r, mx, 6, 4, mx, 8, 4, kEisen, s + 7, 2);                    // Achse
			// Stammauflage links und rechts der nativen Saege (Rollbank), ein Stamm darauf
			Quader(r, 0, 3, 0, 1, 5, 1, kHolzD, s + 8, 4); Quader(r, W - 2, 3, 0, W - 1, 5, 1, kHolzD, s + 9, 4);
			for (int x = 0; x < W; x++) if (x < mx - 1 || x > mx + 1) { r.Setze(x, 4, 2, Streuen(kRinde, Hash(x, 4, 2, s + 10), 8)); }
			r.Setze(0, 4, 2, kSchnitt); r.Setze(W - 1, 4, 2, kSchnitt);
			// Holzstapel und Saegemehl hinten
			Holzstapel(r, 1, D - 1, 0, W - 2, 1, 2, true, kRinde, kSchnitt, s + 11);
			Haufen(r, W - 3, 1, 0, 1.6f, 1, kSchnitt, s + 12, 10);
			r.Setze(2, 2, 8, kLaterne); r.Setze(W - 3, 2, 8, kLaterne);
			m.station = Cw::Stationen::Auf(Cw::Stationen::SAEGE, mx, my, 0);
			return m;
		}

		// ---- Esse: gemauerte Feuerstelle um den nativen Ofen, Rauchfang und Schornstein, Blasebalg, Glut ----
		Modell Esse(uint32_t seed) {
			Modell m; Raster& r = m.r; const int W = 13, D = 11; r.Anlegen(W, D, 18);
			const uint32_t s = seed ^ 0xE55E02u;
			const int mx = W / 2, my = 4;                                     // nativer Ofen 3 x 3 x 6 (x mx-1..mx+1, y my-1..my+1)
			// Seitenwangen und Rueckwand aus Mauerwerk (Ofen bleibt frei)
			Quader(r, 1, 2, 0, mx - 3, D - 2, 4, kStein, s + 1, 6);
			Quader(r, mx + 3, 2, 0, W - 2, D - 2, 4, kStein, s + 2, 6);
			Quader(r, mx - 2, my + 3, 0, mx + 2, D - 2, 7, kSteinD, s + 3, 6);
			// Glut in Mulden auf den Wangen (Licht)
			Quader(r, 2, 4, 4, mx - 4, 7, 4, kGluten[0], 0, 0); Quader(r, mx + 4, 4, 4, W - 3, 7, 4, kGluten[1], 0, 0);
			// Rauchfang ueber allem: Kragen auf Hoehe 8..9, oben verjuengt; Schornstein
			QuaderHohl(r, 1, 2, 8, W - 2, D - 2, 9, kSteinH, 1, false, true, s + 4, 6);
			Quader(r, 3, 3, 10, W - 4, D - 3, 10, kSteinD, s + 5, 6);
			Schornstein(r, mx, my + 2, 11, 17, 2.6f, 2.0f, 1.0f, kStein, kRuss, kSteinH, 2, s + 6);
			// Pfeiler vorn, die den Rauchfang tragen
			for (int x : { 1, W - 2 }) Quader(r, x, 1, 0, x, 1, 7, kSteinD, s + 7, 4);
			// Blasebalg rechts (Leder mit Holzplatten), Wassertrog links, Werkzeug
			Quader(r, W - 2, 3, 5, W - 1, 5, 6, kLeder, s + 8, 6); Quader(r, W - 2, 3, 7, W - 1, 5, 7, kHolzD, s + 9, 4);
			QuaderHohl(r, 0, 6, 0, 1, 9, 2, kHolzD, 1, true, false, s + 10, 3);
			r.Setze(1, 1, 8, kLaterne); r.Setze(W - 2, 1, 8, kLaterne);
			m.station = Cw::Stationen::Auf(Cw::Stationen::OFEN, mx, my, 0);
			return m;
		}

		// ---- Webeinheit: grosser Webrahmen um den nativen Webstuhl, Kettfaeden, Warenbaum, Garnkoerbe, Stoffbahn ----
		Modell Weben(uint32_t seed) {
			Modell m; Raster& r = m.r; const int W = 14, D = 9; r.Anlegen(W, D, 11);
			const uint32_t s = seed ^ 0x3EB703u;
			const int mx = W / 2, my = 3;                                     // nativer Webstuhl (1,5 x 1,5 x 3)
			// Rahmen: vier Pfosten, Oberbalken vorn und hinten, Querbalken
			for (int x : { 1, W - 2 }) for (int y : { 2, 6 }) Pfosten(r, x, y, 0, 8, kHolzD, s + 1);
			Quader(r, 1, 2, 9, W - 2, 2, 9, kHolz, s + 2, 4); Quader(r, 1, 6, 9, W - 2, 6, 9, kHolz, s + 3, 4);
			Quader(r, 1, 3, 9, 1, 5, 9, kHolz, s + 4, 4); Quader(r, W - 2, 3, 9, W - 2, 5, 9, kHolz, s + 5, 4);
			// Kettfaeden (eine helle Garnfarbe mit leichter Streuung, kein Streifenmuster) von oben zum Brustbaum hinten
			for (int x = 3; x <= W - 4; x++) for (int z = 2; z <= 8; z++) r.Setze(x, 6, z, Streuen(kGarn, Hash(x, 6, z, s + 6), 6));
			Quader(r, 2, 6, 1, W - 3, 6, 1, kHolzH, s + 7, 3);                  // Brustbaum
			// Gewebtes Tuch auf dem Warenbaum hinten (eine Farbe, gestreut)
			Quader(r, 2, 7, 0, W - 3, 8, 1, kTuch, s + 8, 10);
			// Garnkoerbe links und rechts vorn
			for (int x : { 2, W - 3 }) { QuaderHohl(r, x - 1, 0, 0, x, 1, 1, kHolzD, 1, true, false, s + 9, 3); r.Setze(x, 1, 1, Streuen(kTuch2, Hash(x, 1, 1, s), 10)); }
			r.Setze(1, 2, 10, kLaterne); r.Setze(W - 2, 2, 10, kLaterne);
			m.station = Cw::Stationen::Auf(Cw::Stationen::WEBSTUHL, mx, my, 0);
			return m;
		}

		// ---- Braueinheit: Kupferkessel auf gemauertem Herd ueber dem nativen Lagerfeuer, Rauchhaube, Faesser, Malzsaecke ----
		Modell Brauen(uint32_t seed) {
			Modell m; Raster& r = m.r; const int W = 13, D = 12; r.Anlegen(W, D, 16);
			const uint32_t s = seed ^ 0xB4A504u;
			const int mx = W / 2, my = 5;                                     // natives Lagerfeuer (2,4 x 2,4 x 0,5) unter dem Kessel
			// Herdring aus Stein (vorn offen, das Feuer bleibt frei und sichtbar)
			for (int y = my - 3; y <= my + 3; y++) for (int x = mx - 3; x <= mx + 3; x++) {
				const float d = std::hypot((float)(x - mx), (float)(y - my));
				if (d < 2.2f || d > 3.4f || (y < my - 1 && std::abs(x - mx) <= 1)) continue;
				for (int z = 0; z <= 2; z++) r.Setze(x, y, z, Streuen(kStein, Hash(x, y, z, s + 1), 8));
			}
			// Kupferkessel (Rohr) auf dem Herd, Rand, Maische darin
			Zylinder(r, mx, my, 3, 7, 3.2f, kKupfer, 1.0f, s + 2, 6);
			Zylinder(r, mx, my, 3, 3, 2.6f, kKupferD, 0.0f, s + 3, 4);         // Boden
			Zylinder(r, mx, my, 6, 6, 2.2f, Farbe{ 150, 112, 60 }, 0.0f, s + 4, 10);   // Maische
			Zylinder(r, mx, my, 8, 8, 3.6f, kKupferD, 1.0f, s + 5, 4);         // Rand
			// Rauchhaube und Abzug
			QuaderHohl(r, mx - 4, my - 4, 11, mx + 4, my + 4, 12, kSteinH, 1, false, true, s + 6, 6);
			for (int x : { mx - 4, mx + 4 }) for (int y : { my - 4, my + 4 }) Quader(r, x, y, 0, x, y, 10, kHolzD, s + 7, 4);
			Schornstein(r, mx, my, 13, 15, 1.8f, 1.5f, 0.8f, kKupferD, kRuss, kKupfer, 1, s + 8);
			// Faesser hinten, Malzsaecke rechts
			for (int i = 0; i < 3; i++) { const int fx = 2 + 4 * i; Zylinder(r, fx, D - 2, 0, 3, 1.4f, kHolz, 0.0f, s + 9 + (uint32_t)i, 6); Quader(r, fx - 1, D - 2, 2, fx + 1, D - 2, 2, kEisen, s + 12, 2); }
			Quader(r, W - 2, 3, 0, W - 1, 5, 1, Farbe{ 182, 160, 118 }, s + 13, 10);
			r.Setze(mx - 4, my - 5, 10, kLaterne); r.Setze(mx + 4, my - 5, 10, kLaterne);
			m.station = Cw::Stationen::Auf(Cw::Stationen::LAGERFEUER, mx, my, 0);
			return m;
		}

		struct Eintrag { int art; float x, y; int z; };
		std::mutex& Sperre() { static std::mutex m; return m; }
		std::vector<Eintrag>& Liste() { static std::vector<Eintrag> l; return l; }
	}

	const char* Name(int art) {
		switch (art) { case GROSSE_SAEGE: return "Grosse Saege"; case ESSE: return "Esse"; case WEBEINHEIT: return "Webeinheit"; case BRAUEINHEIT: return "Braueinheit"; default: return "?"; }
	}
	int StationTyp(int art) {
		switch (art) { case GROSSE_SAEGE: return Cw::Stationen::SAEGE; case ESSE: return Cw::Stationen::OFEN; case WEBEINHEIT: return Cw::Stationen::WEBSTUHL; default: return Cw::Stationen::LAGERFEUER; }
	}
	Modell Bauen(int art, uint32_t seed) {
		switch (art) { case GROSSE_SAEGE: return Saege(seed); case ESSE: return Esse(seed); case WEBEINHEIT: return Weben(seed); default: return Brauen(seed); }
	}

	void Melde(int art, float wx, float wy, int wz) {
		std::lock_guard<std::mutex> l(Sperre());
		for (const Eintrag& e : Liste()) if (e.art == art && std::fabs(e.x - wx) < 0.5f && std::fabs(e.y - wy) < 0.5f && e.z == wz) return;   // Zone neu gebaut
		Liste().push_back({ art, wx, wy, wz });
	}
	int Finde(float wx, float wy, float wz, float* dist) {
		std::lock_guard<std::mutex> l(Sperre());
		int best = -1; float bd = kReichweite;
		for (const Eintrag& e : Liste()) {
			if (std::fabs(wz - (float)e.z) > 6.0f) continue;
			const float d = std::hypot(e.x - wx, e.y - wy);
			if (d <= bd) { bd = d; best = e.art; }
		}
		if (dist) *dist = bd;
		return best;
	}
	int Anzahl() { std::lock_guard<std::mutex> l(Sperre()); return (int)Liste().size(); }
}
}
