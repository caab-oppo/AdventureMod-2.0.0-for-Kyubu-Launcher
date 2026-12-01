#pragma once
// ============================================================================
// Cw/Bauteile.h -- wiederverwendbare Bauteile fuer prozedurale Gebaeude (reine Rechnung, ohne Spielzugriff).
//
// Alle Funktionen schreiben Voxel in ein Cw::Bauteile::Raster. Das Raster hat dasselbe Speicherlayout wie ein
// natives Modell und wie Lab::Structure (x laeuft am schnellsten, dann y, dann z; Farbe je Voxel R, G, B;
// (0,0,0) = leer). Ein Raster laesst sich deshalb ohne Umrechnung nach Lab::Structure kopieren (sx, sy, sz, rgb).
//
// Regeln:
//   * Farben laufen durch Sicher(): nie (0,0,0), nie eine Markerfarbe (Kanalwerte nur aus 0/127/255), sonst wuerde
//     placeStructure mit Kultur 1 daraus Tueren, Fenster oder Lampen machen. Gewollte Marker (Laterne, Fenster, Tuer)
//     werden nur ueber die Konstanten kLaterne, kFenster, kTuer gesetzt.
//   * Koordinaten sind ganze Voxel, Bereiche immer einschliesslich beider Enden (x0..x1).
//   * Zufall nur ueber Hash() (= Cw::Bau::Formel::Stadt); gleiche Eingabe ergibt dasselbe Raster in Client und Server.
//   * Die Datei bindet nichts vom Spiel ein und laesst sich unter Linux mit g++ uebersetzen (Werkzeuge/werkhoefe_vorschau.cpp).
// ============================================================================
#include <cstdint>
#include <string>
#include <vector>

namespace Cw {
namespace Material { struct Palette; struct Pflasterart; }
namespace Bauteile {
	struct Farbe { uint8_t r, g, b; };
	extern const Farbe kLaterne, kFenster, kTuer;           // Markerfarben (Kultur 1: native Laterne, Fenster 2 x 2, Tuer)
	extern const Farbe kGluten[2];                           // Lichtbloecke (Glut): City::IsGlowColor kennt beide
	extern const Farbe kWasser;                              // Farbe eines Wasserblocks (Typ 2), siehe Cw/Gewaesser.h

	uint32_t Hash(int x, int y, int z, uint32_t salz);       // Cw::Bau::Formel::Stadt
	Farbe Sicher(Farbe c);                                   // keine Markerfarbe, nicht (0,0,0)
	Farbe Streuen(Farbe c, uint32_t h, int amplitude);       // Farbe um +-amplitude verschieben (alle Kanaele gleich), dann Sicher()
	Farbe Mischen(Farbe a, Farbe b, float t);                // lineare Mischung, t = 0 -> a

	// Zugangsteil (Treppe, Wendeltreppe, Tuer, Fenster): wird von Cw/Zugang.h beim Bauen eingetragen und von Zugang::Pruefe
	// gegen die fertigen Voxel geprueft. v[] haelt die Masse (Bedeutung je Art: Zugang.h).
	struct Teil { int art = 0; int v[14] = {}; };

	struct Raster {
		int sx = 0, sy = 0, sz = 0;
		std::vector<uint8_t> rgb;
		std::vector<Teil> teile;                             // Treppen, Tueren, Fenster dieses Rasters (fuer Zugang::Pruefe)
		int erde = -1000;                                    // Hoehe des gewachsenen Bodens AUSSERHALB des Rasters (Voxel z <= erde gelten als fest); -1000 = keiner
		void Anlegen(int x, int y, int z);                   // leeres Raster
		bool Innen(int x, int y, int z) const { return x >= 0 && y >= 0 && z >= 0 && x < sx && y < sy && z < sz; }
		size_t Index(int x, int y, int z) const { return (((size_t)sy * z + y) * sx + x) * 3; }
		void Setze(int x, int y, int z, Farbe c);            // ausserhalb: ignoriert
		void Loesche(int x, int y, int z);
		bool Fest(int x, int y, int z) const;                // gefuellt?
		bool Lies(int x, int y, int z, Farbe* c) const;
		bool Get(int x, int y, int z, uint8_t& r, uint8_t& g, uint8_t& b) const;   // wie Lab::Structure::Get (false = leer)
		long Zaehle() const;                                 // Anzahl gefuellter Voxel
	};

