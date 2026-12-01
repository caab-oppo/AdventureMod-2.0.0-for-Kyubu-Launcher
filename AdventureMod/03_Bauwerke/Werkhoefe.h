#pragma once
//
// Werkhoefe.h -- die drei grossen Handwerksgebaeude der Zwergenstadt (prozedural, ohne Spielzugriff)
// ------------------------------------------------------------------------------------------------
// Grosse Schmiede, Saegewerk am Muehlbach mit Wasserrad, Weberei. Jedes Gebaeude ist ein Cw::Bauteile::Raster (gleiches
// Layout wie Lab::Structure) plus die Liste der nativen Handwerksstationen in Modellkoordinaten. Alles ist deterministisch
// aus dem Samen (Cw::Bau::Formel::Stadt); Client und Server bauen dasselbe Gebaeude. Die Datei bindet nichts vom Spiel ein
// und laesst sich unter Linux uebersetzen (Werkzeuge/werkhoefe_vorschau.cpp schreibt .cub-Dateien und PNG-Ansichten).
//
// Hoehen: fz = Modellhoehe der Bodenplatte. Bei der Platzierung liegt die Bodenplatte buendig mit dem obersten Bodenblock:
// Ursprung = Bodenoberkante + 1 + zoff mit zoff = -1 - fz (City.cpp). Stationen stehen auf fz + 1 (Fuss = erster Luftblock).
// Kleinteile fuer den Hof (Kohlehaufen, Holzlager ...) haben fz = -1: ihre unterste Lage steht direkt auf dem Boden.
//
// Saegewerk: der Muehlbach ist KEIN Teil des Rasters. Das Raster laesst die Rinne frei (kanalY - kanalHalb .. kanalY +
// kanalHalb auf der ganzen Breite); der Stadtplan legt dort den Lauf hin (Cw::Gewaesser), Wasser und Ufer setzt
// Cw::Welt::KanalSaeule. Das Wasserrad (im Raster) taucht mit der untersten Lage in das Wasser.
//
#include "Cw/Bauteile.h"
#include "Cw/Stationen.h"
#include <cstdint>
#include <vector>

namespace Werkhoefe {
	enum Art { SCHMIEDE = 0, SAEGEWERK = 1, WEBEREI = 2, ART_ANZAHL = 3 };
	// Kleinteile fuer den Hof
	enum Hofstueck { KOHLEBUNKER = 0, ERZLAGER, HOLZLAGER, BRETTERLAGER, TROCKENGESTELL, FAERBEBOTTICHE, HOF_ANZAHL };

	struct Gebaeude {
		Cw::Bauteile::Raster r;
		int fz = 0;                                          // Modellhoehe der Bodenplatte (-1: Kleinteil ohne Platte)
		std::vector<Cw::Stationen::Modellstation> stationen; // Modellkoordinaten, Fuss auf fz + 1
		std::vector<int> grossArt;                           // je Station: Cw::Grossstationen::Art (grosse Station in der Halle) oder -1
		int tuerX = 0;                                       // Mitte der Vorderseite (y = 0), Modell-x
		// Saegewerk
		int kanalY = -1, kanalHalb = 0;                      // Mittelzelle und Halbbreite der Rinne (Modell-y); -1 = keine
		int radX = -1;                                       // Mitte des Wasserrads (Modell-x)
		int brueckeX0 = -1, brueckeX1 = -1;                  // Steg ueber den Bach (Modell-x)
	};

	const char* Name(int art);                                // "Grosse Schmiede", "Saegewerk", "Weberei"
	const char* HofName(int h);
	Gebaeude Schmiede(uint32_t seed);                         // 96 x 62 x 60
	Gebaeude Saegewerk(uint32_t seed);                        // 84 x 74 x 38, Rinne y 18..26, Bogenbruecke y 5..27 (seit 2026-12-01 10 Zeilen laenger)
	Gebaeude Weberei(uint32_t seed);                          // 88 x 58 x 40
	Gebaeude Hof(int hofstueck, uint32_t seed);               // Kleinteil
	Gebaeude Bauen(int art, uint32_t seed);                   // Schmiede / Saegewerk / Weberei
	int Anzahl(const Gebaeude& g, int typ);                    // Anzahl der Stationen eines Typs
}
