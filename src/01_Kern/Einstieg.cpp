#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// ==========================================================================
// Einstieg.cpp -- AdventureMod fuer kyubu: Start in Cube.exe und Server.exe.
//
// kyubu laedt mods\adventuremod\bin\adventuremod.dll und ruft kyubu_mod_init je
// Seite. Cw::StarteSeite waehlt die Seite des Prozesses (Cube.exe: Client,
// Server.exe: Server); dort laeuft der Start wie frueher in main.cpp:
//   Cube.exe   -> StartClient(): alle Bausteine, Spieltakt je Bild, LAB-Fenster
//   Server.exe -> StartServer(): Welterzeugung, Wesen, Mod-Kanal, Server-Takt
// Die Server-Seite in Cube.exe (Einzelspieler) bleibt ohne eigenen Start.
// ==========================================================================
#include "Cw.h"
#include "Cw/Schutz.h"
#include "Einstieg.h"
#include <windows.h>
#include <cstdio>
#include <iostream>
#include <string>
#include "06_Handel_Reisen/WanderingMerchant.h"
#include "06_Handel_Reisen/AirshipSpawner.h"
#include "02_Welt/Wegfinder.h"
#include "03_Bauwerke/MountainVillage.h"
#include "06_Handel_Reisen/AirshipTaxi.h"
#include "06_Handel_Reisen/BlacksmithNpc.h"
#include "05_Spiel/GemForge.h"
#include "03_Bauwerke/NativeHouseProbe.h"
#include "09_Lab/LabWindow.h"
#include "09_Lab/LabBridge.h"
#include "PerfTweaks.h"
#include "02_Welt/BiomeMod.h"
#include "05_Spiel/Recipes.h"
#include "05_Spiel/Items.h"
#include "04_Wesen/TierGelenke.h"
#include "08_Oberflaeche/NativeUi.h"
#include "05_Spiel/Skills.h"
#include "03_Bauwerke/Temples.h"
#include "03_Bauwerke/Dungeons.h"
#include "08_Oberflaeche/Tracking.h"
#include "05_Spiel/Boat.h"
#include "08_Oberflaeche/MapMarkers.h"
#include "08_Oberflaeche/RegionExplorer.h"
#include "04_Wesen/ModelIds.h"
#include "07_Netz/NetSpawn.h"
#include "09_Lab/LabNet.h"
#include "06_Handel_Reisen/Ships.h"
#include "05_Spiel/InventorySort.h"
#include "05_Spiel/BatchActions.h"
#include "02_Welt/ZoneSplit.h"
#include "04_Wesen/MobLab.h"
#include "05_Spiel/Effects.h"
#include "03_Bauwerke/City.h"
#include "06_Handel_Reisen/Vendors.h"
#include "03_Bauwerke/Bergdorf.h"
#include "04_Wesen/Wildlife.h"
#include <fstream>
#include "05_Spiel/Quests.h"
#include "02_Welt/Aether.h"
#include "10_Zusatzmods/Zusatzmods.h"
#include <iostream>

static bool g_entwicklung = false;
bool Entwicklung() { return g_entwicklung; }

