#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// ==========================================================================
// Spieltakt.cpp -- was der AdventureMod in jedem Bild tut (Client).
// Frueher im D3D9-EndScene-Hook von main.cpp; jetzt ruft kyubu den Takt kurz
// vor Present (Ereignis render.overlay, ueber Cw::Takt::BeiBild).
// Tasten:
//   [R]   natives Talk-/Shop-Menue (Spiel-eigen); an der Werkbank der Dorf-Schmiede GemForge
//   [F9]  Anzeige unten rechts: Koordinaten, Biom, angehakte Strukturen (Tracking.cpp)
//   [F10] LAB-Fenster ein/aus
// Nur in der Entwicklungsfassung (Option "entwicklung" in kyubu\config\adventuremod.toml):
//   [L] Labor-/Test-Menue und die STRG-Tasten (Haendler spawnen, Scanner, GemForge-Hilfstasten).
// ==========================================================================
#include <windows.h>
#include <cstdio>
#include <iostream>
#include <string>
#include "Cw.h"
#include <d3d9.h>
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
#include "Einstieg.h"
#include <d3d9.h>

static bool g_cheats_enabled = false;
static bool g_lab_open = false;

// Vom LAB-Fenster aus aufrufbar (Knopf "Tracking-Anzeige [F9]").
void AdventureMain_ToggleTracking() { g_cheats_enabled = !g_cheats_enabled; }

// ALLE Spiel-Hotkeys laufen hierueber. GetAsyncKeyState ist GLOBAL -- es meldet
// Tasten auch dann, wenn ein anderes Fenster den Fokus hat. Solange das LAB-
// Fenster vorne ist, gehoeren die Tasten ihm: sonst loeste z.B. Strg+X beim
// Ausschneiden im LAB-Suchfeld "Extra-Cubes verwerfen" aus. Ebenso, wenn ein ganz anderes Programm (z.B. Visual Studio)
// vorne ist: Tasten zaehlen nur, solange das Vordergrundfenster zu DIESEM Prozess gehoert.
static bool KeyAny(int vk) {                       // F9/F10: auch in Menues (nur nicht im LAB / beim Tippen)
	{ HWND fg = GetForegroundWindow(); DWORD pid = 0; if (fg) GetWindowThreadProcessId(fg, &pid); if (pid != GetCurrentProcessId()) return false; }
	if (LabWindow::IsForeground()) return false;
	if (NativeUi::Typing()) return false;            // Runenstein-Name wird getippt (Eingabefenster im Spielstil)
	return (GetAsyncKeyState(vk) & 0x8000) != 0;
}
// 2026-10-29: Spieltasten nur im laufenden Spiel -- nicht in Menue-Bildschirmen (Welt erstellen ...), nicht bei offener
// Chatzeile, nicht solange die Spielerzone noch erzeugt wird (NativeUi::PlayInput, je Bild in Hooked_EndScene).
static bool Key(int vk) {
	if (!NativeUi::PlayInputCached()) return false;
	return KeyAny(vk);
}
// Tastenflanke: Hit() ist genau in dem Bild wahr, in dem die Taste (oder Kombination) neu gedrueckt wurde.
// Verwendung: static KeyEdge k; if (k.Hit(Key(VK_CONTROL) && Key('1'))) { ... }
struct KeyEdge {
	bool down = false;
	bool Hit(bool now) { const bool hit = now && !down; down = now; return hit; }
};

// ---------------------------------------------------------------------
// SEH-Isolation (MSVC C2712: CW_TRY darf nicht im selben Frame wie Objekte
// mit Destruktor stehen -- Hooked_EndScene hat ein std::string-Local).
// ---------------------------------------------------------------------
// LAB-Auftraege (Fenster-Thread -> Spielthread). Eigene SEH-Huelle wie oben.
static void SafeLabDrain(cube::GameController* gc) {
	CW_TRY {
		LabBridge::Drain(gc);
	} CW_EXCEPT {
		std::cout << "[LAB] FEHLER: Drain abgestuerzt (SEH abgefangen)." << std::endl;
	}
}

