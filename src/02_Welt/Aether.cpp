#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Aether.cpp -- Himmelswelt als echte zweite Welt (2026-11-03, Etappe 3). Siehe Aether.h.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Cw.h"
#include "Cw/Material.h"
#include "Aether.h"
#include "09_Lab/LabBridge.h"
#include "04_Wesen/MobLab.h"
#include "05_Spiel/Effects.h"
#include "05_Spiel/Items.h"
#include "BiomeMod.h"
#include "08_Oberflaeche/Tracking.h"
#include "03_Bauwerke/City.h"
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <vector>
#include <unordered_map>
#include <sstream>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <climits>
#include <memory>

namespace Aether {
	static Cw::Sperre g_sperre;

	static uint32_t H(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
		return Cw::Bau::Formel::Aether(a, b, c, d);                              // Formel in Cw/BauFormel.h
	}
	static float U01(uint32_t h) { return (float)(h & 0xFFFFFF) / 16777215.0f; }
	static uint32_t Fnv(const std::string& s) { uint32_t h = 2166136261u; for (unsigned char c : s) { h ^= c; h *= 16777619u; } return h; }

	// Feste Orte in jeder Himmelswelt
	static const int kCX = 0x800000 + 128, kCY = 0x800000 + 128;       // Ankunftsinsel (Mitte einer Zone)
	static const int kDX = kCX + 1100, kDY = kCY;                       // Bronze-Dungeon
	static const int kArriveR = 46, kArriveBlend = 72, kDunR = 64, kDunBlend = 96;

	// ---- Einstellungen ---------------------------------------------------------------------------------------------
	static Settings g_set; static bool g_setLoaded = false;
	static volatile LONG g_mobReload = 1;
	std::string SettingsPath() { return Lab::StructuresDir() + "\\Aether\\aether.cfg"; }
	static int Cl(int v, int a, int b) { return std::max(a, std::min(b, v)); }
	static void Sanitize(Settings& s) {
		s.on = s.on ? 1 : 0; s.portalGrid = Cl(s.portalGrid, 1, 64); s.portalPct = Cl(s.portalPct, 0, 100);
		s.isleScale = Cl(s.isleScale, 40, 800); s.isleDensity = Cl(s.isleDensity, 5, 100);
		s.isleTopMin = Cl(s.isleTopMin, 60, 470); s.isleTopMax = Cl(s.isleTopMax, s.isleTopMin, 480);
		s.isleThick = Cl(s.isleThick, 6, 200); s.hill = Cl(s.hill, 0, 120); s.treePct = Cl(s.treePct, 0, 100); s.plantPermille = Cl(s.plantPermille, 0, 400);
		s.cloudPct = Cl(s.cloudPct, 0, 100); s.cloudZMin = Cl(s.cloudZMin, 20, 490); s.cloudZMax = Cl(s.cloudZMax, s.cloudZMin, 495);
		s.arriveTop = s.arriveTop <= 0 ? 0 : Cl(s.arriveTop, 60, 470); s.dungeonTop = s.dungeonTop <= 0 ? 0 : Cl(s.dungeonTop, 60, 460);
		s.floorZ = Cl(s.floorZ, 8, s.isleTopMin - 40); s.fallZ = Cl(s.fallZ, s.floorZ + 5, s.isleTopMin - 20);
		s.cloudZMin = std::max(s.cloudZMin, s.floorZ + 10); s.cloudZMax = std::max(s.cloudZMax, s.cloudZMin);
		s.animalMax = Cl(s.animalMax, 0, 40); s.enemyMax = Cl(s.enemyMax, 0, 40);
		s.sentryCount = Cl(s.sentryCount, 0, 16); s.bossLvlPlus = Cl(s.bossLvlPlus, -50, 500);
		s.bossSize = std::max(0.0f, std::min(8.0f, s.bossSize)); s.loot = s.loot ? 1 : 0;
		s.titanPct = Cl(s.titanPct, 0, 50); s.titanMax = Cl(s.titanMax, 0, 8); s.titanType = Cl(s.titanType, -1, 2); s.titanBuildPct = Cl(s.titanBuildPct, 60, 125); s.titanColH = s.titanColH <= 0 ? 0 : Cl(s.titanColH, 20, 90); s.titanHpMul = Cl(s.titanHpMul, 1, 200); s.titanDmgPct = Cl(s.titanDmgPct, 50, 1000); s.fastGen = s.fastGen ? 1 : 0; s.titanDoorH = s.titanDoorH <= 0 ? 0 : Cl(s.titanDoorH, 16, 80); s.titanLvlPlus = Cl(s.titanLvlPlus, -50, 500); s.lootPlus = Cl(s.lootPlus, 0, 100);
	}
	static std::string Trim(std::string v) {
		while (!v.empty() && (v.back() == '\r' || v.back() == ' ' || v.back() == '\t')) v.pop_back();
		size_t i = 0; while (i < v.size() && (v[i] == ' ' || v[i] == '\t')) i++;
		return v.substr(i);
	}
	static void LoadFile(Settings& s) {
		s = Settings();
		std::ifstream in(SettingsPath()); std::string l;
		while (std::getline(in, l)) {
			l = Trim(l); if (l.empty() || l[0] == '#') continue;
			size_t eq = l.find('='); if (eq == std::string::npos) continue;
			const std::string k = Trim(l.substr(0, eq)), v = Trim(l.substr(eq + 1)); const int n = atoi(v.c_str());
			if (k == "an") s.on = n; else if (k == "portal_raster") s.portalGrid = n; else if (k == "portal_anteil") s.portalPct = n;
			else if (k == "insel_groesse") s.isleScale = n; else if (k == "insel_dichte") s.isleDensity = n;
			else if (k == "insel_hoehe_min") s.isleTopMin = n; else if (k == "insel_hoehe_max") s.isleTopMax = n;
			else if (k == "insel_dicke") s.isleThick = n; else if (k == "huegel") s.hill = n; else if (k == "baeume") s.treePct = n; else if (k == "pflanzen") s.plantPermille = n;
			else if (k == "wolken") s.cloudPct = n; else if (k == "wolken_z_min") s.cloudZMin = n; else if (k == "wolken_z_max") s.cloudZMax = n;
			else if (k == "ankunft_hoehe") s.arriveTop = n; else if (k == "dungeon_hoehe") s.dungeonTop = n; else if (k == "fall_z") s.fallZ = n; else if (k == "wolkenboden") s.floorZ = n;
			else if (k == "tiere_max") s.animalMax = n; else if (k == "feinde_max") s.enemyMax = n;
			else if (k == "waechter_anzahl") s.sentryCount = n; else if (k == "boss_level_plus") s.bossLvlPlus = n;
			else if (k == "boss_groesse") s.bossSize = (float)atof(v.c_str()); else if (k == "beute") s.loot = n;
			else if (k == "titanen_anteil") s.titanPct = n; else if (k == "titanen_max") s.titanMax = n; else if (k == "titanen_level_plus") s.titanLvlPlus = n; else if (k == "titanen_beute_plus") s.lootPlus = n;
			else if (k == "titanen_bauart") s.titanType = n; else if (k == "titanen_bau_groesse") s.titanBuildPct = n; else if (k == "titanen_saeulen_hoehe") s.titanColH = n; else if (k == "titanen_tuer_hoehe") s.titanDoorH = n;
			else if (k == "titanen_leben_faktor") s.titanHpMul = n; else if (k == "titanen_schaden_prozent") s.titanDmgPct = n; else if (k == "schnelle_erzeugung") s.fastGen = n;
			else if (k == "tiere") s.animals = v; else if (k == "feinde") s.enemies = v; else if (k == "waechter") s.sentries = v; else if (k == "boss") s.boss = v;
		}
		Sanitize(s);
	}
	Settings Get() {
		{ Cw::Sperre::Halter l(g_sperre); if (g_setLoaded) return g_set; }
		Settings s; LoadFile(s);
		Cw::Sperre::Halter l(g_sperre); if (!g_setLoaded) { g_set = s; g_setLoaded = true; } return g_set;
	}
	void Set(const Settings& in) {
		Settings s = in; Sanitize(s);
		Cw::Sperre::Halter l(g_sperre); g_set = s; g_setLoaded = true;
		InterlockedExchange(&g_mobReload, 1);
	}
	void ReloadSettings() { Settings s; LoadFile(s); Set(s); }
	bool SaveSettings(std::string& err) {
		const Settings s = Get();
		CreateDirectoryA((Lab::StructuresDir() + "\\Aether").c_str(), NULL);
		std::ofstream o(SettingsPath(), std::ios::trunc);
		if (!o) { err = "kann " + SettingsPath() + " nicht schreiben"; return false; }
		o << "# Aether / Himmelswelt (Aether.cpp): eigene Welt 'Aether-XXXXXX' je Ursprungswelt. Im LAB-Reiter \"Aether\" aenderbar.\n"
		  << "# Insel-Werte gelten fuer Zonen, die NEU erzeugt werden (die Himmelswelt baut jede Zone beim Laden neu).\n"
		  << "an=" << s.on << "\n"
		  << "# Portale in der Normalwelt: je Raster aus N x N Zonen hoechstens eines, mit P Prozent Chance\n"
		  << "portal_raster=" << s.portalGrid << "\nportal_anteil=" << s.portalPct << "\n"
		  << "# Inseln: Groesse (Bloecke, Durchmesser ~ Zellgroesse), Anteil der Zellen mit Insel (%), Hoehe der Grasdecke\n"
		  << "# min/max (steigt/faellt weich von Insel zu Insel), groesste Dicke, Huegel; zwischen den Inseln 8..30 Bloecke Luft\n"
		  << "insel_groesse=" << s.isleScale << "\ninsel_dichte=" << s.isleDensity << "\n"
		  << "insel_hoehe_min=" << s.isleTopMin << "\ninsel_hoehe_max=" << s.isleTopMax << "\n"
		  << "insel_dicke=" << s.isleThick << "\nhuegel=" << s.hill << "\nbaeume=" << s.treePct << "\n"
		  << "# Gras und Blumen (native Pflanzen) in Promille der Grasflaeche\npflanzen=" << s.plantPermille << "\n"
		  << "wolken=" << s.cloudPct << "\nwolken_z_min=" << s.cloudZMin << "\nwolken_z_max=" << s.cloudZMax << "\n"
		  << "# Hoehe der Ankunfts- und der Dungeon-Insel, 0 = automatisch (passend zur Inselkette dort)\n"
		  << "ankunft_hoehe=" << s.arriveTop << "\ndungeon_hoehe=" << s.dungeonTop << "\n"
		  << "# Wolkenboden (darunter ist alles fest; je hoeher, desto weniger Speicher je Zone) und Rueckfall-Hoehe\n"
		  << "wolkenboden=" << s.floorZ << "\n"
		  << "# unter dieser Hoehe: zurueck in die Ursprungswelt\nfall_z=" << s.fallZ << "\n"
		  << "# Mobs (Dateien in Strukturen\\Mobs\\Aether ohne .mob, mit Komma getrennt; mehrfach = haeufiger)\n"
		  << "tiere_max=" << s.animalMax << "\ntiere=" << s.animals << "\n"
		  << "feinde_max=" << s.enemyMax << "\nfeinde=" << s.enemies << "\n"
		  << "# Bronze-Dungeon\nwaechter_anzahl=" << s.sentryCount << "\nwaechter=" << s.sentries << "\n"
		  << "boss=" << s.boss << "\nboss_level_plus=" << s.bossLvlPlus << "\n# 0 = Groesse aus der .mob\nboss_groesse=" << s.bossSize << "\n"
		  << "# Sieg ueber den Boss: lila Waffe der eigenen Klasse\nbeute=" << s.loot << "\n"
		  << "# Titanen-Inseln: Anteil der Inseln (%), Titanen je Insel, Level ueber dem Spieler, Truhen: legendaer mit Level Spieler + N\n"
		  << "titanen_anteil=" << s.titanPct << "\ntitanen_max=" << s.titanMax << "\ntitanen_level_plus=" << s.titanLvlPlus << "\ntitanen_beute_plus=" << s.lootPlus << "\n"
		  << "# Titanen-Bau: Bauart (-1 zufaellig, 0 Tempel, 1 Rundtempel, 2 Halle), Groesse (%), Saeulen-/Tuerhoehe (0 = aus der Groesse)\n"
		  << "titanen_bauart=" << s.titanType << "\ntitanen_bau_groesse=" << s.titanBuildPct << "\ntitanen_saeulen_hoehe=" << s.titanColH << "\ntitanen_tuer_hoehe=" << s.titanDoorH << "\n"
		  << "# Titanen als Bosse: Leben x Faktor (auf die Zyklop-Werte), Schaden in Prozent\n"
		  << "titanen_leben_faktor=" << s.titanHpMul << "\ntitanen_schaden_prozent=" << s.titanDmgPct << "\n"
		  << "# 1 = Himmelszonen ohne die (verworfene) native Erzeugung bauen -- Betreten und Nachladen viel schneller\n"
		  << "schnelle_erzeugung=" << s.fastGen << "\n";
		return (bool)o;
	}
	// 2026-11-10: Im Server keine Portale -- die Himmelswelt ist eine eigene Welt (changeWorld), ein Server hat genau eine.
	bool PortalParams(int* grid, int* pct) { const Settings s = Get(); *grid = s.portalGrid; *pct = s.portalPct; return s.on != 0 && !Cw::IstServer() && !(Cw::Netz::ClientLinked() && Cw::Schalter::Get("netz_aether_aus", true)); }   // 2026-11-16: Himmelswelt ist nur lokal, im Mehrspieler keine Portale
	static bool OnlineRaw(cube::GameController* gc) { if (Cw::Netz::ClientLinked()) return true; CW_TRY { return ((uint8_t*)gc)[0x8009B0] != 0; } CW_EXCEPT { return true; } }

	// ---- Welt erkennen ---------------------------------------------------------------------------------------------
	// World (GC+0x2E4): Name std::string bei +0x94 (Puffer/Zeiger, Laenge +0xA4, Kapazitaet +0xA8; gemessen an
	// GameController::disconnect 0x471B26: lea eax,[esi+0x378] = GC+0x2E4+0x94), Seed +0x800164 (World::setup 0x5A5324).
	static bool WorldNameRaw(const uint8_t* w, char* out, int cap) {
		out[0] = 0;
		CW_TRY {
			const uint32_t len = *(const uint32_t*)(w + 0xA4), c = *(const uint32_t*)(w + 0xA8);
			if (len > 255 || c < len) return false;
			const char* p = c >= 16 ? *(const char* const*)(w + 0x94) : (const char*)(w + 0x94);
			int n = (int)std::min<uint32_t>(len, (uint32_t)cap - 1); memcpy(out, p, n); out[n] = 0; return true;
		} CW_EXCEPT { return false; }
	}
	static bool IsAetherName(const char* n) { return strncmp(n, "Aether-", 7) == 0; }
	bool IsAetherWorld(const void* world) { char n[64]; return world && WorldNameRaw((const uint8_t*)world, n, 64) && IsAetherName(n); }
	static std::string AetherNameFor(int seed, const std::string& name) { char b[32]; snprintf(b, sizeof(b), "Aether-%06X", H((uint32_t)seed, Fnv(name), 0xAE7u, 1u) & 0xFFFFFFu); return b; }
	static int AetherSeedFor(int seed, const std::string& name) { return (int)(H((uint32_t)seed, Fnv(name), 0xAE7u, 2u) & 0x7FFFFFFFu); }

