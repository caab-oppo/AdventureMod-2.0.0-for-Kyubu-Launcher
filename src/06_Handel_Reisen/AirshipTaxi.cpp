#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
#include "AirshipTaxi.h"
#include "Cw.h"
#include "AirshipSpawner.h"
#include "03_Bauwerke/MountainVillage.h"
#include "04_Wesen/MobLab.h"
#include "09_Lab/LabBridge.h"
#include "05_Spiel/Items.h"
#include "09_Lab/LabStructure.h"
#include "Vendors.h"
#include <fstream>
#include <string>
#include <windows.h>
#include <iostream>
#include <vector>
#include <cstring>
#include <cstdint>
#include <algorithm>
#include <cstdlib>

// ===================================================================
// AirshipTaxi.cpp -- Turm-Vendor + Luftschiff-Taxi zwischen Bergdoerfern.
// Ablauf:
//   1) Dorfbau -> OnVillageBuilt: Vendor-NPC aufs Turmdach, 4-Item-Katalog
//      (Nord/Ost/Sued/West), jede Ware mit einem Richtungs-Marker im Item.
//   2) Spieler spricht NPC an -> Shop kopiert unseren Katalog nach GC+0x800c0c.
//      Wir erkennen den Marker -> Schiff dockt am Turm an (AirshipSpawner::DockAt).
//   3) Spieler kauft eine Ware -> Menge dieser Richtung sinkt -> Depart:
//      Zieldorf via MountainVillage::NextVillageInDirection, Abflug ~10s spaeter.
// Katalog-Layout (aus RE_Notizen_Haendler): Slot = { int32 amount; Item item }
// = 0x11C Byte; amount @slot+0, Item @slot+4. Vendor-Vektor an Creature+0x11dc
// (start/end/cap) bzw. aktiver Shop an GC+0x800c0c/0x800c10/0x800c14.
// ===================================================================

namespace AirshipTaxi {

	static const int64_t kU = 65536;          // Positionseinheiten je Block
	static const int     kTowerHeight = 40;   // = PlanTower height -> Dach bei deckZ+40
	static const int32_t kMarkerBase  = 0x5A110000; // "SAIL" | dir in Item.field_8
	static const DWORD   kBoardDelayMs = 10000;     // ~10 s nach Kauf abfliegen
	static const int     kNpcNearBlocks = 34;       // Overlay/Poll-Reichweite

	struct TaxiPost {
		int cx, cy, deckZ;        // Dorfmitte + Deckhoehe (Block)
		int topZ;                 // Turm-Dachhoehe = deckZ + kTowerHeight
		int npcX, npcY, npcZ;     // NPC-Standort (Block)
		int dockX, dockY, dockZ;  // Anlege-Position des Schiffs (ueber dem +X-Steg)
		uint64_t npcGuid;
		cube::Creature* npcPtr;
		bool spawned;
		int race;                 // Rasse des NPC (Stadt: Elf/Zwerg, Bergdorf: Mensch)
		DWORD lastTry;
	};
	static std::vector<TaxiPost> g_posts;

	// Kauf-Poll-Zustand.
	static int  g_prevPlayer[4] = { -1,-1,-1,-1 }; // Spieler-Inventar (Kauf-Beweis)
	static int  g_pendingDeleteDir = -1;           // gekauftes Marker-Item nach Abflug loeschen
	static int  g_activePost   = -1;   // naechster Turm-Posten zum Spieler
	static bool g_bubbleActive = false;
	static const int kDockNearBlocks = 12; // so nah -> Schiff dockt an (wie "hingehen zum Reden")

	// ---- 4-Item-Richtungskatalog auf einen Vendor schreiben ------------------
	// Baut EINEN eigenen Item-Puffer (amount=1 je Slot) + 1-Kategorie-Puffer und
	// haengt ihn an Creature+0x11dc. Items = Kopie eines getragenen Spieler-Items
	// (garantiert gueltig/bepreist), je Richtung eigene Raritaet + Marker.
	static bool BuildTemplateItem(cube::GameController* gc, ::Item& out) {
		if (!gc || !gc->local_player) return false;
		auto& eq = gc->local_player->entity_data.equipment;
		const ::Item* cand[5] = { &eq.right_weapon, &eq.left_weapon, &eq.chest, &eq.hands, &eq.feet };
		for (int i = 0; i < 5; i++) {
			if (cand[i]->category_id != 0 || cand[i]->item_id != 0) { out = *cand[i]; return true; }
		}
		return false;
	}