// Leistungsbericht fuer den Logger (gemeinsamer Speicher), etwa einmal je Sekunde.
static void PublishPerfText() {
	static Cw::Drossel drossel;
	if (!drossel.Bereit(1000)) return;
	std::string t = PerfTweaks::Report();
	BiomeMod::Status s = BiomeMod::GetStatus();
	char b[400];
	snprintf(b, sizeof(b), "Biome: %s, %d aktiv, hier %s | Zonen geschmueckt %ld (wartend %ld), Pflanzen %ld, Dungeons %ld, Minen %ld | eigene Mobs verfolgt %d\r\n",
	          BiomeMod::IsEnabled() ? "AN" : "AUS", s.biomes, s.hereBiome ? s.hereName.c_str() : "-", s.zonesDecorated, s.queue,
	          s.plantsPlaced, s.dungeonsPlaced, s.minesCarved, s.mobsTracked);
	t += b;
	Cw::Leistung::Bericht(t.c_str());
}
static void SafePublishPerf() {
	CW_TRY { PublishPerfText(); } CW_EXCEPT {}
}

static void SafeBatchHotkey(cube::GameController* gc) { CW_TRY { BatchActions::Hotkey(gc, "Tastaturabfrage im Spieltakt"); } CW_EXCEPT { std::cout << "[Serie] FEHLER: Taste abgestuerzt (SEH abgefangen)." << std::endl; } }
static void SafeBatchTick(cube::GameController* gc, bool umschalt) { CW_TRY { BatchActions::Frame(gc, umschalt); } CW_EXCEPT { std::cout << "[Serie] FEHLER: Takt abgestuerzt (SEH abgefangen), Serie beendet." << std::endl; } }
static void SafeRecipesTick(cube::GameController* gc) {
	CW_TRY { Recipes::Tick(gc); } CW_EXCEPT {}
	CW_TRY { Effects::Tick(gc); } CW_EXCEPT {}
	CW_TRY { Items::Tick(gc); } CW_EXCEPT {}
	CW_TRY { City::Tick(gc); } CW_EXCEPT {}
	CW_TRY { Bergdorf::Tick(gc); } CW_EXCEPT {}        // Bergdorf: Taxi-Posten, Bewohner
	CW_TRY { Skills::Tick(gc); } CW_EXCEPT {}
	CW_TRY { Temples::Tick(gc); } CW_EXCEPT {}
	CW_TRY { Dungeons::Tick(gc); } CW_EXCEPT {}
	CW_TRY { Boat::Tick(gc); } CW_EXCEPT {}
	CW_TRY { ZoneSplit::Tick(gc); } CW_EXCEPT {}
	CW_TRY { MobLab::FlightTick(gc); } CW_EXCEPT {}
	CW_TRY { MobLab::SwimTick(gc); } CW_EXCEPT {}
	CW_TRY { MobLab::SolidTick(gc); } CW_EXCEPT {}
	CW_TRY { MobLab::ModCreatureTick(gc); } CW_EXCEPT {}
	CW_TRY { MobLab::PetSkinTick(gc); } CW_EXCEPT {}
	CW_TRY { Wildlife::Tick(gc); } CW_EXCEPT {}
	CW_TRY { Quests::Tick(gc); } CW_EXCEPT {}          // Questsystem (Spielthread)
	CW_TRY { Aether::Tick(gc); } CW_EXCEPT {}          // Himmelswelt: Portale, Rueckfall, Dungeon
}
// Skill-Leiste (unten rechts). Eigene SEH-Huelle: Hooked_EndScene hat Objekte mit Destruktor.
static void TrackingInto(cube::GameController* gc, std::string* out) { *out = Tracking::Text(gc); }
static bool TrackingTextSeh(cube::GameController* gc, std::string* out) {
	CW_TRY { TrackingInto(gc, out); return true; } CW_EXCEPT { return false; }   // C2712: kein Objekt hier
}
static std::string SafeTrackingText(cube::GameController* gc) { std::string s; if (!TrackingTextSeh(gc, &s)) s.clear(); return s; }
// 2026-10-29: ohne D3DX -- Schrift = Textknoten des Spiels (NativeUi::Hud*), keine Skill-Leiste/Effekt-Kaestchen mehr.
static void SafeSkillsHud(LPDIRECT3DDEVICE9 dev, int w, int h) {
	cube::GameController* gc = cube::GetGameController();
	CW_TRY { Skills::DrawHud(gc, w, h); } CW_EXCEPT {}
	CW_TRY { MapMarkers::Draw(gc, dev, w, h); } CW_EXCEPT {}
	CW_TRY { RegionExplorer::Draw(gc, dev, w, h); } CW_EXCEPT {}   // Regionen-Liste auf der Karte
	CW_TRY { InventorySort::Tick(gc); } CW_EXCEPT {}           // Rucksack nach Art ordnen
	CW_TRY { Quests::DrawHud(gc, w, h); } CW_EXCEPT {}       // aktive Auftraege oben rechts
}
static void SafeHud(cube::GameController* gc, int step) {
	CW_TRY { if (step == 0) NativeUi::HudBegin(gc); else if (step == 1) NativeUi::HudEnd(gc); else NativeUi::HudHideAll(); } CW_EXCEPT {}
}

