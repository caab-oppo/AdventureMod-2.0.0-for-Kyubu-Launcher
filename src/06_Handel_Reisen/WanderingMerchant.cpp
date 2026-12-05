#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
#include "07_Netz/NetSpawn.h"
#include "WanderingMerchant.h"
#include "Cw.h"
#include "04_Wesen/MobLab.h"
#include "Vendors.h"
#include <windows.h>
#include <iostream>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

// ===================================================================
// WanderingMerchant.cpp  (aufgeraeumte Fassung, 2026-07-12)
// -------------------------------------------------------------------
// Enthaelt nur noch den funktionierenden Kern:
//   - Auto-Spawn eines wandernden Haendlers (char_class 0x80, native
//     [R]-Talk-Interaktion, +0x1b0/+0x1b4/+0x1b8 Katalog-IDs)
//   - Vendor-Katalog aus der Spieler-Ausruestung (Layout { amount; Item },
//     getrennte Puffer fuer GC+0x800c0c und Kreatur+0x11dc -- siehe
//     Einarbeitung_Haendler_Inventar.md im Hauptordner fuer die 3 Bugfixes)
//   - Zone-Hook (Gebaeude-Anker) + Schild-Experiment
//   - GUID-Tracking-API (TrackEntity/TrackPlayer/TrackMerchant)
// Die frueheren Experimente (native Item-Konstruktion FUN_00595010,
// Session-wares-Injektion, Byte-Vergleichs-Debugtasten K/L/M/N/H/P) sind
// entfernt -- sie waren tote Sackgassen (siehe RE_Notizen_Haendler.md).
// ===================================================================

namespace AdventureMod {

	// 1 Block = 65536 Positionseinheiten (Vector3<int64_t>).
	static const int64_t kBlockUnits = 65536;

	// ---------------------------------------------------------------
	// Haendler-Zustand -- bewusst NICHT in der cube::Creature-Struktur
	// gespeichert, sondern separat im Mod ueber Creature*+GUID verknuepft.
	// ---------------------------------------------------------------
	static bool             g_hasMerchant = false;
	static cube::Creature*  g_merchantPtr = nullptr;
	static uint64_t         g_merchantGuid = 0;

	static const int64_t kZoneSizeBlocks = 256; // zoneCoord = blockCoord / 256 (empirisch)
	static int ComputeZoneCoord(int64_t posUnits) {
		return (int)(posUnits / (kBlockUnits * kZoneSizeBlocks));
	}

	// ---------------------------------------------------------------
	// Adressierung: Ghidra-Adressen sind relativ zu ImageBase 0x400000.
	// Zur Laufzeit reloziert Cube.exe -> immer ueber Cw::Adr() rechnen.
	// ---------------------------------------------------------------

	// ===============================================================
	// Vendor-Katalog
	// ===============================================================
	// Uebernimmt ein getragenes Spieler-Item 1:1 in den Katalog, mit drei
	// Anpassungen:
	//   1. Voxel-Adaptionen nullen (adaption_count/adapted/customization_data)
	//      -- sonst laeuft die native Namens-/Tooltip-Schleife FUN_00598a50
	//      ueber den Puffer hinaus -> Absturz (siehe Doku, Crash-Ursache 2).
	//   2. Powerlevel = Charakterlevel des Spielers.
	//   3. Rarity eine Stufe ueber der aktuell getragenen (max 5).
	// Name/Preis/Icon haengen NUR an category_id/item_id/rarity/material/level,
	// daher sind diese Anpassungen gefahrlos.
	static bool CopyPlayerSlotItem(const Item& playerSlot, uint16_t playerLevel, Item& out) {
		if (playerSlot.category_id == 0 && playerSlot.item_id == 0) return false;
		out = playerSlot; // 1:1-Kopie
		out.adaption_count = 0;
		out.adapted = 0;
		memset(out.customization_data, 0, sizeof(out.customization_data));
		out.level = playerLevel;
		out.rarity = (uint8_t)(playerSlot.rarity < 5 ? playerSlot.rarity + 1 : 5);
		// material NICHT ueberschreiben -- das echte Material des Spieler-Items
		// bleibt erhalten (es bestimmt Modell/Look; frueher faelschlich auf
		// rarity gesetzt -> Rarity 5 wurde zu Material 5 = Obsidian).
		return true;
	}

