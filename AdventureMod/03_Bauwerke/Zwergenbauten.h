#pragma once
// Zwergenbauten.h -- kleine Gebaeude des Handwerksviertels der Zwergenstadt: Werkstatt (mit Treppe zum Dachboden), Koehlerei,
// Lagerschuppen und Erzhalde. Reine Rechnung (Cw/Bauteile, Cw/Zugang), kein Spielzugriff; Treppen, Tueren und Fenster entstehen mit
// Cw::Zugang und werden von Zugang::Pruefe kontrolliert (0 Fehler, Werkzeuge/werkhoefe_vorschau.cpp).
#include "Werkhoefe.h"
namespace Zwergenbauten {
	enum Art { WERKSTATT = 0, KOEHLEREI, SCHUPPEN, ERZHALDE, ANZAHL };
	const char* Name(int art);
	Werkhoefe::Gebaeude Bauen(int art, uint32_t seed);      // Boden (Bodenplatte) bei fz = 0, Vorderseite y = 0, Tuer bei tuerX
}