	// ---- Eigene Waren je Richtung (LAB -> Gegenstaende -> Luftschiff-Taxi) -------------------
	// Strukturen\Gegenstaende\_luftschifftaxi.txt: nord/ost/sued/west = Kennung eines eigenen Gegenstands
	// (0 = wie bisher: Kopie der angelegten Waffe, Seltenheit = Richtung), ticket_behalten = 0/1.
	// Erkannt wird ein Kauf weiter am Marker in field_8 und zusaetzlich an der Kennung (Items, +4).
	static int  g_dirItem[4] = { 0, 0, 0, 0 };
	static bool g_keepTicket = false;
	static volatile LONG g_cfgVer = 1;
	static LONG g_cfgApplied = 0;
	static bool g_cfgLoaded = false;
	static std::string TaxiCfgPath() { return Items::ItemsDir() + "\\_luftschifftaxi.txt"; }
	static void LoadTaxiCfg() {
		g_cfgLoaded = true;
		std::ifstream f(TaxiCfgPath()); std::string line;
		static const char* key[4] = { "nord", "ost", "sued", "west" };
		while (std::getline(f, line)) {
			size_t eq = line.find('='); if (eq == std::string::npos || line[0] == '#') continue;
			std::string k = line.substr(0, eq); int v = atoi(line.c_str() + eq + 1);
			for (int d = 0; d < 4; d++) if (k == key[d]) g_dirItem[d] = v > 0 ? v : 0;
			if (k == "ticket_behalten") g_keepTicket = v != 0;
		}
	}
	void GetDirectionItems(int ids[4], bool* keepTicket) {
		if (!g_cfgLoaded) LoadTaxiCfg();
		for (int d = 0; d < 4; d++) ids[d] = g_dirItem[d];
		if (keepTicket) *keepTicket = g_keepTicket;
	}
	bool SetDirectionItems(const int ids[4], bool keepTicket) {
		for (int d = 0; d < 4; d++) g_dirItem[d] = ids[d] > 0 ? ids[d] : 0;
		g_keepTicket = keepTicket; g_cfgLoaded = true;
		InterlockedIncrement(&g_cfgVer);                       // Spielthread setzt die Kataloge neu
		Lab::EnsureDir(Lab::StructuresDir()); Lab::EnsureDir(Items::ItemsDir());
		std::ofstream f(TaxiCfgPath());
		if (!f) return false;
		f << "# Luftschiff-Taxi: Ware je Richtung = Kennung eines eigenen Gegenstands (0 = Kopie der angelegten Waffe)\n";
		f << "nord=" << g_dirItem[0] << "\nost=" << g_dirItem[1] << "\nsued=" << g_dirItem[2] << "\nwest=" << g_dirItem[3] << "\n";
		f << "# ticket_behalten: 1 = gekaufte Ware bleibt im Inventar, 0 = wird nach dem Abflug entfernt (Fahrkarte)\n";
		f << "ticket_behalten=" << (g_keepTicket ? 1 : 0) << "\n";
		return true;
	}
	static bool ApplyCatalogRaw(cube::GameController* gc, cube::Creature* vendor, const uint8_t (*custom)[0x118], const bool* has);
	static bool ApplyDirectionCatalog(cube::GameController* gc, cube::Creature* vendor) {
		if (!g_cfgLoaded) LoadTaxiCfg();
		uint8_t custom[4][0x118]; bool has[4] = { false, false, false, false };
		for (int d = 0; d < 4; d++) {
			Items::ItemDef def;
			if (g_dirItem[d] > 0 && Items::ById(g_dirItem[d], &def) && def.enabled) { Items::FillItem(def, custom[d]); has[d] = true; }
		}
		return ApplyCatalogRaw(gc, vendor, custom, has);
	}
	static bool ApplyCatalogRaw(cube::GameController* gc, cube::Creature* vendor, const uint8_t (*custom)[0x118], const bool* has) {
		CW_TRY {
			::Item tmpl;
			bool allCustom = has[0] && has[1] && has[2] && has[3];
			if (!BuildTemplateItem(gc, tmpl) && !allCustom) {
				return false;
			}
			uint16_t plvl = (uint16_t)gc->local_player->entity_data.level;

			const int N = 4;
			::Item waren[N];                      // je Richtung ein Item, Anzahl 1 je Slot
			for (int dir = 0; dir < N; dir++) {
				::Item it = tmpl;
				if (has[dir]) {                       // eigener Gegenstand (Name/Modell/Preis aus seiner Definition)
					memcpy(&it, custom[dir], sizeof(::Item));
					it.field_8 = kMarkerBase | dir;
					waren[dir] = it;
					continue;
				}
				it.adaption_count = 0; it.adapted = 0;
				memset(it.customization_data, 0, sizeof(it.customization_data));
				it.level = 1;                         // BILLIG -> Kauf klappt sicher
				it.rarity = (uint8_t)(1 + dir);       // 1..4 -> optisch unterscheidbar
				it.field_8 = kMarkerBase | dir;       // Richtungs-Marker (unser Erkennungsfeld)
				(void)plvl;
				waren[dir] = it;
			}
			// EINE Kategorie mit den vier Waren (Anzahl 1) nach Kreatur+0x11dc (Spiel-Allokator, Cw::Handel)
			return Cw::Handel::KatalogSchreiben(vendor, (const uint8_t*)waren, N, nullptr, 1, false);
		} CW_EXCEPT {
			return false;
		}
	}