	// ---- Grundkoerper ----
	void Quader(Raster& r, int x0, int y0, int z0, int x1, int y1, int z1, Farbe c, uint32_t salz = 0, int streuung = 0);
	// Hohlquader: Wandstaerke w; deckel/boden = Decke bzw. Boden mitbauen
	void QuaderHohl(Raster& r, int x0, int y0, int z0, int x1, int y1, int z1, Farbe c, int w, bool boden, bool deckel, uint32_t salz = 0, int streuung = 0);
	void Leere(Raster& r, int x0, int y0, int z0, int x1, int y1, int z1);        // Bereich ausraeumen
	// Boden aus unregelmaessigen Pflastersteinen (Cw/Material.h, Regel 15: kein Schachbrett). a = dunkler, b = hellerer Ton der
	// Steine; k = mittlere Steingroesse; Fugen und Steinformen folgen einem Voronoi-Muster ohne Raster.
	void Pflaster(Raster& r, int x0, int y0, int x1, int y1, int z, Farbe a, Farbe b, int k, uint32_t salz = 0, int streuung = 3);
	// Wie Pflaster, mit fertiger Pflasterart (Material.h); abnutzung/moos 0..1
	void Boden(Raster& r, int x0, int y0, int x1, int y1, int z, const Cw::Material::Pflasterart& art, uint32_t salz, float abnutzung = 0.0f, float moos = 0.0f);
	// Zylinder um (cx, cy): voll oder als Rohr (wand = Wandstaerke in Bloecken, 0 = voll)
	void Zylinder(Raster& r, int cx, int cy, int z0, int z1, float radius, Farbe c, float wand = 0.0f, uint32_t salz = 0, int streuung = 0);
	// Gemauerter Schornstein: Radius verjuengt sich von rUnten (z0) nach rOben (z1), Rohr mit Wandstaerke wand,
	// Russband (dunkel) auf den obersten russHoehe Lagen, Kranz (breiterer Ring, Zierfarbe) auf der obersten Lage.
	void Schornstein(Raster& r, int cx, int cy, int z0, int z1, float rUnten, float rOben, float wand, Farbe stein, Farbe russ, Farbe kranz, int russHoehe, uint32_t salz = 0);
	// Kegelhaufen (Kohle, Sand, Getreide)
	void Haufen(Raster& r, int cx, int cy, int z0, float radius, int hoehe, Farbe c, uint32_t salz = 0, int streuung = 8);
	// Gerader Balken mit quadratischem Querschnitt (Kante dicke) von (x0,y0,z0) nach (x1,y1,z1)
	void Balken(Raster& r, int x0, int y0, int z0, int x1, int y1, int z1, int dicke, Farbe c);

