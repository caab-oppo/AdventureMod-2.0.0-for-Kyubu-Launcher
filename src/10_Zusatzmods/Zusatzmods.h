#pragma once
// ============================================================================
// Zusatzmods.h -- sechs alte Fremd-Mods, im AdventureMod nachgebaut (Verhalten wie im Original).
//   CommandsMod (mit CallbackManager)   Befehle_CommandsMod.cpp   /help /coords /chunks /tp /tpch /move /settime
//   StutterFix                          RuckelFix.cpp             PRAGMA synchronous=OFF vor jedem Datenbankschreiben
//   UnlimitedItemStacks                 Stapel.cpp                keine Stapelgrenze fuer Gegenstaende
//   CreatureLevelDisplay                LevelAnzeige.cpp          "LV n Art" im Namensschild
//   MovingClouds                        Wolken.cpp                Wind verschiebt das Himmelsgitter
//   PetFoodNamesMod                     Futternamen.cpp           Futtername + " (Tierart)"
// Pflichtenhefte: Doku/ZUSATZ_CommandsMod.md, Doku/ZUSATZ_KleineMods.md.
// Alle sechs sind reine Client-Funktionen: Install() wird nur aus StartClient gerufen (in Server.exe passiert nichts).
// ============================================================================
//
// Einzeln abschaltbar (config.toml, Gruppe "Zusatzmods" im Mods-Menue): zusatz_commandsmod, zusatz_stutterfix,
// zusatz_unlimitedstacks, zusatz_creaturelevel, zusatz_movingclouds, zusatz_petfoodnames (alle Vorgabe true).
//   * Beim Start abgeschaltet: die Stelle wird gar nicht angefasst (kein Hook, keine Anmeldung).
//   * Spaeter eingeschaltet: wird erst dann installiert (einmal; die Hooks bleiben danach bis zum Prozessende stehen).
//   * Ausgeschaltet: ein Schalter (g_an) hebt die Wirkung sofort auf, der Hook bleibt eingehaengt und tut nichts:
//       Stapel -> ruft das Original; RuckelFix, LevelAnzeige, Futternamen -> Rueckruf kehrt sofort zurueck;
//       Wolken -> Rueckruf kehrt zurueck, Gitter steht still (Rueckkehr auf die unverschobene Lage); CommandsMod -> Befehle
//       fehlen im Verteiler und in Tab. Cw::Hook::Remove gilt nur fuer Funktions-Hooks, nicht fuer Mitte-Hooks.
// Die Umschaltung kommt ueber das kyubu-Ereignis config.changed (Cw::BeiOptionGeaendert), im Hauptthread.
namespace Zusatzmods {
	enum Id { kCommands = 0, kRuckelFix, kStapel, kLevel, kWolken, kFutter, kAnzahl };
	extern volatile bool g_an[kAnzahl];     // true = Wirkung an (von den Hooks gelesen)

	// Liest die sechs Optionen, installiert die eingeschalteten, schreibt je eine Zeile ins Protokoll (std::cout) und
	// meldet sich fuer config.changed an. Nur Client.
	void Install();

	// Einzelne Mods (jeweils true = aktiv). Nicht einzeln aufrufen, ausser zum Testen.
	bool InstallBefehle();      // Befehle_CommandsMod.cpp
	bool InstallRuckelFix();    // RuckelFix.cpp
	bool InstallStapel();       // Stapel.cpp
	bool InstallLevelAnzeige(); // LevelAnzeige.cpp
	bool InstallWolken();       // Wolken.cpp
	bool InstallFuttername();   // Futternamen.cpp
}