	static void ConfigVendorSafe(cube::Creature* c) {
		Cw::Handel::VendorEinrichten(c, cube::util::CharClass::Vendor, 4);      // 4 Waren
	}

	// ---- Vendor-NPC auf dem Turmdach spawnen ---------------------------------
	void OnVillageBuilt(cube::GameController* gc, int cx, int cy, int deckZ) {
		if (!gc || !gc->local_player) return;
		for (size_t i = 0; i < g_posts.size(); i++)
			if (g_posts[i].cx == cx && g_posts[i].cy == cy) return; // schon vorhanden

		TaxiPost p; memset(&p, 0, sizeof(p));
		p.cx = cx; p.cy = cy; p.deckZ = deckZ;
		p.topZ = deckZ + kTowerHeight;
		// NPC an der Turmbasis nahe dem Eingang (deckZ hat GARANTIERT Boden -> PlanTower
		// setzt Floor(x,y,deckZ) fuer jede Turmzelle). Gut sichtbar/erreichbar.
		p.npcX = cx; p.npcY = cy - 12; p.npcZ = deckZ + 1;
		// Anlege-Position: ueber der Dock-Plattform / dem Anlegemast des +X-Stegs
		// (PlanTower: Steg auf +X, Plattform cx+29, Mast bei cx+31,cy, Deck auf topZ).
		// ~31 Bloecke aus der Turmmitte, und der Schwebepunkt liegt ~5 Bloecke hoeher
		// (DockAt schwebt auf dockZ+5 -> topZ+10, klar ueber Mast + Signalfeuer).
		p.dockX = cx + 31; p.dockY = cy; p.dockZ = p.topZ + 5;
		p.spawned = false; p.npcPtr = nullptr; p.npcGuid = 0; p.race = (int)cube::Creature::Race::HumanMale; p.lastTry = 0;

		Vector3<int64_t> pos((int64_t)p.npcX * kU, (int64_t)p.npcY * kU, (int64_t)p.npcZ * kU);
		uint64_t here[1] = {};
		cube::Creature* c = nullptr;
		if (MobLab::CountCreaturesNear(gc, p.npcX, p.npcY, p.npcZ, 4, 6, 0x80, 3, here, 1) > 0) {   // steht schon einer da
			p.npcGuid = here[0]; p.npcPtr = MobLab::CreatureByGuid(gc, here[0]); p.spawned = p.npcPtr != nullptr;
			g_posts.push_back(p);
			return;
		}
		c = cube::util::SpawnCreature(
			pos, cube::Creature::Race::HumanMale, cube::util::Hostility::Talkable, /*level=*/1, /*owner=*/0);
		if (c) {
			ConfigVendorSafe(c);
			ApplyDirectionCatalog(gc, c);
			p.npcPtr = c; p.npcGuid = (uint64_t)c->GUID; p.spawned = true;
		}
		g_posts.push_back(p);
	}

