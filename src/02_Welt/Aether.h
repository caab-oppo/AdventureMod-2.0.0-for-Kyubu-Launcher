#pragma once
//
// Aether.h -- Himmelswelt als ECHTE ZWEITE WELT (2026-11-03, Etappe 3)
// ---------------------------------------------------------------
// Wie in Minecraft eine eigene Welt mit eigener Karte und eigenem Speicherstand: Das Spiel kann die Welt zur Laufzeit
// wechseln (GameController::changeWorld 0x46F620, Infinite-Cubes GameController.cpp:2079; der Zonen-Thread erkennt
// m_seed != World-Seed, entlaedt alles, ruft World::setup(seed, name) -> Save\world_<name>.db + map_<name>.db, und
// setzt den Spieler). Portal in der Normalwelt -> Welt "Aether-XXXXXX" (je Ursprungswelt eine, Seed abgeleitet);
// Rueckportal / Herunterfallen -> zurueck in die Ursprungswelt an den gemerkten Punkt.
// In jeder Welt, deren Name mit "Aether-" beginnt, baut der Mod JEDE Zone selbst (Saeulen direkt geschrieben, nichts
// Natives): schwebende Inselketten (Rauschfeld: grosse Inseln dicht beieinander, Hoehen zwischen min und max, die von
// Insel zu Insel weich ansteigen/abfallen, Huegel und Taeler), Skyroot-Baeume, Wolken, darunter das Meer auf Hoehe 0.
// Ankunftsinsel mit Rueckportal in der Mitte (8.388.736 / 8.388.736), Bronze-Dungeon 1100 Bloecke oestlich.
// Mobs: eigene Rassen 400.. (Strukturen\Mobs\Aether). Einstellungen: Strukturen\Aether\aether.cfg (LAB-Reiter "Aether").
//
#include "Cw.h"
#include "09_Lab/LabStructure.h"
#include <string>
#include <vector>
#include <cstdint>

namespace Aether {
	struct Realm { bool ok = false; int cx = 0, cy = 0, r = 0; };
	// Zonen-Thread (world = World*, aus dem Hook auf den Sonnenlicht-Aufruf)
	bool IsAetherWorld(const void* world);                             // Name beginnt mit "Aether-"
	void ZoneRealm(const void* world, void* zone, int zx, int zy);     // ganze Zone bauen (alles Native weg)
	// Portal (8 x 5 Grundflaeche, 8 hoch) mit unterer Ecke (x0, y0) und Sockel auf z0 stempeln und anmelden
	bool StampPortal(void* zone, int x0, int y0, int z0, uint32_t seed, bool realmSide);
	bool PortalParams(int* grid, int* pct);                            // fuer BiomeMod: false = Aether aus
	// Testwelt 0033: Titanen-Bau (Art 0..2, Mitte cx/cy, Boden top) als Voxel (Weltkoordinaten, Wert = R,G,B,Typ), Bronze-Dungeon
	void ShowcaseTitan(int type, int cx, int cy, int top, std::vector<int>& xs, std::vector<int>& ys, std::vector<int>& zs, std::vector<uint32_t>& vs);
	const char* ShowcaseTitanName(int type);
	void ShowcaseBronze(Lab::Structure& d, Lab::Structure& glow);
	bool InstallHooks();                                               // vor Patch::EnableAll(): Karte der Himmelswelt
	// Spielthread
	void Tick(cube::GameController* gc);
	std::string Status();

