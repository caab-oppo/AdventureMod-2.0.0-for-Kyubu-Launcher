#pragma once
// ============================================================================
// Cw/Symbole.h -- kleine Pixelsymbole in einer Reihe unter einem Teil der Spieleranzeige (kyubu ui_widgets, API 1.6).
//
// Ein Pixelbild besteht aus gleich langen Textzeilen: '.' ist durchsichtig, '1' bis '9' waehlen die Farbe farben[n-1]
// (0xRRGGBB). Die Reihe haengt als eigenes Widget unter einem Knoten der Spieleroberflaeche, z. B. "experiencebar"
// (Erfahrungsbalken oben links). Sie wandert deshalb mit dessen Lage und Groesse und verschwindet mit ihm in den Menues.
// Die Symbole werden so hoch wie der Balken gezeichnet und stehen knapp darunter; unter jedem Symbol stehen ein kurzer
// Text (z. B. die Restzeit) und ein duenner Balken fuer den Anteil der verbleibenden Zeit.
// Findet sich der Knoten nicht, steht die Reihe oben links in festem Abstand.
// Nur Client, nur Spielthread. Reihe() je Bild aufrufen; ohne Aufruf (oder mit leerer Liste) ist die Reihe nach 300 ms aus.
// ============================================================================
#include <cstdint>
#include <string>
#include <vector>

namespace Cw {
	namespace Symbole {
		struct Bild {
			const char* const* zeilen = nullptr;   // hoehe Zeilen gleicher Laenge
			int hoehe = 0;
			uint32_t farben[9] = {};                // 0xRRGGBB fuer '1'..'9'
		};
		struct Eintrag {
			const Bild* bild = nullptr;
			float anteil = 1.0f;                    // 0..1: Balken unter dem Symbol (Restzeit); < 0 = kein Balken
			std::string text;                       // kurzer Text unter dem Symbol (UTF-8), leer = keiner
		};
		// Setzt die Reihe fuer das aktuelle Bild. knoten = Name des Spielknotens, unter dem die Reihe steht
		// (beim ersten Aufruf festgelegt). false = Widget nicht verfuegbar (API < 1.6, Spiel noch nicht bereit).
		bool Reihe(const char* knoten, const std::vector<Eintrag>& eintraege);
		// Zeile fuer das Protokoll: Knoten gefunden, Lage in Pixeln.
		std::string Status();
	}
}
