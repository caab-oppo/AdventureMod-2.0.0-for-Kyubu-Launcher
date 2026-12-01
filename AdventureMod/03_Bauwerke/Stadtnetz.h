#pragma once
//
// Stadtnetz.h -- Gassen-, Weg- und Platznetz der Zwergenstadt (reine Rechnung, ohne Spielzugriff, Linux-tauglich)
// ------------------------------------------------------------------------------------------------
// Die Zwergenstadt ab Radius 900 hat keine Ringstrassen und kein Hausraster mehr. Das Netz besteht aus
//   * Hauptwegen (8 bis 13 Bloecke breit, Haendlerwege mindestens 10): ein Wegegraph zwischen Knoten (Festung, Tore, Plaetze,
//     Werkhoefe, Viertel, Kreuzungen); jede Kante ist eine Polylinie mit Windungen (Wegegraph),
//   * Nebengassen (3 bis 5 Bloecke breit, krumm, mit Knicken, Sackgassen und kleinen Hoefen): die Kanten eines gestoerten Voronoi-
//     Musters (ErzeugeGassen): Saatpunkte auf einem verwackelten Gitter, Zelle = Schnitt der Halbebenen zu den Nachbarsaaten.
//     Kanten werden je Nachbarpaar nach einem Hash geschlossen (dann verschmelzen zwei Haeuserbloecke zu einem Hof) oder bleiben Gasse,
//   * unregelmaessigen Plaetzen (Platz: Ellipse mit drei Randwellen) und Bogenbruecken an den Kreuzungen mit dem Fluss.
// Alle Zahlen kommen aus Cw::Bauteile::Hash (= Cw::Bau::Formel::Stadt) und den uebergebenen Eingaben: Client und Server rechnen dasselbe.
// Koordinaten sind Bloecke relativ zur Stadtmitte.
//
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

namespace Stadtnetz {
	struct Pt { float x, y; };
	enum Klasse : uint8_t { GASSE = 0, HAUPTWEG = 1, HAENDLERWEG = 2 };
	struct Seg { float x0, y0, x1, y1, hw; uint8_t klasse; };

	uint32_t H(int x, int y, int z, uint32_t salz);              // Hash
	inline float U(uint32_t h) { return (float)(h & 0xFFFFFF) / 16777215.0f; }

	// Unregelmaessiger Platz: Ellipse (Halbachsen ra, rb, Drehung psi) mit drei Randwellen (Frequenz 2, 3, 5)
	struct Platz {
		float x = 0, y = 0, ra = 20, rb = 20, psi = 0;
		float w[3] = { 0.14f, 0.09f, 0.05f }, p[3] = { 0, 0, 0 };
		int art = 0;                                             // 0 Haendlerplatz, 1 Torplatz, 2 Kreuzungsplatz, 3 Hofplatz
		float Radius(float th) const {
			const float c = std::cos(th - psi), s = std::sin(th - psi);
			const float e = ra * rb / std::sqrt(rb * rb * c * c + ra * ra * s * s);
			return e * (1.0f + w[0] * std::sin(2.0f * th + p[0]) + w[1] * std::sin(3.0f * th + p[1]) + w[2] * std::sin(5.0f * th + p[2]));
		}
		// < 0 innen (Abstand zum Rand, naeherungsweise), > 0 aussen
		float Spalt(float px, float py) const {
			const float dx = px - x, dy = py - y, d = std::sqrt(dx * dx + dy * dy);
			return d - Radius(std::atan2(dy, dx));
		}
		float MaxRadius() const { return std::max(ra, rb) * (1.0f + w[0] + w[1] + w[2]); }
	};