	// ---- Waende ----
	enum OeffnungsArt { FENSTER = 0, TUER = 1, TOR = 2, BOGENTOR = 3 };
	struct Oeffnung {
		int pos;            // Lage entlang der Wand (von x0 bzw. y0 an gezaehlt)
		int breite;
		int zUnten;         // Hoehe der Unterkante (absolut)
		int hoehe;
		int art;            // OeffnungsArt: FENSTER bleibt als Loch, optional mit Glasfarbe
		Farbe glas;         // nur FENSTER: gefuellt, wenn glasAn
		bool glasAn;
	};
	// Wand entlang x (y0 == y1) oder entlang y (x0 == x1), von z0 bis z1, Dicke dicke (waechst zu +y bzw. +x).
	// Mauerwerk aus unregelmaessig langen Steinen (Schichten je musterHoehe), Ton zwischen c und c2 ueber Rauschen. Oeffnungen werden ausgespart.
	void Wand(Raster& r, int x0, int y0, int x1, int y1, int z0, int z1, int dicke, Farbe c, Farbe c2, int musterHoehe, uint32_t salz, const std::vector<Oeffnung>& offen, int streuung = 4);
	// Fachwerkwand: Putz mit Balken (Rahmen, Pfosten im Abstand pfosten, Mittelriegel, Streben); Oeffnungen wie bei Wand.
	void Fachwerk(Raster& r, int x0, int y0, int x1, int y1, int z0, int z1, int dicke, Farbe putz, Farbe balken, int pfosten, uint32_t salz, const std::vector<Oeffnung>& offen);
	// Pfeiler (quadratisch) von z0 bis z1, Kantenlaenge k, Sockel und Kapitell (je 1 Lage breiter) in Zierfarbe
	void Pfeiler(Raster& r, int x, int y, int z0, int z1, int k, Farbe c, Farbe zier, uint32_t salz = 0);

	// ---- Daecher ----
	// Satteldach ueber [x0..x1] x [y0..y1] ab Traufhoehe zTrauf. First entlang x (firstX) oder y. Je Block Hoehe laufen lauf
	// Bloecke waagerecht (1.0 = 45 Grad, 2.0 = flach). ueberstand: Dachkante ragt so weit ueber die Wand. dicke: Schalenstaerke.
	// giebel: Dreieck unter dem Dach an beiden Stirnseiten mit dieser Farbe fuellen (giebelAn). Rueckgabe: Hoehe des Firstes (z).
	int Satteldach(Raster& r, int x0, int y0, int x1, int y1, int zTrauf, bool firstX, int ueberstand, float lauf, int dicke, Farbe a, Farbe b, Farbe first, bool giebelAn, Farbe giebel, uint32_t salz = 0);
	// Pultdach (eine Neigung, ansteigend zu +y bzw. +x), sonst wie Satteldach
	int Pultdach(Raster& r, int x0, int y0, int x1, int y1, int zTrauf, bool steigtX, int ueberstand, float lauf, int dicke, Farbe a, Farbe b, uint32_t salz = 0);

	// ---- Treppen, Tueren, Fenster: Cw/Zugang.h (Zugang::Treppe, Wendeltreppe, Tuer, Fenster, Pruefe) ----
	// ---- Rad ----
	// Wasserrad (Muehlrad): Achse entlang y (achseY = true) bzw. x. Das Rad liegt in der x-z- bzw. y-z-Ebene um (m, z) mit
	// dem Halbmesser radius; breite = Ausdehnung entlang der Achse, ab a0. Felge (2 Lagen) an beiden Seiten, Speichen (n),
	// Schaufeln (n, ragen 3 Bloecke ueber die Felge, ueber die ganze Breite), Nabe, Achse (achsVon..achsBis).
	struct RadFarben { Farbe felge, speiche, schaufel, nabe, achse; };
	void Rad(Raster& r, bool achseY, int mLage, int fest0, int breite, int z, float radius, int speichen, int schaufeln, int achsVon, int achsBis, const RadFarben& f, uint32_t salz = 0);

	// ---- Stapel ----
	// Holzstapel aus Rundhoelzern (Stirn sichtbar): liegt entlang der Achse (laengs x oder y), laenge x breite x hoehe Stamm-Lagen
	void Holzstapel(Raster& r, int x0, int y0, int z0, int laenge, int breite, int lagen, bool laengsX, Farbe rinde, Farbe schnitt, uint32_t salz = 0);
	// Bretterstapel (flach, mit Zwischenlatten)
	void Bretterstapel(Raster& r, int x0, int y0, int z0, int laenge, int breite, int hoehe, bool laengsX, Farbe brett, Farbe latte, uint32_t salz = 0);
	// Stoffballen-Regal: Fachboeden mit Ballen in wechselnden Farben
	void Ballenregal(Raster& r, int x0, int y0, int z0, int laenge, int tiefe, int faecher, bool laengsX, const Farbe* ballen, int nBallen, Farbe holz, uint32_t salz = 0);

