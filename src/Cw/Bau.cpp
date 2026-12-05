#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Bau.cpp -- siehe Bau.h.
#include "Bau.h"
#include "Kern.h"
#include "Spiel.h"
#include "Seh.h"
#include "Hilfen.h"
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>

namespace Cw {
namespace Bau {
	namespace {
		std::vector<Art> g_arten;                         // angemeldet beim Start, danach nur gelesen
		std::vector<std::string> g_vorrang;
		Cw::Sperre g_sperre;                              // Vorrang (LAB kann neu laden)
		struct Zahl { volatile LONG gebaut = 0, abgewiesen = 0; };
		std::map<std::string, Zahl> g_zahl;

		const char* kVorgabe[] = { "stadt", "spawntempel", "bergdorf", "nativ", "tempel", "portal", "dungeon",
		                           "zonenmodell", "hangbaum", "pflanze", "biomdungeon", "mine" };
		std::string kDatei() { return InhaltOrdner() + "\\Bauvorrang.txt"; }

		const Art* Finde(const char* id) {
			if (!id) return nullptr;
			for (const Art& a : g_arten) if (strcmp(a.id, id) == 0) return &a;
			return nullptr;
		}
		bool IstVonHand(const char* id) { const Art* a = Finde(id); return a && a->vonHand; }
		bool IstFest(const char* id) { const Art* a = Finde(id); return a && a->fest; }
		Klasse KlasseVon(const char* id) { const Art* a = Finde(id); return a ? a->klasse : BAUWERK; }

		// Gilt eine geplante Flaeche von "von" fuer die Art "fuer"?
		bool Gilt(const Flaeche& g, const char* fuer) {
			if (!g.art || strcmp(g.art, fuer) == 0) return false;                      // eigene Art
			if (!g.sperrtBewuchs && KlasseVon(fuer) == BEWUCHS) return false;
			if (IstVonHand(g.art)) return !IstFest(fuer) && !IstVonHand(fuer);         // Handplatzierungen: verschiebbare Arten weichen
			return HatVorrang(g.art, fuer);
		}
		void ZoneRechteck(const Flaeche& g, int& x0, int& y0, int& x1, int& y1) {
			x0 = g.zx * 256; y0 = g.zy * 256; x1 = x0 + 256; y1 = y0 + 256;
		}
		// Flaeche als Rechteck. Wie die alte Placed-Liste: ein Kreis nimmt sein gespeichertes Rechteck x0..y1
		// (Flaeche::Kreis setzt x +- half; Bausteine duerfen es ueberschreiben, z. B. das Modellrechteck eines Baums).
		void AlsRechteck(const Flaeche& f, int& x0, int& y0, int& x1, int& y1) {
			if (f.form == Flaeche::ZONE) ZoneRechteck(f, x0, y0, x1, y1);
			else { x0 = f.x0; y0 = f.y0; x1 = f.x1; y1 = f.y1; }
		}
		// Woertlich die alte Pruefung Conflicts (BiomeMod) fuer EINEN Eintrag p gegen den Kandidaten f.
		bool Stoesst(const Flaeche& f, const Flaeche& p) {
			const int sp = std::max(f.abstand, p.abstand);
			const bool fBox = f.form == Flaeche::RECHTECK || f.form == Flaeche::ZONE;
			const bool pBox = p.form == Flaeche::RECHTECK || p.form == Flaeche::ZONE;
			if (fBox || pBox) {
				int ax0, ay0, ax1, ay1, bx0, by0, bx1, by1;
				AlsRechteck(f, ax0, ay0, ax1, ay1);
				AlsRechteck(p, bx0, by0, bx1, by1);
				return ax0 - sp < bx1 && ax1 + sp > bx0 && ay0 - sp < by1 && ay1 + sp > by0;
			}
			const float need = (float)std::max(sp, (int)(0.7f * (f.half + p.half)));
			const float dx = (float)(p.x - f.x), dy = (float)(p.y - f.y);
			return dx * dx + dy * dy < need * need;
		}
		// geplante Flaeche g gegen Kandidat f
		bool StoesstGeplant(const Flaeche& f, const Flaeche& g) {
			if (g.form == Flaeche::NAHE) {                                              // frueher NearSite: 90 + half
				const int dx = g.x - f.x, dy = g.y - f.y, r = g.radius + f.half;
				return dx * dx + dy * dy < r * r;
			}
			if (g.form == Flaeche::ZONE) {                                              // ganze Zone: Rechteck ohne Abstand
				int ax0, ay0, ax1, ay1, bx0, by0, bx1, by1;
				AlsRechteck(f, ax0, ay0, ax1, ay1);
				ZoneRechteck(g, bx0, by0, bx1, by1);
				return ax0 < bx1 && ax1 > bx0 && ay0 < by1 && ay1 > by0;
			}
			return Stoesst(f, g);
		}
		void Plane(Zone& z) {
			if (z.geplantDa) return;
			z.geplant.clear();
			for (const Art& a : g_arten) {
				if (!a.plane) continue;
				const size_t vor = z.geplant.size();
				CW_TRY { a.plane(z.welt, z.zx, z.zy, z.geplant); } CW_EXCEPT { z.geplant.resize(vor); }
				for (size_t i = vor; i < z.geplant.size(); i++) z.geplant[i].art = a.id;
			}
			z.geplantDa = true;
		}
		void RufeSetze(SetzeFn f, Zone& z) { CW_TRY { f(z); } CW_EXCEPT {} }
	}