static void StartClient() {
	if (g_entwicklung) { AllocConsole(); FILE* f = nullptr; freopen_s(&f, "CONOUT$", "w", stdout); }
	// Ab hier geht jede Konsolenzeile zusaetzlich ins LAB-Protokoll.
	LabBridge::InstallLogTee();

	std::cout << "========================================" << std::endl;
	std::cout << " AdventureMod gestartet (kyubu) " << std::endl;
	std::cout << " Build " << __DATE__ << " " << __TIME__ << std::endl;
	std::cout << "========================================" << std::endl;
	cube::InitGlobals();
	Cw::Schutz::Installiere();                  // XAudio festnageln, COM-Entladen sperren, Glyphen-Schutz
	// Bauwerks-Arten anmelden (Cw::Bau), dann die Vorrangliste laden -- vor der ersten Zonenerzeugung (Hook in BiomeMod::Install)
	BiomeMod::InstallBau();
	Skills::InstallBau();
	LabBridge::InstallBau();
	Cw::Bau::LadeVorrang();
	// Karte & Leistung: Stellen pruefen, Einstellungen laden. Angewendet wird erst im ersten Spielbild (PerfTweaks::Tick).
	PerfTweaks::Install();
	BiomeMod::Install();                        // eigene Biome (RE_Biome.md); ohne aktive .biom-Datei bitgleich Vanilla
	Aether::InstallHooks();                     // Karte der Himmelswelt ohne graue Landschaft
	MobLab::InstallBodyHook();                  // Koerperbau je Rasse (LAB > Mobs)
	GemForge::InstallLampPatches();             // Lampe an der Bench + Schimmerpilze -> Lichtradius
	Items::Reload();                            // eigene Gegenstaende (LAB -> Gegenstaende), vor den Rezepten
	Dungeons::Reload();                         // Dungeon-Baukasten (Strukturen\\Dungeons)
	Skills::Reload();                           // eigene Skills (LAB -> Skills); legt Teleport/Beschwoeren an
	Recipes::Install();                         // eigene Handwerksrezepte (LAB -> Rezepte)
	Effects::Install();                         // Wirkungen der Effekt-Traenke + Reiter "Effekte"
	TierGelenke::Install();                     // eigene Bein-Gelenke
	Cw::Netz::SetzeModellPruefsumme(&ModelIds::Hash);
	Cw::Netz::Install();                        // Mod-Kanal zum Mod-Server (kyubu-Kanal adventuremod:netz)
	NetSpawn::Install();                        // Mod-Wesen im Mehrspieler vom Server
	Temples::NetInstall();                      // gemeinsame Tempelfunde
	LabNet::Install();                          // LAB-Bauten fuer alle
	Ships::Install();                           // Schiffe im Server, Client fragt an
	ModelIds::Build();                          // feste Modellnummern fuer eigene .cub-Teile (Mehrspieler)

	// Bausteine anmelden (OnInitialize, OnGameTick, OnZoneGenerated)
	AdventureMod::RegisterWithFramework();
	AirshipSpawner::RegisterWithFramework();
	MountainVillage::RegisterWithFramework();
	AirshipTaxi::RegisterWithFramework();
	BlacksmithNpc::RegisterWithFramework();     // nur noch wegen des Hooks 0x588500 (GemForge zeichnet die Extra-Cubes)
	GemForge::RegisterWithFramework();
	Vendors::InstallShopGuard();                // Laden im Mehrspieler (Waren beim Oeffnen, Reiter abfangen)
	LabBridge::RegisterWithFramework();         // LAB: gemerkte Strukturen nach jeder Zonenerzeugung neu setzen
	BiomeMod::RegisterWithFramework();          // Biome: Pflanzen/Dungeons nach jeder Zonenerzeugung, Mobs in Spielernaehe

	Cw::Takt::InstalliereZonenMeldung();        // OnZoneGenerated
	Cw::Takt::BeiBild(&Spieltakt);              // Spieltakt je Bild
	BatchActions::InstallCommands();            // /serie, /batch, /herstellen [n] (Mehrfach-Herstellen)
	Zusatzmods::Install();                      // CommandsMod, StutterFix, UnlimitedItemStacks, CreatureLevelDisplay, MovingClouds, PetFoodNamesMod (nur Client)

	const std::string r = Cw::Hook::Report();
	std::cout << "[Hook] " << r.substr(0, r.find("\r\n")) << std::endl;
	if (Cw::Hook::ConflictCount() > 0) std::cout << r << std::endl;

	// Zweites Fenster: das LAB. Eigener Thread, fasst das Spiel nur ueber LabBridge::Post an. [F10] blendet es ein/aus.
	LabWindow::Start();
	std::cout << " - LAB-Fenster bereit (unsichtbar, [F10] ein/aus)." << std::endl;
	std::cout << " - GemForge: In der Dorf-Schmiede an die WERKBANK stellen und [R] druecken." << std::endl;
	if (g_entwicklung) {
		std::cout << "   [STRG+4] Edelstein-Zutaten in setzbare Cubes umwandeln (Waffe anlegen!)" << std::endl;
		std::cout << "   [STRG+B] binden, [STRG+UMSCHALT+X] Extras loeschen, [STRG+I] Bench-Dump, [STRG+U] Inventar" << std::endl;
	}
}

