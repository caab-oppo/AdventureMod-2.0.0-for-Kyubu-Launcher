#pragma once
// ============================================================================
// Cw/Bau.h -- Platzieren von Bauwerken: Verteiler, Belegung, Vorrang.
//
// Jede Bauwerksart (Stadt, Bergdorf, Tempel, Dungeon ...) meldet sich einmal
// mit Cw::Bau::Melde an. Danach gilt fuer jede neu erzeugte Zone:
//
//   1. Cw::Bau::Zonenlauf ruft die Arten in der Reihenfolge der VORRANGLISTE
//      auf (Datei Strukturen\Bauvorrang.txt, oben = hoechster Vorrang).
//   2. Jede Art fragt vor dem Setzen, ob der Platz frei ist:
//        ZoneFrei(z, art)          -- darf in dieser Zone ueberhaupt gebaut werden?
//        Frei(z, art, Flaeche)     -- steht an dieser Stelle schon etwas?
//      und traegt nach dem Setzen ihre Flaeche ein: Belege(z, art, Flaeche).
//   3. "Steht schon etwas" heisst:
//        a) in dieser Zone bereits gesetzt (frueher die Liste pl), oder
//        b) GEPLANT von einer Art mit hoeherem Vorrang. Geplante Flaechen
//           rechnet jede Art aus Samen und Formel (ohne Gelaende), deshalb
//           haengt das Ergebnis NICHT davon ab, welche Zone zuerst entsteht.
//           Beispiele: Stadtzonen, Bergdorf-Rasterpunkte (3 x 3 Zonen),
//           native Orte des Spiels, Spawn-Tempel, LAB-Platzierungen.
//
// Arten mit festem Plan (Stadt, Bergdorf, Spawn-Tempel) verschieben sich nicht;
// sie entfallen nur, wenn eine Art mit hoeherem Vorrang den Platz plant.
// Von Hand gesetzte Bauwerke (LAB-Platzierungen, Runensteine) stehen nicht in
// der Vorrangliste: sie werden immer gesetzt, und verschiebbare Arten weichen
// ihnen aus.
//
// Die Ortsformeln selbst stehen bitgenau in Cw/BauFormel.h.
// ============================================================================
#include <cstdint>
#include <string>
#include <vector>
#include "BauFormel.h"

namespace Cw {
namespace Bau {
	enum Klasse : uint8_t { BAUWERK = 0, BEWUCHS = 1 };       // Bewuchs: Baeume, Blumen, Pflanzen, Sammelbares

	// Eine belegte oder geplante Flaeche (Weltbloecke).
	struct Flaeche {
		enum Form : uint8_t {
			KREIS = 0,      // Mitte (x, y), Halbmesser half; Abstand wie frueher Conflicts: max(abstand, 0.7*(half+andere.half))
			RECHTECK = 1,   // [x0, x1) x [y0, y1), um den Abstand erweitert
			NAHE = 2,       // Punkt (x, y): belegt, wenn ein anderer Mittelpunkt naeher als radius + dessen half liegt (native Orte)
			ZONE = 3        // die ganze Zone (zx, zy)
		};
		Form form = KREIS;
		int x = 0, y = 0, half = 0, abstand = 0;   // Mitte, Halbmesser, Mindestabstand
		int x0 = 0, y0 = 0, x1 = 0, y1 = 0;        // Rechteck
		int radius = 0;                            // NAHE
		int zx = 0, zy = 0;                        // ZONE
		bool sperrtBewuchs = true;                 // false: gilt nur fuer Bauwerke (z. B. Stadtzonen: Baeume regelt die Ebene)
		const char* art = "";                      // wer belegt (Kennung der Art)
		std::string name;                          // fuer Berichte (z. B. "Elfenstadt", "Dungeon Gruft")

		static Flaeche Kreis(int x, int y, int half, int abstand);
		static Flaeche Rechteck(int x0, int y0, int x1, int y1, int abstand);
		static Flaeche Nahe(int x, int y, int radius);
		static Flaeche GanzeZone(int zx, int zy);
	};