	// Landeplatz einer Stadt (City.cpp, natives Modell 0x887): NPC auf dem Deck, Schiff schwebt neben dem Deck.
	// cx, cy = Stadtmitte (fuer die Zielsuche in Nord/Ost/Sued/West). Doppelte Meldungen werden ignoriert.
	bool AddLandingPost(cube::GameController* gc, int cx, int cy, int npcX, int npcY, int npcZ, int dockX, int dockY, int dockZ, int race) {
		if (!gc || !gc->local_player) return false;
		for (size_t i = 0; i < g_posts.size(); i++)
			if (g_posts[i].npcX == npcX && g_posts[i].npcY == npcY) return false;
		TaxiPost p; memset(&p, 0, sizeof(p));
		p.cx = cx; p.cy = cy; p.deckZ = npcZ; p.topZ = npcZ;
		p.npcX = npcX; p.npcY = npcY; p.npcZ = npcZ;
		p.dockX = dockX; p.dockY = dockY; p.dockZ = dockZ;
		p.race = race; p.lastTry = 0;
		// NICHT sofort spawnen: der Landeplatz wird beim ERZEUGEN seiner Zone gemeldet -- oft weit weg vom
		// Spieler, die Zone ist dann noch nicht geladen und der NPC fiel ins Leere. EnsureNpcs setzt ihn,
		// sobald der Spieler naeher als 160 Bloecke ist und die Zone geladen ist (und erneut, falls er fehlt).
		p.spawned = false; p.npcPtr = nullptr; p.npcGuid = 0;
		g_posts.push_back(p);
		return true;
	}
	static void EnsureNpcs(cube::GameController* gc) {
		static DWORD last = 0; DWORD now = GetTickCount();
		if (now - last < 2000 || !gc || !gc->local_player) return;
		last = now;
		int px = (int)(gc->local_player->entity_data.position.X / kU), py = (int)(gc->local_player->entity_data.position.Y / kU);
		for (TaxiPost& p : g_posts) {
			long long dx = p.npcX - px, dy = p.npcY - py;
			if (dx * dx + dy * dy > 160LL * 160LL) continue;
			// Wer steht schon am Posten? (Vendor 0x80, ansprechbar, +-4 Bloecke). Frueher wurde nur die GUID
			// geprueft -- fand die Suche den NPC unter seiner GUID nicht, kam alle 8 s ein weiterer dazu.
			uint64_t here[8] = {};
			int n = MobLab::CountCreaturesNear(gc, p.npcX, p.npcY, p.npcZ, 4, 6, 0x80, 3, here, 8);
			if (n > 0) {
				bool mine = false;
				for (int i = 0; i < n && i < 8; i++) if (here[i] == p.npcGuid) mine = true;
				if (!mine) { p.npcGuid = here[0]; p.npcPtr = MobLab::CreatureByGuid(gc, here[0]); p.spawned = p.npcPtr != nullptr; }
				// 2026-11-30 Mehrspieler: Die Kopie vom Server kommt ohne Richtungs-Katalog (das Abbild traegt das Inventar nicht).
				if (Cw::Netz::ClientLinked() && p.npcPtr && !Vendors::HasWares((const uint8_t*)p.npcPtr)) {
					const bool ok = ApplyDirectionCatalog(gc, p.npcPtr);
					static int logged = 0; if (logged++ < 10) std::cout << "[AirshipTaxi] Richtungs-Waren fuer den Taxi-NPC vom Server " << (ok ? "gesetzt." : "NICHT gesetzt.") << std::endl;
				}
				for (int i = 0; i < n && i < 8; i++)                                          // Doppelte wegraeumen
					if (here[i] != p.npcGuid && MobLab::SinkCreature(gc, here[i]))
						std::cout << "[AirshipTaxi] Doppelten Taxi-NPC bei (" << p.npcX << "," << p.npcY << ") entfernt." << std::endl;
				continue;
			}
			if (p.spawned && p.npcGuid) { int64_t x, y, z; if (MobLab::CreaturePos(gc, p.npcGuid, &x, &y, &z)) continue; }   // lebt, ist nur weggelaufen
			if (now - p.lastTry < 30000) continue;                                         // hoechstens alle 30 s neu setzen
			p.lastTry = now;
			if (!LabBridge::ZoneAt(gc, p.npcX >> 8, p.npcY >> 8)) continue;          // Zone noch nicht geladen
			Vector3<int64_t> pos((int64_t)p.npcX * kU + kU / 2, (int64_t)p.npcY * kU + kU / 2, (int64_t)p.npcZ * kU);
			cube::Creature* c = cube::util::SpawnCreature(pos, (cube::Creature::Race)p.race, cube::util::Hostility::Talkable, 1, 0);
			if (!c) continue;
			ConfigVendorSafe(c);
			ApplyDirectionCatalog(gc, c);
			p.npcPtr = c; p.npcGuid = (uint64_t)c->GUID; p.spawned = true;
			std::cout << "[AirshipTaxi] Taxi-NPC bei (" << p.npcX << "," << p.npcY << "," << p.npcZ << ") gesetzt." << std::endl;
		}
	}

