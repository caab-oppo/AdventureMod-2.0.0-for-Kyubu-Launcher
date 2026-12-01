// zugangtest.cpp -- Negativtests der Zugangspruefung (Cw::Zugang::Pruefe): absichtlich fehlerhafte Bauteile muessen gemeldet werden.
// Bau: g++ -std=c++20 -I AdventureSDK Werkzeuge/zugangtest.cpp AdventureSDK/Cw/Bauteile.cpp AdventureSDK/Cw/Material.cpp AdventureSDK/Cw/Zugang.cpp -o /tmp/zt
#include "Cw/Zugang.h"
#include <cstdio>
using namespace Cw::Bauteile; namespace Z = Cw::Zugang;
static Raster Basis() {
	Raster r; r.Anlegen(60, 40, 30); r.erde = 0;
	for (int y = 0; y < 40; y++) for (int x = 0; x < 60; x++) r.Setze(x, y, 0, Farbe{ 120, 118, 110 });
	for (int y = 4; y < 36; y++) for (int x = 4; x < 56; x++) r.Setze(x, y, 9, Farbe{ 150, 110, 70 });   // Decke / Obergeschoss
	return r;
}
static int Fall(const char* name, Raster& r, bool erwarteFehler) {
	std::vector<std::string> f; const int e = Z::Pruefe(r, f);
	const bool ok = erwarteFehler ? e > 0 : e == 0;
	printf("%-44s Fehler=%d  %s%s%s\n", name, e, ok ? "ok" : "FALSCH", f.empty() ? "" : "  z. B. ", f.empty() ? "" : f[0].c_str());
	return ok ? 0 : 1;
}
int main() {
	int bad = 0; std::string e;
	{ Raster r = Basis(); Z::TreppeSpec t; t.x = 8; t.y = 10; t.richtung = 0; t.hoehe = 9; Z::Treppe(r, t, &e); bad += Fall("Treppe sauber", r, false); }
	{ Raster r = Basis(); Z::TreppeSpec t; t.x = 8; t.y = 10; t.richtung = 0; t.hoehe = 9; Z::Treppe(r, t, &e); r.Setze(14, 11, 8, Farbe{ 100, 90, 80 }); bad += Fall("Treppe, Balken in Kopfhoehe", r, true); }
	{ Raster r = Basis(); Z::TreppeSpec t; t.x = 8; t.y = 10; t.richtung = 0; t.hoehe = 9; Z::Treppe(r, t, &e); r.Loesche(12, 11, 3); bad += Fall("Treppe, Stufe fehlt", r, true); }
	{ Raster r = Basis(); Z::TreppeSpec t; t.x = 8; t.y = 10; t.richtung = 0; t.hoehe = 9; Z::Treppe(r, t, &e); for (int y = 9; y < 15; y++) for (int x = 24; x < 28; x++) r.Loesche(x, y, 9); bad += Fall("Treppe, oben kein Anschluss", r, true); }
	{ Raster r = Basis(); Z::TreppeSpec t; t.x = 8; t.y = 10; t.richtung = 0; t.hoehe = 9; t.breite = 1; bool ok = Z::Treppe(r, t, &e); std::vector<std::string> f; printf("%-44s abgelehnt=%s (%s)\n", "Treppe Breite 1", ok ? "NEIN" : "ja", e.c_str()); bad += ok ? 1 : 0; }
	{ Raster r = Basis(); for (int x = 10; x < 40; x++) for (int z = 1; z <= 8; z++) { r.Setze(x, 10, z, Farbe{ 128, 124, 118 }); r.Setze(x, 11, z, Farbe{ 128, 124, 118 }); }
	  Z::TuerSpec d; d.x = 20; d.y = 10; d.achse = 0; d.aussen = -1; Z::Tuer(r, d, &e); bad += Fall("Tuer in Wand", r, false); r.Setze(20, 8, 1, Farbe{ 90, 90, 90 }); bad += Fall("Tuer, 1 Block Stufe davor (erlaubt)", r, false); r.Setze(20, 8, 2, Farbe{ 90, 90, 90 }); bad += Fall("Tuer, 2 Block hohes Hindernis davor", r, true);
	  Raster q = Basis(); for (int x = 10; x < 40; x++) for (int z = 1; z <= 8; z++) { q.Setze(x, 10, z, Farbe{ 128, 124, 118 }); q.Setze(x, 11, z, Farbe{ 128, 124, 118 }); }
	  Z::Tuer(q, d, &e); q.Loesche(20, 10, 2); bad += Fall("Tuer, Marker entfernt", q, true); }
	{ Raster r = Basis(); for (int x = 10; x < 40; x++) for (int z = 1; z <= 8; z++) { r.Setze(x, 10, z, Farbe{ 128, 124, 118 }); r.Setze(x, 11, z, Farbe{ 128, 124, 118 }); }
	  Z::FensterSpec w; w.x = 20; w.y = 10; w.achse = 0; w.aussen = -1; w.zBoden = 0; w.zUnten = 3; Z::Fenster(r, w, &e); bad += Fall("Fenster in Wand", r, false);
	  Raster q = Basis(); for (int x = 10; x < 40; x++) for (int z = 1; z <= 8; z++) { q.Setze(x, 10, z, Farbe{ 128, 124, 118 }); q.Setze(x, 11, z, Farbe{ 128, 124, 118 }); }
	  Z::FensterSpec v = w; v.zUnten = 0; bool ok = Z::Fenster(q, v, &e); printf("%-44s abgelehnt=%s (%s)\n", "Fenster unter Bodenhoehe", ok ? "NEIN" : "ja", e.c_str()); bad += ok ? 1 : 0; }
	{ Raster r = Basis(); Z::WendelSpec w; w.cx = 30; w.cy = 20; w.zUnten = 0; w.hoehe = 9; Z::Wendeltreppe(r, w, &e); bad += Fall("Wendeltreppe sauber", r, false); r.Setze(33, 20, 7, Farbe{ 100, 90, 80 }); r.Setze(27, 20, 7, Farbe{ 100, 90, 80 }); r.Setze(30, 23, 7, Farbe{ 100, 90, 80 }); r.Setze(30, 17, 7, Farbe{ 100, 90, 80 }); bad += Fall("Wendeltreppe, Blocke in Kopfhoehe", r, true); }
	printf("%s (%d Fehlfaelle)\n", bad ? "FEHLGESCHLAGEN" : "alle Negativtests bestanden", bad); return bad;
}