	// Bogenbruecke ueber den Fluss: Mitte, Achse (Einheitsvektor, entlang der Bruecke), Laenge entlang der Achse, Breite quer (Fahrbahn + Bruestung)
	struct Bruecke {
		float x = 0, y = 0, dx = 1, dy = 0; int laenge = 37, breite = 12; uint8_t klasse = 0; int stich = 4;
		void Lokal(float px, float py, float* t, float* u) const { const float ax = px - x, ay = py - y; *t = ax * dx + ay * dy; *u = -ax * dy + ay * dx; }
		bool Innen(float px, float py, float rand) const {
			float t, u; Lokal(px, py, &t, &u);
			return std::fabs(t) <= laenge * 0.5f + rand && std::fabs(u) <= (breite + 4) * 0.5f + rand;
		}
	};

	struct Netz {
		std::vector<Seg> segs;                                   // Gassen und Hauptwege
		std::vector<Platz> plaetze;
		std::vector<Bruecke> bruecken;
		std::vector<Pt> kerne;                                   // Saatpunkte der Haeuserbloecke (fuer Hofgaerten)
		// Raster fuer schnelle Abfragen (nach dem Fuellen von segs aufrufen; Indiziere neu, wenn segs sich aendern)
		void Indiziere(float R);
		// Kleinster Abstand zu einer Strasse minus ihre Halbbreite (< 0 = auf der Strasse). klasse/hw: die naechste. Gueltig bis margin Bloecke ausserhalb der Strasse.
		float Spalt(float px, float py, uint8_t* klasse = nullptr) const;
		// Platz, in dem der Punkt liegt (Rand + rand), sonst -1
		int PlatzAn(float px, float py, float rand = 0.0f) const;
		float PlatzSpalt(float px, float py, int* index = nullptr) const;       // kleinster Spalt zu einem Platz
		int BrueckeAn(float px, float py, float rand = 0.0f) const;
		float gx0 = 0, gy0 = 0; int gw = 0, gh = 0; std::vector<std::vector<int>> raster;
		static const int kZelle = 32;
	};

	// Gestoertes Voronoi-Gassennetz. S = mittlere Zellgroesse; zu(x, y) = Wahrscheinlichkeit, dass eine Kante dort geschlossen wird;
	// erlaubt(x, y) = Kante darf an dieser Stelle liegen (Mitte der Kante). Fuellt n.segs (Klasse GASSE) und n.kerne.
	void ErzeugeGassen(Netz& n, float R, uint32_t seed, float S, const std::function<float(float, float)>& zu, const std::function<bool(float, float)>& erlaubt);

	// Wegegraph
	struct Knoten { float x, y; int typ; float breite; int platz = -1; };    // typ: 0 Festung, 1 Tor, 2 Platz, 3 Werkhof, 4 Kreuzung, 5 Viertel, 6 Landeplatz; breite = Weg-Breite (Halbbreite = breite / 2)
	struct Hindernis { float x0, y0, x1, y1; };
	struct Kante { int a, b; float hw; uint8_t klasse; std::vector<Pt> pts; };
	// flussAbstand(x, y): Abstand zur Flussachse minus (Halbbreite + Ufer): < 0 im Flussbett. Kanten duerfen den Fluss kreuzen (Bruecke), aber nicht an ihm entlanglaufen.
	void Wegegraph(const std::vector<Knoten>& kn, const std::vector<Hindernis>& hind, const std::vector<Platz>& plaetze, uint32_t seed, float maxLaenge,
	               const std::function<float(float, float)>& flussAbstand, std::vector<Kante>& out);

	inline float AbstandStrecke(float px, float py, float ax, float ay, float bx, float by) {
		const float vx = bx - ax, vy = by - ay, l2 = vx * vx + vy * vy;
		float t = l2 > 0.0f ? ((px - ax) * vx + (py - ay) * vy) / l2 : 0.0f;
		t = std::max(0.0f, std::min(1.0f, t));
		const float ex = ax + vx * t - px, ey = ay + vy * t - py;
		return std::sqrt(ex * ex + ey * ey);
	}
	// Schnittpunkt zweier Strecken; true mit Parametern ta (auf a) und tb (auf b)
	bool Schnitt(float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy, float* ta, float* tb);
}