	// Erkennt eines unserer 4 Richtungs-Items -> Richtung 0..3, sonst -1.
	// Primaer ueber den field_8-Marker; falls der beim Kauf genullt wird (bei cat=3
	// im Spieler-Inventar beobachtet), ueber die SIGNATUR: cat=3,id=5,mat=1,lvl=1,
	// rarity=1..4 (Richtung = rarity-1). Echte Spieler-Items sind hochstufig -> kein Konflikt.
	static int MarkerDir(const ::Item* it) {
		if (((uint32_t)it->field_8 & 0xFFFF0000) == kMarkerBase) return (int)(it->field_8 & 3);
		uint32_t mod = (uint32_t)it->modifier;                        // eigener Gegenstand als Ware (Kennung, auch ohne Marker)
		if ((mod & 0xFFFF0000u) == Items::kItemTag)
			for (int d = 0; d < 4; d++) if (g_dirItem[d] > 0 && (int)(mod & 0xFFFFu) == g_dirItem[d]) return d;
		if (it->category_id == 3 && it->item_id == 5 && it->material == 1 && it->level == 1
			&& it->rarity >= 1 && it->rarity <= 4) return (int)it->rarity - 1;
		return -1;
	}
	// Zaehlt unsere Richtungs-Items im Katalog/Inventar (Kategorie-Vektor [catStart,catEnd),
	// je 0xC; Items = { int32 amount; Item } = 0x11C). cnt[dir] = Anzahl. true = irgendetwas gefunden.
	static bool ReadMarkerCounts(uint32_t catStart, uint32_t catEnd, int cnt[4]) {
		for (int k = 0; k < 4; k++) cnt[k] = 0;
		bool ours = false;
		CW_TRY {
			if (catStart == 0 || catEnd <= catStart) return false;
			uint32_t ccount = (catEnd - catStart) / 0xC;
			if (ccount == 0 || ccount > 16) return false;
			const uint32_t stride = (uint32_t)(sizeof(int32_t) + sizeof(::Item)); // 0x11C
			for (uint32_t c = 0; c < ccount; c++) {
				uint8_t* cat = (uint8_t*)(uintptr_t)(catStart + c * 0xC);
				uint32_t itemStart = *(uint32_t*)(cat + 0);
				uint32_t itemEnd   = *(uint32_t*)(cat + 4);
				if (itemStart == 0 || itemEnd <= itemStart) continue;
				uint32_t icount = (itemEnd - itemStart) / stride;
				if (icount > 60000) continue; // Sicherheitsgrenze (echte Inventare < ~3000)
				for (uint32_t i = 0; i < icount; i++) {
					::Item* it = (::Item*)(uintptr_t)(itemStart + i * stride + 4);
					int dir = MarkerDir(it);
					if (dir >= 0) { cnt[dir]++; ours = true; }
				}
			}
		} CW_EXCEPT { return false; }
		return ours;
	}
	// Kreatur-Inventar (Creature+0x11dc) -- Kategorie-Vektoren.
	static bool ReadVendorAmounts(cube::Creature* v, int cnt[4]) {
		if (!v) { for (int k = 0; k < 4; k++) cnt[k] = 0; return false; }
		uint32_t start = 0, end = 0;
		CW_TRY { uint8_t* cb = (uint8_t*)v; start = *(uint32_t*)(cb + 0x11dc); end = *(uint32_t*)(cb + 0x11e0); }
		CW_EXCEPT { return false; }
		return ReadMarkerCounts(start, end, cnt);
	}
	// Neutralisiert ALLE Marker-Items im Spieler-Inventar: Slot an Ort NULLEN
	// (amount=0 + Item leeren -> cat=0/id=0 = leerer Slot, wie es sie nativ gibt).
	// KEIN Vektor-Umbau (memmove/Ende verschieben) -> kein Dangling-Pointer-Crash.
	static int DeletePlayerMarkerItems(cube::Creature* player) {
		if (!player) return 0;
		int removed = 0;
		CW_TRY {
			uint8_t* cb = (uint8_t*)player;
			uint32_t catStart = *(uint32_t*)(cb + 0x11dc);
			uint32_t catEnd   = *(uint32_t*)(cb + 0x11e0);
			if (catStart == 0 || catEnd <= catStart) return 0;
			uint32_t ccount = (catEnd - catStart) / 0xC;
			if (ccount == 0 || ccount > 16) return 0;
			const uint32_t stride = (uint32_t)(sizeof(int32_t) + sizeof(::Item)); // 0x11C
			for (uint32_t c = 0; c < ccount; c++) {
				uint8_t* cat = (uint8_t*)(uintptr_t)(catStart + c * 0xC);
				uint32_t itemStart = *(uint32_t*)(cat + 0);
				uint32_t itemEnd   = *(uint32_t*)(cat + 4);
				if (itemStart == 0 || itemEnd <= itemStart) continue;
				uint32_t icount = (itemEnd - itemStart) / stride;
				if (icount > 60000) continue;
				for (uint32_t i = 0; i < icount; i++) {
					uint8_t* slot = (uint8_t*)(uintptr_t)(itemStart + i * stride);
					::Item* it = (::Item*)(slot + 4);
					if (MarkerDir(it) >= 0) {
						*(int32_t*)slot = 0;            // amount = 0 (leerer Slot)
						memset(it, 0, sizeof(::Item));  // Item leeren -> nicht mehr erkannt
						removed++;
					}
				}
			}
		} CW_EXCEPT { return removed; }
		return removed;
	}

