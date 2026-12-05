#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Zusatzmods.cpp -- Zusatzmods::Install, siehe Zusatzmods.h.
#include "Zusatzmods.h"
#include "Cw.h"
#include <iostream>

#include <cstring>

namespace Zusatzmods {
	volatile bool g_an[kAnzahl] = { false, false, false, false, false, false };

	namespace {
		struct Eintrag { const char* schluessel; const char* name; bool (*fn)(); const char* was; bool installiert; };
		Eintrag g_liste[kAnzahl] = {
			{ "zusatz_commandsmod",   "CommandsMod",          &InstallBefehle,      "/help /coords /chunks /tp /tpch /move /settime (Verteiler Cw::Befehle)", false },
			{ "zusatz_stutterfix",    "StutterFix",           &InstallRuckelFix,    "PRAGMA synchronous=OFF vor jedem Datenbankschreiben (0x449A1C)", false },
			{ "zusatz_unlimitedstacks", "UnlimitedItemStacks", &InstallStapel,      "keine Stapelgrenze (0x43E4A0)", false },
			{ "zusatz_creaturelevel", "CreatureLevelDisplay", &InstallLevelAnzeige, "\"LV n Art\" im Namensschild (0x49AE36)", false },
			{ "zusatz_movingclouds",  "MovingClouds",         &InstallWolken,       "Wind verschiebt das Himmelsgitter (0x4B1903)", false },
			{ "zusatz_petfoodnames",  "PetFoodNamesMod",      &InstallFuttername,   "Futtername mit Tierart (0x599FDD)", false },
		};

		// Setzt den Zustand von Mod i nach der Option; installiert beim ersten Einschalten. beimStart: ausfuehrliche Zeile.
		void Anwenden(int i, bool beimStart) {
			Eintrag& e = g_liste[i];
			const bool soll = Cw::OptionBool(e.schluessel, true);
			if (!soll) {
				const bool warAn = g_an[i];
				g_an[i] = false;
				if (beimStart) std::cout << "[Zusatz] " << e.name << ": aus (Option " << e.schluessel << ", nichts veraendert)" << std::endl;
				else if (warAn) std::cout << "[Zusatz] " << e.name << ": aus (Mods-Menue)" << std::endl;
				return;
			}
			if (!e.installiert) {
				const bool ok = e.fn ? e.fn() : false;
				e.installiert = ok;
				if (beimStart) std::cout << "[Zusatz] " << e.name << ": " << (ok ? "aktiv - " : "NICHT aktiv - ") << e.was << std::endl;
				else std::cout << "[Zusatz] " << e.name << ": " << (ok ? "an (Mods-Menue)" : "an (Mods-Menue), aber NICHT installiert") << std::endl;
				g_an[i] = ok;
				return;
			}
			const bool warAus = !g_an[i];
			g_an[i] = true;                      // ab jetzt wirken die schon eingehaengten Hooks wieder
			if (warAus && !beimStart) std::cout << "[Zusatz] " << e.name << ": an (Mods-Menue)" << std::endl;
		}

		void BeiAenderung(const char* key) {     // Hauptthread; im Einzelspieler evtl. doppelt (je Seite), Anwenden ist wiederholbar
			if (!key) return;
			for (int i = 0; i < kAnzahl; i++) if (strcmp(key, g_liste[i].schluessel) == 0) { Anwenden(i, false); return; }
		}
	}

	void Install() {
		if (!Cw::IstClient()) return;           // reine Client-Funktionen
		for (int i = 0; i < kAnzahl; i++) Anwenden(i, true);
		Cw::BeiOptionGeaendert(&BeiAenderung);
	}
}