	// Schreibt den Katalog nach Kreatur+0x11dc (eigener Puffer, Spiel-Allokator).
	// POD-only + CW_TRY (kein C++-Objekt mit Destruktor im Scope, C2712).
	static bool ApplyCustomVendorCatalog(cube::GameController* gc, const Item* itemsData, size_t itemCount) {
		CW_TRY {
			// Puffer 1 -> Kreatur+0x11dc: die QUELLE, aus der FUN_004a2300 beim
			// [R]-Oeffnen nach GC+0x800c0c kopiert (Source of Truth).
			uint32_t srcCatStart = 0, srcCatEnd = 0;
			if (g_hasMerchant && g_merchantPtr) {
				// EIN in sich geschlossener Katalog (eigener Item-Puffer + eigener 1-Kategorie-Puffer, amount = 1 je Slot,
				// Slot { int32 amount; Item } = 0x11C, bewiesen aus FUN_004c2050, Vendor-Modus), Spiel-Allokator
				if (!Cw::Handel::KatalogBauen((const uint8_t*)itemsData, (int)itemCount, nullptr, 1, &srcCatStart, &srcCatEnd)) {
					return false;
				}
				if (!Cw::Handel::KatalogSetzen(g_merchantPtr, srcCatStart, srcCatEnd)) return false;
			}

			// GC+0x800c0c (aktiver Laden) wird NICHT mehr beschrieben: war gerade ein anderer Laden offen, zeigte
			// dessen Fenster danach auf unseren Puffer. Das Spiel kopiert Kreatur+0x11dc beim [R]-Oeffnen selbst.
			(void)gc;
			return true;
		} CW_EXCEPT {
			return false;
		}
	}

	bool BuildCustomVendorCatalog(cube::GameController* gc) {
		if (!gc->local_player) return false;

		auto& eq = gc->local_player->entity_data.equipment;
		uint16_t playerLevel = (uint16_t)gc->local_player->entity_data.level;

		std::vector<Item> items;
		Item tmp;

		auto addSlot = [&](const Item& playerSlot) {
			if (CopyPlayerSlotItem(playerSlot, playerLevel, tmp)) {
				items.push_back(tmp);
			}
		};

		addSlot(eq.right_weapon);
		addSlot(eq.left_weapon);
		addSlot(eq.left_ring);
		addSlot(eq.right_ring);
		addSlot(eq.necklace);
		addSlot(eq.shoulder);
		addSlot(eq.chest);
		addSlot(eq.hands);
		addSlot(eq.feet);
		addSlot(eq.light);

		if (items.empty()) {
			return false;
		}

		return ApplyCustomVendorCatalog(gc, items.data(), items.size());
	}

	// ===============================================================
	// Spawn -- NUR an festen Haendlerposten (2026-10-13)
	// ---------------------------------------------------------------
	// Posten melden: Bergdorf (vor dem Turm), Elfenstadt (Aussichtsbalkon des Mutterbaums),
	// Zwergenstadt (Marktplatz). Es gibt EINEN Haendler; er steht am Posten, der dem Spieler am
	// naechsten ist (< 140 Bloecke). Kein Zufalls-Spawn mehr neben dem Spieler, keine Lebenszeit,
	// keine Schilder in fremden Zonen-Vektoren.
	// Absturz-Ursachen der alten Fassung (behoben):
	//  - g_merchantPtr wurde ohne Pruefung beschrieben (Wegraeumen beim Neusetzen/Ablauf). Hatte das Spiel
	//    die Kreatur inzwischen entfernt, schrieb das in freigegebenen Speicher. Jetzt nur noch ueber die
	//    GUID in der EntitesMap (MobLab::SinkCreature).
	//  - Der Katalog wurde zusaetzlich nach GC+0x800c0c (aktiver Laden) geschrieben -- auch wenn gerade ein
	//    ANDERER Laden offen war. Jetzt nur noch Kreatur+0x11dc; das Spiel kopiert ihn beim [R]-Oeffnen selbst.
	// ===============================================================
	struct MerchantPost { int64_t x, y, z; bool gear; };   // Bloecke (Fuesse); gear = Bergdorf-Haendler (Ausruestung des Spielers, eine Stufe besser)
	static std::vector<MerchantPost> g_posts;
	static DWORD g_lastPostTick = 0, g_lastSpawnTry = 0;
	static bool  g_forceRespawn = false;

