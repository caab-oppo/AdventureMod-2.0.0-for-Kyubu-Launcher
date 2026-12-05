#pragma once
// ============================================================================
// Cw/Zugang.h -- Treppen, Wendeltreppen, Tueren und Fenster, die nicht nur Bloecke setzen, sondern ihre Regeln einhalten
// und pruefbar sind (reine Rechnung auf Cw::Bauteile::Raster, Linux-tauglich).
//
// REGELN (Nutzervorgabe 2026-12-01, strenger als GEHIRN 3.1; Doku/GEHIRN_Kopie.md Abschnitt 3):
//   Treppe        Stufe steigt genau 1 Block; Stufentiefe >= 1 (bevorzugt 2); lichte Breite >= 2; ueber JEDER Stufe und jedem
//                 Podest 4 Bloecke frei (kFrei); unten und oben ein Podest von mindestens 2 x 2 (hier 2 Zellen Laenge x Breite)
//                 an Boden bzw. Flur; Durchgang frei geraeumt; Decke ueber dem Treppenloch ausgeschnitten, Gelaender am Loch.
//   Wendeltreppe  um eine Saeule; gleiche Regeln; Radius so, dass die Lauflinie mindestens 2 breit ist (breite >= 2.5) und
//                 pro Umlauf mindestens 7 Stufen liegen, damit ueber jeder Stufe 4 frei bleiben (auch unter dem naechsten Umlauf).
//   Tuer          Oeffnung >= 1 breit (Standard 2) und >= 3 hoch; dahinter lichter Raum >= 4; davor und dahinter je 2 Bloecke
//                 frei auf gleicher Bodenhoehe oder mit Stufe <= 1; natives Tuerobjekt (Markerfarbe 255,0,0 = Typ 0x01,
//                 2 breit x 3 hoch) oder offenes Tor (art OFFEN/BOGEN); Rahmen mit Sturz.
//   Fenster       Oeffnung in der Wand mit Bruestung (unten mindestens 1 Block Wand ueber dem Boden) und Sturz (oben Wand);
//                 natives Fensterobjekt (Marker 0,255,0 = Typ 0x03, 2 x 2) oder Loch; nie in einer Treppe, nie unter Bodenhoehe.
//
// Jede Bau-Funktion setzt Bloecke UND traegt ein Cw::Bauteile::Teil in Raster::teile ein. Zugang::Pruefe(raster, fehler) liest
// danach die FERTIGEN Voxel (auch nach Daechern, Moebeln, Waenden, die spaeter kamen) und prueft alles gegen die Regeln;
// zusaetzlich geht eine Begehbarkeitsprobe (Breitensuche) vom unteren zum oberen Podest. Rueckgabe: Zahl der Fehler.
// Fuer eine fertige Lab::Structure: Zugang::PruefeStruktur(struktur, raster.teile, raster.erde, fehler) (Schablone unten).
//
// Voxel: Raster z = Hoehe, (0,0,0) = leer. Marker (Tuer 255,0,0) zaehlen beim Gehen als frei, Fenstermarker als fest.
// Rasterkoordinaten ausserhalb: Voxel z <= Raster::erde gelten als fest (gewachsener Boden), darueber als frei.
// ============================================================================
#include "Bauteile.h"
#include "Material.h"
#include <functional>
#include <string>
#include <vector>

namespace Cw {
namespace Zugang {
	using Cw::Bauteile::Raster;
	using Cw::Bauteile::Farbe;
	enum Art { TREPPE = 0, WENDEL = 1, TUER = 2, FENSTER = 3 };
	enum TuerArt { NATIV = 0, OFFEN = 1, BOGEN = 2 };       // NATIV: Marker (Typ 0x01); OFFEN: Tor ohne Objekt; BOGEN: Tor mit Rundbogen
	enum FensterArt { MARKER = 0, LOCH = 1 };               // MARKER: natives Fenster 2 x 2; LOCH: freie Oeffnung (Schlitz)
	const int kFrei = 4;                                    // lichte Hoehe ueber Stufen und Podesten
	const int kTuerHoehe = 3;

	// ---- Gerade Treppe ----
	// Laufflaeche beginnt bei (x, y) = Zelle 0 der ersten Stufe (links unten in Laufrichtung gesehen: lateral waechst nach +x bzw. +y).
	// Laufposition p: Stufe k (1 .. hoehe-1) belegt p = (k-1)*tiefe .. k*tiefe-1 und hat die Oberkante zUnten + k. Das untere Podest
	// liegt bei p = -podest .. -1 (Oberkante zUnten), das obere bei p = (hoehe-1)*tiefe .. +podest-1 (Oberkante zUnten + hoehe).
	struct TreppeSpec {
		int x = 0, y = 0;
		int richtung = 0;               // aufwaerts: 0 = +x, 1 = +y, 2 = -x, 3 = -y
		int zUnten = 0;                 // Oberkante des unteren Bodens (fest)
		int hoehe = 9;                  // Hoehenunterschied zur Oberkante des oberen Bodens (>= 2)
		int breite = 2;                 // lichte Breite (>= 2)
		int tiefe = 2;                  // Stufentiefe (1 oder 2)
		int podest = 2;                 // Laenge der Podeste in Laufrichtung (>= 2)
		int decke = 1;                  // Dicke der Decke ueber dem Loch (Oberkante = zUnten + hoehe)
		bool gelaender = true;
		bool holz = true;               // Holzstufen (sonst Stein)
		uint32_t salz = 0;
	};
	bool Treppe(Raster& r, const TreppeSpec& s, std::string* fehler = nullptr);

