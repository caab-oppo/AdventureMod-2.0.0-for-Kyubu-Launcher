#pragma once
// Zwergenhaeuser.h -- Wohnhaeuser, Terrassenhaeuser, Marktstaende und Brunnen der verwinkelten Zwergenstadt (Stadtnetz.h).
// Reine Rechnung (Cw/Bauteile, Cw/Zugang, Cw/Material), kein Spielzugriff. Tueren, Fenster und Treppen entstehen mit Cw::Zugang und werden
// von Zugang::Pruefe kontrolliert (0 Fehler, Werkzeuge/stadthaeuser_test.cpp). Vorderseite bei y = 0, Tuer bei tuerX.
//   Wohnhaus      10 Varianten, 11 bis 24 breit, 1 bis 2 Geschosse, vier Stilrichtungen (Granit, Sandstein, Fachwerk, Kalk), Satteldach (First quer oder
//                 laengs) oder Pultdach, Schornstein; ab 18 Breite fuehrt eine Treppe (Cw::Zugang::Treppe) ins Obergeschoss
//   Terrassenhaus 4 Varianten auf einem Sockel von 2 bis 3 Bloecken mit Stuetzmauern, Treppe aus der Strasse zum Vorgarten (Cw::Zugang::Treppe),
//                 Beeten und Bruestung
//   Marktstand    3 Varianten (Tuchdach in einer Farbe, Theke, Waren, Faesser)
//   Brunnen       3 Groessen: rundes Becken (Stein, Rand, Stufen), Mittelsaeule mit zweiter Schale; Wasser setzt die Stadt (BrunnenWasser)
#include "Werkhoefe.h"
#include <string>
#include <vector>

namespace Zwergenhaeuser {
	enum Art { WH0 = 0, WH_ANZ = 10, TH0 = 10, TH_ANZ = 4, MS0 = 14, MS_ANZ = 3, BR0 = 17, BR_ANZ = 3, ANZAHL = 20 };
	const char* Name(int art);
	// Wohn- und Terrassenhaeuser: fz = 0 (Bodenplatte buendig mit dem Boden, zoff = -1); Marktstaende fz = -1 (stehen auf dem Boden); Brunnen fz = 0
	Werkhoefe::Gebaeude Bauen(int art, uint32_t seed);
	struct Wasser { int x, y, z; };
	std::vector<Wasser> BrunnenWasser(int art);                 // Wasserzellen (Modellkoordinaten), die die Stadt als Wasser (Typ 2) setzt
	int Pruefe(int art, uint32_t seed, std::vector<std::string>& fehler);   // Zugang::Pruefe ueber das fertige Raster
}