	static void RegisterPost(int64_t bx, int64_t by, int64_t bz, bool gear) {
		for (MerchantPost& p : g_posts)
			if (std::llabs(p.x - bx) < 8 && std::llabs(p.y - by) < 8) { p.z = bz; p.gear = gear; return; }
		g_posts.push_back({ bx, by, bz, gear });
		std::cout << "[Haendler] Fester Posten bei (" << bx << "," << by << "," << bz << ") angemeldet ("
		          << g_posts.size() << " Posten)." << std::endl;
	}

	static bool ConfigVillageMerchantSafe(cube::Creature* m) {
		return Cw::Handel::VendorEinrichten(m, cube::util::CharClass::Vendor, 6);
	}
	// Waren: LAB -> Haendler, Rolle "markt" (Strukturen\Haendler\markt.haendler). Leer -> wie frueher die
	// getragene Ausruestung des Spielers.
	// CW_TRY und Objekte mit Destruktor (VendorDef) nicht in derselben Funktion (C2712) -> getrennt
	static bool BuildPlayerCatalogSafe(cube::GameController* gc) {
		CW_TRY { BuildCustomVendorCatalog(gc); return true; }
		CW_EXCEPT { return false; }
	}
	void RegisterMerchantPost(int64_t bx, int64_t by, int64_t bz) { RegisterPost(bx, by, bz, false); }
	static bool BuildCatalogSafe(cube::GameController* gc, bool gear) {
		if (gear) return BuildPlayerCatalogSafe(gc);                  // Bergdorf: urspruenglicher Haendler (Spieler-Ausruestung, Seltenheit +1)
		Vendors::VendorDef d;
		if (g_merchantPtr && Vendors::ForRole("markt", &d) && Vendors::ApplyTo(gc, g_merchantPtr, d)) return true;
		return BuildPlayerCatalogSafe(gc);
	}

	static void SpawnAtPost(cube::GameController* gc, const MerchantPost& p) {
		if (g_hasMerchant) MobLab::SinkCreature(gc, g_merchantGuid);    // nur wenn er per GUID noch existiert
		g_hasMerchant = false; g_merchantPtr = nullptr; g_merchantGuid = 0;
		Vector3<int64_t> pos(p.x * kBlockUnits + kBlockUnits / 2, p.y * kBlockUnits + kBlockUnits / 2, p.z * kBlockUnits);
		cube::Creature* merchant = cube::util::SpawnCreature(
			pos, cube::Creature::Race::HumanMale, cube::util::Hostility::Talkable, /*level=*/1, /*owner_guid=*/0);
		if (!merchant) return;
		ConfigVillageMerchantSafe(merchant);
		g_merchantPtr = merchant;                         // gueltig: gerade erzeugt (nur fuer den Katalog direkt hiernach)
		g_merchantGuid = (uint64_t)merchant->GUID;
		g_hasMerchant = true;
		BuildCatalogSafe(gc, p.gear);
		g_merchantPtr = nullptr;                          // danach NIE mehr direkt benutzen -- immer ueber die GUID
		NetSpawn::MirrorNow(gc);                          // Mehrspieler: sofort zum Server (sonst verwirft das Spiel ihn, 2026-11-17)
		std::cout << "[Haendler] Am Posten (" << p.x << "," << p.y << "," << p.z << ") gesetzt." << std::endl;
	}

	// 2026-11-17 Mehrspieler: der vom Server uebernommene Haendler hat keinen Katalog (das Abbild traegt das Inventar nicht) -> hier
	// nachtragen, nur wenn leer (Einzelspieler: der Katalog ist schon da, nichts passiert).
	static void EnsureWares(cube::GameController* gc, uint64_t guid, bool gear) {
		if (!Cw::Netz::ClientLinked()) return;
		uint8_t* c = MobLab::CreatureInWorld(&gc->world, guid);
		if (!c || Vendors::HasWares(c)) return;
		g_merchantPtr = (cube::Creature*)c;
		const bool ok = BuildCatalogSafe(gc, gear);
		g_merchantPtr = nullptr;
		static int logged = 0;
		if (logged++ < 20) std::cout << "[Haendler] Waren fuer Server-Haendler " << (ok ? "gesetzt." : "NICHT gesetzt.") << std::endl;
	}