static void SafePerfTick(cube::GameController* gc) {
	SafeRecipesTick(gc);
	SafePublishPerf();
	CW_TRY {
		PerfTweaks::Tick(gc);
	} CW_EXCEPT {
		std::cout << "[Leistung] FEHLER: Tick abgestuerzt (SEH abgefangen)." << std::endl;
	}
}

static void SafeDispatchGameTick(cube::GameController* gc) {
	CW_TRY { Cw::Netz::PumpClient(); } CW_EXCEPT {}   // Mod-Kanal: empfangene Pakete zustellen
	CW_TRY { NetSpawn::ClientTick(gc); } CW_EXCEPT {}   // neue lokale Mod-Wesen an den Server
	CW_TRY { LabNet::ClientTick(gc); } CW_EXCEPT {}   // LAB-Bauten vom Server (2026-11-16)
	CW_TRY {
		Cw::Takt::Bild(gc);
	} CW_EXCEPT {
		std::cout << "[AdventureMod] FEHLER: DispatchGameTick() abgestuerzt (SEH abgefangen) in Baustein '"
			<< Cw::Takt::AktuellerBaustein() << "' -- Spiel laeuft weiter." << std::endl;
	}
}


// F9-Anzeige unten rechts: Widget des SDK (Cw::Anzeige), sonst alter Weg (HudText) mit der Fenstergroesse des Spiels.
static void TrackingUntenRechts(cube::GameController* gc, const std::string& t, bool kopfzeile) {
	if (t.empty()) return;
	Cw::Anzeige::Stil st; st.kopfzeile = kopfzeile;
	if (Cw::Anzeige::Block(Cw::Anzeige::Ecke::UntenRechts, t, st)) return;
	float sw = 0, sh = 0;
	if (NativeUi::ScreenSize(gc, &sw, &sh))
		NativeUi::HudText(gc, t, sw - 12.0f - 6.0f, sh - 12.0f - 18.0f * (float)NativeUi::HudLines(t), 2);
}

