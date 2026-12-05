#pragma once
// ============================================================================
// Cw/Material.h -- natuerliche Oberflaechen fuer Boeden, Waende, Daecher und Holz (reine Rechnung, Linux-tauglich).
//
// REGEL 15 (Doku/GEHIRN_Kopie.md, Abschnitt 6): Kein Schachbrett- und kein Karomuster, nirgends. Keine Farbe wechselt im
// regelmaessigen Rhythmus ((x+y)&1, (x/n+y/n)%2, Gitterlinien, Rauten, Streifen mit starkem Kontrast). Flaechen entstehen
// immer aus WENIGEN NAHEN Farbtoenen (Palette), gemischt ueber weiches Rauschen (Value-Noise aus dem Stadt-Hash) und
// einem feinen Zufallsanteil je Voxel. Fugen folgen unregelmaessigen Steinen (Voronoi), nicht einem Raster.
//
// Alles ist deterministisch aus Koordinaten und Salz (Cw::Bau::Formel::Stadt): Client und Server rechnen dasselbe.
// Die Funktionen liefern Cw::Bauteile::Farbe; Ergebnisse sind nie (0,0,0) und nie eine Markerfarbe (Bauteile::Sicher).
// ============================================================================
#include "Bauteile.h"
#include <cstdint>

namespace Cw {
namespace Material {
	typedef Cw::Bauteile::Farbe Farbe;

	// ---- Rauschen ----
	float Zufall(int x, int y, int z, uint32_t salz);                       // 0..1, ein Wert je Gitterpunkt
	float Rauschen(float x, float y, float z, uint32_t salz);               // 0..1, weich (Value-Noise, trilinear mit Glaettung)
	float Fraktal(float x, float y, float z, uint32_t salz, int oktaven);
	inline bool Fleck(int x, int y, int z, uint32_t salz, float masstab = 0.45f) { return Rauschen((float)x * masstab, (float)y * masstab, (float)z * masstab, salz) > 0.5f; }   // weiche, unregelmaessige Zweiteilung (statt (x+y)&1)   // 0..1, Summe aus Oktaven (Grundwellenlaenge 1)

	// ---- Paletten: 2 bis 4 nahe Farbtoene, dunkel -> hell ----
	struct Palette { Farbe t[4]; int n; };
	Farbe Aus(const Palette& p, float v);                                   // v 0..1: Mischung ueber die Toene
	extern const Palette kGranit, kSchiefer, kSandstein, kMarmor, kKalk, kBasalt;      // Stein
	extern const Palette kErde, kGras, kMoos, kKies, kSand, kRuss;                     // Boden
	extern const Palette kEiche, kFichte, kBrettHell, kRindeP;                         // Holz
	extern const Palette kZiegelrot, kSchieferdach, kSchindelP, kStrohP;               // Daecher
	extern const Palette kEisen, kKupfer;

	// ---- Flecken: Palette ueber weiches Rauschen (Wellenlaenge `masstab` Bloecke) plus Feinrauschen +-fein ----
	Farbe Flecken(int x, int y, int z, uint32_t salz, const Palette& p, float masstab, int fein);

	// ---- Mauerwerk: Schichten (hoehe Bloecke) aus unregelmaessig langen Steinen, versetzt je Schicht. u = Lage entlang der Wand.
	// Liefert Farbe; fuge (optional) = 1, wenn die Zelle auf einer Fuge liegt (nur leicht dunkler gemalt, nie ein Raster).
	Farbe Mauer(int u, int z, int tiefe, uint32_t salz, const Palette& p, int hoehe = 2);
	// Ton 0..1 des Steins an der Stelle (fuer Bauteile, die zwei Farben mischen)
	float MauerTon(int u, int z, int tiefe, uint32_t salz, int hoehe, bool* fuge);

	// ---- Pflaster aus unregelmaessigen Steinen unterschiedlicher Groesse (Voronoi), Fugen ohne Raster ----
	struct Pflasterart {
		Palette stein;          // 3 bis 4 nahe Toene
		Farbe fuge;             // dunkle Fuge/Erde
		Farbe moos;             // Moos in Fugen und Ecken
		float groesse;          // mittlere Steingroesse in Bloecken (2.5 .. 6)
		float fuge_breite;      // Fugenbreite in Bloecken (0.4 .. 0.9)
	};
	extern const Pflasterart kPflasterGrau, kPflasterBraun, kPflasterSchiefer, kPflasterSand, kPflasterMarmor, kPflasterMoos, kPflasterRuss, kPflasterHell;
	// abnutzung 0..1: Weg/Laufflaeche (heller, glatter, schmalere Fugen); moos 0..1: Anteil Moos in Fugen und Flecken
	Farbe Pflaster(int x, int y, uint32_t salz, const Pflasterart& a, float abnutzung = 0.0f, float moos = 0.0f);

	// ---- Holz (Dielen, Balken): achse 0 = Maserung laeuft entlang x, 1 = entlang y, 2 = entlang z ----
	Farbe Holz(int x, int y, int z, uint32_t salz, const Palette& p, int achse);

	// ---- Boden ohne Pflaster: Erde, Gras, Kies gemischt; gras/kies 0..1 Anteil; ergibt gewachsenen Untergrund ----
	Farbe Boden(int x, int y, uint32_t salz, float gras, float kies);

	// ---- Dach: Ziegel/Schindeln/Schiefer. reihe = Zeile von der Traufe, pos = Lage entlang der Zeile ----
	Farbe Dach(int x, int y, int z, int reihe, int pos, uint32_t salz, const Palette& p);
}
}