	// 2026-11-30: Waren sofort beim Ansprechen (Vendors::InstallShopGuard). true = Katalog da.
	bool WaresForShop(cube::GameController* gc, uint64_t guid) {
		int64_t x, y, z; if (!gc || !MobLab::CreaturePos(gc, guid, &x, &y, &z)) return false;
		x /= kBlockUnits; y /= kBlockUnits; z /= kBlockUnits;
		for (const MerchantPost& p : g_posts) {
			if (std::llabs(p.x - x) > 6 || std::llabs(p.y - y) > 6 || std::llabs(p.z - z) > 6) continue;
			EnsureWares(gc, guid, p.gear);
			uint8_t* c = MobLab::CreatureInWorld(&gc->world, guid);
			return c && Vendors::HasWares(c);
		}
		return false;
	}

	static void Update(cube::GameController* gc) {
		if (!gc || !gc->local_player || g_posts.empty()) return;
		DWORD now = GetTickCount();
		if (now - g_lastPostTick < 2000) return;
		g_lastPostTick = now;
		int64_t px, py, pz;
		if (!Cw::Spiel::SpielerPos(gc, &px, &py, &pz)) return;
		px /= kBlockUnits; py /= kBlockUnits; pz /= kBlockUnits;
		int best = -1; long long bestD = 140LL * 140LL;
		for (size_t i = 0; i < g_posts.size(); i++) {
			long long dx = g_posts[i].x - px, dy = g_posts[i].y - py, d = dx * dx + dy * dy;
			if (d < bestD) { bestD = d; best = (int)i; }
		}
		if (best < 0) { g_forceRespawn = false; return; }
		const MerchantPost& p = g_posts[best];
		// Wer steht schon am Posten (Vendor 0x80, ansprechbar, +-4 Bloecke)?
		uint64_t here[8] = {};
		int n = MobLab::CountCreaturesNear(gc, p.x, p.y, p.z, 4, 6, 0x80, 3, here, 8);
		if (n > 0 && !g_forceRespawn) {
			bool mine = false;
			for (int i = 0; i < n && i < 8; i++) if (g_hasMerchant && here[i] == g_merchantGuid) mine = true;
			if (!mine) { g_merchantGuid = here[0]; g_hasMerchant = true; }
			EnsureWares(gc, g_merchantGuid, p.gear);
			for (int i = 0; i < n && i < 8; i++)
				if (here[i] != g_merchantGuid && MobLab::SinkCreature(gc, here[i]))
					std::cout << "[Haendler] Doppelten Haendler am Posten entfernt." << std::endl;
			return;
		}
		// Mehrspieler: das Abbild ist unterwegs (Antwort hoechstens 5 s) -> nicht gleich einen zweiten setzen.
		if (g_hasMerchant && !g_forceRespawn && Cw::Netz::ClientLinked() && NetSpawn::Pending(g_merchantGuid)) return;
		// Unser Haendler lebt noch woanders und der Spieler steht bei ihm (< 60 Bloecke) -> nicht wegholen.
		if (g_hasMerchant && !g_forceRespawn) {
			int64_t mx, my, mz;
			if (MobLab::CreaturePos(gc, g_merchantGuid, &mx, &my, &mz)) {
				double dx = (double)(mx / kBlockUnits - px), dy = (double)(my / kBlockUnits - py);
				if (dx * dx + dy * dy < 60.0 * 60.0) return;
			}
		}
		if (!g_forceRespawn && now - g_lastSpawnTry < 20000) return;   // hoechstens alle 20 s
		cube::Zone* z = Cw::Welt::HoleZone(&gc->world, (int)(p.x >> 8), (int)(p.y >> 8));
		if (!z) return;                                              // Zone noch nicht geladen
		g_lastSpawnTry = now;
		g_forceRespawn = false;
		SpawnAtPost(gc, p);
	}

	// LAB-Knopf: Haendler am naechsten festen Posten neu setzen (nur in < 140 Bloecken).
	void ForceSpawn(cube::GameController* gc) {
		(void)gc;
		g_forceRespawn = true;
		g_lastPostTick = 0;
		if (g_posts.empty()) std::cout << "[Haendler] Kein fester Posten bekannt (Bergdorf, Elfen- oder Zwergenstadt besuchen)." << std::endl;
	}