	static int NearestPostToPlayer(cube::GameController* gc, int& outDistBlocks) {
		outDistBlocks = 1 << 30;
		if (!gc || !gc->local_player) return -1;
		int px = (int)(gc->local_player->entity_data.position.X / kU);
		int py = (int)(gc->local_player->entity_data.position.Y / kU);
		int best = -1;
		for (size_t i = 0; i < g_posts.size(); i++) {
			long long dx = g_posts[i].npcX - px, dy = g_posts[i].npcY - py;
			int d = (int)std::min<long long>(1LL << 30, dx * dx + dy * dy);
			if (d < outDistBlocks) { outDistBlocks = d; best = (int)i; }
		}
		return best;
	}

	// ---- Tick: Andocken beim Ansprechen, Depart beim Kauf ---------------------
	// 2026-11-30: Laden des Taxi-NPC wird gerade geoeffnet (Vendors::InstallShopGuard) -> Richtungs-Waren sofort. true = Taxi-NPC.
	bool WaresForShop(cube::GameController* gc, uint64_t guid) {
		int64_t x, y, z; if (!gc || !MobLab::CreaturePos(gc, guid, &x, &y, &z)) return false;
		const int bx = (int)(x / kU), by = (int)(y / kU), bz = (int)(z / kU);
		for (TaxiPost& p : g_posts) {
			if (std::abs(p.npcX - bx) > 6 || std::abs(p.npcY - by) > 6 || std::abs(p.npcZ - bz) > 6) continue;
			cube::Creature* c = MobLab::CreatureByGuid(gc, guid); if (!c) return false;
			p.npcGuid = guid; p.npcPtr = c; p.spawned = true;
			if (!Vendors::HasWares((const uint8_t*)c)) ApplyDirectionCatalog(gc, c);
			return true;
		}
		return false;
	}