	struct Zone;
	typedef void (*SetzeFn)(Zone& z);                                                       // baut in der Zone
	typedef void (*PlaneFn)(const void* welt, int zx, int zy, std::vector<Flaeche>& aus);   // geplante Flaechen, die die Zone beruehren

	struct Art {
		const char* id = "";            // Kennung in der Vorrangliste, z. B. "stadt"
		const char* name = "";          // Klartext
		Klasse klasse = BAUWERK;
		bool fest = false;              // fester Plan: weicht nur geplanten Flaechen mit hoeherem Vorrang, nie Handplatzierungen
		bool vonHand = false;           // LAB-Platzierungen, Runensteine: nicht in der Vorrangliste, werden immer gesetzt
		SetzeFn setze = nullptr;        // nullptr: wird woanders gesetzt (nur Planung)
		PlaneFn plane = nullptr;        // nullptr: plant nichts im Voraus
	};
	void Melde(const Art& a);           // einmal beim Start (Client und Server)

	// ---- Vorrang ----
	// Vorgabe (heutige Reihenfolge): stadt, spawntempel, bergdorf, nativ, tempel, portal, dungeon, zonenmodell,
	// hangbaum, pflanze, biomdungeon, mine. "nativ" sind die Orte des Spiels (Doerfer, Dungeons, Portale).
	bool LadeVorrang();                                   // Strukturen\Bauvorrang.txt (fehlt sie: Vorgabe schreiben)
	const std::vector<std::string>& Vorrang();
	int Rang(const char* art);                            // 0 = hoechster; Handplatzierungen -1; unbekannt: hinter allen
	bool HatVorrang(const char* a, const char* b);        // hat a Vorrang vor b?

	// ---- Zone in Arbeit ----
	struct Zone {
		const void* welt = nullptr;
		void* zone = nullptr;           // cube::Zone* (noch nicht veroeffentlicht)
		int zx = 0, zy = 0;
		uint32_t samen = 0;             // Cw::Spiel::ErzeugungsSamen(welt)
		std::vector<Flaeche> belegt;    // in dieser Zone schon gesetzt
		std::vector<Flaeche> geplant;   // geplante Flaechen aller Arten (einmal je Zone berechnet)
		bool geplantDa = false;
		const char* aktuell = "";       // Art, die gerade baut
	};
	// Darf art in dieser Zone bauen? false, wenn eine Art mit hoeherem Vorrang die ganze Zone plant
	// (Stadtzone, Zonen-Datensatz eines nativen Orts, 3 x 3 Zonen um einen Bergdorf-Rasterpunkt).
	bool ZoneFrei(Zone& z, const char* art);
	// Ist die Flaeche frei? Prueft gegen schon gesetzte Flaechen der Zone und gegen geplante Flaechen mit hoeherem Vorrang.
	bool Frei(Zone& z, const char* art, const Flaeche& f);
	// Flaeche als gesetzt eintragen.
	void Belege(Zone& z, const char* art, const Flaeche& f);
	// Alle Arten in Vorrang-Reihenfolge bauen lassen (Zonen-Thread, aus der Zonenerzeugung).
	void Zonenlauf(const void* welt, void* zone, int zx, int zy);

	// ---- Abfragen (beliebiger Ort, z. B. LAB oder Handbau) ----
	// Was steht (geplant) an dieser Stelle? Liefert die Flaechen aller Arten, die das Rechteck beruehren.
	std::vector<Flaeche> WasStehtHier(const void* welt, int x0, int y0, int x1, int y1);
	// Kurztext fuer eine Meldung, leer wenn frei: "Elfenstadt, natives Dorf"
	std::string Belegt(const void* welt, int x0, int y0, int x1, int y1);
	std::string Bericht();                                // Zaehler je Art (gebaut, abgewiesen)
	void Zaehle(const char* art, bool gebaut);            // fuer den Bericht
}
}