static void StartServer() {
	std::cout << "========================================" << std::endl;
	std::cout << " AdventureMod -- SERVER-Modus (Server.exe, kyubu)" << std::endl;
	std::cout << " Build " << __DATE__ << " " << __TIME__ << " (Mod-Protokoll " << Cw::Netz::kProtokoll << ")" << std::endl;
	std::cout << "========================================" << std::endl;
	std::cout << "[Adresse] Tabelle: " << Cw::AdrTabelleBelegt() << " von " << Cw::AdrTabelleGroesse()
	          << " Cube.exe-Adressen haben ein Server-Gegenstueck." << std::endl;
	Cw::Takt::InstalliereServerTakt();          // Welt-Takt des Servers (cube::World::update, Weltsperre gehalten)
	// Bauwerks-Arten anmelden (Cw::Bau), dann die Vorrangliste laden -- vor der ersten Zonenerzeugung (Hook in BiomeMod::Install)
	BiomeMod::InstallBau();
	Skills::InstallBau();
	LabBridge::InstallBau();
	Cw::Bau::LadeVorrang();
	BiomeMod::Install();                        // Weltgenerierung (fehlt eine Adresse im Server, prueft Install das selbst)
	MobLab::InstallBodyHook();                  // Koerperbau je Rasse + friedliche Tiere
	Items::Reload();                            // eigene Gegenstaende (Beute in Dungeon-Truhen)
	Dungeons::Reload();                         // Dungeon-Baukasten
	Skills::Reload();                           // Runensteine je Welt
	Cw::Netz::SetzeModellPruefsumme(&ModelIds::Hash);
	Cw::Netz::Install();                        // Mod-Kanal zu den Mod-Clients
	NetSpawn::Install();                        // Mod-Wesen im Mehrspieler
	Temples::NetInstall();
	LabNet::Install();
	Ships::Install();
	ModelIds::Build();                          // feste Modellnummern (gleich wie bei den Clients)
	Cw::Takt::ImServerTakt(&Wildlife::ServerTick);    // Tierwelt-Ersatz am nativen Spawn
	Cw::Takt::ImServerTakt(&MobLab::FlightServerTick); // Flug-/Sprung-KI eigener Tiere
	Wildlife::ServerTick(nullptr, 0);           // sofort vorbereiten (vor den ersten Zonen)
	Dungeons::Tick(nullptr);                    // eigene Dungeon-Bewohner
	Cw::Takt::ImServerTakt(&City::ServerStoryTick);    // Hochelfenkoenig + Tempelhueter
	Skills::ServerInstall();                    // Beschworene der Spieler (Haustier-Patches im Server)
	std::cout << "[Server] Biome: " << (BiomeMod::GetStatus().hooksOk ? "bereit" : BiomeMod::GetStatus().hookReport) << std::endl;
	const std::string r = Cw::Hook::Report();
	std::cout << "[Hook] " << r.substr(0, r.find("\r\n")) << std::endl;
	if (Cw::Hook::ConflictCount() > 0) std::cout << r << std::endl;
	std::cout.flush();
}

struct AdventureModEinstieg {
	explicit AdventureModEinstieg(kyubu::Mod& m) {
		if (!Cw::StarteSeite(m)) return;          // nur die Seite des Prozesses startet
		g_entwicklung = m.config_bool("entwicklung", false);
		if (Cw::IstServer()) { StartServer(); return; }      // Server: sofort (vor der ersten Zonenerzeugung)
		// Client: wenn das Spiel steht (erstes Bild, Startmenue) -- wie frueher, als der Mod ~2 s nach dem Start einstieg
		m.on("lifecycle.game_ready", [](KyubuEvent&) {
			static bool gestartet = false;
			if (gestartet) return;
			gestartet = true;
			StartClient();
		});
	}
};
KYUBU_MOD("adventuremod", KY_SIDE_CLIENT | KY_SIDE_SERVER, AdventureModEinstieg)