	class TaxiMod : public Cw::Baustein {
	public:
		void OnGameTick(cube::GameController* gc) override {
			if (!gc || !gc->local_player || g_posts.empty()) return;
			EnsureNpcs(gc);
			if (g_cfgApplied != g_cfgVer) {                              // LAB hat die Waren geaendert -> Kataloge neu
				g_cfgApplied = g_cfgVer;
				for (TaxiPost& p : g_posts) {
					int64_t x, y, z;
					if (p.spawned && p.npcPtr && MobLab::CreaturePos(gc, p.npcGuid, &x, &y, &z)) ApplyDirectionCatalog(gc, p.npcPtr);
				}
			}

			int d2 = 0; int postIdx = NearestPostToPlayer(gc, d2);
			g_bubbleActive = (postIdx >= 0 && d2 <= kNpcNearBlocks * kNpcNearBlocks);
			g_activePost = postIdx;

			// Andocken per NAEHE (zuverlaessig, unabhaengig von der Shop-Erkennung):
			// gehst du zum NPC, erscheint das Schiff am Turmdach.
			if (postIdx >= 0 && d2 <= kDockNearBlocks * kDockNearBlocks && !AirshipSpawner::IsBusy()) {
				TaxiPost& p = g_posts[postIdx];
				AirshipSpawner::DockAt(gc, (int64_t)p.dockX * kU, (int64_t)p.dockY * kU, (int64_t)p.dockZ * kU);
			}

			// KAUF-BEWEIS ueber das SPIELER-INVENTAR (Player+0x11dc, gleiche Tab-Struktur):
			// das gekaufte Marker-Item taucht dort auf -> zuverlaessig, egal wie der Vendor
			// intern zaehlt.
			int pAmt[4];
			ReadVendorAmounts(gc->local_player, pAmt);

			// Kauf = Anzahl unserer Richtungs-Items im Spieler-Inventar ist gestiegen.
			int bought = -1;
			static bool s_playerBaselined = false;
			if (s_playerBaselined) {
				for (int dir = 0; dir < 4; dir++)
					if (pAmt[dir] > g_prevPlayer[dir]) bought = dir;
			}
			for (int k = 0; k < 4; k++) g_prevPlayer[k] = pAmt[k];
			s_playerBaselined = true;

			if (bought >= 0 && postIdx >= 0 && AirshipSpawner::IsDocked()) {
				TaxiPost& p = g_posts[postIdx];
				int tx, ty;
				if (MountainVillage::NextVillageInDirection(gc, p.cx, p.cy, bought, tx, ty)) {
					AirshipSpawner::Depart(gc, (int64_t)tx * kU, (int64_t)ty * kU, kBoardDelayMs);
					g_pendingDeleteDir = bought;
				}
			}

			// Nach dem Ablegen (Schiff fliegt) das gekaufte Marker-Item wieder entfernen.
			if (g_pendingDeleteDir >= 0 && AirshipSpawner::IsCruising()) {
				if (!g_keepTicket) DeletePlayerMarkerItems(gc->local_player);   // eigene Ware darf bleiben
				g_pendingDeleteDir = -1;
				for (int k = 0; k < 4; k++) g_prevPlayer[k] = -1;
			}
		}
	};
	static TaxiMod g_mod;



	void OnWorldReload() {
		g_posts.clear();
		g_activePost = -1; g_bubbleActive = false; g_pendingDeleteDir = -1;
		for (int k = 0; k < 4; k++) g_prevPlayer[k] = -1;
	}

	void RegisterWithFramework() {
		Cw::Anmelden(&g_mod);
	}
}
