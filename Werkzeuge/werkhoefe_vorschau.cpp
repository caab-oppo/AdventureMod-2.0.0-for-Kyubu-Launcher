// werkhoefe_vorschau.cpp -- schreibt die Werkhoefe als .cub (Linux, ohne Spiel). Ansichten: Werkzeuge/werkhoefe_vorschau.py
// Bau: g++ -std=c++20 -O1 -I AdventureSDK -I AdventureMod/03_Bauwerke Werkzeuge/werkhoefe_vorschau.cpp AdventureMod/03_Bauwerke/Werkhoefe.cpp AdventureSDK/Cw/Bauteile.cpp AdventureSDK/Cw/Material.cpp AdventureSDK/Cw/Zugang.cpp AdventureMod/03_Bauwerke/Zwergenbauten.cpp -o /tmp/wvor
// Aufruf: /tmp/wvor <Ausgabeordner> [Samen]
#include "Werkhoefe.h"
#include "Cw/Zugang.h"
#include "Zwergenbauten.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <queue>
#include <cmath>
using namespace Werkhoefe;
int main(int argc, char** argv) {
	const std::string dir = argc > 1 ? argv[1] : "/home/claude/vorschau"; const uint32_t seed = argc > 2 ? (uint32_t)strtoul(argv[2], nullptr, 10) : 12345u;
	const char* nm[3] = { "Schmiede", "Saegewerk", "Weberei" };
	for (int a = 0; a < ART_ANZAHL; a++) {
		Gebaeude g = Bauen(a, seed);
		Cw::Bauteile::SchreibeCub(g.r, (dir + "/" + nm[a] + ".cub").c_str());
		if (a == SAEGEWERK) {   // Vorschau mit Wasser und Ufer (so wie City.cpp den Bach legt)
			Gebaeude w = g;
			for (int y = g.kanalY - g.kanalHalb - 1; y <= g.kanalY + g.kanalHalb + 1; y++) for (int x = 0; x < w.r.sx; x++) {
				const bool ufer = y == g.kanalY - g.kanalHalb - 1 || y == g.kanalY + g.kanalHalb + 1;
				if (ufer) { if (!w.r.Fest(x, y, g.fz)) w.r.Setze(x, y, g.fz, Cw::Bauteile::Farbe{ 120, 118, 112 }); continue; }
				for (int z = g.fz - 2; z <= g.fz - 1; z++) if (!w.r.Fest(x, y, z)) w.r.Setze(x, y, z, Cw::Bauteile::kWasser);
				if (!w.r.Fest(x, y, g.fz - 3)) w.r.Setze(x, y, g.fz - 3, Cw::Bauteile::Farbe{ 90, 80, 70 });
			}
			Cw::Bauteile::SchreibeCub(w.r, (dir + "/Saegewerk_Wasser.cub").c_str());
		}
		{   // Pruefung: Stationen frei von Voxeln? vom Eingang aus erreichbar (Boden fz, 2 Bloecke Kopffreiheit)?
			const Cw::Bauteile::Raster& r = g.r; const int fz = g.fz;
			auto Frei = [&](int x, int y) { return x >= 0 && y >= 0 && x < r.sx && y < r.sy && !r.Fest(x, y, fz + 1) && !r.Fest(x, y, fz + 2) && r.Fest(x, y, fz); };
			std::vector<char> seen((size_t)r.sx * r.sy, 0); std::queue<std::pair<int, int>> q; q.push({ g.tuerX, 0 }); seen[g.tuerX] = 1;
			// Der Boden vor dem Eingang kann ausserhalb des Rasters liegen; (tuerX, 0) liegt immer auf dem Vorplatz
			while (!q.empty()) { auto c = q.front(); q.pop(); const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
				for (int k = 0; k < 4; k++) { int x = c.first + dx[k], y = c.second + dy[k]; if (!Frei(x, y) || seen[(size_t)y * r.sx + x]) continue; seen[(size_t)y * r.sx + x] = 1; q.push({ x, y }); } }
			int blockiert = 0, unerreichbar = 0;
			for (auto& s : g.stationen) {
				const int x0 = (int)std::floor(s.x + 0.5f - s.sx * 0.5f), x1 = (int)std::ceil(s.x + 0.5f + s.sx * 0.5f) - 1, y0 = (int)std::floor(s.y + 0.5f - s.sy * 0.5f), y1 = (int)std::ceil(s.y + 0.5f + s.sy * 0.5f) - 1;
				bool voll = false, nah = false;
				for (int z = s.z; z < s.z + (int)std::ceil(s.sz); z++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (r.Fest(x, y, z)) voll = true;
				for (int y = y0 - 1; y <= y1 + 1; y++) for (int x = x0 - 1; x <= x1 + 1; x++) if (x >= 0 && y >= 0 && x < r.sx && y < r.sy && seen[(size_t)y * r.sx + x]) nah = true;
				if (voll) { blockiert++; printf("  Station %s (%d,%d) steckt in Voxeln\n", Cw::Stationen::Name(s.typ), s.x, s.y); }
				if (!nah) { unerreichbar++; printf("  Station %s (%d,%d) nicht erreichbar\n", Cw::Stationen::Name(s.typ), s.x, s.y); }
			}
			printf("%s: %zu Stationen, %d blockiert, %d unerreichbar\n", nm[a], g.stationen.size(), blockiert, unerreichbar);
		}
		{   // Zugangspruefung (Cw::Zugang): Treppen, Tueren, Fenster, 4 Bloecke Freiraum
			std::vector<std::string> f; const int e = Cw::Zugang::Pruefe(g.r, f); int t = 0, w = 0, tu = 0, fe = 0; Cw::Zugang::Zaehle(g.r, &t, &w, &tu, &fe);
			printf("%s: Zugangspruefung %d Fehler (Treppen %d, Wendeltreppen %d, Tueren %d, Fenster %d)\n", nm[a], e, t, w, tu, fe);
			for (size_t i = 0; i < f.size() && i < 25; i++) printf("    %s\n", f[i].c_str());
		}
		int n[8] = {}; for (auto& s : g.stationen) if (s.typ >= 0x47 && s.typ <= 0x4D) n[s.typ - 0x47]++;
		printf("%s %dx%dx%d Voxel=%ld Ofen=%d Amboss=%d Spinnrad=%d Webstuhl=%d Saege=%d Werkbank=%d Anpassung=%d\n", nm[a], g.r.sx, g.r.sy, g.r.sz, g.r.Zaehle(), n[0], n[1], n[2], n[3], n[4], n[5], n[6]);
	}
	for (int a = 0; a < Zwergenbauten::ANZAHL; a++) {   // kleine Zwergenbauten: Zugangspruefung und .cub
		Gebaeude g = Zwergenbauten::Bauen(a, seed); const char* n = Zwergenbauten::Name(a);
		Cw::Bauteile::SchreibeCub(g.r, (dir + "/Zb_" + n + ".cub").c_str());
		std::vector<std::string> f; const int e = Cw::Zugang::Pruefe(g.r, f); int t = 0, w = 0, tu = 0, fe = 0; Cw::Zugang::Zaehle(g.r, &t, &w, &tu, &fe);
		printf("%s %dx%dx%d: Zugangspruefung %d Fehler (Treppen %d, Tueren %d, Fenster %d)\n", n, g.r.sx, g.r.sy, g.r.sz, e, t, tu, fe);
		for (size_t i = 0; i < f.size() && i < 25; i++) printf("    %s\n", f[i].c_str());
	}
	const char* hn[6] = { "Kohlebunker", "Erzlager", "Holzlager", "Bretterlager", "Trockengestell", "Faerbebottiche" };
	for (int h = 0; h < HOF_ANZAHL; h++) { Gebaeude g = Hof(h, seed); Cw::Bauteile::SchreibeCub(g.r, (dir + "/Hof_" + hn[h] + ".cub").c_str()); }
	return 0;
}