	// ---- Bogenbruecke (2026-12) ----
	// Gemauerte Segmentbogenbruecke ueber einen Wasserlauf. Das Raster liegt mit z = 0 auf Hoehe der Strassenoberflaeche (= oberster
	// Bodenblock der Stadt), die Bruecke laeuft entlang x (laenge Zellen), die Fahrbahn quer dazu entlang y (breite Zellen zwischen den
	// Bruestungen; das Raster ist mit Widerlagern 4 Zellen breiter, Fahrbahn y = 3 .. breite). An beiden Enden schliesst die Fahrbahn auf
	// z = 0 an die Strasse an (Rampe 4 Zellen, je 2 Zellen Stufenhoehe 1 -- NPCs laufen ohne Sprung); dazwischen steigt der Bogen: die
	// Unterseite ist ein Kreisabschnitt (Stichhoehe stich ueber der Kaempferlinie z = 0), die Fahrbahn liegt 2 Zellen darueber. Steigung der
	// Fahrbahn hoechstens 0,75 je Block, damit jeder Schritt (auch schraeg) hoechstens 1 Block hoch ist (GEHIRN 2.2, 3.1). Unter dem Bogen
	// bleibt der Raum ueber dem Wasser frei (Wasser selbst setzt die Stadt: Cw::Welt::KanalSaeule). Mauerwerk mit unregelmaessigen Steinen
	// (Material::Mauer), Bogenring aus hellerem Ton, Bruestung (2 Lagen mit Deckplatte), Pfeiler an den Widerlagern, Laternen an den Enden.
	struct BrueckenArt { const Cw::Material::Palette* mauer; const Cw::Material::Palette* bogen; const Cw::Material::Pflasterart* belag; Farbe deckel; };
	extern const BrueckenArt kBrueckeGranit, kBrueckeSandstein;
	struct BrueckenInfo {
		int laenge = 0, breite = 0, stich = 0;         // tatsaechliche Masse (stich ist ggf. auf BrueckeStichMax gekuerzt)
		int fahrY0 = 0, fahrY1 = 0;                    // Fahrbahn: y von .. bis (einschliesslich)
		int hoehe = 0;                                 // Rasterhoehe
		int deckMax = 0;                               // hoechste Fahrbahnlage (z der obersten Fahrbahnzelle)
		float radius = 0.0f;                           // Kreisradius des Bogens
		std::vector<int> deck;                         // je x: z der Fahrbahnzelle (Stehhoehe = deck + 1)
		int lampen = 0;
	};
	int BrueckeStichMax(int laenge);                   // groesster Stich, bei dem die Fahrbahn hoechstens 0,75 steigt (0 = Laenge zu kurz)
	bool Bogenbruecke(Raster& r, int laenge, int breite, int stich, const BrueckenArt& art, bool gelaender, uint32_t salz, BrueckenInfo* info = nullptr);
	// Begehbarkeit der Fahrbahn: jede Fahrbahnzelle hat darueber 4 freie Bloecke, benachbarte Zellen (auch schraeg) unterscheiden sich
	// hoechstens um 1 Block, Anfang und Ende liegen auf z = 0. Rueckgabe: Zahl der Fehler.
	int PruefeBruecke(const Raster& r, const BrueckenInfo& info, std::vector<std::string>& fehler);

	// ---- Ausgabe ----
	// .cub schreiben (int32 sx, sy, sz, danach rgb) -- fuer die Vorschau unter Linux. true bei Erfolg.
	bool SchreibeCub(const Raster& r, const char* pfad);
}
}