// --- Spieltakt: jedes Bild kurz vor Present (kyubu render.overlay, frueher D3D9-EndScene-Hook) ---
void Spieltakt(void* device, uint32_t, uint32_t) {
	LPDIRECT3DDEVICE9 pDevice = (LPDIRECT3DDEVICE9)device;
	Cw::Leistung::Herzschlag(Cw::Leistung::BEAT_GAME);

	auto gc = cube::GetGameController();
	if (gc && gc->local_player) {
		NativeUi::PlayInput(gc);                                  // Spieltasten erlaubt? (Menues, Chat, Welterzeugung)

		D3DVIEWPORT9 vp; pDevice->GetViewport(&vp);
		NativeUi::HudRef((int)vp.Width, (int)vp.Height);
		SafeHud(gc, 0);                                           // Schrift des Spiels: Zeilen dieses Bildes beginnen

		// --- ADVENTURE-MOD-FRAMEWORK (OnInitialize einmalig + OnGameTick) ---
		SafeDispatchGameTick(gc);

		// --- LAB: Auftraege aus dem zweiten Fenster auf DIESEM Thread ausfuehren ---
		LabBridge::SetOverlayFlags(g_cheats_enabled, false);
		SafeLabDrain(gc);

		// --- Karte & Leistung: adaptive Pausen, Patches nachfuehren, Messung ---
		SafePerfTick(gc);

		// --- [F10]: LAB-Fenster ein/aus ---
		static KeyEdge f10_pressed;
		if (f10_pressed.Hit(KeyAny(VK_F10))) { LabWindow::Toggle(); }

		// --- [Strg+Umschalt+H]: Mehrfach-Herstellen (BatchActions): startet eine Serie (so viele Runden wie moeglich) oder bricht sie ab ---
		// Bewusst KeyAny statt Key: Key() waere im Herstellfenster falsch (PlayInput faellt bei Fokus-Widgets aus). Die Chatzeile prueft
		// BatchActions::Hotkey (mit Protokollzeile). Zweiter Weg unabhaengig von GetAsyncKeyState: Tastenhoerer im Hook handleKeyDown
		// (BatchActions::OnKey). Der Chatbefehl /serie [n] geht ueber Cw::Befehle; Umschalt + Herstellen erkennt BatchActions::Frame.
		static KeyEdge batch_pressed;
		const bool umschalt = KeyAny(VK_SHIFT);
		if (batch_pressed.Hit(KeyAny(VK_CONTROL) && umschalt && KeyAny('H'))) SafeBatchHotkey(gc);
		SafeBatchTick(gc, umschalt);                              // Zustandsautomat der Serie, Umschalt + Herstellen, Hinweiszeile (je Bild)

		// --- [F9]: Tracking-Anzeige ein/aus ---
		static bool f9_pressed = false;
		if (KeyAny(VK_F9)) {
			if (!f9_pressed) {
				f9_pressed = true;
				g_cheats_enabled = !g_cheats_enabled;
				// std::cout << "[Tracking] Anzeige " << (g_cheats_enabled ? "AN" : "AUS") << std::endl;
			}
		}
		else { f9_pressed = false; }

		// --- [F9]: unten rechts (Veroeffentlichung): Koordinaten, Biom, angehakte Strukturen (Tracking.cpp) ---
		// Gezeichnet vom Widget des SDK (Cw::Anzeige: kleine Schrift, Fenstergroesse aus dem Zeichen-Rueckruf). Faellt es aus,
		// der alte Weg (HudText) mit der Fenstergroesse des Spiels statt des Viewports.
		const bool imSpiel = NativeUi::InGame(gc);
		// 2026-12-01: beide Fassungen (Veroeffentlichung und Entwicklung) stehen unten rechts (Wunsch Sim).
		if (!imSpiel || !g_cheats_enabled) Cw::Anzeige::Aus(Cw::Anzeige::Ecke::UntenRechts);
		Cw::Anzeige::Aus(Cw::Anzeige::Ecke::ObenLinks);
		if (imSpiel && !Entwicklung() && g_cheats_enabled) TrackingUntenRechts(gc, SafeTrackingText(gc), false);
		SafeSkillsHud(pDevice, (int)vp.Width, (int)vp.Height);
		if (imSpiel && Entwicklung() && g_cheats_enabled) {
			AdventureMod::TrackResult player = AdventureMod::TrackPlayer(gc);
			AdventureMod::TrackResult merchant = AdventureMod::TrackMerchant(gc);

			char linebuf[256];
			std::string overlay = "--- Tracking (F9 zum Ausschalten) ---\n";

			if (player.found) {
				snprintf(linebuf, sizeof(linebuf), "Spieler   Block (%lld, %lld, %lld)   Zone (%d, %d)\n",
					(long long)player.pos.blockX, (long long)player.pos.blockY, (long long)player.pos.blockZ,
					player.pos.zoneX, player.pos.zoneY);
				overlay += linebuf;
			}

			if (merchant.found) {
				snprintf(linebuf, sizeof(linebuf), "Haendler  Block (%lld, %lld, %lld)   Zone (%d, %d)   Entfernung %.1f Bloecke\n",
					(long long)merchant.pos.blockX, (long long)merchant.pos.blockY, (long long)merchant.pos.blockZ,
					merchant.pos.zoneX, merchant.pos.zoneY, merchant.distanceBlocks);
				overlay += linebuf;
			}
			else {
				overlay += "Haendler  kein aktiver Haendler\n";
			}

			// Bergdoerfer (auffindbar machen)
			MountainVillage::AppendTracking(gc, overlay);
			overlay += BiomeMod::TrackingText(gc);             // eigene Biome (Seed-Rechner)

			TrackingUntenRechts(gc, overlay, true);
		}

		// --- [L]: Labor-/Test-Menue ein/aus ---
		static bool l_pressed = false;
		if (Entwicklung() && Key(0x4C)) { // 'L' (Veroeffentlichung: aus)
			if (!l_pressed) {
				l_pressed = true;
				g_lab_open = !g_lab_open;
			}
		}
		else { l_pressed = false; }

		if (Entwicklung() && g_lab_open) {
			char labbuf[512]; // gross genug fuer alle Menuezeilen (sprintf_s bricht sonst hart ab)
			snprintf(labbuf, sizeof(labbuf),
				"=== LABOR-MENUE (L schliesst) ===\n"
				"[STRG+1] Haendler spawnen\n"
				"[STRG+2] Test-Zwerg bei mir spawnen (Flag-Test)\n"

				"[STRG+9] Persistenz-Marker setzen (Test der Welt-DB)\n"
				"[STRG+0] Bergflughafen bauen (eigenes Dorf, an deiner Position)\n"
				"[STRG+P] Native-Deko-Prop-Test\n"
				"[F10]    LAB-Fenster ein/aus (alles hier + Struktur-Editor)");
			NativeUi::HudText(gc, labbuf, 10.0f, 390.0f, 0);

			// [1] Haendler spawnen
			static bool lab1_pressed = false;
			if (Key(VK_CONTROL) && Key('1')) {
				if (!lab1_pressed) {
					lab1_pressed = true;
					AdventureMod::ForceSpawn(gc);
				}
			}
			else { lab1_pressed = false; }

			// [2] Test-Zwerg an der Spielerposition spawnen (Flag-Test in MakeVillager)
				static KeyEdge lab2_pressed;
				if (lab2_pressed.Hit(Key(VK_CONTROL) && Key('2'))) { MountainVillage::SpawnTestDwarfAtPlayer(gc); }

				// [3] Inventar-Dump (Kauf-Diagnose fuer das Luftschiff-Taxi)

				// [6] frueher Ozean-Weltgen (OceanContent) -- entfernt 2026-10-16, Tiere kommen ueber die Tierwelt

				// [7] Machbarkeitsprobe: laesst sich ein natives Hausteil setzen?
				// Reine Vorpruefung, ruft noch nichts im Spiel auf.
				static KeyEdge lab7_pressed;
				if (lab7_pressed.Hit(Key(VK_CONTROL) && Key('7'))) { NativeHouseProbe::Probe(gc); }

				// [8] Modell-Browser: naechste zehn Modelle als Reihe vor den Spieler.
				static KeyEdge lab8_pressed;
				if (lab8_pressed.Hit(Key(VK_CONTROL) && Key('8'))) { NativeHouseProbe::BrowseModels(gc); }

				// [J] SCANNER: Bauten im Umkreis erfassen -> HausScan.txt.
				// Radius 40 erfasst genau ein Haus; mehrfach druecken haengt an.
				static KeyEdge labJ_pressed;
				if (labJ_pressed.Hit(Key(VK_CONTROL) && Key('J'))) { NativeHouseProbe::ScanArea(gc, 40); }

				// [Y] placeStructure-Argumente durchschalten + Testhaus setzen.
				static KeyEdge labY_pressed;
				if (labY_pressed.Hit(Key(VK_CONTROL) && Key('Y'))) { NativeHouseProbe::CycleArgs(gc); }

				// [L] Registry als Textdatei ausgeben (ModelRegistry.txt).
				static KeyEdge labL_pressed;
				if (labL_pressed.Hit(Key(VK_CONTROL) && Key('L'))) { NativeHouseProbe::DumpRegistry(gc); }

				// [O] Modell-Browser auf einen bestimmten Index zuruecksetzen.
				static KeyEdge labO_pressed;
				if (labO_pressed.Hit(Key(VK_CONTROL) && Key('O'))) { NativeHouseProbe::ResetBrowse(0x839); }

				// [T] Objekt-Tester: naechster Objekttyp, 40 Bloecke in +X.
				static KeyEdge labT_pressed;
				if (labT_pressed.Hit(Key(VK_CONTROL) && Key('T'))) { MountainVillage::ObjectTester(gc); }

				// [H] BLOCKSCAN: Hausschale als Voxel erfassen -> HausBloecke.txt.
				// Radius 22, z -4..+28 deckt ein zweigeschossiges Haus ab.
				static KeyEdge labH_pressed;
				if (labH_pressed.Hit(Key(VK_CONTROL) && Key('H'))) { MountainVillage::ScanBlocksAtPlayer(gc, 22, -4, 28); }

				// [G] Blockscan-Datei leeren.
				static KeyEdge labG_pressed;
				if (labG_pressed.Hit(Key(VK_CONTROL) && Key('G'))) { MountainVillage::ResetBlockScan(); }

				// [K] Scan-Datei leeren (neu anfangen).
				static KeyEdge labK_pressed;
				if (labK_pressed.Hit(Key(VK_CONTROL) && Key('K'))) { NativeHouseProbe::ResetScan(); }

			// [9] Persistenz-Marker-Test: setzt EINEN Block persistent (0x14-Record + zone dirty). BACKUP!
			static KeyEdge lab9_pressed;
			if (lab9_pressed.Hit(Key(VK_CONTROL) && Key('9'))) { MountainVillage::PersistMarkerAtPlayer(gc); }

			// [0] Bergflughafen / eigenes Dorf an der Spielerposition bauen
			static KeyEdge lab0_pressed;
			if (lab0_pressed.Hit(Key(VK_CONTROL) && Key('0'))) { MountainVillage::BuildAtPlayer(gc); }

			// [P] Weg-1-Test: native Deko-Props an die Zone anhaengen -> rendern sie?
			static KeyEdge labP_pressed;
			if (labP_pressed.Hit(Key(VK_CONTROL) && Key('P'))) { MountainVillage::PropTestAtPlayer(gc); }

			// [R] Schmied: nahe dem Schmied -> Waffen-Customization-UI oeffnen (native Interakt-Taste).
			static KeyEdge labR_pressed;
			if (labR_pressed.Hit(Key('R'))) { /* Schmied entfernt -- [R] ist wieder das native Menue */ }

			// GemForge: Cubes werden an der NATIVEN Customization Bench gesetzt
			// (Schmied -> [R] -> Cube im Vorrat waehlen -> auf die Waffe klicken).
			// Hier nur zwei Hilfstasten.
			{
				bool ctrl = Key(VK_CONTROL) != 0;
				// STRG+B: angelegte Waffe (erneut) an die offene Bench binden.
				static KeyEdge gfB_pressed;
				if (gfB_pressed.Hit(ctrl && Key('B'))) { GemForge::BindEquippedWeaponToBench(gc); }
				// STRG+UMSCHALT+X: Extra-Cubes (>nativ) der angelegten Waffe verwerfen -- nur an der offenen Bench.
				static KeyEdge gfX_pressed;
				if (gfX_pressed.Hit(ctrl && Key(VK_SHIFT) && Key('X'))) {
					if (GemForge::BenchOpen()) GemForge::ClearExtras(gc);
					else std::cout << "[GemForge] Strg+Umschalt+X wirkt nur an der offenen Werkbank." << std::endl;
				}
				// STRG+I: Bench-Zustand auslesen (Vorrat, Auswahl, Trefferpunkt, Material-IDs).
				static KeyEdge gfI_pressed;
				if (gfI_pressed.Hit(ctrl && Key('I'))) { GemForge::DumpBenchState(gc); }
				// STRG+U: kompletter Inventar-Scan (Kategorien, Material-IDs, Level).
				static KeyEdge gfU_pressed;
				if (gfU_pressed.Hit(ctrl && Key('U'))) { GemForge::DumpInventory(gc); }
// STRG+4: Edelstein-Zutaten in setzbare Cubes umwandeln.
				static KeyEdge gf4_pressed;
				if (gf4_pressed.Hit(ctrl && Key('4'))) { GemForge::ToggleGemSupply(); }
			}
		}

		SafeHud(gc, 1);                                           // ungenutzte Zeilen ausblenden
	} // Ende "if (gc && gc->local_player)"
	else SafeHud(nullptr, 2);

}

