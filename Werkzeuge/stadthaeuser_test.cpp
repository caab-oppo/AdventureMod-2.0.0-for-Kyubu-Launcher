// stadthaeuser_test.cpp -- baut alle Zwergenhaeuser (Wohnhaus, Terrassenhaus, Marktstand, Brunnen), prueft Zugang::Pruefe und schreibt .cub fuer die Vorschau.
// Aufruf: stadthaeuser_test [Ausgabeordner]   (Bau: Werkzeuge/stadthaeuser_test.sh)
#include "Zwergenhaeuser.h"
#include "Cw/Bauteile.h"
#include "Cw/Zugang.h"
#include <cstdio>
#include <string>
int main(int argc, char** argv) {
	const char* dir = argc > 1 ? argv[1] : nullptr; int bad = 0;
	for (int a = 0; a < Zwergenhaeuser::ANZAHL; a++) {
		Werkhoefe::Gebaeude g = Zwergenhaeuser::Bauen(a, 0x5EED17u);
		std::vector<std::string> f; const int n = Zwergenhaeuser::Pruefe(a, 0x5EED17u, f);
		int tr, we, tu, fe; Cw::Zugang::Zaehle(g.r, &tr, &we, &tu, &fe);
		printf("%-16s %2dx%2dx%2d  Treppen %d Tueren %d Fenster %2d  Voxel %6ld  Fehler %d\n", Zwergenhaeuser::Name(a), g.r.sx, g.r.sy, g.r.sz, tr, tu, fe, g.r.Zaehle(), n);
		for (const std::string& e : f) printf("    %s\n", e.c_str());
		bad += n;
		if (dir) Cw::Bauteile::SchreibeCub(g.r, (std::string(dir) + "/" + Zwergenhaeuser::Name(a) + ".cub").c_str());
	}
	printf("Fehler gesamt: %d\n", bad);
	return bad ? 1 : 0;
}