	// ---- Wendeltreppe um eine Saeule ----
	struct WendelSpec {
		int cx = 0, cy = 0;             // Mittelzelle der Saeule
		int zUnten = 0, hoehe = 12;     // wie Treppe
		float rInnen = 1.5f;            // Saeulenradius (Zellmitten mit Abstand < rInnen gehoeren zur Saeule)
		float breite = 3.0f;            // Breite der Lauflinie (>= 2.5)
		int dir = 1;                    // +1 gegen den Uhrzeigersinn (steigt mit wachsendem Winkel), -1 im Uhrzeigersinn
		float winkel0 = 0.0f;           // Winkel (Bogenmass) der Mitte der ersten Stufe: Anfang der ersten Stufe
		int tiefe = 2;                  // Stufentiefe auf der Mittellinie (1 oder 2)
		int podest = 2;                 // zusaetzliche Stufenlaengen als Podest oben und unten (>= 2)
		int decke = 1;
		bool gelaender = true;
		bool holz = true;
		uint32_t salz = 0;
	};
	bool Wendeltreppe(Raster& r, const WendelSpec& s, std::string* fehler = nullptr);
	int WendelStufenProUmlauf(const WendelSpec& s);          // Nrev (0 = Angaben unzulaessig)

	// ---- Tuer / Tor ----
	// Wand verlaeuft entlang x (achse 0: Durchgang in y-Richtung, Wandstaerke dicke ab y) oder entlang y (achse 1: Durchgang in x-Richtung,
	// Wandstaerke ab x). (x, y) = kleinste Zelle der Oeffnung in der ersten Wandlage. aussen: +1 / -1 = Seite der Aussenseite
	// (dort liegt die Markerlage).
	struct TuerSpec {
		int x = 0, y = 0;
		int achse = 0;
		int dicke = 2;
		int aussen = -1;
		int zBoden = 0;                 // Oberkante des Bodens in der Oeffnung
		int breite = 2;                 // >= 1 (NATIV immer genau 2)
		int hoehe = kTuerHoehe;         // >= 3 (NATIV genau 3)
		int art = NATIV;
		Farbe rahmen{ 150, 144, 134 };  // Pfosten und Sturz
		uint32_t salz = 0;
	};
	bool Tuer(Raster& r, const TuerSpec& s, std::string* fehler = nullptr);

	// ---- Fenster ----
	struct FensterSpec {
		int x = 0, y = 0;
		int achse = 0;
		int dicke = 2;
		int aussen = -1;
		int zBoden = 0;                 // Oberkante des Bodens im Raum
		int zUnten = 0;                 // Unterkante der Oeffnung (>= zBoden + 2: mindestens 1 Block Bruestung)
		int breite = 2, hoehe = 2;      // MARKER: je ein Vielfaches von 2
		int art = MARKER;
		Farbe rahmen{ 150, 144, 134 };
		uint32_t salz = 0;
	};
	bool Fenster(Raster& r, const FensterSpec& s, std::string* fehler = nullptr);

	// ---- Pruefung ----
	// voxel(x, y, z): 0 frei, 1 fest, 2 Tuermarker (frei beim Gehen), 3 Fenstermarker (fest)
	typedef std::function<int(int, int, int)> VoxelFn;
	int PruefeGitter(const VoxelFn& voxel, int sx, int sy, int sz, const std::vector<Cw::Bauteile::Teil>& teile, std::vector<std::string>& fehler);
	int Pruefe(const Raster& r, std::vector<std::string>& fehler);
	// Beliebige Struktur mit sx, sy, sz und bool Get(x, y, z, r, g, b) (z. B. Lab::Structure)
	template <class S>
	int PruefeStruktur(const S& s, const std::vector<Cw::Bauteile::Teil>& teile, int erde, std::vector<std::string>& fehler) {
		const int sx = s.sx, sy = s.sy, sz = s.sz;
		return PruefeGitter([&s, sx, sy, sz, erde](int x, int y, int z) -> int {
			if (x < 0 || y < 0 || z < 0 || x >= sx || y >= sy || z >= sz) return z <= erde ? 1 : 0;
			uint8_t r, g, b;
			if (!s.Get(x, y, z, r, g, b)) return 0;
			return (r == 255 && g == 0 && b == 0) ? 2 : ((r == 0 && g == 255 && b == 0) ? 3 : 1);
		}, sx, sy, sz, teile, fehler);
	}
	// Eine gepruefte Zahl fuer Berichte: Anzahl Teile je Art
	void Zaehle(const Raster& r, int* treppen, int* wendel, int* tueren, int* fenster);
}
}