	// ---- Einstellungen (Strukturen\Aether\aether.cfg) -- jeder Thread --------------------------------------------
	struct Settings {
		int on = 1;                                   // 0 = keine Portale
		int portalGrid = 8, portalPct = 40;           // je Raster aus N x N Zonen hoechstens ein Portal, mit P % Chance
		int isleScale = 170;                          // Groesse der Inseln (Wellenlaenge des Rauschens, Bloecke)
		int isleDensity = 90;                         // Anteil der Zellen mit Insel (%)
		int isleTopMin = 160, isleTopMax = 420;       // Hoehe der Grasdecke (steigt/faellt weich von Insel zu Insel)
		int isleThick = 90;                           // groesste Dicke unter der Mitte einer Insel
		int hill = 40;                                // Huegel/Taeler auf den Inseln
		int treePct = 55;                             // Baeume (% der Felder 12 x 12)
		int plantPermille = 80;                       // Gras/Blumen (Promille der Grasflaeche)
		int cloudPct = 35, cloudZMin = 140, cloudZMax = 470;   // Wolken je Zone (%), Hoehe
		int arriveTop = 0, dungeonTop = 0;            // Hoehe der Ankunfts-/Dungeon-Insel, 0 = automatisch
		int floorZ = 120;                             // Wolkenboden: darunter alles fest (spart Speicher)
		int fallZ = 145;                              // darunter: zurueck in die Ursprungswelt
		int animalMax = 18, enemyMax = 4;             // gleichzeitig um den Spieler
		int sentryCount = 6, bossLvlPlus = 5;         // Bronze-Dungeon
		float bossSize = 0.0f;                        // 0 = Groesse aus der .mob
		int loot = 1;                                 // Sieg: lila Waffe der eigenen Klasse
		int titanPct = 7;                             // Anteil der Inseln mit Titanen-Bau (%)
		int titanMax = 3, titanLvlPlus = 8;           // Titanen je Insel (hoechstens), Level ueber dem Spieler
		int lootPlus = 4;                             // Truhen der Titanen: legendaer, Level = Spieler + lootPlus
		int titanType = -1;                           // Bauart: -1 zufaellig, 0 Peripteros, 1 Tholos, 2 Megaron
		int titanBuildPct = 100;                      // Groesse der Bauten (%)
		int titanColH = 0, titanDoorH = 0;            // Saeulen-/Tuerhoehe, 0 = aus der Groesse (50 / 42)
		int titanHpMul = 12;                          // Leben der Titanen x (auf die Zyklop-Werte), Bosse
		int titanDmgPct = 150;                        // Schaden der Titanen (%)
		int fastGen = 1;                              // 1 = Himmelszonen ohne native Erzeugung (viel schneller)
		std::string animals = "moa_blau,moa_weiss,moa_schwarz,aerbunny,fliegende_kuh,sheepuff,phyg,aerwhale";
		std::string enemies = "zephyr,wirbelwind,cockatrice,swet_blau,swet_gold";
		std::string sentries = "sentry,sentry,mimic,steinwaechter,valkyrie,feuerdiener";
		std::string boss = "slider";
	};
	Settings Get();
	void Set(const Settings& s);                       // sofort aktiv (neue Zonen / naechster Tick)
	bool SaveSettings(std::string& err);
	void ReloadSettings();
	std::string SettingsPath();

	// ---- Befehle aus dem LAB (laufen im naechsten Tick auf dem Spielthread) ---------------------------------------
	enum Cmd { CMD_NONE = 0, CMD_TO_REALM, CMD_TO_DUNGEON, CMD_TO_PORTAL, CMD_BACK, CMD_RESET_BRONZE, CMD_TEST_PORTAL, CMD_CLEAR_MOBS, CMD_TEST_MOB,
	           CMD_TO_TITAN, CMD_TITAN_BUILD, CMD_TITAN_SPAWN, CMD_TITAN_LOOT };   // arg bei CMD_TITAN_BUILD: Bauart -1..2
	void Request(int cmd, const std::string& arg = "");

	// ---- Anzeige (LAB) -------------------------------------------------------------------------------------------
	struct PortalInfo { int x, y, z; bool realm; int dist; };
	struct TitanInfo { int x, y, z, type, dist, titans; };
	struct Info {
		bool game = false, realmOk = false, inRealm = false, haveRet = false, bronzeDone = false, bossAlive = false, switching = false;
		std::string world, origin;                    // aktuelle Welt, Ursprungswelt (in der Himmelswelt)
		int realmX = 0, realmY = 0, distRealm = 0, dirDeg = 0;    // Ankunftsinsel (in der Himmelswelt)
		int px = 0, py = 0, pz = 0;
		int animals = 0, enemies = 0, sentries = 0, zones = 0, mobFiles = 0, foreign = 0;
		std::vector<PortalInfo> portals;              // nach Entfernung, hoechstens 12
		std::vector<TitanInfo> titans;                // Titanen-Inseln in der Naehe (Himmelswelt), hoechstens 6
		int titanChests = 0;                          // seit Start gefuellte Titanen-Truhen
		std::string last;                             // letzte Meldung
	};
	Info GetInfo();
}