	// ---- Flaechen ----
	Flaeche Flaeche::Kreis(int x, int y, int half, int abstand) {
		Flaeche f; f.form = KREIS; f.x = x; f.y = y; f.half = half; f.abstand = abstand;
		f.x0 = x - half; f.y0 = y - half; f.x1 = x + half; f.y1 = y + half; return f;
	}
	Flaeche Flaeche::Rechteck(int x0, int y0, int x1, int y1, int abstand) {
		Flaeche f; f.form = RECHTECK; f.x0 = x0; f.y0 = y0; f.x1 = x1; f.y1 = y1; f.abstand = abstand;
		f.x = (x0 + x1) / 2; f.y = (y0 + y1) / 2; f.half = std::max(x1 - x0, y1 - y0) / 2; return f;
	}
	Flaeche Flaeche::Nahe(int x, int y, int radius) {
		Flaeche f; f.form = NAHE; f.x = x; f.y = y; f.radius = radius;
		f.x0 = x - radius; f.y0 = y - radius; f.x1 = x + radius; f.y1 = y + radius; return f;
	}
	Flaeche Flaeche::GanzeZone(int zx, int zy) {
		Flaeche f; f.form = ZONE; f.zx = zx; f.zy = zy;
		f.x0 = zx * 256; f.y0 = zy * 256; f.x1 = f.x0 + 256; f.y1 = f.y0 + 256; f.x = f.x0 + 128; f.y = f.y0 + 128; f.half = 128; return f;
	}

	// ---- Arten ----
	void Melde(const Art& a) {
		if (!a.id || !*a.id) return;
		for (Art& x : g_arten) if (strcmp(x.id, a.id) == 0) { x = a; return; }
		g_arten.push_back(a);
		g_zahl[a.id];
	}

	// ---- Vorrang ----
	bool LadeVorrang() {
		std::vector<std::string> v;
		std::ifstream f(kDatei());
		bool ausDatei = false;
		if (f) {
			std::string z;
			while (std::getline(f, z)) {
				z = Trim(z);
				if (z.empty() || z[0] == '#') continue;
				const size_t leer = z.find_first_of(" \t#");
				if (leer != std::string::npos) z = Trim(z.substr(0, leer));
				for (char& c : z) c = (char)tolower((unsigned char)c);
				if (!z.empty() && std::find(v.begin(), v.end(), z) == v.end()) v.push_back(z);
			}
			ausDatei = true;
		}
		// fehlende bekannte Arten in Vorgabe-Reihenfolge hinten anfuegen
		for (const char* k : kVorgabe) if (std::find(v.begin(), v.end(), k) == v.end()) v.push_back(k);
		if (!ausDatei) {
			std::ofstream o(kDatei());
			if (o) {
				o << "# Vorrang der Bauwerke des AdventureMod (oben = hoechster Vorrang).\n"
				     "# Ueberschneiden sich zwei Bauwerke, entfaellt das untere bzw. es sucht sich einen anderen Platz.\n"
				     "# Reihenfolge aendern, speichern, Spiel neu starten. Gilt fuer NEU erzeugte Zonen.\n"
				     "# Im Mehrspieler muessen Server und alle Clients dieselbe Datei haben.\n"
				     "# Arten: stadt (Elfen-/Zwergenstadt), spawntempel (Tempel am Weltspawn), bergdorf, nativ (Orte des Spiels),\n"
				     "#        tempel (kleine Tempel), portal (Aether-Portal), dungeon (Dungeon-Baukasten), zonenmodell (LAB-Zonenmodelle),\n"
				     "#        hangbaum, pflanze (Biompflanzen), biomdungeon (Biom-Dungeons), mine (Minen).\n"
				     "# LAB-Platzierungen und Runensteine stehen nicht hier: sie werden immer gesetzt, verschiebbare Bauwerke weichen ihnen.\n";
				for (const std::string& s : v) o << s << "\n";
			}
		}
		{ Cw::Sperre::Halter h(g_sperre); g_vorrang = v; }
		std::string t;
		for (size_t i = 0; i < v.size(); i++) t += (i ? " > " : "") + v[i];
		std::cout << "[Bau] Vorrang" << (ausDatei ? " (" : " (Vorgabe, ") << kDatei() << "): " << t << std::endl;
		return ausDatei;
	}
	const std::vector<std::string>& Vorrang() { return g_vorrang; }
	int Rang(const char* art) {
		if (!art) return 1000;
		if (IstVonHand(art)) return -1;
		Cw::Sperre::Halter h(g_sperre);
		for (size_t i = 0; i < g_vorrang.size(); i++) if (g_vorrang[i] == art) return (int)i;
		return 1000;
	}
	bool HatVorrang(const char* a, const char* b) { return Rang(a) < Rang(b); }