	// Alte Schnittstelle: meldet nur noch den Posten an, gesetzt wird im Tick.
	void SpawnMerchantAt(cube::GameController* gc, Vector3<int64_t> pos) {
		(void)gc;
		RegisterPost(pos.X / kBlockUnits, pos.Y / kBlockUnits, pos.Z / kBlockUnits, true);   // Bergdorf: Ausruestungs-Katalog wie frueher
	}

	// ===============================================================
	// GUID-Tracking-API (Basis fuer spaeteres Quest-/NPC-Tracking)
	// ===============================================================
	static WorldCoord MakeWorldCoord(const Vector3<int64_t>& raw) {
		WorldCoord c;
		c.raw = raw;
		c.blockX = raw.X / kBlockUnits;
		c.blockY = raw.Y / kBlockUnits;
		c.blockZ = raw.Z / kBlockUnits;
		c.zoneX = ComputeZoneCoord(raw.X);
		c.zoneY = ComputeZoneCoord(raw.Y);
		return c;
	}

	// Sucht eine Kreatur per GUID. Schnellpfade fuer Spieler und eigenen
	// Haendler; sonst iterative BST-Suche in gc->world.EntitesMap
	// (MSVCBinCompat::map<uint64_t, Creature*>). SEH-abgesichert, da die
	// Map zur Laufzeit vom Spiel veraendert werden kann.
	static cube::Creature* FindCreatureByGuid(cube::GameController* gc, uint64_t guid) {
		if (!gc) return nullptr;
		if (gc->local_player && (uint64_t)gc->local_player->GUID == guid) return gc->local_player;
		CW_TRY {
			auto* entMap = gc->world.EntitesMap;
			if (!entMap) return nullptr;
			const uint64_t m = NetSpawn::Remap(guid);                 // Mehrspieler: Wesen kommt vom Server
			if (m != guid) { cube::Creature* c = entMap->Find(m); if (c) return c; }
			return entMap->Find(guid);
		} CW_EXCEPT {
			return nullptr;
		}
	}

	// Kernfunktion: verfolgt eine beliebige Entity per GUID und liefert
	// Weltposition (roh + Block + Zone) sowie die Distanz zum Spieler.
	TrackResult TrackEntity(cube::GameController* gc, uint64_t guid) {
		TrackResult r;
		r.found = false;
		r.guid = guid;
		r.distanceBlocks = -1.0;
		memset(&r.pos, 0, sizeof(r.pos));

		cube::Creature* c = FindCreatureByGuid(gc, guid);
		if (!c) return r;

		int64_t ex, ey, ez;
		if (!Cw::Wesen::Pos(c, &ex, &ey, &ez)) return r;
		r.pos = MakeWorldCoord(Vector3<int64_t>(ex, ey, ez));
		r.found = true;

		if (gc && gc->local_player) {
			int64_t px, py, pz;
			if (Cw::Spiel::SpielerPos(gc, &px, &py, &pz)) {
				double dx = (double)(ex - px) / (double)kBlockUnits;
				double dy = (double)(ey - py) / (double)kBlockUnits;
				double dz = (double)(ez - pz) / (double)kBlockUnits;
				r.distanceBlocks = std::sqrt(dx * dx + dy * dy + dz * dz);
			}
		}
		return r;
	}

	TrackResult TrackPlayer(cube::GameController* gc) {
		TrackResult r;
		r.found = false; r.guid = 0; r.distanceBlocks = 0.0;
		memset(&r.pos, 0, sizeof(r.pos));
		if (!gc || !gc->local_player) return r;
		return TrackEntity(gc, (uint64_t)gc->local_player->GUID);
	}

	TrackResult TrackMerchant(cube::GameController* gc) {
		TrackResult r;
		r.found = false; r.guid = 0; r.distanceBlocks = -1.0;
		memset(&r.pos, 0, sizeof(r.pos));
		if (!g_hasMerchant) return r;
		return TrackEntity(gc, g_merchantGuid);
	}

	uint64_t GetMerchantGuid() {
		return (g_hasMerchant ? g_merchantGuid : 0);
	}

	// ===============================================================
	// Framework-Anbindung
	// ===============================================================
	class WanderingMerchantMod : public Cw::Baustein {
	public:
		void OnGameTick(cube::GameController* gc) override { Update(gc); }   // kein Zufalls-Spawn mehr -- nur feste Posten
	};

	static WanderingMerchantMod g_wanderingMerchantMod;

	void RegisterWithFramework() {
		Cw::Anmelden(&g_wanderingMerchantMod);
	}

}