	// ---- Inselfeld (Rauschen, nahtlos ueber Zonengrenzen) ----------------------------------------------------------
	static float Lat(uint32_t s, int x, int y) { return U01(H(s, (uint32_t)x, (uint32_t)y, 0x51u)); }
	static float VNoise(uint32_t s, float x, float y) {
		const float fx = std::floor(x), fy = std::floor(y); const int ix = (int)fx, iy = (int)fy;
		float tx = x - fx, ty = y - fy; tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty);
		const float a = Lat(s, ix, iy), b = Lat(s, ix + 1, iy), c = Lat(s, ix, iy + 1), d = Lat(s, ix + 1, iy + 1);
		return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * ty;
	}
	static float Fbm(uint32_t s, float x, float y, int oct) {
		float sum = 0, amp = 0.5f, norm = 0, f = 1;
		for (int i = 0; i < oct; i++) { sum += VNoise(s + i * 7919u, x * f, y * f) * amp; norm += amp; amp *= 0.5f; f *= 2.03f; }
		return sum / norm;
	}
	static float Sm(float a, float b, float x) { float t = std::max(0.0f, std::min(1.0f, (x - a) / (b - a))); return t * t * (3 - 2 * t); }
	struct Col { bool land = false; int top = 0, bot = 0; float e = 0; int kind = 0; };   // kind 1 Ankunft, 2 Dungeon
	// Inselketten: Voronoi-Zellen (Zellgroesse = isleScale, Mittelpunkte zufaellig versetzt) -- jede Zelle ist eine Insel,
	// zwischen den Zellen bleibt ein Spalt von 8..30 Bloecken (Rauschen), die Raender sind verbogen (Domain-Warp).
	// Hoehe je Insel: sehr weites Rauschen ueber die Zellmitte (Ketten steigen/fallen weich von Insel zu Insel) +/- 15,
	// darauf Huegel/Taeler. Unterseite: umgedrehter Kegel, dick in der Mitte, duenn am Rand.
	static float ChainTop(uint32_t seed, float x, float y, const Settings& S) {
		return S.isleTopMin + (S.isleTopMax - S.isleTopMin) * Sm(0.32f, 0.68f, Fbm(seed ^ 0xA17A17u, x / 1500.0f, y / 1500.0f, 2));
	}
	static int ArriveTop(uint32_t seed, const Settings& S) { return S.arriveTop > 0 ? S.arriveTop : (int)ChainTop(seed, (float)kCX, (float)kCY, S) + 10; }
	static int DungeonTop(uint32_t seed, const Settings& S) { return S.dungeonTop > 0 ? S.dungeonTop : (int)ChainTop(seed, (float)kDX, (float)kDY, S) + 10; }
	// Titanen-Inseln (2026-11-03): manche Zellen tragen eine grosse Plattform (Radius kTitanR) mit einem griechischen Bau
	// in Titanengroesse (Titanen: Zyklop-Skelett 10,8 Bloecke hoch x Faktor 2,6..3,2 = 28..35 Bloecke).
	static const int kTitanR = 100, kTitanFlat = 88;
	struct TitanSite { bool ok = false; int cx = 0, cy = 0, top = 0, rot = 0, type = 0; uint32_t h = 0; };
	static bool TitanSiteOf(uint32_t seed, int gx, int gy, const Settings& S, TitanSite& t) {
		t = TitanSite();
		const float C = (float)S.isleScale;
		const uint32_t h = H(seed, (uint32_t)gx, (uint32_t)gy, 0xC311u);
		if ((int)((h >> 10) % 100u) >= S.isleDensity) return false;                 // leere Zelle
		if ((int)(H(h, 0x7174u, seed, 3u) % 100u) >= S.titanPct) return false;
		const int sx = (int)((gx + 0.15f + 0.7f * U01(h)) * C), sy = (int)((gy + 0.15f + 0.7f * U01(h >> 5)) * C);
		if (std::hypot((double)(sx - kCX), (double)(sy - kCY)) < 900 || std::hypot((double)(sx - kDX), (double)(sy - kDY)) < 500) return false;
		t.ok = true; t.cx = sx; t.cy = sy; t.h = H(h, 0x7E3u, seed, 9u);
		t.top = std::max(S.floorZ + 40, std::min(400, (int)ChainTop(seed, (gx + 0.5f) * C, (gy + 0.5f) * C, S) + (int)((h >> 17) % 17u) - 8 + 4));
		t.rot = (int)(t.h % 4u); const int ty = (int)((t.h >> 4) % 10u); t.type = S.titanType >= 0 ? S.titanType : ty < 6 ? 0 : ty < 8 ? 1 : 2;
		return true;
	}
	// Rausch-Raster je Zone (2026-11-03, Tempo): die weichen Rauschwerte (Verbiegung, Spaltbreite, Huegel, Dicke) werden
	// je Zone einmal auf einem 4-Block-Raster berechnet und dazwischen linear gemittelt -- rund 16-mal weniger Rauschen je
	// Saeule. Ankunfts-/Dungeon-Hoehe einmal je Zone. Ausserhalb der Zone (Baeume/Wolken am Rand) wird direkt gerechnet.
	struct ZCache {
		uint32_t seed = 0; int X0 = 0, Y0 = 0; int aTop = 0, dTop = 0;
		float wx[66][66], wy[66][66], gap[66][66], hill[66][66], thick[66][66];
		std::vector<TitanSite> titans;                                  // Titanen-Orte, die die Zone beruehren koennen
		mutable int cellX[24], cellY[24]; mutable float cellTop[24]; mutable int nCells = 0;   // ChainTop je Zelle
	};
	static thread_local const ZCache* t_zc = nullptr;
	static void FillZCache(ZCache& z, uint32_t seed, int zx, int zy, int aTop, int dTop) {
		z.seed = seed; z.X0 = zx * 256; z.Y0 = zy * 256; z.aTop = aTop; z.dTop = dTop;
		for (int j = 0; j < 66; j++) for (int i = 0; i < 66; i++) {
			const float x = (float)(z.X0 + i * 4), y = (float)(z.Y0 + j * 4);
			z.wx[j][i] = (Fbm(seed ^ 0x31u, x / 70.0f, y / 70.0f, 2) - 0.5f) * 44.0f;
			z.wy[j][i] = (Fbm(seed ^ 0x32u, x / 70.0f, y / 70.0f, 2) - 0.5f) * 44.0f;
			z.gap[j][i] = VNoise(seed ^ 0x9u, x / 90.0f, y / 90.0f);
			z.hill[j][i] = Fbm(seed ^ 0x4111u, x / 55.0f, y / 55.0f, 3);
			z.thick[j][i] = Fbm(seed ^ 0x777u, x / 30.0f, y / 30.0f, 2);
		}
	}
	static inline float ZLerp(const float (&g)[66][66], int lx, int ly) {
		const int i = lx >> 2, j = ly >> 2; const float fx = (lx & 3) * 0.25f, fy = (ly & 3) * 0.25f;
		const float a = g[j][i] + (g[j][i + 1] - g[j][i]) * fx, b = g[j + 1][i] + (g[j + 1][i + 1] - g[j + 1][i]) * fx;
		return a + (b - a) * fy;
	}
	static void IslandAt(uint32_t seed, int x, int y, const Settings& S, Col& c) {
		c = Col();
		const float C = (float)S.isleScale;
		const ZCache* zc = (t_zc && t_zc->seed == seed && x >= t_zc->X0 && y >= t_zc->Y0 && x < t_zc->X0 + 256 && y < t_zc->Y0 + 256) ? t_zc : nullptr;
		const int lx = zc ? x - zc->X0 : 0, ly = zc ? y - zc->Y0 : 0;
		const float wx = x + (zc ? ZLerp(zc->wx, lx, ly) : (Fbm(seed ^ 0x31u, x / 70.0f, y / 70.0f, 2) - 0.5f) * 44.0f);
		const float wy = y + (zc ? ZLerp(zc->wy, lx, ly) : (Fbm(seed ^ 0x32u, x / 70.0f, y / 70.0f, 2) - 0.5f) * 44.0f);
		const int gx = (int)std::floor(wx / C), gy = (int)std::floor(wy / C);
		float F1 = 1e9f, F2 = 1e9f; int bx = 0, by = 0; uint32_t bh = 0;
		for (int oy = -1; oy <= 1; oy++) for (int ox = -1; ox <= 1; ox++) {
			const int cx = gx + ox, cy = gy + oy;
			const uint32_t h = H(seed, (uint32_t)cx, (uint32_t)cy, 0xC311u);
			const float sx = (cx + 0.15f + 0.7f * U01(h)) * C, sy = (cy + 0.15f + 0.7f * U01(h >> 5)) * C;
			const float d = std::sqrt((wx - sx) * (wx - sx) + (wy - sy) * (wy - sy));
			if (d < F1) { F2 = F1; F1 = d; bx = cx; by = cy; bh = h; } else if (d < F2) F2 = d;
		}
		const bool empty = (int)((bh >> 10) % 100u) >= S.isleDensity;
		const float de = (F2 - F1) * 0.5f, g = 8.0f + 22.0f * (zc ? ZLerp(zc->gap, lx, ly) : VNoise(seed ^ 0x9u, x / 90.0f, y / 90.0f));
		bool land = !empty && de > g * 0.5f;
		float e = std::max(0.0f, std::min(1.0f, (de - g * 0.5f) / (C * 0.28f)));
		const float dA = (float)std::hypot((double)(x - kCX), (double)(y - kCY)), dD = (float)std::hypot((double)(x - kDX), (double)(y - kDY));
		if (dA < kArriveBlend) { land = true; e = std::max(e, 1.0f - dA / kArriveBlend); }
		if (dD < kDunBlend) { land = true; e = std::max(e, 1.0f - dD / kDunBlend); }
		TitanSite ts; float dT = 1e9f;
		if (zc) {
			for (const TitanSite& t : zc->titans) {
				const float d = (float)std::hypot((double)(x - t.cx), (double)(y - t.cy));
				if (d < kTitanR + 8 && d < kTitanR + 8 * VNoise(seed ^ 0x55u, x / 20.0f, y / 20.0f)) { ts = t; dT = d; break; }
			}
		} else if (S.titanPct > 0) for (int oy = -1; oy <= 1 && !ts.ok; oy++) for (int ox = -1; ox <= 1 && !ts.ok; ox++) {
			TitanSite t; if (!TitanSiteOf(seed, gx + ox, gy + oy, S, t)) continue;
			const float d = (float)std::hypot((double)(x - t.cx), (double)(y - t.cy));
			if (d < kTitanR + 8 && d < kTitanR + 8 * VNoise(seed ^ 0x55u, x / 20.0f, y / 20.0f)) { ts = t; dT = d; }
		}
		if (ts.ok) { land = true; e = std::max(e, Sm((float)kTitanR, (float)kTitanFlat - 20, dT)); }
		if (!land) return;
		float ct = 0;
		if (zc) {
			int k = 0; for (; k < zc->nCells; k++) if (zc->cellX[k] == bx && zc->cellY[k] == by) break;
			if (k < zc->nCells) ct = zc->cellTop[k];
			else { ct = ChainTop(seed, (bx + 0.5f) * C, (by + 0.5f) * C, S); if (zc->nCells < 24) { zc->cellX[zc->nCells] = bx; zc->cellY[zc->nCells] = by; zc->cellTop[zc->nCells] = ct; zc->nCells++; } }
		} else ct = ChainTop(seed, (bx + 0.5f) * C, (by + 0.5f) * C, S);
		float top = ct + (float)((int)((bh >> 17) % 17u) - 8);          // je Insel nur +-8: Nachbarn liegen naeher beieinander
		top += ((zc ? ZLerp(zc->hill, lx, ly) : Fbm(seed ^ 0x4111u, x / 55.0f, y / 55.0f, 3)) - 0.5f) * 1.2f * S.hill + std::sqrt(e) * S.hill * 0.5f;   // Huegel, Taeler
		top -= (1.0f - e) * (1.0f - e) * 6.0f;                                                                            // Raender fallen ab
		const float wA = dA < kArriveBlend ? Sm((float)kArriveBlend, (float)kArriveR, dA) : 0.0f;
		const float wD = dD < kDunBlend ? Sm((float)kDunBlend, (float)kDunR, dD) : 0.0f;
		if (wA > 0.0f) top = top * (1 - wA) + (zc ? zc->aTop : ArriveTop(seed, S)) * wA;
		if (wD > 0.0f) top = top * (1 - wD) + (zc ? zc->dTop : DungeonTop(seed, S)) * wD;
		if (dA < kArriveR) c.kind = 1; else if (dD < kDunR) c.kind = 2;
		if (ts.ok) { const float wT = Sm((float)kTitanR, (float)kTitanFlat, dT); top = top * (1 - wT) + ts.top * wT; if (dT < kTitanFlat) c.kind = 3; }
		const float th = 3.0f + std::pow(e, 0.8f) * S.isleThick * (0.75f + 0.5f * (zc ? ZLerp(zc->thick, lx, ly) : Fbm(seed ^ 0x777u, x / 30.0f, y / 30.0f, 2)));
		c.top = std::max(S.floorZ + 20, std::min(488, (int)std::lround(top)));
		c.bot = std::max(S.floorZ + 12, c.top - (int)th);
		c.e = e; c.land = true;
	}

	// ---- Zone bauen ------------------------------------------------------------------------------------------------
	// Zone-Layout (Infinite-Cubes alpha include/cube/Zone.h, 32 Bit, an den bekannten Feldern gemessen):
	//   +0x04 m_plants (std::list)  +0x0C m_objects  +0x18 m_spawns (City::ScrubRaw)  +0x24 m_airships  +0x30 m_items
	//   +0x3C m_buildings  +0x48 m_generationMarkers  +0x88 m_houses  +0xA0 m_baseSpawnCount  +0xA8 m_fields (0x4347A0)
	//   +0xAC m_cells (1024 Listen). Field (0x20): +0x10 m_baseZ, +0x14 m_groundZ, +0x18 m_blocks, +0x1C m_size.
	// Unter m_baseZ gilt eine Saeule als FEST (Field::getBlock), darueber bis z 0 Wasser, sonst Luft. Jede Saeule
	// beginnt deshalb bei z -8 (heller Meeresgrund) und reicht bis zur obersten Insel-/Baum-/Wolkenlage.
	// Speicher der Bloecke wie das Spiel: operator new (0x68D668) / delete[] (IAT 0x6FC450, msvcr110).
	// Eine Saeule ersetzen: blocks[0..n) ab z = -8 (je 4 Byte: R, G, B, Typ)
	static volatile LONG c_allocFail = 0;
	static bool PutColumnRaw(uint8_t* field, const uint32_t* blocks, int n, int baseZ, int groundZ) {
		if (Cw::Welt::SaeuleSetzen(field, blocks, n, baseZ, groundZ)) return true;
		InterlockedIncrement(&c_allocFail); return false;
	}

	struct Vox { int16_t z; uint32_t v; };
	using Cw::Welt::BlockFarbe;
	static uint32_t BkVar(int r, int g, int b, int t, uint32_t h, int a) {
		return BlockFarbe(r + (int)(h % (2 * a + 1)) - a, g + (int)((h >> 8) % (2 * a + 1)) - a, b + (int)((h >> 16) % (2 * a + 1)) - a, t);
	}
	// Typen (Block.h): 6 = Baustein (eigene Farbe; Typ 1 faerbt die Karte als Fels um), 3 = nasser Boden, 13 = Licht
	enum { T_SOLID = 1, T_WET = 3, T_GRASS = 4, T_GROUND = 5, T_BUILD = 6, T_TREE = 7, T_LEAVES = 8, T_LIGHT = 13 };

	// ---- Griechische Bauten in Titanengroesse (2. Fassung: viele Raeume, versteckte Truhen) ------------------------
	// Massstab: Titan 28..35 Bloecke hoch, 13 breit -> Haupthallen mit lichter Hoehe >= 48, Tueren 24 x 42, Saeulen 6 dick.
	// Verstecke sind SPIELERGROSS (Durchgaenge 3 breit / 5 hoch, Gaenge 3 breit / 7 hoch) -- dorthin folgen die Titanen nicht:
	//  * Krypta im Unterbau (12 hoch): Treppe 3 breit hinter dem Altar hinab, Ringgang mit Nischen, Truhen in den Nischen.
	//  * Seitenkammern in den dicken Cellawaenden, nur durch schmale Durchgaenge; dunkel.
	//  * Dachboden (Peripteros): Schacht in einer Seitenkammer nach oben (klettern), Truhe unter dem First.
	//  * Vorratskammern hinter der Halle (Megaron), Nischen hinter der Rundcella (Tholos).
	// Lokale Koordinaten: u quer, v laengs, Vorderseite bei -v; z ab der Inselplatte (t.top + 1). Gebaut wird in einem
	// Raster (fuellen UND aushoehlen), danach werden alle gefuellten Zellen ausgegeben.
	struct TitanChest { int x, y, z; };
	template <class F> static void TitanBuild(const TitanSite& t, F&& put, std::vector<TitanChest>* chests, const Settings& S) {
		const uint32_t h = t.h;
		const float sc = S.titanBuildPct / 100.0f;
		auto K = [&](int v) { return (int)std::lround(v * sc); };
		const int DOORH = S.titanDoorH > 0 ? S.titanDoorH : K(42), DOORW = K(12), COLR = std::max(2, K(3));
		const int GR = 104, GH = 112;                                  // Raster: u, v in [-GR, GR), z in [0, GH)
		std::vector<uint32_t> g((size_t)(2 * GR) * (2 * GR) * GH, 0u);
		auto I = [&](int u, int v, int z) -> int { if (u < -GR || u >= GR || v < -GR || v >= GR || z < 0 || z >= GH) return -1; return ((z * 2 * GR) + (v + GR)) * 2 * GR + (u + GR); };
		auto Set = [&](int u, int v, int z, uint32_t c) { const int i = I(u, v, z); if (i >= 0) g[(size_t)i] = c; };
		auto Clr = [&](int u, int v, int z) { const int i = I(u, v, z); if (i >= 0) g[(size_t)i] = 0; };
		auto marble = [&](int u, int v, int z) { const uint32_t hv = H(h, (uint32_t)(u + 512), (uint32_t)(v + 512), (uint32_t)z); return BkVar(((u + v + z) & 7) == 0 ? 214 : 232, ((u + v + z) & 7) == 0 ? 210 : 228, ((u + v + z) & 7) == 0 ? 198 : 218, T_BUILD, hv, 4); };
		auto dark = [&](int u, int v, int z) { const uint32_t hv = H(h, (uint32_t)(u + 512), (uint32_t)(v + 512), (uint32_t)z ^ 77u); return BkVar(150, 144, 132, T_BUILD, hv, 6); };
		const uint32_t GOLD = BlockFarbe(232, 186, 60, T_BUILD), ROOF = BlockFarbe(176, 86, 58, T_BUILD), ROOF2 = BlockFarbe(158, 74, 50, T_BUILD), FIRE = BlockFarbe(255, 170, 60, T_LIGHT), BRONZE = BlockFarbe(160, 112, 62, T_BUILD), TORCH = BlockFarbe(255, 196, 110, T_LIGHT);
		auto Box = [&](int u0, int u1, int v0, int v1, int z0, int z1, int kind) {   // halboffen [u0,u1) ...; kind 0 Marmor, 1 dunkel
			for (int z = z0; z < z1; z++) for (int v = v0; v < v1; v++) for (int u = u0; u < u1; u++) Set(u, v, z, kind ? dark(u, v, z) : marble(u, v, z));
		};
		auto Carve = [&](int u0, int u1, int v0, int v1, int z0, int z1) { for (int z = z0; z < z1; z++) for (int v = v0; v < v1; v++) for (int u = u0; u < u1; u++) Clr(u, v, z); };
		auto chest = [&](int u, int v, int z) {
			if (!chests) return;
			int x, y;
			switch (t.rot) { case 0: x = t.cx + u; y = t.cy + v; break; case 1: x = t.cx - v; y = t.cy + u; break;
			                 case 2: x = t.cx - u; y = t.cy - v; break; default: x = t.cx + v; y = t.cy - u; break; }
			chests->push_back({ x, y, t.top + 1 + z });
		};
		auto column = [&](int cu, int cv, int z0, int hgt, float rad) {
			for (int z = z0; z < z0 + hgt; z++) {
				const bool base = z < z0 + 2, cap = z >= z0 + hgt - 2;
				const float r = base || cap ? rad + 1.2f : rad;
				for (int dv = -6; dv <= 6; dv++) for (int du = -6; du <= 6; du++) {
					const float d = std::sqrt((float)(du * du + dv * dv));
					if (cap ? (std::abs(du) > (int)r || std::abs(dv) > (int)r) : d > r) continue;
					const bool flute = !base && !cap && d > rad - 1.0f && ((int)std::lround(std::atan2((float)dv, (float)du) * 3.82f) & 1);
					Set(cu + du, cv + dv, z, cap && z == z0 + hgt - 1 ? GOLD : flute ? BlockFarbe(206, 202, 190, T_BUILD) : marble(cu + du, cv + dv, z));
				}
			}
		};
		auto brazier = [&](int u, int v, int z) {
			for (int dz = 0; dz < 6; dz++) Set(u, v, z + dz, BRONZE);
			for (int dv = -2; dv <= 2; dv++) for (int du = -2; du <= 2; du++) Set(u + du, v + dv, z + 6, GOLD);
			for (int dv = -1; dv <= 1; dv++) for (int du = -1; du <= 1; du++) Set(u + du, v + dv, z + 7, FIRE);
			Set(u, v, z + 8, FIRE);
		};
		const int KP = 12, zf = KP;                                    // Unterbau 12 hoch (Krypta darin), Laufhoehe 12
		// Unterbau: Stufen rundum (je 2 hoch, 3 tief) und volle Platte
		auto podium = [&](int hw, int hl, bool round, int R) {
			const int n = KP / 2;
			for (int k = 0; k < n; k++) {
				const int out = 3 * (n - k);
				for (int v = -hl - out; v < hl + out; v++) for (int u = -hw - out; u < hw + out; u++) {
					if (round && u * u + v * v > (R + out) * (R + out)) continue;
					for (int z = 2 * k; z < 2 * k + 2; z++) Set(u, v, z, marble(u, v, z));
				}
			}
			for (int v = -hl; v < hl; v++) for (int u = -hw; u < hw; u++) {
				if (round && u * u + v * v > R * R) continue;
				Set(u, v, zf - 1, (Cw::Material::Fleck(u, v, zf, 0xAE01u, 0.25f) ? marble(u, v, zf - 1) : BlockFarbe(196, 190, 176, T_BUILD)));
			}
		};
		// Krypta: Ringgang (3 breit, 7 hoch) im Unterbau, Treppe hinab bei (su, sv) Richtung +v, Nischen mit Truhen
		auto crypt = [&](int hw, int hl, int su, int sv, int nChests) {
			const int in = 6, z0 = 1, z1 = 8;
			const int a0 = -hw + in, a1 = hw - in, b0 = -hl + in, b1 = hl - in;
			Carve(a0, a1, b0, b0 + 3, z0, z1); Carve(a0, a1, b1 - 3, b1, z0, z1);                 // Ring
			Carve(a0, a0 + 3, b0, b1, z0, z1); Carve(a1 - 3, a1, b0, b1, z0, z1);
			Carve(-1, 2, b0, b1, z0, z1);                                                          // Mittelgang
			for (int k = 0; k < zf - 1; k++) {                                                     // Treppe 3 breit
				const int tz = zf - 2 - k; const int vv = sv + k;
				Carve(su - 1, su + 2, vv, vv + 1, std::max(z0, tz + 1), std::min(GH, tz + 7));
			}
			Carve(su - 1, su + 2, sv + zf - 2, sv + zf + 1, z0, z1);
			static const int nic[6][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 }, { 2, 0 }, { 2, 1 } };
			for (int i = 0; i < 6; i++) {                                                          // Nischen 3x3 nach aussen
				const int side = nic[i][0], end = nic[i][1];
				int nu, nv, du, dv;
				if (side == 0) { nu = a0 - 3; nv = end ? b1 - 9 : b0 + 6; du = 3; dv = 3; }
				else if (side == 1) { nu = a1; nv = end ? b1 - 9 : b0 + 6; du = 3; dv = 3; }
				else { nu = end ? a1 - 12 : a0 + 9; nv = end ? b1 : b0 - 3; du = 3; dv = 3; }
				Carve(nu, nu + du, nv, nv + dv, z0, z0 + 5);
				Set(nu + 1, nv + 1, z0 + 4, TORCH);
				if (i < nChests) chest(nu + 1, nv + 1, z0);
			}
		};
		if (t.type == 0) {
			// ---------------- Peripteros mit Pronaos, Naos, Opisthodomos, Seitenkammern, Krypta, Dachboden
			const int W = K(72 + (int)(h % 3u) * 4), L = K(104 + (int)((h >> 3) % 3u) * 8), hw = W / 2, hl = L / 2, CH = S.titanColH > 0 ? S.titanColH : K(50);
			podium(hw, hl, false, 0);
			const int nu = std::max(2, (int)std::lround((W - 8) / (16.0 * sc))), nv = std::max(2, (int)std::lround((L - 8) / (16.0 * sc)));
			for (int i = 0; i <= nu; i++) { const int u = -hw + 4 + (W - 8) * i / nu; column(u, -hl + 4, zf, CH, (float)COLR); column(u, hl - 5, zf, CH, (float)COLR); }
			for (int i = 1; i < nv; i++) { const int v = -hl + 4 + (L - 9) * i / nv; column(-hw + 4, v, zf, CH, (float)COLR); column(hw - 5, v, zf, CH, (float)COLR); }
			const int ze = zf + CH;
			for (int z = ze; z < ze + 6; z++) for (int v = -hl; v < hl; v++) for (int u = -hw; u < hw; u++) {
				const bool rim = u < -hw + 8 || u >= hw - 8 || v < -hl + 8 || v >= hl - 8;
				if (!rim && z < ze + 5) continue;
				const bool edge = u == -hw || u == hw - 1 || v == -hl || v == hl - 1;
				Set(u, v, z, z == ze + 2 && edge ? GOLD : (z == ze + 3 || z == ze + 4) && edge && Cw::Material::Fleck(u, v, z, 0xAE02u, 0.3f) ? BlockFarbe(70, 90, 150, T_BUILD) : marble(u, v, z));
			}
			for (int u = -hw - 2; u < hw + 2; u++) {                   // Giebeldach, darunter hohl = Dachboden
				const int d = std::min(u + hw + 2, hw + 1 - u), hz = ze + 6 + d / 3;
				for (int v = -hl - 2; v < hl + 2; v++) { Set(u, v, hz, Cw::Material::Fleck(u, v, hz, 0xAE03u, 0.5f) ? ROOF : ROOF2); Set(u, v, hz - 1, ROOF2); }
				for (int z = ze + 6; z < hz; z++) { Set(u, -hl, z, marble(u, -hl, z)); Set(u, hl - 1, z, marble(u, hl - 1, z)); }
				if (d == hw + 1 || d == hw) { Set(u, -hl - 1, hz + 1, GOLD); Set(u, hl, hz + 1, GOLD); }
			}
			// Cella: Aussenwaende 9 dick (Seitenkammern darin), Querwaende 4 dick
			const int cu0 = -hw + 12, cu1 = hw - 12, cv0 = -hl + 16, cv1 = hl - 12, WT = 9;
			const int vP = cv0 + 16, vO = cv1 - 18;                    // Pronaos | Naos | Opisthodomos
			for (int z = zf; z < ze; z++) for (int v = cv0; v < cv1; v++) for (int u = cu0; u < cu1; u++) {
				const bool outer = u < cu0 + WT || u >= cu1 - WT || v < cv0 + 4 || v >= cv1 - 4;
				const bool cross = (v >= vP && v < vP + 4) || (v >= vO && v < vO + 4);
				if (outer || cross) Set(u, v, z, z == zf + DOORH ? GOLD : marble(u, v, z));
			}
			Carve(-DOORW, DOORW, cv0, cv0 + 4, zf, zf + DOORH);         // Haupttuer vorne
			Carve(-DOORW, DOORW, vP, vP + 4, zf, zf + DOORH);           // Pronaos -> Naos
			Carve(-DOORW, DOORW, cv1 - 4, cv1, zf, zf + DOORH);         // Opisthodomos nach hinten offen
			// Seitenkammern in den Langwaenden: je Seite drei Kammern 5 x 10 x 7, schmale Durchgaenge zur Naos
			for (int s = -1; s <= 1; s += 2) {
				const int wu0 = s < 0 ? cu0 + 2 : cu1 - WT + 2, wu1 = wu0 + 5;
				for (int k = 0; k < 3; k++) {
					const int kv0 = vP + 8 + k * ((vO - vP - 12) / 3), kv1 = kv0 + 10;
					Carve(wu0, wu1, kv0, kv1, zf, zf + 7);
					const int du0 = s < 0 ? wu1 : cu1 - WT, du1 = s < 0 ? cu0 + WT : wu0;
					Carve(du0, du1, kv0 + 4, kv0 + 7, zf, zf + 5);      // Durchgang 3 breit, 5 hoch
					Set(s < 0 ? wu0 : wu1 - 1, kv0 + 1, zf + 5, TORCH);
				}
			}
			chest(cu0 + 4, vP + 8 + ((vO - vP - 12) / 3) * 2 + 7, zf);  // links hinten in der Kammer
			// Schacht in der rechten vorderen Kammer bis ueber die Decke (klettern), Truhe unter dem First
			{
				const int su0 = cu1 - WT + 3, sv0 = vP + 9;
				Carve(su0, su0 + 3, sv0, sv0 + 3, zf, ze + 6);
				chest(0, 0, ze + 6);
				Set(0, 4, ze + 7, TORCH);
			}
			// Naos: Altar, Feuerschalen; Treppe zur Krypta hinter dem Altar
			for (int z = zf; z < zf + 5; z++) for (int v = vO - 14; v < vO - 8; v++) for (int u = -8; u < 8; u++) Set(u, v, z, z == zf + 4 ? GOLD : marble(u, v, z));
			brazier(cu0 + WT + 5, vP + 8, zf); brazier(cu1 - WT - 6, vP + 8, zf); brazier(cu0 + WT + 5, vO - 6, zf); brazier(cu1 - WT - 6, vO - 6, zf);
			crypt(hw, hl, 0, vO - 7, 3);
			// Opisthodomos: Statue (Sockel + gold), Feuerschalen
			for (int z = zf; z < zf + 4; z++) for (int v = vO + 8; v < vO + 12; v++) for (int u = -3; u < 3; u++) Set(u, v, z, z == zf + 3 ? GOLD : dark(u, v, z));
			brazier(-hw - 14, -hl - 14, 0); brazier(hw + 13, -hl - 14, 0);
		} else if (t.type == 1) {
			// ---------------- Tholos: Rundtempel, Cella mit Nischen hinter der Wand, Krypta im runden Unterbau
			const int R = K(38 + (int)(h % 3u) * 3), CH = S.titanColH > 0 ? S.titanColH - 4 : K(46);
			podium(R, R, true, R);
			const int nc = 18;
			for (int i = 0; i < nc; i++) { const float a = i * 6.2831853f / nc; column((int)std::lround(std::cos(a) * (R - 4)), (int)std::lround(std::sin(a) * (R - 4)), zf, CH, (float)COLR); }
			const int ze = zf + CH;
			for (int z = ze; z < ze + 5; z++) for (int v = -R - 1; v <= R + 1; v++) for (int u = -R - 1; u <= R + 1; u++) {
				const int d2 = u * u + v * v; if (d2 > (R + 1) * (R + 1) || d2 < (R - 9) * (R - 9)) continue;
				Set(u, v, z, z == ze + 2 && d2 > R * R ? GOLD : marble(u, v, z));
			}
			for (int v = -R - 1; v <= R + 1; v++) for (int u = -R - 1; u <= R + 1; u++) {
				const float d = std::sqrt((float)(u * u + v * v)); if (d > R + 1) continue;
				const int hz = ze + 5 + (int)std::lround(std::sqrt(std::max(0.0f, (float)((R + 1) * (R + 1)) - d * d)) * 0.6f);
				Set(u, v, hz, d < 3 ? GOLD : BRONZE); Set(u, v, hz - 1, BRONZE);
			}
			const int CR = R - K(12), CW = 7;                          // Cella-Wand 7 dick mit Nischen darin
			for (int z = zf; z < ze; z++) for (int v = -CR; v <= CR; v++) for (int u = -CR; u <= CR; u++) {
				const int d2 = u * u + v * v; if (d2 > CR * CR || d2 < (CR - CW) * (CR - CW)) continue;
				Set(u, v, z, marble(u, v, z));
			}
			Carve(-DOORW, DOORW, -CR - 1, -CR + CW + 1, zf, zf + DOORH);
			for (int i = 0; i < 4; i++) {                              // vier Nischen in der Wand, je ein schmaler Zugang
				const float a = 0.785f + i * 1.5708f; const int nu = (int)std::lround(std::cos(a) * (CR - 3.5f)), nv = (int)std::lround(std::sin(a) * (CR - 3.5f));
				Carve(nu - 2, nu + 3, nv - 2, nv + 3, zf, zf + 6);
				const int iu = (int)std::lround(std::cos(a) * (CR - CW - 1)), iv = (int)std::lround(std::sin(a) * (CR - CW - 1));
				for (int k = 0; k <= 6; k++) { const int pu = iu + (nu - iu) * k / 6, pv = iv + (nv - iv) * k / 6; Carve(pu - 1, pu + 2, pv - 1, pv + 2, zf, zf + 5); }
				Set(nu, nv, zf + 5, TORCH);
				if (i == 2) chest(nu, nv, zf);
			}
			brazier(-CR + CW + 5, 4, zf); brazier(CR - CW - 6, 4, zf);
			crypt(R / 2 + 4, R / 2 + 4, 0, -4, 2);
		} else {
			// ---------------- Megaron: Vorhalle, Halle mit Thron, drei Vorratskammern dahinter, Krypta
			const int W = K(64 + (int)(h % 3u) * 4), L = K(96 + (int)((h >> 3) % 3u) * 6), hw = W / 2, hl = L / 2, WH = S.titanColH > 0 ? S.titanColH + 4 : K(54);
			podium(hw, hl, false, 0);
			const int vF = -hl + K(18), vB = hl - 20;                  // Frontwand | Rueckwand der Halle
			for (int z = zf; z < zf + WH; z++) for (int v = -hl; v < hl; v++) for (int u = -hw; u < hw; u++) {
				const bool side = u < -hw + 4 || u >= hw - 4, back = v >= hl - 4, front = v >= vF && v < vF + 4, rear = v >= vB && v < vB + 4;
				const bool split = v >= vB + 4 && (std::abs(u - (-hw / 3)) < 2 || std::abs(u - hw / 3) < 2);
				if (side || back || front || rear || split) Set(u, v, z, ((z == zf + DOORH && front) ? GOLD : marble(u, v, z)));
			}
			Carve(-DOORW, DOORW, vF, vF + 4, zf, zf + DOORH);
			const float cr = (float)COLR;
			column(-K(12), -hl + K(6), zf, WH, cr); column(K(11), -hl + K(6), zf, WH, cr);
			column(-K(14), 0, zf, WH, cr); column(K(13), 0, zf, WH, cr); column(-K(14), vB - 14, zf, WH, cr); column(K(13), vB - 14, zf, WH, cr);
			for (int z = zf + WH; z < zf + WH + 4; z++) for (int v = -hl - 2; v < hl + 2; v++) for (int u = -hw - 2; u < hw + 2; u++) {
				const bool rim = u < -hw || u >= hw || v < -hl || v >= hl;
				Set(u, v, z, rim && z == zf + WH + 1 ? GOLD : rim ? marble(u, v, z) : (z == zf + WH + 3 ? ROOF : marble(u, v, z)));
			}
			for (int k = -1; k <= 1; k++) {                            // drei Vorratskammern, je ein schmaler Durchgang
				const int mu = k * (hw * 2 / 3);
				Carve(mu - 1, mu + 2, vB, vB + 4, zf, zf + 5);
				Set(mu, hl - 6, zf + 6, TORCH);
				if (k != 0) chest(mu + (k < 0 ? -4 : 4), hl - 8, zf);
			}
			for (int z = zf; z < zf + 6; z++) for (int v = vB - 10; v < vB - 2; v++) for (int u = -6; u < 6; u++) Set(u, v, z, z >= zf + 4 ? GOLD : marble(u, v, z));   // Thron
			brazier(-hw + 10, vF + 12, zf); brazier(hw - 11, vF + 12, zf); brazier(-hw + 10, vB - 8, zf); brazier(hw - 11, vB - 8, zf);
			crypt(hw, hl, -hw / 2, vF + 8, 2);
		}
		// gefallene Saeulentrommeln auf der Platte
		for (int i = 0; i < 3; i++) {
			const uint32_t hi = H(h, (uint32_t)i, 0xD70u, 0);
			const float a = U01(hi) * 6.2831853f, r = std::min(84.0f, 74.0f * sc + U01(hi >> 7) * 8.0f);
			const int cu = (int)(std::cos(a) * r), cv = (int)(std::sin(a) * r), len = 10 + (int)(hi % 8u);
			const bool alongU = (hi >> 20) & 1;
			for (int k = 0; k < len; k++) for (int dz = 0; dz < 6; dz++) for (int dw = -3; dw <= 3; dw++) {
				if ((dz - 2.5f) * (dz - 2.5f) + dw * dw > 9.5f) continue;
				if (alongU) Set(cu + k, cv + dw, dz, marble(cu + k, cv + dw, dz)); else Set(cu + dw, cv + k, dz, marble(cu + dw, cv + k, dz));
			}
		}
		// ausgeben
		for (size_t i = 0; i < g.size(); i++) {
			const uint32_t c = g[i]; if (!c) continue;
			const int u = (int)(i % (2 * GR)) - GR, v = (int)((i / (2 * GR)) % (2 * GR)) - GR, z = (int)(i / ((size_t)(2 * GR) * (2 * GR)));
			int x, y;
			switch (t.rot) { case 0: x = t.cx + u; y = t.cy + v; break; case 1: x = t.cx - v; y = t.cy + u; break;
			                 case 2: x = t.cx - u; y = t.cy - v; break; default: x = t.cx + v; y = t.cy - u; break; }
			put(x, y, t.top + 1 + z, c);
		}
	}
	// Bau-Voxel je Titanen-Ort zwischenspeichern: die Nachbarzonen eines Ortes werden meist nacheinander erzeugt
	struct TitanVox { uint64_t key = ~0ull; std::vector<int> x, y, z; std::vector<uint32_t> v; std::vector<TitanChest> chests; };
	static const TitanVox& TitanVoxels(const TitanSite& t, const Settings& S) {
		static thread_local TitanVox cache[3]; static thread_local int next = 0;
		const uint64_t key = ((uint64_t)(uint32_t)t.cx << 32 | (uint32_t)t.cy) ^ ((uint64_t)t.type << 61) ^ ((uint64_t)S.titanBuildPct << 40) ^ ((uint64_t)S.titanColH << 50) ^ ((uint64_t)S.titanDoorH << 20) ^ t.h;
		for (TitanVox& c : cache) if (c.key == key) return c;
		TitanVox& c = cache[next]; next = (next + 1) % 3;
		c.key = key; c.x.clear(); c.y.clear(); c.z.clear(); c.v.clear(); c.chests.clear();
		TitanBuild(t, [&](int x, int y, int z, uint32_t v) { c.x.push_back(x); c.y.push_back(y); c.z.push_back(z); c.v.push_back(v); }, &c.chests, S);
		return c;
	}
	// Titanen-Orte, deren Plattform das Rechteck (x0..x1, y0..y1) beruehrt
	static void TitanSitesNear(uint32_t seed, const Settings& S, int x0, int y0, int x1, int y1, std::vector<TitanSite>& out) {
		if (S.titanPct <= 0) return;
		const float C = (float)S.isleScale;
		const int gx0 = (int)std::floor((x0 - 140) / C), gx1 = (int)std::floor((x1 + 140) / C), gy0 = (int)std::floor((y0 - 140) / C), gy1 = (int)std::floor((y1 + 140) / C);
		for (int gy = gy0; gy <= gy1; gy++) for (int gx = gx0; gx <= gx1; gx++) {
			TitanSite t; if (!TitanSiteOf(seed, gx, gy, S, t)) continue;
			if (t.cx + 140 < x0 || t.cx - 140 > x1 || t.cy + 140 < y0 || t.cy - 140 > y1) continue;
			out.push_back(t);
		}
	}

	static volatile LONG c_zones = 0;
	// Baeume (Skyroot, selten golden) und Wolken als zusaetzliche Voxel je Saeule (nur Saeulen dieser Zone)
	static void AddFeatures(uint32_t seed, int zx, int zy, const Settings& S, std::unordered_map<int, std::vector<Vox>>& ex, std::vector<TitanChest>* chests) {
		const int X0 = zx * 256, Y0 = zy * 256;
		auto add = [&](int x, int y, int z, uint32_t v) {
			if (x < X0 || y < Y0 || x >= X0 + 256 || y >= Y0 + 256 || z < 0 || z > 498) return;
			ex[(x - X0) + (y - Y0) * 256].push_back(Vox{ (int16_t)z, v });
		};
		// Titanen-Bauten (zuerst: Baeume/Wolken weichen aus, weil nur Luft ueberschrieben wird)
		{
			std::vector<TitanSite> ts; TitanSitesNear(seed, S, X0, Y0, X0 + 255, Y0 + 255, ts);
			for (const TitanSite& t : ts) {
				const TitanVox& tv = TitanVoxels(t, S);
				for (size_t i = 0; i < tv.v.size(); i++) add(tv.x[i], tv.y[i], tv.z[i], tv.v[i]);
				if (chests) for (const TitanChest& c : tv.chests) if (c.x >= X0 && c.y >= Y0 && c.x < X0 + 256 && c.y < Y0 + 256) chests->push_back(c);
			}
		}
		// Baeume (2026-11-09, mehr Leben): Raster 12 x 12, vier Arten -- Skyroot (rund), Himmelstanne (spitz, hoch),
		// Goldeiche (breit, golden), Busch (klein, oft). Anteil S.treePct je Feld.
		const int G = 12;
		for (int gy = (Y0 - 10) / G; gy <= (Y0 + 266) / G; gy++) for (int gx = (X0 - 10) / G; gx <= (X0 + 266) / G; gx++) {
			const uint32_t h = H(seed, (uint32_t)gx, (uint32_t)gy, 0x7EEu);
			if ((int)(h % 100u) >= S.treePct) continue;
			const int tx = gx * G + 2 + (int)((h >> 8) % (uint32_t)(G - 4)), ty = gy * G + 2 + (int)((h >> 16) % (uint32_t)(G - 4));
			Col c; IslandAt(seed, tx, ty, S, c);
			if (!c.land || c.kind != 0 || c.e < 0.2f) continue;
			int sort = (int)((h >> 24) % 10u);                         // 0..3 Skyroot, 4..5 Tanne, 6 Goldeiche (selten), 7..9 Busch
			if (sort == 6 && (h >> 4) % 4u) sort = 2;
			auto leaf = [&](int dx, int dy, int dz, int r, int g, int b) { const uint32_t hv = H(h, (uint32_t)(dx + 9), (uint32_t)(dy + 9), (uint32_t)(dz + 9)); return BkVar(r, g, b, T_LEAVES, hv, 10); };
			if (sort <= 3 || sort == 6) {
				const bool golden = sort == 6;
				const int th = (golden ? 6 : 5) + (int)((h >> 4) % 4u), R = (golden ? 5 : 3) + (int)((h >> 6) % 2u);
				for (int z = c.top + 1; z <= c.top + th; z++) add(tx, ty, z, BkVar(golden ? 190 : 214, golden ? 160 : 204, golden ? 110 : 176, T_TREE, H(h, z, 1, 2), 6));
				const int lz = c.top + th + 1;
				for (int dz = -R; dz <= R; dz++) for (int dy = -R; dy <= R; dy++) for (int dx = -R; dx <= R; dx++) {
					if (dx * dx + dy * dy + dz * dz * 2 > R * R + 1) continue;
					if (dx == 0 && dy == 0 && dz < 0) continue;
					add(tx + dx, ty + dy, lz + dz, golden ? leaf(dx, dy, dz, 244, 212, 96) : leaf(dx, dy, dz, 96, 196, 112));
				}
			} else if (sort <= 5) {
				const int th = 10 + (int)((h >> 4) % 6u);              // Himmelstanne: Stamm + Kegel aus Ringen
				for (int z = c.top + 1; z <= c.top + th; z++) add(tx, ty, z, BkVar(150, 120, 90, T_TREE, H(h, z, 3, 2), 6));
				for (int k = 0; k < th - 2; k++) {
					const int z = c.top + 4 + k, r = std::max(0, (th - 2 - k) / 3 + ((k & 1) ? 0 : 1));
					for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) if (dx * dx + dy * dy <= r * r + 1 && (dx || dy || k > th - 5)) add(tx + dx, ty + dy, z, leaf(dx, dy, k, 70, 160, 130));
				}
				add(tx, ty, c.top + th + 1, leaf(0, 0, 99, 120, 220, 170));
			} else {
				const int R = 1 + (int)((h >> 6) % 2u);                // Busch, manchmal mit Bluetenpunkten
				for (int dz = 0; dz <= R; dz++) for (int dy = -R - 1; dy <= R + 1; dy++) for (int dx = -R - 1; dx <= R + 1; dx++) {
					if (dx * dx + dy * dy + dz * dz * 3 > (R + 1) * (R + 1)) continue;
					const bool blossom = ((h >> 12) & 1) && H(h, (uint32_t)(dx + 9), (uint32_t)(dy + 9), (uint32_t)dz) % 7u == 0;
					add(tx + dx, ty + dy, c.top + 1 + dz, blossom ? leaf(dx, dy, dz, 250, 160, 210) : leaf(dx, dy, dz, 110, 190, 90));
				}
			}
		}
		// Bruecken zwischen benachbarten Inseln (2026-11-09): je Zellpaar (rechts, unten, diagonal) eine Holzbruecke 3 breit
		// mit Goldgelaender ueber den Spalt, von Inselrand zu Inselrand, Hoehe gleitet linear (Stufen bis 1:1).
		{
			const float C = (float)S.isleScale;
			const int cx0 = (int)std::floor((X0 - 200) / C), cx1 = (int)std::floor((X0 + 456) / C), cy0 = (int)std::floor((Y0 - 200) / C), cy1 = (int)std::floor((Y0 + 456) / C);
			static const int nb[3][2] = { { 1, 0 }, { 0, 1 }, { 1, 1 } };
			for (int cy = cy0; cy <= cy1; cy++) for (int cx = cx0; cx <= cx1; cx++) for (int k = 0; k < 3; k++) {
				const int dx2 = cx + nb[k][0], dy2 = cy + nb[k][1];
				const uint32_t ha = H(seed, (uint32_t)cx, (uint32_t)cy, 0xC311u), hb = H(seed, (uint32_t)dx2, (uint32_t)dy2, 0xC311u);
				if ((int)((ha >> 10) % 100u) >= S.isleDensity || (int)((hb >> 10) % 100u) >= S.isleDensity) continue;
				if (k == 2 && (H(ha, hb, 0xB71u, seed) % 100u) >= 35u) continue;       // Diagonalen seltener
				const float ax = (cx + 0.15f + 0.7f * U01(ha)) * C, ay = (cy + 0.15f + 0.7f * U01(ha >> 5)) * C;
				const float bx = (dx2 + 0.15f + 0.7f * U01(hb)) * C, by = (dy2 + 0.15f + 0.7f * U01(hb >> 5)) * C;
				const float L = std::hypot(bx - ax, by - ay); if (L < 20 || L > C * 2.4f) continue;
				// Bruecke nur, wenn ihr Rechteck die Zone beruehrt
				if (std::max(ax, bx) + 8 < X0 || std::min(ax, bx) - 8 > X0 + 256 || std::max(ay, by) + 8 < Y0 || std::min(ay, by) - 8 > Y0 + 256) continue;
				const float ux = (bx - ax) / L, uy = (by - ay) / L;
				// Rand von A (letztes Land auf dem Weg nach B) und von B (erstes Land danach)
				int sA = -1, sB = -1, topA = 0, topB = 0; Col c;
				for (int st = 0; st < (int)L; st++) {                       // letztes Land von A vor dem ersten Spalt
					IslandAt(seed, (int)(ax + ux * st), (int)(ay + uy * st), S, c);
					if (c.land) { sA = st; topA = c.top; } else if (sA >= 0) break;
				}
				for (int st = sA + 1; st < (int)L && sA >= 0; st++) { IslandAt(seed, (int)(ax + ux * st), (int)(ay + uy * st), S, c); if (c.land) { sB = st; topB = c.top; break; } }
				if (sA < 0 || sB < 0) continue;
				const int gap = sB - sA; if (gap < 3 || gap > 90) continue;
				if (std::abs(topB - topA) > gap * 3 / 2 + 10) continue;   // zu steil: dort keine Bruecke
				const int s0 = std::max(0, sA - 3), s1 = std::min((int)L, sB + 3);
				for (int st = s0; st <= s1; st++) {
					const float t = gap > 0 ? std::max(0.0f, std::min(1.0f, (float)(st - sA) / gap)) : 0.0f;
					const int z = (int)std::lround(topA + (topB - topA) * t);
					const float px = ax + ux * st, py = ay + uy * st;
					for (int w = -2; w <= 2; w++) {
						const int qx = (int)std::lround(px - uy * w), qy = (int)std::lround(py + ux * w);
						if (std::abs(w) <= 1) add(qx, qy, z, BkVar(160, 112, 68, T_BUILD, H(ha, (uint32_t)st, (uint32_t)(w + 3), 5u), 5));
						else { add(qx, qy, z, BkVar(140, 96, 56, T_BUILD, H(hb, (uint32_t)st, (uint32_t)(w + 3), 6u), 4)); if (st % 3 == 0) add(qx, qy, z + 1, BlockFarbe(232, 186, 60, T_BUILD)); if (st % 9 == 0) add(qx, qy, z + 2, BlockFarbe(255, 214, 140, T_LIGHT)); }
					}
				}
			}
		}
		// Wolken: je Zone (auch Nachbarn, damit Wolken ueber Zonengrenzen ganz bleiben) mit S.cloudPct % eine bis zwei
		for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) {
			const uint32_t hz = H(seed, (uint32_t)(zx + a), (uint32_t)(zy + b), 0xC10Du);
			if ((int)(hz % 100u) >= S.cloudPct) continue;
			const int nc = 1 + (int)((hz >> 7) % 2u);
			for (int i = 0; i < nc; i++) {
				const uint32_t hc = H(hz, (uint32_t)i, 0xC1u, seed);
				const int rx = 14 + (int)(hc % 30u), ry = 10 + (int)((hc >> 6) % 20u);
				const int cx = (zx + a) * 256 + (int)((hc >> 3) % 256u), cy = (zy + b) * 256 + (int)((hc >> 11) % 256u);
				const int cz = S.cloudZMin + (int)((hc >> 19) % (uint32_t)(S.cloudZMax - S.cloudZMin + 1));
				const bool blue = (hc >> 12) % 4u == 0;
				for (int y = cy - ry; y <= cy + ry; y++) for (int x = cx - rx; x <= cx + rx; x++) {
					if (x < X0 || y < Y0 || x >= X0 + 256 || y >= Y0 + 256) continue;
					const float fx = (x - cx) / (float)rx, fy = (y - cy) / (float)ry, d = fx * fx + fy * fy;
					if (d > 1.0f + 0.15f * std::sin(x * 0.4f + (hc & 15)) * std::cos(y * 0.5f)) continue;
					Col c; IslandAt(seed, x, y, S, c);
					for (int z = 0; z < 3; z++) {
						if (z != 1 && d >= 0.6f) continue;
						const int zz = cz + z;
						if (c.land && zz >= c.bot - 6 && zz <= c.top + 16) continue;            // nicht in Inseln
						add(x, y, zz, blue ? BkVar(168, 200, 252, T_SOLID, H(hc, x, y, z), 3) : BkVar(244, 247, 252, T_SOLID, H(hc, x, y, z), 3));
					}
				}
			}
		}
	}
	// Wolkenboden statt Meer (2026-11-03, 2. Fassung): jede Saeule beginnt erst bei S.floorZ (Block 0 = Wolkendecke, darunter
	// gilt alles als fest, Field::getBlock). Spart gegenueber dem Meeresgrund bei z -8 rund drei Viertel Speicher und
	// Vermaschungs-Arbeit je Zone (gemessen: 23 MB -> 6 MB je Zone bei 55 % Inselflaeche) -- sonst kam das Nachladen beim
	// Laufen nicht hinterher.
	struct PlantSpot { int x, y, z, type; float scale, rot; };
	static size_t BuildZone(uint32_t seed, void* zone, int zx, int zy, const Settings& S, std::vector<TitanChest>* chests, std::vector<PlantSpot>* plants) {
		uint8_t* f = Cw::Welt::Felder(zone); if (!f) return 0;
		std::unique_ptr<ZCache> zcache(new ZCache()); FillZCache(*zcache, seed, zx, zy, ArriveTop(seed, S), DungeonTop(seed, S));
		TitanSitesNear(seed, S, zx * 256, zy * 256, zx * 256 + 255, zy * 256 + 255, zcache->titans);
		struct TlsGuard { TlsGuard(const ZCache* p) { t_zc = p; } ~TlsGuard() { t_zc = nullptr; } } tg(zcache.get());
		std::unordered_map<int, std::vector<Vox>> ex; ex.reserve(4096);
		AddFeatures(seed, zx, zy, S, ex, chests);
		std::vector<uint32_t> col; col.reserve(512);
		const int base = S.floorZ; size_t bytes = 0;
		for (int ly = 0; ly < 256; ly++) for (int lx = 0; lx < 256; lx++) {
			const int x = zx * 256 + lx, y = zy * 256 + ly, i = lx + ly * 256;
			Col c; IslandAt(seed, x, y, S, c);
			int maxZ = base;
			if (c.land) maxZ = c.top;
			auto it = ex.find(i);
			if (it != ex.end()) for (const Vox& v : it->second) maxZ = std::max(maxZ, (int)v.z);
			const int n = maxZ - base + 1;
			col.assign((size_t)n, 0u);
			const uint32_t hb = H(seed, (uint32_t)x, (uint32_t)y, 9u);
			col[0] = BkVar(238, 242, 250, T_WET, hb, 4);   // Wolkendecke; Typ 3 (nass): fest wie Boden, die Karte zeichnet ihn als Wasser (WorldMap::loadZone)
			if (c.land) {
				const uint32_t hc = H(seed, (uint32_t)x, (uint32_t)y, 3u);
				for (int z = std::max(c.bot, base + 1); z <= c.top; z++) {
					const uint32_t hv = H(hc, (uint32_t)z, 0, 0);
					uint32_t v;
					if (z == c.top && c.kind == 3) v = (Cw::Material::Fleck(x, y, 0, 0xAE04u, 0.25f) ? BkVar(226, 222, 210, T_BUILD, hv, 4) : BkVar(206, 200, 186, T_BUILD, hv, 4));
					else if (z == c.top) v = c.kind == 2 ? BkVar(150, 104, 58, T_SOLID, hv, 5) : BkVar((hv & 1) ? 120 : 140, (hv & 1) ? 214 : 228, (hv & 1) ? 132 : 150, T_GRASS, hv >> 3, 6);
					else if (z >= c.top - 3) v = BkVar(146, 116, 84, T_GROUND, hv, 6);
					else if (z < c.bot + 2 && c.e < 0.35f && (hv & 31u) == 0) v = BlockFarbe(250, 226, 120, T_SOLID);     // Ambrosium
					else v = BkVar(((x + y + z) & 3) == 0 ? 186 : 206, ((x + y + z) & 3) == 0 ? 192 : 210, ((x + y + z) & 3) == 0 ? 202 : 216, T_BUILD, hv, 5);
					col[(size_t)(z - base)] = v;
				}
			}
			if (it != ex.end()) for (const Vox& v : it->second) { const int k = v.z - base; if (k > 0 && k < n && (col[(size_t)k] >> 24) == 0) col[(size_t)k] = v.v; }
			// Pflanzen (native Gras-/Blumen-Props) auf freiem Gras
			if (plants && c.land && (c.kind == 0 || c.kind == 1) && (c.top + 1 - base >= n || (col[(size_t)(c.top + 1 - base)] >> 24) == 0)) {
				const uint32_t hp = H(seed, (uint32_t)x, (uint32_t)y, 0x9147u) % 1000u;
				if ((int)hp < S.plantPermille) {
					static const int kGrass[3] = { 2, 3, 4 }, kFlower[5] = { 0, 1, 20, 21, 11 };
					const int pick = (int)hp * 100 / std::max(1, S.plantPermille);   // 0..99
					const int type = pick < 72 ? kGrass[hp % 3u] : pick < 97 ? kFlower[hp % 5u] : 25;
					// Groesse wie die native Erzeugung (Infinite-Cubes WorldGeneration.cpp:6901ff./7005): Gras 0.075, Blumen 0.1,
					// Sonnenblume 0.2 (Feldgenerator) -- je +-10 %
					const float base = type == 25 ? 0.20f : (pick < 72 ? 0.075f : 0.10f);
					plants->push_back({ x, y, c.top + 1, type, base * (0.9f + (hp % 5u) * 0.05f), (float)(hp % 360u) });
				}
			}
			PutColumnRaw(f + (size_t)i * 0x20, col.data(), n, base, c.land ? c.top : base);
			bytes += (size_t)n * 4;
		}
		return bytes;
	}

	struct C3 { uint8_t r, g, b; };
	static C3 Var(C3 c, uint32_t h, int a) {
		auto v = [&](int x, int s) { int d = (int)((h >> s) % (uint32_t)(2 * a + 1)) - a; return (uint8_t)std::max(1, std::min(254, x + d)); };
		return { v(c.r, 0), v(c.g, 8), v(c.b, 16) };
	}
	static void P(Lab::Structure& s, int x, int y, int z, C3 c) { if (s.In(x, y, z)) s.Set(x, y, z, c.r, c.g, c.b); }
	// Bronze-Dungeon: 50 x 50 x 12. Aussenmauer mit Tor im Westen, innerer Gang-Ring, Bossraum (16 x 16) in der Mitte.
	static const int kDunS = 50;
	static void BuildBronze(Lab::Structure& s, Lab::Structure& glow) {
		s.Create(kDunS, kDunS, 12); glow.Create(kDunS, kDunS, 12);
		const C3 tile1{ 150, 104, 58 }, tile2{ 124, 86, 48 }, wall{ 168, 118, 64 }, wall2{ 140, 96, 54 }, trim{ 210, 170, 90 }, lamp{ 255, 196, 96 };
		auto wallAt = [&](int x, int y, int z, uint32_t salt) { P(s, x, y, z, Var(Cw::Material::Fleck(x, y, z, 0xAE06u, 0.5f) ? wall2 : wall, H(salt, (uint32_t)x, (uint32_t)y, (uint32_t)z), 5)); };
		for (int y = 0; y < kDunS; y++) for (int x = 0; x < kDunS; x++) {
			P(s, x, y, 0, Cw::Material::Fleck(x, y, 0, 0xAE05u, 0.3f) ? tile1 : tile2);                 // Boden
			P(s, x, y, 11, (x == 0 || y == 0 || x == kDunS - 1 || y == kDunS - 1) ? trim : wall2);   // Dach
		}
		auto ring = [&](int a, int b, int doorSide, int z1) {             // Quadrat von a..b, Tuer (4 breit) an einer Seite
			for (int i = a; i <= b; i++) for (int z = 1; z <= z1; z++) {
				const int mid = (a + b) / 2; const bool door = std::abs(i - mid) <= 2 && z <= 5;
				if (!(door && doorSide == 0)) wallAt(i, a, z, 1);           // Sued
				if (!(door && doorSide == 1)) wallAt(i, b, z, 2);           // Nord
				if (!(door && doorSide == 2)) wallAt(a, i, z, 3);           // West
				if (!(door && doorSide == 3)) wallAt(b, i, z, 4);           // Ost
			}
		};
		ring(0, kDunS - 1, 2, 10);                                         // Aussenmauer, Tor West
		ring(9, kDunS - 10, 3, 10);                                        // Gang-Ring, Durchgang Ost
		ring(17, kDunS - 18, 0, 10);                                       // Bossraum, Tuer Sued
		for (int k = 0; k < 4; k++) { const int px = (k & 1) ? 21 : 28, py = (k & 2) ? 21 : 28; for (int z = 1; z <= 10; z++) P(s, px, py, z, trim); }   // Saeulen
		for (int i = 3; i < kDunS - 3; i += 6) {                           // Lampen an den Waenden (Lichtbloecke)
			P(glow, i, 1, 6, lamp); P(glow, i, kDunS - 2, 6, lamp); P(glow, 1, i, 6, lamp); P(glow, kDunS - 2, i, 6, lamp);
			P(glow, i, 10, 6, lamp); P(glow, i, kDunS - 11, 6, lamp);
		}
		P(glow, 24, 24, 10, lamp); P(glow, 25, 25, 10, lamp);
	}

	// ---- Portale ---------------------------------------------------------------------------------------------------------
	struct Portal { int x0, y0, z0; bool realm; };
	static std::vector<Portal> g_portals;
	bool StampPortal(void* zone, int x0, int y0, int z0, uint32_t seed, bool realmSide) {
		(void)seed;
		Lab::Structure base; base.Create(8, 5, 1);
		const C3 holy{ 206, 210, 216 }, gold{ 250, 214, 110 };
		for (int y = 0; y < 5; y++) for (int x = 0; x < 8; x++) P(base, x, y, 0, Var(holy, H(x, y, 0, 77), 5));
		Lab::Structure frame; frame.Create(8, 5, 8);
		for (int z = 1; z <= 7; z++) { P(frame, 1, 2, z, gold); P(frame, 6, 2, z, gold); }
		for (int x = 1; x <= 6; x++) { P(frame, x, 2, 7, gold); P(frame, x, 2, 1, gold); }
		int ok = LabBridge::StampInPlace(base, x0, y0, z0, 0, 0, 0, zone);
		ok += LabBridge::StampInPlaceFlags(frame, x0, y0, z0, 0, 0, 0, zone, 0x0D);      // Gluehstein = Lichtbloecke
		if (ok <= 0) return false;
		Cw::Sperre::Halter l(g_sperre);
		for (const Portal& p : g_portals) if (p.x0 == x0 && p.y0 == y0) return true;
		g_portals.push_back({ x0, y0, z0, realmSide });
		return true;
	}

	// Truhe fuellen wie Dungeons::FillChestRaw (Gegenstand-Erzeuger 0x5F7A60 thiscall(World, Item*, level, staerke),
	// in die Truhe 0x46EBE0, Reiter anlegen 0x487380, Zustand 2 = gefuellt), dann Seltenheit 4 = legendaer (Item+0x0C).
	static volatile LONG g_playerLevel = 1;
	static volatile LONG c_titanChests = 0;
	static int FillTitanChestRaw(const void* world, void* zone, int level, uint32_t h) {
		int n = 0;
		CW_TRY {
			uint8_t* b = *(uint8_t**)((uint8_t*)zone + 0x0C); uint8_t* e = *(uint8_t**)((uint8_t*)zone + 0x10);
			if (!b || e - b < 0x188) return 0;
			uint8_t* obj = e - 0x188;                                                // eben angehaengte Truhe
			if (*(int*)obj != 0x0A) return 0;
			Cw::Inventar::SeitenAnlegen(obj + 0x48, 5);
			const int cnt = 3 + (int)(h % 3u);
			alignas(8) uint8_t it[0x118];
			for (int i = 0; i < cnt; i++) {
				uint8_t* item = it;
				for (int tr = 0; tr < 8; tr++) {                                  // bis Ausruestung kommt (Waffe .. Ring, Kategorie 3..9)
					memset(it, 0, sizeof(it));
					uint8_t* r = (uint8_t*)Cw::Inventar::Erzeuge(world, it, level, 5);
					item = r ? r : it;
					if (item[0] >= 3 && item[0] <= 9) break;
				}
				if (item[0] >= 3 && item[0] <= 9) { item[0x0C] = 4; *(uint16_t*)(item + 0x10) = (uint16_t)std::max(1, level); }   // legendaer, Level
				Cw::Inventar::Gib(obj + 0x48, item); n++;
			}
			obj[0x30] = 2;
			InterlockedIncrement(&c_titanChests);
		} CW_EXCEPT {}
		return n;
	}

	// ---- Zonen der Himmelswelt -------------------------------------------------------------------------------------
	// Native Pflanzen (Gras, Blumen, Sonnenblumen) wie City::PushPropRaw: Eintrag 0x40 Byte (Infinite-Cubes Zone::Plant):
	// Vorgaben 0x58E9F0, +0x00 Art, +0x08/+0x10/+0x18 Position (Blockmitte), +0x20 Groesse, +0x24 Drehung, +0x28 Tageslicht,
	// +0x38 Flags (4 = wiegt im Wind), anhaengen an Zone+4 ueber 0x4862E0. Tageslicht setzt sonst die native Erzeugung nach
	// dem Sonnenlicht -- in der Schnellerzeugung gibt es den Schritt nicht, darum hier gleich hell.
	typedef void* (__fastcall* PropInit_t)(void* rec, void* edx);
	typedef void  (__fastcall* PropPush_t)(void* list, void* edx, const void* rec);
	static volatile LONG c_plants = 0;
	static bool PushPlantRaw(void* zone, int type, int x, int y, int z, float scale, float rotDeg) {
		CW_TRY {
			alignas(8) uint8_t rec[0x40]; memset(rec, 0, sizeof(rec));
			((PropInit_t)Cw::Adr(0x58E9F0))(rec, nullptr);
			*(int*)(rec + 0x00) = type;
			*(int64_t*)(rec + 0x08) = ((int64_t)x << 16) + 0x8000;
			*(int64_t*)(rec + 0x10) = ((int64_t)y << 16) + 0x8000;
			*(int64_t*)(rec + 0x18) = (int64_t)z << 16;
			*(float*)(rec + 0x20) = scale;
			*(float*)(rec + 0x24) = rotDeg;
			*(float*)(rec + 0x28) = 230.0f;
			*(int*)(rec + 0x38) = 4 | 2;
			((PropPush_t)Cw::Adr(0x4862E0))((uint8_t*)zone + 4, nullptr, rec);
			InterlockedIncrement(&c_plants);
			return true;
		} CW_EXCEPT { return false; }
	}

	// Gepluenderte Titanen-Truhen (je Himmelswelt): beim Neu-Erzeugen der Zone nicht wieder anlegen. Der Spielthread
	// merkt sich eine Truhe, sobald ihr Zustand nicht mehr 2 (gefuellt) ist (Zone::Object +0x30).
	static std::map<std::string, std::set<uint64_t>> g_looted;            // unter Lock
	static uint64_t ChestKey(int x, int y, int z) { return ((uint64_t)(uint32_t)x << 32) ^ ((uint64_t)(uint32_t)y << 8) ^ (uint64_t)(uint32_t)z; }
	static std::string LootKey(const std::string& world) { return "AdventureMod_titantruhen_" + world + ".txt"; }
	static std::set<uint64_t>& LootedLocked(const std::string& world) {
		auto it = g_looted.find(world);
		if (it != g_looted.end()) return it->second;
		std::set<uint64_t>& st = g_looted[world];
		std::istringstream in(Cw::Ablage::Txt(LootKey(world))); std::string l;
		while (std::getline(in, l)) { if (l.empty() || l[0] == '#') continue; st.insert(_strtoui64(l.c_str(), nullptr, 16)); }
		return st;
	}
	static bool IsLooted(const std::string& world, int x, int y, int z) { Cw::Sperre::Halter l(g_sperre); return LootedLocked(world).count(ChestKey(x, y, z)) != 0; }
	static void MarkLooted(const std::string& world, int x, int y, int z) {
		std::ostringstream o;
		{ Cw::Sperre::Halter l(g_sperre); std::set<uint64_t>& st = LootedLocked(world); if (!st.insert(ChestKey(x, y, z)).second) return;
		  o << "# gepluenderte Titanen-Truhen (Schluessel hex)\n"; for (uint64_t k : st) o << std::hex << k << "\n"; }
		Cw::Ablage::WriteText(LootKey(world), o.str());
	}

	// ---- Wiederbelebungsstatuen (2026-11-09) ------------------------------------------------------------------------
	// Nativ steht in jeder zweiten Zone ((x + y) % 2 == 0) eine Statue (Zone::Object Typ 0 = StaticObjectStatue, Groesse
	// 2 x 2 x 8, Fuss auf dem obersten festen Block + 1; Infinite-Cubes WorldGeneration.cpp:6597ff.). World::respawnPosition
	// (World.cpp:3176) sucht die naechste Statue in den 3 x 3 Zonen um den Spieler. Die Schnellerzeugung der Himmelswelt
	// laesst die native Erzeugung weg -> hier nachgestellt: freie, ebene Grasflaeche (3 x 3 gleich hoch, oberster Block
	// Gras), bevorzugt nahe der Zonenmitte; in der Ankunftszone neben dem Rueckportal.
	static volatile LONG c_statues = 0;
	static bool GrassTopRaw(uint8_t* fields, int lx, int ly, int* top) {
		CW_TRY {
			uint8_t* f = fields + (size_t)(lx + ly * 256) * 0x20;
			const int base = *(int*)(f + 0x10), n = *(int*)(f + 0x1C); const uint32_t* b = *(const uint32_t* const*)(f + 0x18);
			if (!b || n < 2) return false;
			if (((b[n - 1] >> 24) & 0x1F) != T_GRASS) return false;
			*top = base + n - 1; return true;
		} CW_EXCEPT { return false; }
	}
	static bool PlaceStatue(uint32_t seed, void* zone, int zx, int zy, int prefX, int prefY) {
		uint8_t* F = Cw::Welt::Felder(zone); if (!F) return false;
		int bestX = 0, bestY = 0, bestZ = 0; long long bestD = -1;
		for (int k = 0; k < 160; k++) {
			const uint32_t h = H(seed, (uint32_t)(zx * 977 + k), (uint32_t)zy, 0x57A7u);
			const int lx = 8 + (int)(h % 240u), ly = 8 + (int)((h >> 8) % 240u);
			int z0; if (!GrassTopRaw(F, lx, ly, &z0)) continue;
			bool flat = true;
			for (int dy = -2; dy <= 2 && flat; dy++) for (int dx = -2; dx <= 2 && flat; dx++) { int z; if (!GrassTopRaw(F, lx + dx, ly + dy, &z) || z != z0) flat = false; }
			if (!flat) continue;
			const long long ddx = zx * 256 + lx - prefX, ddy = zy * 256 + ly - prefY, d = ddx * ddx + ddy * ddy;
			if (bestD < 0 || d < bestD) { bestD = d; bestX = zx * 256 + lx; bestY = zy * 256 + ly; bestZ = z0; }
		}
		if (bestD < 0) return false;
		if (!City::PushObject(zone, 0x00, bestX + 0.5f, bestY + 0.5f, bestZ + 1, (int)(H((uint32_t)bestX, (uint32_t)bestY, 3u, 4u) & 3u), 2.0f, 2.0f, 8.0f)) return false;
		InterlockedIncrement(&c_statues);
		return true;
	}

	void ZoneRealm(const void* world, void* zone, int zx, int zy) {
		if (!world || !zone) return;
		int seed = 0; if (!Cw::Lies((const uint8_t*)world + Cw::Spiel::kWorldUserSeed, seed)) return;
		const Settings S = Get();
		LARGE_INTEGER t0, t1, fq; QueryPerformanceCounter(&t0);
		Cw::Welt::ZoneLeeren(zone);
		std::vector<TitanChest> chests;
		std::vector<PlantSpot> plants; plants.reserve(4096);
		const size_t bytes = BuildZone((uint32_t)seed, zone, zx, zy, S, &chests, S.plantPermille > 0 ? &plants : nullptr);
		for (const PlantSpot& p : plants) PushPlantRaw(zone, p.type, p.x, p.y, p.z, p.scale, p.rot);
		char wn[64] = ""; WorldNameRaw((const uint8_t*)world, wn, 64);
		for (const TitanChest& c : chests) {                              // Truhen mit Beute der Titanen (legendaer)
			if (IsLooted(wn, c.x, c.y, c.z)) continue;
			if (City::PushObject(zone, 0x0A, c.x + 0.5f, c.y + 0.5f, c.z, (int)(H((uint32_t)c.x, (uint32_t)c.y, 1u, 2u) & 3u), 1.0f, 0.75f, 0.9f))
				FillTitanChestRaw(world, zone, std::max(1, (int)g_playerLevel + S.lootPlus), H((uint32_t)c.x, (uint32_t)c.y, (uint32_t)seed, 7u));
		}
		if ((kCX >> 8) == zx && (kCY >> 8) == zy) StampPortal(zone, kCX - 4, kCY - 2, ArriveTop((uint32_t)seed, S) + 1, (uint32_t)seed, true);   // Rueckportal
		// Wiederbelebungsstatue: jede zweite Zone wie nativ, immer in der Ankunftszone (nahe dem Rueckportal)
		{
			const bool arrive = (kCX >> 8) == zx && (kCY >> 8) == zy;
			if (arrive || ((zx + zy) & 1) == 0) PlaceStatue((uint32_t)seed, zone, zx, zy, arrive ? kCX + 12 : zx * 256 + 128, arrive ? kCY : zy * 256 + 128);
		}
		if ((kDX >> 8) == zx && (kDY >> 8) == zy) {
			Lab::Structure d, g; BuildBronze(d, g);
			LabBridge::StampInPlace(d, kDX - kDunS / 2, kDY - kDunS / 2, DungeonTop((uint32_t)seed, S) + 1, 0, 0, 0, zone);
			LabBridge::StampInPlaceFlags(g, kDX - kDunS / 2, kDY - kDunS / 2, DungeonTop((uint32_t)seed, S) + 1, 0, 0, 0, zone, 0x0D);
		}
		const LONG n = InterlockedIncrement(&c_zones);
		QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&fq);
		const double ms = (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)fq.QuadPart;
		if (n <= 3 || n % 25 == 0 || c_allocFail) {
			char b[200]; snprintf(b, sizeof(b), "[Aether] Himmelszone %d (%d, %d) gebaut: %.0f ms, %.1f MB Bloecke%s", (int)n, zx, zy, ms, bytes / 1048576.0,
			                       c_allocFail ? " -- SPEICHER KNAPP (Saeulen nicht angelegt)" : "");
			std::cout << b << std::endl;
		}
	}

	// ---- Schnelle Zonenerzeugung in der Himmelswelt (2026-11-03) -----------------------------------------------------
	// Die native Erzeugung (World::generateZone 0x5E4850, Infinite-Cubes WorldGeneration.cpp:5772, ~1400 Zeilen: Gelaende,
	// Pflanzen, Haeuser, Dungeons, Spawns) wurde in der Himmelswelt komplett gebaut und dann verworfen. Jetzt nur noch
	// das Noetige, in derselben Reihenfolge wie das Original:
	//  Regionen 3 x 3 erzeugen (0x5DA280 thiscall(World, rx, ry)), vorhandene Zone? (0x434D10), Zone anlegen
	//  (operator new 0xC8 + ctor 0x6240F0: Felder + Zellen), Position +0x60, Zelle der Region nach +0x78 (16 Byte von
	//  Region+0x18+i*16, i = (x%64)*64 + y%64; 0x5E6B63..0x5E6BC0), Inhalt bauen (BuildZone & Co.), Sonnenlicht
	//  (0x59A0E0 thiscall(World, x0, y0, x1, y1, 0, zone)), Objekte in ihre 8x8-Zellen (0x42F640 getCellObjects +
	//  0x5F4B50 list::push_back mit {Object*, x, y, i}), Zone in die Region (Region+0x10018+i*4). Ret 8, Rueckgabe Zone*.
	// Nicht uebernommen: gespeicherte Spieleraenderungen der Zone (Bloecke) -- Truhen merkt sich der Mod selbst.
	typedef void* (__fastcall* GenZone_t)(void* w, void* edx, int x, int y);
	static GenZone_t o_GenZone = nullptr;
	typedef void (__fastcall* GenRegion_t)(void* w, void* edx, int rx, int ry);
	typedef void* (__fastcall* ZoneOf_t)(void* w, void* edx, int x, int y);
	typedef void* (__fastcall* ZoneCtor_t)(void* z, void* edx);
	typedef void (__fastcall* Light_t)(void* w, void* edx, int x0, int y0, int x1, int y1, int margin, void* zone);
	typedef void* (__fastcall* CellList_t)(void* w, void* edx, int cx, int cy, void* zone);
	typedef void (__fastcall* ListPush_t)(void* list, void* edx, const void* rec);
	static void* GenPrepRaw(uint8_t* w, int x, int y, uint8_t** regionOut) {
		CW_TRY {
			const int rx = x >> 6, ry = y >> 6;
			for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) ((GenRegion_t)Cw::Adr(0x5DA280))(w, nullptr, rx + i, ry + j);
			uint8_t* region = *(uint8_t**)(w + 0xBC + ((rx << 10) + ry) * 4);
			if (!region) return nullptr;
			*regionOut = region;
			if (void* ex = ((ZoneOf_t)Cw::Adr(0x434D10))(w, nullptr, x, y)) return ex;
			uint8_t* z = (uint8_t*)Cw::Spiel::Neu(0xC8);
			if (!z) return nullptr;
			((ZoneCtor_t)Cw::Adr(0x6240F0))(z, nullptr);
			*(int*)(z + 0x60) = x; *(int*)(z + 0x64) = y;
			const int idx = (x % 64) * 64 + (y % 64);
			memcpy(z + 0x78, region + 0x18 + idx * 16, 16);
			return z;
		} CW_EXCEPT { return nullptr; }
	}
	static bool GenFinishRaw(uint8_t* w, uint8_t* z, uint8_t* region, int x, int y) {
		CW_TRY {
			*(int*)(z + 0xA0) = 0;
			((Light_t)Cw::Adr(0x59A0E0))(w, nullptr, x * 256, y * 256, x * 256 + 256, y * 256 + 256, 0, z);
			uint8_t* ob = *(uint8_t**)(z + 0x0C); uint8_t* oe = *(uint8_t**)(z + 0x10);
			const int n = (ob && oe > ob) ? (int)((oe - ob) / 0x188) : 0;
			for (int i = 0; i < n; i++) {
				uint8_t* o = ob + i * 0x188;
				const int bx = (int)(*(int64_t*)(o + 0x08) >> 16), by = (int)(*(int64_t*)(o + 0x10) >> 16);
				void* lst = ((CellList_t)Cw::Adr(0x42F640))(w, nullptr, bx >> 3, by >> 3, z);
				if (!lst) continue;
				struct { void* obj; int x, y, i; } rec = { o, x, y, i };
				((ListPush_t)Cw::Adr(0x5F4B50))(lst, nullptr, &rec);
			}
			const int idx = (x % 64) * 64 + (y % 64);
			*(void**)(region + 0x10018 + idx * 4) = z;
			return true;
		} CW_EXCEPT { return false; }
	}
	static volatile LONG c_fastZones = 0;
	static void* __fastcall H_GenZone(void* w, void* edx, int x, int y) {
		if (x < 0 || y < 0 || x >= 0x10000 || y >= 0x10000 || !IsAetherWorld(w) || !Get().fastGen) return o_GenZone(w, edx, x, y);
		uint8_t* region = nullptr;
		uint8_t* z = (uint8_t*)GenPrepRaw((uint8_t*)w, x, y, &region);
		if (!z) return o_GenZone(w, edx, x, y);
		if (*(int*)(z + 0x60) != x || *(int*)(z + 0x64) != y || *(void**)(region + 0x10018 + ((x % 64) * 64 + (y % 64)) * 4) == z) return z;   // gab es schon
		ZoneRealm(w, z, x, y);
		if (!GenFinishRaw((uint8_t*)w, z, region, x, y)) std::cout << "[Aether] Schnellerzeugung: Abschluss der Zone (" << x << ", " << y << ") fehlgeschlagen." << std::endl;
		const LONG n = InterlockedIncrement(&c_fastZones);
		if (n == 1) std::cout << "[Aether] Schnellerzeugung aktiv: Himmelszonen ohne native Erzeugung." << std::endl;
		return z;
	}

	// ---- Karte der Himmelswelt -------------------------------------------------------------------------------------
	// Die Karte zeichnet unter den Zonen-Kacheln eine graue "Landschaft" aus den Regionsdaten (WorldMap::loadLandscape
	// 0x6024D0, thiscall(WorldMap*, x, y), ret 8; Infinite-Cubes WorldMap.cpp:850: "grey otherwise"). Die gibt es in der
	// Himmelswelt nicht -> dort wird sie nicht gebaut. Die Zonen-Kacheln (WorldMap::loadZone) zeigen die echten Inseln; den
	// Wolkenboden (Typ 3) zeichnet die Karte als Wasser.
	typedef void (__fastcall* LoadLand_t)(void* map, void* edx, int x, int y);
	static LoadLand_t o_LoadLand = nullptr;
	static void __fastcall H_LoadLand(void* map, void* edx, int x, int y) {
		const void* w = Cw::LiesFeld<const void*>(map, 0xAC, nullptr);
		if (w && IsAetherWorld(w)) return;
		o_LoadLand(map, edx, x, y);
	}
	// Creature::isBoss (0x4445D0, thiscall, Rasse +0x64; Infinite-Cubes CreatureStats.cpp:2754): Boss-Musik, x20 Erfahrung,
	// kaum betaeubbar, schneller (WorldUpdate.cpp:3494). Eigene Boss-Rassen (Titanen, Aether-Bosse) zaehlen jetzt dazu.
	static volatile uint8_t g_bossRace[512] = {};
	typedef bool (__fastcall* IsBoss_t)(void* c, void* edx);
	static IsBoss_t o_IsBoss = nullptr;
	static bool __fastcall H_IsBoss(void* c, void* edx) {
		int r; if (Cw::Lies((const uint8_t*)c + 0x64, r) && r >= 200 && r < 512 && g_bossRace[r]) return true;
		return o_IsBoss(c, edx);
	}
	static bool PrologueRaw(const uint8_t* p, const uint8_t* pro, size_t n) { return Cw::Hook::VerifyPtr(p, pro, n); }
	bool InstallHooks() {
		uint8_t* p = (uint8_t*)(uintptr_t)Cw::Adr(0x6024D0);
		static const uint8_t pro[6] = { 0x55, 0x8B, 0xEC, 0x6A, 0xFF, 0x68 };
		const bool ok = PrologueRaw(p, pro, 6) && Cw::Hook::FunktionPtr("Aether", "Karte: Landschaft laden 0x6024D0", p, (void*)&H_LoadLand, (void**)&o_LoadLand);
		std::cout << "[Aether] Karte: Landschaft in der Himmelswelt aus " << (ok ? "(Hook 0x6024D0)" : "-- FEHLT (Bytes passen nicht)") << std::endl;
		uint8_t* g = (uint8_t*)(uintptr_t)Cw::Adr(0x5E4850);
		const bool ok2 = PrologueRaw(g, pro, 6) && Cw::Hook::FunktionPtr("Aether", "World::GenerateZone 0x5E4850 (schnelle Zonen)", g, (void*)&H_GenZone, (void**)&o_GenZone);
		std::cout << "[Aether] Schnelle Zonenerzeugung (Hook 0x5E4850): " << (ok2 ? "bereit" : "FEHLT (Bytes passen nicht)") << std::endl;
		uint8_t* b = (uint8_t*)(uintptr_t)Cw::Adr(0x4445D0);
		static const uint8_t proB[6] = { 0x8B, 0x41, 0x64, 0x83, 0xF8, 0x6C };
		const bool ok3 = PrologueRaw(b, proB, 6) && Cw::Hook::FunktionPtr("Aether", "Creature::isBoss 0x4445D0 (Titanen)", b, (void*)&H_IsBoss, (void**)&o_IsBoss);
		std::cout << "[Aether] Titanen als Bosse (Hook Creature::isBoss 0x4445D0): " << (ok3 ? "bereit" : "FEHLT (Bytes passen nicht)") << std::endl;
		return ok;
	}

	// ---- Spielthread ---------------------------------------------------------------------------------------------------
	typedef void* (__fastcall* WCtor_t)(void* ws, void* edx, const wchar_t* s);
	typedef void  (__fastcall* WDtor_t)(void* ws, void* edx);
	typedef void  (__fastcall* ChatPrint_t)(void* chat, void* edx, void* ws, void* color);
	static bool PlayerRaw(cube::GameController* gc, int64_t* x, int64_t* y, int64_t* z, int* lvl, int* cls) {
		uint8_t* c = Cw::Spiel::Spieler(gc); uint8_t k = 0;
		if (!c || !Cw::Wesen::Pos(c, x, y, z) || !Cw::Lies(c + 0x190, *lvl) || !Cw::Lies(c + 0x140, k)) return false;
		*cls = k; return true;
	}
	static bool SetPlayerRaw(cube::GameController* gc, int64_t x, int64_t y, int64_t z) {
		return Cw::Wesen::Versetze(Cw::Spiel::Spieler(gc), x, y, z);
	}

	// Weltwechsel wie das Spiel: GameController::changeWorld(int seed, const std::string& name) 0x46F620 (thiscall,
	// ret 8; Aufruf in GameController::disconnect 0x471B35). std::string (msvcp110): Puffer/Zeiger, Laenge, Kapazitaet.
	typedef void (__fastcall* ChangeWorld_t)(void* gc, void* edx, int seed, const void* name);
	static bool ChangeWorldRaw(cube::GameController* gc, int seed, const char* name) {
		struct S { union { char buf[16]; char* ptr; }; uint32_t size, cap; } s; memset(&s, 0, sizeof(s));
		const size_t n = strlen(name);
		bool heap = n > 15;
		CW_TRY {
			if (heap) { s.ptr = (char*)Cw::Spiel::Neu(n + 1); if (!s.ptr) return false; memcpy(s.ptr, name, n + 1); s.cap = (uint32_t)n; }
			else { memcpy(s.buf, name, n + 1); s.cap = 15; }
			s.size = (uint32_t)n;
			((ChangeWorld_t)Cw::Adr(0x46F620))(gc, nullptr, seed, &s);
			if (heap) Cw::Spiel::LoescheFeld(s.ptr);
			return true;
		} CW_EXCEPT { return false; }
	}
	static bool CurWorld(cube::GameController* gc, int* seed, std::string& name) {
		const uint8_t* w = (const uint8_t*)gc + 0x2E4; char n[256];
		if (!Cw::Lies(w + Cw::Spiel::kWorldUserSeed, *seed) || !WorldNameRaw(w, n, 256)) return false;
		name = n; return true;
	}

	// Zuordnung Himmelswelt -> Ursprungswelt (Save\AdventureMod.db, "AdventureMod_aetherwelten.txt": Name<TAB>Seed<TAB>Ursprung)
	struct Origin { int seed = 0; std::string name; };
	static std::map<std::string, Origin> g_origins; static bool g_originsLoaded = false;
	static const char* kOriginKey = "AdventureMod_aetherwelten.txt";
	static void LoadOrigins() {
		if (g_originsLoaded) return; g_originsLoaded = true;
		std::istringstream in(Cw::Ablage::Txt(kOriginKey)); std::string l;
		while (std::getline(in, l)) {
			if (!l.empty() && l.back() == '\r') l.pop_back();
			if (l.empty() || l[0] == '#') continue;
			size_t a = l.find('\t'), b = a == std::string::npos ? a : l.find('\t', a + 1); if (b == std::string::npos) continue;
			Origin o; o.seed = atoi(l.substr(a + 1, b - a - 1).c_str()); o.name = l.substr(b + 1); g_origins[l.substr(0, a)] = o;
		}
	}
	static void SaveOrigins() {
		std::ostringstream o; o << "# Himmelswelt<TAB>Seed der Ursprungswelt<TAB>Name der Ursprungswelt\n";
		for (auto& kv : g_origins) o << kv.first << '\t' << kv.second.seed << '\t' << kv.second.name << '\n';
		Cw::Ablage::WriteText(kOriginKey, o.str());
	}

	// Zustand je Ursprungswelt: Rueckkehrpunkt (Subbloecke) und Bronze-Dungeon
	struct State { std::string key; bool loaded = false; int64_t rx = 0, ry = 0, rz = 0; bool haveRet = false; bool bronzeDone = false; };
	static State g_st;
	static std::string StateKey(int seed, const std::string& name) { char b[64]; snprintf(b, sizeof(b), "AdventureMod_aether_%08X.txt", H((uint32_t)seed, Fnv(name), 0x5u, 0u)); return b; }
	static void Save() {
		if (g_st.key.empty()) return;
		std::ostringstream o; o << "# Aether: rueckkehr x y z (Subbloecke), bronze_besiegt\n" << (g_st.haveRet ? 1 : 0) << ' ' << g_st.rx << ' ' << g_st.ry << ' ' << g_st.rz << ' ' << (g_st.bronzeDone ? 1 : 0) << '\n';
		Cw::Ablage::WriteText(g_st.key, o.str());
	}
	static void LoadState(const std::string& key) {
		if (g_st.loaded && g_st.key == key) return;
		g_st = State(); g_st.key = key; g_st.loaded = true;
		std::istringstream in(Cw::Ablage::Txt(key)); std::string l;
		while (std::getline(in, l)) {
			if (l.empty() || l[0] == '#') continue;
			std::istringstream s(l); int hr = 0, bd = 0; s >> hr >> g_st.rx >> g_st.ry >> g_st.rz >> bd; g_st.haveRet = hr != 0; g_st.bronzeDone = bd != 0;
		}
	}

	static int64_t g_holdX = 0, g_holdY = 0, g_holdZ = 0; static DWORD g_holdUntil = 0; static bool g_hold = false;
	static DWORD g_lastGuard = 0; static int g_foreign = 0;
	static DWORD g_cool = 0, g_lastFx = 0, g_lastMobs = 0, g_lastEnemy = 0, g_lastInfo = 0;
	static std::vector<uint64_t> g_animals, g_enemies, g_sentries; static uint64_t g_boss = 0; static float g_bossHpMin = 1e30f, g_bossHp0 = 0;
	static bool g_sentriesUp = false;
	struct TitanCamp { std::vector<uint64_t> g; int cx = 0, cy = 0; };
	static std::map<uint64_t, TitanCamp> g_camps; static DWORD g_lastTitan = 0;
	static std::vector<std::pair<int, std::string>> g_cmds;            // unter Lock
	static Info g_info;                                                 // unter Lock
	static std::string g_last, g_worldNow; static uint32_t g_curSeed = 0; static bool g_curSeedOk = false;
	// laufender Weltwechsel: Ziel, danach Spieler an (x, y, z) setzen
	struct Switch { bool active = false; int seed = 0; std::string name; int64_t x = 0, y = 0, z = 0; DWORD since = 0; };
	static Switch g_sw;

	void Request(int cmd, const std::string& arg) { Cw::Sperre::Halter l(g_sperre); g_cmds.push_back({ cmd, arg }); }
	Info GetInfo() { Cw::Sperre::Halter l(g_sperre); return g_info; }
	static void Note(const std::string& s) { g_last = s; std::cout << "[Aether] " << s << std::endl; }

	static void Hold(cube::GameController* gc, int64_t x, int64_t y, int64_t z, int ms) {
		g_holdX = x; g_holdY = y; g_holdZ = z; g_holdUntil = GetTickCount() + ms; g_hold = true; g_cool = GetTickCount() + 4000;
		SetPlayerRaw(gc, x, y, z);
	}
	static void Effect(cube::GameController* gc, int64_t x, int64_t y, int64_t z) {
		Effects::Burst(gc, (float)(x / 65536.0), (float)(y / 65536.0), (float)(z / 65536.0) + 1.0f, 0.45f, 0.75f, 1.0f, 60, 0.35f, 3.0f, 4.0f, 2, 1400);
	}
	static bool BeginSwitch(cube::GameController* gc, int seed, const std::string& name, int64_t x, int64_t y, int64_t z) {
		if (g_sw.active) return false;
		if (OnlineRaw(gc)) {                                                            // Mehrspieler: kein Weltwechsel (GC+0x8009B0)
			static DWORD lastMsg = 0; if (GetTickCount() - lastMsg > 8000) { lastMsg = GetTickCount(); Note("Die Himmelswelt gibt es nur im Einzelspieler (verbunden mit einem Server)."); }
			return false;
		}
		if (!ChangeWorldRaw(gc, seed, name.c_str())) { Note("Weltwechsel nach '" + name + "' fehlgeschlagen."); return false; }
		g_sw.active = true; g_sw.seed = seed; g_sw.name = name; g_sw.x = x; g_sw.y = y; g_sw.z = z; g_sw.since = GetTickCount();
		g_cool = GetTickCount() + 6000;
		Note("Weltwechsel nach '" + name + "' (Seed " + std::to_string(seed) + ") ...");
		return true;
	}
	// In die Himmelswelt der aktuellen Welt (Rueckkehrpunkt = aktuelle Stelle bzw. vor dem Portal)
	static bool GoAether(cube::GameController* gc, int curSeed, const std::string& curName, int64_t rx, int64_t ry, int64_t rz, int64_t tx, int64_t ty, int64_t tz) {
		LoadOrigins();
		const std::string an = AetherNameFor(curSeed, curName); const int as = AetherSeedFor(curSeed, curName);
		Origin& o = g_origins[an]; if (o.name != curName || o.seed != curSeed) { o.seed = curSeed; o.name = curName; SaveOrigins(); }
		LoadState(StateKey(curSeed, curName));
		g_st.rx = rx; g_st.ry = ry; g_st.rz = rz; g_st.haveRet = true; Save();
		return BeginSwitch(gc, as, an, tx, ty, tz);
	}
	// Aus der Himmelswelt zurueck in die Ursprungswelt an den Rueckkehrpunkt
	static bool GoBack(cube::GameController* gc, const std::string& curName) {
		LoadOrigins();
		auto it = g_origins.find(curName);
		if (it == g_origins.end()) { Note("Ursprungswelt dieser Himmelswelt unbekannt (" + curName + ")."); return false; }
		LoadState(StateKey(it->second.seed, it->second.name));
		const int64_t U = 65536;
		if (g_st.haveRet) return BeginSwitch(gc, it->second.seed, it->second.name, g_st.rx, g_st.ry, g_st.rz + U);
		return BeginSwitch(gc, it->second.seed, it->second.name, 0, 0, 0);                  // Platz bestimmt das Spiel
	}

	// ---- Eigene Mobs (Strukturen\Mobs\Aether\<name>.mob), Ersatz: native Rasse ----------------------------------------
	static std::map<std::string, MobLab::CustomMob> g_mobs; static std::map<std::string, bool> g_mobMissing;
	static std::vector<std::string> Split(const std::string& s) {
		std::vector<std::string> v; std::string cur;
		for (char c : s + ",") { if (c == ',' || c == ';') { cur = Trim(cur); if (!cur.empty()) v.push_back(cur); cur.clear(); } else cur += c; }
		return v;
	}
	static const MobLab::CustomMob* MobOf(const std::string& name) {
		if (InterlockedExchange(&g_mobReload, 0)) { g_mobs.clear(); g_mobMissing.clear(); }
		auto it = g_mobs.find(name); if (it != g_mobs.end()) return &it->second;
		if (g_mobMissing.count(name)) return nullptr;
		MobLab::CustomMob m; std::string err;
		const std::string dir = name.rfind("titan-", 0) == 0 || name.rfind("kull-", 0) == 0 ? "\\Voelker\\" : "\\Aether\\";   // Titanen: Strukturen\Mobs\Voelker
		if (!MobLab::LoadMob(MobLab::MobsDir() + dir + name + ".mob", m, err)) { g_mobMissing[name] = true; Note("Mob '" + name + "': " + err); return nullptr; }
		return &(g_mobs[name] = m);
	}
	static int NativeRace(const char* want) { for (int r = 0; r < MobLab::kRaceCount; r++) if (_stricmp(MobLab::RaceName(r), want) == 0) return r; return -1; }
	// hostile: -1 = wie in der .mob; level <= 0 = Spielerlevel
	static uint64_t SpawnNamed(cube::GameController* gc, const std::string& name, int level, int64_t x, int64_t y, int64_t z, float size, const char* fallback, bool peacefulFallback) {
		if (const MobLab::CustomMob* pm = MobOf(name)) {
			MobLab::CustomMob m = *pm; m.level = level; if (size > 0.0f) m.sizeFactor = size;
			std::string rep; uint64_t g = MobLab::SpawnCustomAt(gc, m, x, y, z, rep);
			if (g) return g;
		}
		const int race = NativeRace(fallback); if (race < 0) return 0;
		uint64_t g = MobLab::SpawnRaceAt(gc, race, 1, std::max(1, level), x, y, z, false, true, size > 0.0f ? size : 1.0f);
		if (g && peacefulFallback) MobLab::SetPeaceful(gc, g);
		return g;
	}
	// Titanen als Bosse (2026-11-03): Waffen + Ruestung (Ausruestungsplaetze Kreatur+0x300+i*0x118: 2 Brust, 3 Fuesse,
	// 4 Haende, 5 Schultern, 6 Waffe links, 7 Waffe rechts), danach Werte wie ein Zyklop-Boss mal Faktor:
	// Kreatur+0x178 Lebens-, +0x17C Tempo-, +0x180 Schadens-, +0x184 Ruestungs-, +0x188 Widerstandsfaktor (float,
	// Infinite-Cubes Creature::StatMultipliers; Zyklop 2500 / 6 / 5 / 5, WorldGeneration.cpp:873ff.), Leben +0x16C
	// entsprechend hoch (maxHP ~ Lebensfaktor, CreatureStats.cpp:2979), Aussehensflag "Elite" (Bit 9, +0x7E: leuchtet,
	// Boss-Musik). Creature::isBoss gilt fuer die Rasse ueber H_IsBoss.
	static bool BuffBossRaw(uint8_t* c, float hpMul, float dmgMul) {
		CW_TRY {
			float* m = (float*)(c + 0x178);
			const float baseHp = std::max(m[0], 2500.0f);
			m[0] = baseHp * hpMul; m[2] = std::max(m[2], 6.0f) * dmgMul; m[3] = std::max(m[3], 5.0f) * 1.5f; m[4] = std::max(m[4], 5.0f) * 1.5f;
			*(uint16_t*)(c + 0x7E) |= (uint16_t)(1 << 9);
			return true;
		} CW_EXCEPT { return false; }
	}
	static bool HpRaw(uint8_t* c, float* hp, float* mul) { CW_TRY { *hp = *(float*)(c + 0x16C); *mul = *(float*)(c + 0x178); return true; } CW_EXCEPT { return false; } }
	static uint64_t SpawnTitan(cube::GameController* gc, const char* name, int level, int64_t x, int64_t y, int64_t z, const Settings& S) {
		const MobLab::CustomMob* pm = MobOf(name);
		if (!pm) return SpawnNamed(gc, name, level, x, y, z, 0.0f, "Cyclops", false);
		MobLab::CustomMob m = *pm; m.level = level;
		struct W { const char* n; int r, rm, l, lm; } kW[] = {
			{ "titan-atlas", 17, 11, 0, 0 }, { "titan-hyperion", 15, 11, 0, 0 }, { "titan-kronos", 16, 5, 0, 0 },
			{ "titan-okeanos", 5, 12, 13, 12 }, { "titan-prometheus", 2, 11, 2, 11 } };
		W w = { "", 17, 11, 0, 0 }; for (const W& k : kW) if (strcmp(k.n, name) == 0) w = k;
		auto eq = [&](int slot, int cat, int id, int mat) { MobLab::EquipItem& e = m.equip[slot]; e.set = true; e.hasRaw = false; e.category = cat; e.id = id; e.material = mat; e.rarity = 4; e.level = level; };
		eq(7, 3, w.r, w.rm);
		if (w.l || w.lm) eq(6, 3, w.l, w.lm); else { MobLab::EquipItem& e = m.equip[6]; e.set = true; e.category = 0; }
		eq(2, 4, 0, 11); eq(5, 7, 0, 11); eq(4, 5, 0, 1); eq(3, 6, 0, 1);
		std::string rep; const uint64_t g = MobLab::SpawnCustomAt(gc, m, x, y, z, rep);
		if (!g) return 0;
		if (m.ownRace >= 200 && m.ownRace < 512) g_bossRace[m.ownRace] = 1;
		if (uint8_t* c = (uint8_t*)MobLab::CreatureByGuid(gc, g)) {
			float hp0 = 0, mul0 = 0; HpRaw(c, &hp0, &mul0);
			const float hpMul = (float)S.titanHpMul, base = std::max(mul0, 2500.0f);
			BuffBossRaw(c, hpMul, S.titanDmgPct / 100.0f);
			Cw::Schreib<float>(c + 0x16C, std::max(hp0, 1.0f) * base * hpMul / std::max(1.0f, mul0));
		}
		return g;
	}
	// Gepluenderte Truhen finden: alle Truhen (Objekt-Typ 0x0A) der Zonen um den Spieler, Zustand +0x30 != 2
	static int OpenedChestsRaw(void* zone, int* out, int maxN) {
		int n = 0;
		CW_TRY {
			uint8_t* ob = *(uint8_t**)((uint8_t*)zone + 0x0C); uint8_t* oe = *(uint8_t**)((uint8_t*)zone + 0x10);
			if (!ob || oe <= ob) return 0;
			for (uint8_t* o = ob; o + 0x188 <= oe && n < maxN; o += 0x188) {
				if (*(int*)o != 0x0A || o[0x30] == 2) continue;
				out[n * 3] = (int)(*(int64_t*)(o + 0x08) >> 16); out[n * 3 + 1] = (int)(*(int64_t*)(o + 0x10) >> 16); out[n * 3 + 2] = (int)(*(int64_t*)(o + 0x18) >> 16); n++;
			}
		} CW_EXCEPT {}
		return n;
	}
	static void Prune(cube::GameController* gc, std::vector<uint64_t>& v) {
		for (size_t i = 0; i < v.size(); ) { int64_t x, y, z; if (!MobLab::CreaturePos(gc, v[i], &x, &y, &z)) v.erase(v.begin() + i); else i++; }
	}
	static void SinkAll(cube::GameController* gc, std::vector<uint64_t>& v) { for (uint64_t g : v) MobLab::SinkCreature(gc, g); v.clear(); }

	static bool FindSpot(uint32_t aseed, double bx, double by, uint32_t h, const Settings& S, int* x, int* y, int* top) {
		for (int k = 0; k < 16; k++) {
			const uint32_t hk = H(h, (uint32_t)k, 0x5B07u, aseed);
			const double a = U01(hk) * 6.2831853, d = 25.0 + U01(hk >> 5) * 65.0;
			const int sx = (int)(bx + std::cos(a) * d), sy = (int)(by + std::sin(a) * d);
			Col c; IslandAt(aseed, sx, sy, S, c);
			if (c.land && c.kind == 0 && c.e > 0.12f) { *x = sx; *y = sy; *top = c.top; return true; }
		}
		return false;
	}

	// ---- Titanen: LAB-Hilfen -------------------------------------------------------------------------------------------
	static void TitanLocal(const TitanSite& t, int u, int v, int* x, int* y) {
		switch (t.rot) { case 0: *x = t.cx + u; *y = t.cy + v; break; case 1: *x = t.cx - v; *y = t.cy + u; break;
		                 case 2: *x = t.cx - u; *y = t.cy - v; break; default: *x = t.cx + v; *y = t.cy - u; break; }
	}
	static bool NearestTitan(uint32_t aseed, const Settings& S, double bx, double by, TitanSite& best) {
		double bd = 1e30; best = TitanSite();
		for (int r = 1500; r <= 12000 && !best.ok; r *= 2) {
			std::vector<TitanSite> v; TitanSitesNear(aseed, S, (int)bx - r, (int)by - r, (int)bx + r, (int)by + r, v);
			for (const TitanSite& t : v) { const double d = std::hypot(t.cx - bx, t.cy - by); if (d < bd) { bd = d; best = t; } }
		}
		return best.ok;
	}
	static const char* TitanTypeName(int t) { return t == 0 ? "Tempel (Peripteros)" : t == 1 ? "Rundtempel (Tholos)" : "Halle (Megaron)"; }
	// Testbau in JEDER Welt: Voxel in eine Struktur, ueber placeStructure in die geladenen Zonen (Licht getrennt mit 0x0D)
	static std::string TitanTestBuild(cube::GameController* gc, const Settings& S, int type, int px, int py, int pz) {
		TitanSite t; t.ok = true; t.h = GetTickCount() * 2654435761u; t.rot = 0; t.type = type >= 0 ? type : (int)(t.h % 3u);
		t.cx = px + 120; t.cy = py;
		int gz = pz;
		if (cube::Zone* zone = LabBridge::ZoneAt(gc, t.cx >> 8, t.cy >> 8)) { int z; uint8_t ty; if (BiomeMod::ZoneSurfaceAt(zone, t.cx, t.cy, &z, &ty)) gz = z; }
		t.top = gz;
		std::vector<int> xs, ys, zs; std::vector<uint32_t> vs;
		TitanBuild(t, [&](int x, int y, int z, uint32_t v) { xs.push_back(x); ys.push_back(y); zs.push_back(z); vs.push_back(v); }, nullptr, S);
		if (xs.empty()) return "kein Voxel";
		const int x0 = *std::min_element(xs.begin(), xs.end()), y0 = *std::min_element(ys.begin(), ys.end()), z0 = *std::min_element(zs.begin(), zs.end());
		const int x1 = *std::max_element(xs.begin(), xs.end()), y1 = *std::max_element(ys.begin(), ys.end()), z1 = *std::max_element(zs.begin(), zs.end());
		Lab::Structure st, li; st.Create(x1 - x0 + 1, y1 - y0 + 1, z1 - z0 + 1); li.Create(x1 - x0 + 1, y1 - y0 + 1, z1 - z0 + 1);
		int nl = 0;
		for (size_t i = 0; i < xs.size(); i++) {
			const uint32_t v = vs[i]; const uint8_t r = v & 255, g = (v >> 8) & 255, b = (v >> 16) & 255;
			if ((v >> 24) == T_LIGHT) { li.Set(xs[i] - x0, ys[i] - y0, zs[i] - z0, r, g, b); nl++; }
			else st.Set(xs[i] - x0, ys[i] - y0, zs[i] - z0, r, g, b);
		}
		const int ok = LabBridge::StampStructure(gc, st, x0, y0, z0, 0, 0, INT_MIN, INT_MIN);
		for (int zy = y0 >> 8; zy <= y1 >> 8; zy++) for (int zx = x0 >> 8; zx <= x1 >> 8; zx++)
			if (cube::Zone* zone = LabBridge::ZoneAt(gc, zx, zy)) LabBridge::StampInPlaceFlags(li, x0, y0, z0, 0, 0, 0, zone, 0x0D);
		LabBridge::RemeshArea(gc, x0 - 4, y0 - 4, x1 + 4, y1 + 4);
		char b[260]; snprintf(b, sizeof(b), "Titanen-Bau %s bei (%d, %d, %d): %d x %d x %d Bloecke, %d Voxel, %d Lichter, %d Zonen (Mitte 120 Bloecke vor dir, Vorderseite zu dir).",
		                      TitanTypeName(t.type), t.cx, t.cy, t.top + 1, x1 - x0 + 1, y1 - y0 + 1, z1 - z0 + 1, (int)xs.size(), nl, ok);
		return b;
	}
	// ---- Testwelt 0033 (2026-11-10): Titanen-Bau als Voxelliste (Weltkoordinaten), Bronze-Dungeon als Struktur ----
	void ShowcaseTitan(int type, int cx, int cy, int top, std::vector<int>& xs, std::vector<int>& ys, std::vector<int>& zs, std::vector<uint32_t>& vs) {
		const Settings S = Get();
		TitanSite t; t.ok = true; t.h = 0x33u * 2654435761u + (uint32_t)type; t.rot = 0; t.type = type % 3; t.cx = cx; t.cy = cy; t.top = top;
		TitanBuild(t, [&](int x, int y, int z, uint32_t v) { xs.push_back(x); ys.push_back(y); zs.push_back(z); vs.push_back(v); }, nullptr, S);
	}
	const char* ShowcaseTitanName(int type) { return TitanTypeName(type % 3); }
	void ShowcaseBronze(Lab::Structure& d, Lab::Structure& g) { BuildBronze(d, g); }
	static int TitanLootRaw(cube::GameController* gc, int level, uint8_t (*out)[0x118], int maxN) {
		int n = 0;
		CW_TRY {
			const void* world = (uint8_t*)gc + 0x2E4;
			for (int k = 0; k < maxN; k++) {
				uint8_t* it = out[n]; uint8_t* item = it;
				for (int tr = 0; tr < 8; tr++) {
					memset(it, 0, 0x118);
					uint8_t* r = (uint8_t*)Cw::Inventar::Erzeuge(world, it, level, 5);
					item = r ? r : it;
					if (item[0] >= 3 && item[0] <= 9) break;
				}
				if (item != it) memcpy(it, item, 0x118);
				if (it[0] >= 3 && it[0] <= 9) { it[0x0C] = 4; *(uint16_t*)(it + 0x10) = (uint16_t)std::max(1, level); n++; }
			}
		} CW_EXCEPT {}
		return n;
	}

	// ---- Befehle -------------------------------------------------------------------------------------------------------
	static void RunCmd(cube::GameController* gc, int cmd, const std::string& arg, const Settings& S, int seed, const std::string& wname,
	                   int64_t px, int64_t py, int64_t pz, bool inAether, int lvl) {
		const int64_t U = 65536;
		const uint32_t aseed = inAether ? (uint32_t)seed : (uint32_t)AetherSeedFor(seed, wname);
		const int64_t ax = (int64_t)kCX * U, ay = (int64_t)(kCY + 14) * U, az = (int64_t)(ArriveTop(aseed, S) + 3) * U;
		const int64_t dx = (int64_t)(kDX - kDunS / 2 - 8) * U, dy = (int64_t)kDY * U, dz = (int64_t)(DungeonTop(aseed, S) + 3) * U;
		switch (cmd) {
			case CMD_TO_REALM:
				if (inAether) { Hold(gc, ax, ay, az, 1500); Note("LAB: zur Ankunftsinsel."); }
				else GoAether(gc, seed, wname, px, py, pz, ax, ay, az);
				break;
			case CMD_TO_DUNGEON:
				if (inAether) { Hold(gc, dx, dy, dz, 1500); Note("LAB: vor das Tor des Bronze-Dungeons."); }
				else GoAether(gc, seed, wname, px, py, pz, dx, dy, dz);
				break;
			case CMD_TO_PORTAL: {
				std::vector<Portal> ps; { Cw::Sperre::Halter l(g_sperre); ps = g_portals; }
				const Portal* best = nullptr; double bd = 1e30;
				for (const Portal& p : ps) {
					if (p.realm != inAether) continue;
					const double d = std::hypot(p.x0 + 4 - px / (double)U, p.y0 + 2 - py / (double)U);
					if (d < bd) { bd = d; best = &p; }
				}
				if (!best) { Note("LAB: in dieser Welt ist noch kein Portal bekannt (Portale melden sich, sobald ihre Zone geladen wird)."); break; }
				Hold(gc, (int64_t)(best->x0 + 4) * U, (int64_t)(best->y0 - 3) * U, (int64_t)(best->z0 + 2) * U, 1500);
				Note("LAB: zum Portal bei (" + std::to_string(best->x0 + 4) + ", " + std::to_string(best->y0 + 2) + "), " + std::to_string((int)bd) + " Bloecke."); break;
			}
			case CMD_BACK:
				if (inAether) GoBack(gc, wname); else Note("LAB: du bist schon in der Normalwelt.");
				break;
			case CMD_RESET_BRONZE:
				g_st.bronzeDone = false; Save();
				if (g_boss) MobLab::SinkCreature(gc, g_boss); g_boss = 0; SinkAll(gc, g_sentries); g_sentriesUp = false;
				Note("LAB: Bronze-Dungeon zurueckgesetzt (Waechter und Boss erscheinen beim naechsten Betreten)."); break;
			case CMD_CLEAR_MOBS:
				SinkAll(gc, g_animals); SinkAll(gc, g_enemies); SinkAll(gc, g_sentries); if (g_boss) MobLab::SinkCreature(gc, g_boss); g_boss = 0; g_sentriesUp = false;
				Note("LAB: alle Aether-Mobs entfernt."); break;
			case CMD_TEST_PORTAL: {
				int ox = (int)(px / U) + 40, oy = (int)(py / U) - 2;
				if ((ox & 255) > 246) ox -= 12;
				if ((oy & 255) > 249) oy -= 8;
				cube::Zone* zone = LabBridge::ZoneAt(gc, ox >> 8, oy >> 8);
				if (!zone) { Note("LAB: Testportal: Zone nicht geladen."); break; }
				int zmax = INT_MIN;
				for (int j = 0; j <= 2; j++) for (int i = 0; i <= 2; i++) { int z; uint8_t t; if (BiomeMod::ZoneSurfaceAt(zone, ox + 7 * i / 2, oy + 4 * j / 2, &z, &t)) zmax = std::max(zmax, z); }
				if (zmax == INT_MIN) zmax = (int)(pz / U) - 1;
				if (!StampPortal(zone, ox, oy, zmax + 1, (uint32_t)seed, inAether)) { Note("LAB: Testportal: Stempeln fehlgeschlagen."); break; }
				LabBridge::RemeshArea(gc, ox - 4, oy - 4, ox + 12, oy + 9);
				Tracking::Note(Tracking::T_DUNGEON, "Aether-Portal (Test)", ox + 4, oy + 2, zmax + 1, (uint32_t)seed);
				Note("LAB: Testportal bei (" + std::to_string(ox + 4) + ", " + std::to_string(oy + 2) + ", " + std::to_string(zmax + 1) + ")" + (inAether ? " -- fuehrt zurueck in die Ursprungswelt." : " -- fuehrt in die Himmelswelt.")); break;
			}
			case CMD_TO_TITAN: {
				TitanSite t;
				if (!NearestTitan(aseed, S, inAether ? px / (double)U : (double)kCX, inAether ? py / (double)U : (double)kCY, t)) { Note("LAB: keine Titanen-Insel gefunden (Anteil " + std::to_string(S.titanPct) + " %)."); break; }
				int x, y; TitanLocal(t, 0, -96, &x, &y);
				const int64_t tx = (int64_t)x * U, ty = (int64_t)y * U, tz = (int64_t)(t.top + 4) * U;
				if (inAether) { Hold(gc, tx, ty, tz, 1500); Note("LAB: zur Titanen-Insel bei (" + std::to_string(t.cx) + ", " + std::to_string(t.cy) + "), " + TitanTypeName(t.type) + "."); }
				else GoAether(gc, seed, wname, px, py, pz, tx, ty, tz);
				break;
			}
			case CMD_TITAN_BUILD:
				Note("LAB: " + TitanTestBuild(gc, S, atoi(arg.c_str()), (int)(px / U), (int)(py / U), (int)(pz / U) - 1));
				break;
			case CMD_TITAN_SPAWN: {
				static const char* kTitans[] = { "titan-atlas", "titan-hyperion", "titan-kronos", "titan-okeanos", "titan-prometheus" };
				const int n = std::max(1, S.titanMax); int made = 0;
				for (int i = 0; i < n; i++) {
					const int64_t x = px + (60 + i * 18) * U, y = py + (i - n / 2) * 18 * U;
					int64_t z = pz;
					if (cube::Zone* zone = LabBridge::ZoneAt(gc, (int)((x / U) >> 8), (int)((y / U) >> 8))) { int zz; uint8_t t; if (BiomeMod::ZoneSurfaceAt(zone, (int)(x / U), (int)(y / U), &zz, &t)) z = (int64_t)(zz + 3) * U; }
					uint64_t g = SpawnTitan(gc, kTitans[(GetTickCount() / 7 + i) % 5], lvl + S.titanLvlPlus, x, y, z, S);
					if (g) { made++; TitanCamp& c = g_camps[0xFFFFFFFF00000000ull + (uint64_t)i]; c.cx = (int)(px / U); c.cy = (int)(py / U); c.g.push_back(g); }
				}
				Note("LAB: " + std::to_string(made) + " Titanen 60+ Bloecke vor dir (Level " + std::to_string(lvl + S.titanLvlPlus) + ")."); break;
			}
			case CMD_TITAN_LOOT: {
				static uint8_t items[6][0x118];
				const int lv = lvl + S.lootPlus, n = TitanLootRaw(gc, lv, items, 4);
				int given = 0; for (int i = 0; i < n; i++) if (Items::GiveItemRaw(gc, items[i])) given++;
				Note("LAB: Titanen-Beute: " + std::to_string(given) + " legendaere Teile (Level " + std::to_string(lv) + ") ins Inventar."); break;
			}
			case CMD_TEST_MOB: {
				const int64_t x = px + 40 * U, y = py; int64_t z = pz;
				if (cube::Zone* zone = LabBridge::ZoneAt(gc, (int)((x / U) >> 8), (int)((y / U) >> 8))) { int zz; uint8_t t; if (BiomeMod::ZoneSurfaceAt(zone, (int)(x / U), (int)(y / U), &zz, &t)) z = (int64_t)(zz + 2) * U; }
				uint64_t g = SpawnNamed(gc, arg, lvl, x, y, z, 0.0f, "Sheep", false);
				Note("LAB: Testmob '" + arg + "' " + (g ? (MobOf(arg) ? "gespawnt (eigene Rasse)." : "als Ersatz (Schaf) gespawnt -- .mob fehlt.") : std::string("konnte nicht spawnen.")));
				break;
			}
			default: break;
		}
	}

	static void UpdateInfo(const std::string& wname, int64_t px, int64_t py, int64_t pz, bool inAether) {
		const int64_t U = 65536;
		Info in; in.game = true; in.realmOk = true; in.inRealm = inAether; in.switching = g_sw.active; in.world = wname;
		if (inAether) { auto it = g_origins.find(wname); if (it != g_origins.end()) in.origin = it->second.name; }
		in.haveRet = g_st.haveRet; in.bronzeDone = g_st.bronzeDone; in.bossAlive = g_boss != 0;
		in.realmX = kCX; in.realmY = kCY;
		in.px = (int)(px / U); in.py = (int)(py / U); in.pz = (int)(pz / U);
		if (inAether) {
			const double dx = kCX - px / (double)U, dy = kCY - py / (double)U;
			in.distRealm = (int)std::hypot(dx, dy); in.dirDeg = (int)std::lround(std::atan2(dy, dx) * 57.29578); if (in.dirDeg < 0) in.dirDeg += 360;
		}
		in.animals = (int)g_animals.size(); in.enemies = (int)g_enemies.size(); in.sentries = (int)g_sentries.size();
		in.zones = (int)c_zones; in.mobFiles = (int)g_mobs.size(); in.foreign = g_foreign; in.last = g_last;
		std::vector<Portal> ps; { Cw::Sperre::Halter l(g_sperre); ps = g_portals; }
		for (const Portal& p : ps) if (p.realm == inAether) in.portals.push_back({ p.x0 + 4, p.y0 + 2, p.z0, p.realm, (int)std::hypot(p.x0 + 4 - px / (double)U, p.y0 + 2 - py / (double)U) });
		std::sort(in.portals.begin(), in.portals.end(), [](const PortalInfo& a, const PortalInfo& b) { return a.dist < b.dist; });
		in.titanChests = (int)c_titanChests;
		if (inAether && g_curSeedOk) {
			const Settings S = Get();
			std::vector<TitanSite> ts; TitanSitesNear(g_curSeed, S, in.px - 3000, in.py - 3000, in.px + 3000, in.py + 3000, ts);
			for (const TitanSite& t : ts) {
				int nt = 0; const uint64_t key = ((uint64_t)(uint32_t)t.cx << 32) | (uint32_t)t.cy;
				auto it = g_camps.find(key); if (it != g_camps.end()) nt = (int)it->second.g.size();
				in.titans.push_back({ t.cx, t.cy, t.top + 1, t.type, (int)std::hypot((double)(t.cx - in.px), (double)(t.cy - in.py)), nt });
			}
			std::sort(in.titans.begin(), in.titans.end(), [](const TitanInfo& a, const TitanInfo& b) { return a.dist < b.dist; });
			if (in.titans.size() > 6) in.titans.resize(6);
		}
		if (in.portals.size() > 12) in.portals.resize(12);
		Cw::Sperre::Halter l(g_sperre); g_info = in;
	}

	void Tick(cube::GameController* gc) {
		if (!gc || !gc->local_player) { Cw::Sperre::Halter l(g_sperre); g_info.game = false; return; }
		int seed = 0; std::string wname; if (!CurWorld(gc, &seed, wname)) return;
		const Settings S = Get();
		const DWORD now = GetTickCount();
		const int64_t U = 65536;
		if (wname != g_worldNow) {                                        // Welt gewechselt: alle Kreaturen sind neu
			g_worldNow = wname; g_animals.clear(); g_enemies.clear(); g_sentries.clear(); g_boss = 0; g_sentriesUp = false; g_hold = false; g_camps.clear();
			{ Cw::Sperre::Halter l(g_sperre); g_portals.clear(); }
		}
		const bool inAether = IsAetherName(wname.c_str());
		g_curSeed = (uint32_t)seed; g_curSeedOk = true;
		LoadOrigins();
		if (inAether) { auto it = g_origins.find(wname); if (it != g_origins.end()) LoadState(StateKey(it->second.seed, it->second.name)); }
		else LoadState(StateKey(seed, wname));
		int64_t px, py, pz; int lvl = 1, cls = 0; if (!PlayerRaw(gc, &px, &py, &pz, &lvl, &cls)) return;
		InterlockedExchange(&g_playerLevel, std::max(1, lvl));
		// laufender Weltwechsel: warten, bis die Zielwelt aufgesetzt ist, dann den Spieler setzen
		if (g_sw.active) {
			if (seed == g_sw.seed && wname == g_sw.name) {
				g_sw.active = false;
				if (g_sw.x || g_sw.y) Hold(gc, g_sw.x, g_sw.y, g_sw.z, 2500);
				Cw::Spiel::Chat(gc, inAether ? L"You arrive in the Aether." : L"You return to the world below.", 0.65f, 0.85f, 1.0f);
				Note("angekommen in '" + wname + "'.");
			} else if (now - g_sw.since > 120000) { g_sw.active = false; Note("Weltwechsel nach '" + g_sw.name + "' dauert zu lange -- abgebrochen."); }
			UpdateInfo(wname, px, py, pz, inAether);
			return;
		}
		if (now - g_lastInfo > 500) { g_lastInfo = now; UpdateInfo(wname, px, py, pz, inAether); }
		// LAB-Befehle
		std::vector<std::pair<int, std::string>> cmds; { Cw::Sperre::Halter l(g_sperre); cmds.swap(g_cmds); }
		if (!cmds.empty()) {
			for (auto& c : cmds) RunCmd(gc, c.first, c.second, S, seed, wname, px, py, pz, inAether, lvl);
			UpdateInfo(wname, px, py, pz, inAether);
			return;
		}
		// Festhalten nach dem Setzen, bis die Zone da ist (sonst faellt man durch die noch leere Insel)
		if (g_hold) {
			const bool zoneOk = LabBridge::ZoneAt(gc, (int)((g_holdX / U) >> 8), (int)((g_holdY / U) >> 8)) != nullptr;
			if (!zoneOk || (int)(now - g_holdUntil) < 0) { SetPlayerRaw(gc, g_holdX, g_holdY, g_holdZ); return; }
			g_hold = false; Effect(gc, g_holdX, g_holdY, g_holdZ);
		}
		if (!S.on && !inAether) return;
		const double bx = px / (double)U, by = py / (double)U, bz = pz / (double)U;
		std::vector<Portal> ps; { Cw::Sperre::Halter l(g_sperre); ps = g_portals; }
		// Funkeln in den Portalen in der Naehe
		if (now - g_lastFx > 2500) {
			g_lastFx = now;
			for (const Portal& p : ps) if (p.realm == inAether && std::fabs(p.x0 + 4 - bx) < 90 && std::fabs(p.y0 + 2 - by) < 90)
				Effects::AddEmitter((float)p.x0 + 4.0f, (float)p.y0 + 2.5f, (float)p.z0 + 4.0f, 0.4f, 0.7f, 1.0f, 2800, 40, 0, 2.2f);
		}
		// Durchschreiten
		if ((int)(now - g_cool) >= 0) {
			for (const Portal& p : ps) {
				if (p.realm != inAether) continue;
				if (bx < p.x0 + 2 || bx > p.x0 + 6 || std::fabs(by - (p.y0 + 2.5)) > 1.4 || bz < p.z0 || bz > p.z0 + 8) continue;
				if (!inAether) {
					Cw::Spiel::Chat(gc, L"You step through the portal into the Aether...", 0.65f, 0.85f, 1.0f);
					GoAether(gc, seed, wname, (int64_t)(p.x0 + 4) * U, (int64_t)(p.y0 - 2) * U, (int64_t)(p.z0 + 2) * U,
					         (int64_t)kCX * U, (int64_t)(kCY + 14) * U, (int64_t)(ArriveTop((uint32_t)AetherSeedFor(seed, wname), S) + 3) * U);
				} else {
					Cw::Spiel::Chat(gc, L"The portal carries you back to the world below.", 0.65f, 0.85f, 1.0f);
					if (!GoBack(gc, wname)) g_cool = now + 4000;
				}
				return;
			}
		}
		if (!inAether) return;
		const uint32_t aseed = (uint32_t)seed;
		// Herunterfallen -> zurueck
		if (bz < S.fallZ && (int)(now - g_cool) >= 0) {
			Cw::Spiel::Chat(gc, L"You fall from the Aether back into the world below.", 0.65f, 0.85f, 1.0f);
			if (!GoBack(gc, wname)) { g_cool = now + 4000; Hold(gc, (int64_t)kCX * U, (int64_t)(kCY + 14) * U, (int64_t)(ArriveTop(aseed, S) + 3) * U, 1500); }
			return;
		}
		// Himmelswelt sauber halten: alles mit Feindlichkeit 1..4, das keine Aether-Rasse (400..499) ist und nicht von
		// hier stammt (wandernde Gruppen World::populateZone, Tierwelt, Biome-II-Regeln), wird entfernt.
		if (now - g_lastGuard > 1000) {
			g_lastGuard = now;
			static MobLab::CreatureInfo buf[256];
			const int n = MobLab::ListCreaturesNear(gc, (int64_t)bx, (int64_t)by, (int64_t)bz, 220, 400, buf, 256);
			auto ours = [&](uint64_t g) {
				if (g == g_boss) return true;
				for (const std::vector<uint64_t>* v : { &g_animals, &g_enemies, &g_sentries }) for (uint64_t x : *v) if (x == g) return true;
				for (auto& kv : g_camps) for (uint64_t x : kv.second.g) if (x == g) return true;
				return false;
			};
			for (int i = 0; i < n; i++) {
				const MobLab::CreatureInfo& c = buf[i];
				if (c.hostility < 1 || c.hostility > 4 || (c.race >= 400 && c.race < 500) || ours(c.guid)) continue;
				if (MobLab::SinkCreature(gc, c.guid)) g_foreign++;
			}
		}
		// Tiere der Himmelswelt (friedlich)
		if (now - g_lastMobs > 2500) {
			g_lastMobs = now; Prune(gc, g_animals);
			const std::vector<std::string> kinds = Split(S.animals);
			int x, y, top;
			const uint32_t hh = H(now, aseed, (uint32_t)g_animals.size(), 5);
			if ((int)g_animals.size() < S.animalMax && !kinds.empty() && FindSpot(aseed, bx, by, hh, S, &x, &y, &top) && LabBridge::ZoneAt(gc, x >> 8, y >> 8)) {
				const std::string& want = kinds[(hh >> 8) % kinds.size()];
				const bool air = want == "aerwhale";
				const int grp = air ? 1 : 1 + (int)((hh >> 20) % 3u);       // Herden: 1..3 Tiere derselben Art
				for (int gi = 0; gi < grp && (int)g_animals.size() < S.animalMax; gi++) {
					const int ox = gi ? (int)((hh >> (gi * 5)) % 7u) - 3 : 0, oy = gi ? (int)((hh >> (gi * 5 + 3)) % 7u) - 3 : 0;
					uint64_t g = SpawnNamed(gc, want, std::max(1, lvl - 2), (int64_t)(x + ox) * U + U / 2, (int64_t)(y + oy) * U + U / 2, (int64_t)(top + (air ? 16 : 3)) * U, 0.0f, "Sheep", true);
					if (g) g_animals.push_back(g);
				}
			}
		}
		// Feinde (Zephyr, Wirbelwind, Cockatrice, Swets)
		if (now - g_lastEnemy > 6000) {
			g_lastEnemy = now; Prune(gc, g_enemies);
			const std::vector<std::string> kinds = Split(S.enemies);
			int x, y, top;
			const uint32_t hh = H(now, aseed, (uint32_t)g_enemies.size(), 0xE4u);
			const bool nearHome = std::hypot(bx - kCX, by - kCY) < 90;              // Ankunft bleibt friedlich
			if (!nearHome && (int)g_enemies.size() < S.enemyMax && !kinds.empty() && FindSpot(aseed, bx, by, hh, S, &x, &y, &top) && LabBridge::ZoneAt(gc, x >> 8, y >> 8)) {
				const std::string& want = kinds[(hh >> 8) % kinds.size()];
				const bool air = want == "zephyr" || want == "wirbelwind";
				uint64_t g = SpawnNamed(gc, want, lvl, (int64_t)x * U + U / 2, (int64_t)y * U + U / 2, (int64_t)(top + (air ? 12 : 3)) * U, 0.0f, "Bat", false);
				if (g) g_enemies.push_back(g);
			}
		}
		// Titanen auf ihren Inseln: beim Naeherkommen (170 Bloecke) 1..titanMax Titanen am Bau, beim Entfernen (600) weg
		if (now - g_lastTitan > 2000) {
			g_lastTitan = now;
			for (int b2 = -1; b2 <= 1; b2++) for (int a2 = -1; a2 <= 1; a2++) {               // gepluenderte Titanen-Truhen merken
				cube::Zone* zn = LabBridge::ZoneAt(gc, ((int)bx >> 8) + a2, ((int)by >> 8) + b2); if (!zn) continue;
				int pos[3 * 32]; const int n = OpenedChestsRaw(zn, pos, 32);
				for (int i = 0; i < n; i++) if (!IsLooted(wname, pos[i * 3], pos[i * 3 + 1], pos[i * 3 + 2])) { MarkLooted(wname, pos[i * 3], pos[i * 3 + 1], pos[i * 3 + 2]); Note("Titanen-Truhe gepluendert bei (" + std::to_string(pos[i * 3]) + ", " + std::to_string(pos[i * 3 + 1]) + ")."); }
			}
			for (auto it = g_camps.begin(); it != g_camps.end(); ) {
				if (std::hypot(bx - it->second.cx, by - it->second.cy) > 600) { SinkAll(gc, it->second.g); it = g_camps.erase(it); }
				else { Prune(gc, it->second.g); ++it; }
			}
			std::vector<TitanSite> sites; TitanSitesNear(aseed, S, (int)bx - 200, (int)by - 200, (int)bx + 200, (int)by + 200, sites);
			static const char* kTitans[] = { "titan-atlas", "titan-hyperion", "titan-kronos", "titan-okeanos", "titan-prometheus" };
			for (const TitanSite& t : sites) {
				const uint64_t key = ((uint64_t)(uint32_t)t.cx << 32) | (uint32_t)t.cy;
				if (g_camps.count(key) || std::hypot(bx - t.cx, by - t.cy) > 170 || S.titanMax <= 0) continue;
				TitanCamp& c = g_camps[key]; c.cx = t.cx; c.cy = t.cy;
				const int n = 1 + (int)(t.h >> 8) % S.titanMax;
				static const int spots[4][2] = { { 0, 0 }, { 0, -70 }, { -30, -66 }, { 30, -66 } };   // Cella-Mitte, vor dem Bau
				for (int i = 0; i < n; i++) {
					const int u = spots[i % 4][0], v = spots[i % 4][1];
					int x, y;
					switch (t.rot) { case 0: x = t.cx + u; y = t.cy + v; break; case 1: x = t.cx - v; y = t.cy + u; break;
					                 case 2: x = t.cx - u; y = t.cy - v; break; default: x = t.cx + v; y = t.cy - u; break; }
					const int zz = t.top + 1 + (i == 0 ? 6 : 0) + 3;
					uint64_t g = SpawnTitan(gc, kTitans[(t.h >> (4 + i * 3)) % 5u], lvl + S.titanLvlPlus, (int64_t)x * U + U / 2, (int64_t)y * U + U / 2, (int64_t)zz * U, S);
					if (g) c.g.push_back(g);
				}
				if (!c.g.empty()) { Cw::Spiel::Chat(gc, L"The ground trembles... Titans dwell on this island.", 0.65f, 0.85f, 1.0f); Note("Titanen-Insel bei (" + std::to_string(t.cx) + ", " + std::to_string(t.cy) + "): " + std::to_string(c.g.size()) + " Titanen."); }
			}
		}
		// Bronze-Dungeon
		if (g_st.bronzeDone) return;
		const int dcx = kDX, dcy = kDY, fz = DungeonTop(aseed, S) + 1;
		const bool inside = std::fabs(bx - dcx) < kDunS / 2 && std::fabs(by - dcy) < kDunS / 2 && bz > fz - 2 && bz < fz + 13;
		if (inside && !g_sentriesUp) {
			g_sentriesUp = true;
			const std::vector<std::string> kinds = Split(S.sentries);
			static const int pts[8][2] = { { -20, -20 }, { 20, -20 }, { -20, 20 }, { 20, 20 }, { 0, -20 }, { 0, 20 }, { 20, 0 }, { -20, 6 } };
			for (int i = 0; i < S.sentryCount && !kinds.empty(); i++) {
				const int k = i % 8, off = (i / 8) * 3;
				uint64_t g = SpawnNamed(gc, kinds[i % kinds.size()], lvl, (int64_t)(dcx + pts[k][0] + off) * U, (int64_t)(dcy + pts[k][1]) * U, (int64_t)(fz + 2) * U, 0.0f, "Rockling", false);
				if (g) g_sentries.push_back(g);
			}
			Cw::Spiel::Chat(gc, L"Sentries of the Bronze Dungeon wake up!", 0.65f, 0.85f, 1.0f);
		}
		if (!inside && g_sentriesUp && std::hypot(bx - dcx, by - dcy) > 160) { g_sentriesUp = false; Prune(gc, g_sentries); }
		const bool bossRoom = std::fabs(bx - dcx) < 8 && std::fabs(by - dcy) < 8 && bz > fz - 2 && bz < fz + 12;
		uint8_t* bc = g_boss ? (uint8_t*)MobLab::CreatureByGuid(gc, g_boss) : nullptr;
		if (!g_boss && bossRoom) {
			g_boss = SpawnNamed(gc, S.boss, lvl + S.bossLvlPlus, (int64_t)dcx * U, (int64_t)(dcy + 3) * U, (int64_t)(fz + 3) * U, S.bossSize > 0 ? S.bossSize : (MobOf(S.boss) ? 0.0f : 2.2f), "Golem", false);
			g_bossHpMin = 1e30f; g_bossHp0 = 0;
			if (g_boss) { Cw::Spiel::Chat(gc, L"The Slider awakens! Defeat the guardian of stone!", 0.65f, 0.85f, 1.0f); if (const MobLab::CustomMob* bm = MobOf(S.boss)) if (bm->ownRace >= 200 && bm->ownRace < 512) g_bossRace[bm->ownRace] = 1; }
			return;
		}
		if (g_boss) {
			const float hp = Cw::Wesen::Hp(bc, -1.0f);
			if (bc && hp > 0.0f) { if (g_bossHp0 <= 0) g_bossHp0 = hp; g_bossHpMin = std::min(g_bossHpMin, hp); return; }
			const bool won = (bc && hp <= 0.0f) || (!bc && g_bossHp0 > 0 && g_bossHpMin < g_bossHp0 * 0.5f);
			g_boss = 0;
			if (!won) return;
			g_st.bronzeDone = true; Save(); Note("Bronze-Dungeon besiegt.");
			if (S.loot) {
				int n = 0; const Items::WeaponDef* ws = Items::Weapons(&n);
				std::vector<const Items::WeaponDef*> mine; for (int i = 0; i < n; i++) if (ws[i].cls == cls) mine.push_back(&ws[i]);
				if (mine.empty()) for (int i = 0; i < n; i++) mine.push_back(&ws[i]);
				if (!mine.empty()) {
					const Items::WeaponDef* w = mine[H(now, aseed, 7, 7) % mine.size()];
					uint8_t it[0x118]; memset(it, 0, sizeof(it));
					it[0] = 3; it[1] = (uint8_t)w->sub; *(uint32_t*)(it + 4) = H(now, aseed, 1, 2); it[0x0C] = 3; it[0x0D] = (uint8_t)w->mat; *(uint16_t*)(it + 0x10) = (uint16_t)std::max(1, lvl);
					Items::GiveItemRaw(gc, it);
				}
			}
			Effect(gc, (int64_t)dcx * U, (int64_t)dcy * U, (int64_t)(fz + 2) * U);
			Cw::Spiel::Chat(gc, S.loot ? L"The Slider crumbles! You found a purple weapon in its remains." : L"The Slider crumbles!", 0.65f, 0.85f, 1.0f);
		}
	}

	std::string Status() {
		size_t np; { Cw::Sperre::Halter l(g_sperre); np = g_portals.size(); }
		return "Aether: Welt '" + g_worldNow + "'" + (IsAetherName(g_worldNow.c_str()) ? " (Himmelswelt)" : "") + ", Portale bekannt " + std::to_string(np) +
		       ", gebaute Himmelszonen " + std::to_string(c_zones) + ", Statuen " + std::to_string(c_statues) + (g_st.bronzeDone ? ", Bronze-Dungeon besiegt" : "");
	}
}