	// ---- Zone ----
	bool ZoneFrei(Zone& z, const char* art) {
		Plane(z);
		for (const Flaeche& g : z.geplant)
			if (g.form == Flaeche::ZONE && g.zx == z.zx && g.zy == z.zy && Gilt(g, art)) return false;
		return true;
	}
	bool Frei(Zone& z, const char* art, const Flaeche& f) {
		for (const Flaeche& p : z.belegt) if (Stoesst(f, p)) return false;
		Plane(z);
		for (const Flaeche& g : z.geplant) if (Gilt(g, art) && StoesstGeplant(f, g)) return false;
		return true;
	}
	void Belege(Zone& z, const char* art, const Flaeche& f) {
		Flaeche e = f; e.art = art;
		z.belegt.push_back(e);
	}
	void Zonenlauf(const void* welt, void* zone, int zx, int zy) {
		Zone z;
		z.welt = welt; z.zone = zone; z.zx = zx; z.zy = zy;
		z.samen = Cw::Spiel::ErzeugungsSamen(welt);
		// Reihenfolge: zuerst Handplatzierungen (immer), dann die Vorrangliste
		std::vector<const Art*> folge;
		for (const Art& a : g_arten) if (a.vonHand && a.setze) folge.push_back(&a);
		std::vector<std::string> v; { Cw::Sperre::Halter h(g_sperre); v = g_vorrang; }
		for (const std::string& id : v) { const Art* a = Finde(id.c_str()); if (a && !a->vonHand && a->setze) folge.push_back(a); }
		for (const Art& a : g_arten)                                         // angemeldet, aber nicht in der Liste: zuletzt
			if (!a.vonHand && a.setze && std::find(v.begin(), v.end(), a.id) == v.end()) folge.push_back(&a);
		for (const Art* a : folge) {
			z.aktuell = a->id;
			RufeSetze(a->setze, z);
			z.geplantDa = false;                                             // Plaene koennen durch das Bauen entstehen (Stadtauftraege)
		}
	}

	// ---- Abfragen ----
	std::vector<Flaeche> WasStehtHier(const void* welt, int x0, int y0, int x1, int y1) {
		std::vector<Flaeche> aus;
		const int zx0 = FloorDiv(x0, 256), zx1 = FloorDiv(x1 - 1, 256), zy0 = FloorDiv(y0, 256), zy1 = FloorDiv(y1 - 1, 256);
		Flaeche f = Flaeche::Rechteck(x0, y0, x1, y1, 0);
		for (int zx = zx0; zx <= zx1 && zx - zx0 < 8; zx++)
			for (int zy = zy0; zy <= zy1 && zy - zy0 < 8; zy++) {
				Zone z; z.welt = welt; z.zx = zx; z.zy = zy; z.samen = Cw::Spiel::ErzeugungsSamen(welt);
				Plane(z);
				for (const Flaeche& g : z.geplant) {
					if (!StoesstGeplant(f, g)) continue;
					bool doppelt = false;
					for (const Flaeche& a : aus) if (a.art == g.art && a.name == g.name && a.x == g.x && a.y == g.y) { doppelt = true; break; }
					if (!doppelt) aus.push_back(g);
				}
			}
		return aus;
	}
	std::string Belegt(const void* welt, int x0, int y0, int x1, int y1) {
		std::string s;
		for (const Flaeche& g : WasStehtHier(welt, x0, y0, x1, y1)) {
			const Art* a = Finde(g.art);
			const std::string n = !g.name.empty() ? g.name : (a ? a->name : g.art);
			if (s.find(n) != std::string::npos) continue;
			s += (s.empty() ? "" : ", ") + n;
		}
		return s;
	}
	void Zaehle(const char* art, bool gebaut) {
		if (!art) return;
		Zahl* z = nullptr;
		{ Cw::Sperre::Halter h(g_sperre); z = &g_zahl[art]; }
		InterlockedIncrement(gebaut ? &z->gebaut : &z->abgewiesen);
	}
	std::string Bericht() {
		std::string s = "Bauwerke (gebaut / abgewiesen):";
		Cw::Sperre::Halter h(g_sperre);
		for (const std::string& id : g_vorrang) {
			auto it = g_zahl.find(id); if (it == g_zahl.end()) continue;
			s += " " + id + " " + std::to_string((long)it->second.gebaut) + "/" + std::to_string((long)it->second.abgewiesen);
		}
		return s;
	}
}
}
