#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Quest.cpp -- Questsystem. Grundbaustein des Nutzers (2026-10-31), lauffaehig gemacht 2026-11-02. Siehe Quests.h.
//
// Was am Entwurf nicht ging (alter Stand: Projekt\Entfernt\Quest_Entwurf_2026-10-31.cpp.txt):
//  * Quests::Init/Tick wurden nirgends aufgerufen; der eigene Hintergrund-Thread haette sonst ungeschuetzt neben dem
//    Spiel in Kreaturen und Gold geschrieben -> jetzt nur Spielthread (main.cpp, SafeRecipesTick).
//  * Kreaturenliste geraten (World+0x0C als Vektor) -- die Welt haelt sie in einer std::map (World+4); wir nutzen
//    MobLab::ListCreaturesNear (erprobt). Leben lag falsch (+0x11C statt +0x16C), Gold/XP ueber geratene Nachbarfelder.
//    Jetzt: Leben +0x16C, Level +0x190, Erfahrung +0x194 (cwsdk entity_data.experience; das Spiel steigt selbst auf,
//    Infinite-Cubes CreatureStats.cpp:3608), Kupfer-Guthaben/Platin = Creature::money/platinum_coins (cwsdk; Inventar
//    m_copperBalance/m_platinumCoins, Infinite-Cubes Inventory.h).
//  * "Feindlich" war hostility != 0 (dann waeren auch Spieler/Haendler Feinde) -> Feindlichkeit 1 UND greift von sich aus
//    an (creature_isPassive 0x444680 ueber MobLab::PassiveOf). Questgeber = Feindlichkeit 3 (wie "[R] Talk").
//  * Meldungen landeten im Fenstertitel -> Chat des Spiels (ChatWidget::print 0x43AB30, wie Skills/City).
//  * Speichern nach Strukturen\ (waere mit veroeffentlicht worden) -> ModDb je Welt und Charakter.
//  * F6/F7/F8 als Dauer-Cheats -> nur mit Schalter quest_testtasten=1 (AdventureMod_schalter.cfg).
//  * Chatbefehle wurden nie empfangen -> Hook auf GameController::handleKeyDown 0x47E1B0: Enter bei offener Chatzeile
//    (ChatWidget GC+0x800A14, aktiv +0x180, Text std::wstring +0x168, Laenge +0x178 -- 0x47E28F..0x47E2C6).
//    Seit 2026-12-01 sitzt dieser Hook im SDK (Cw/Befehle); Quests meldet /quest und /q dort an (Quests::Init).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Quests.h"
#include "Cw.h"
#include "04_Wesen/MobLab.h"
#include "08_Oberflaeche/NativeUi.h"
#include "03_Bauwerke/City.h"
#include "02_Welt/BiomeMod.h"
#include "07_Netz/NetSpawn.h"
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <cwctype>

namespace Quests {
	namespace {
		constexpr double kU = 65536.0;
		constexpr float kNpcRadius = 5.0f;
		constexpr int kMaxActive = 3;

		std::vector<QuestData> g_quests;
		uint32_t g_nextId = 1001;
		std::string g_key;                    // Speicherschluessel (Welt + Charakter)
		bool g_rWas = false, g_hooked = false;
		DWORD g_lastScan = 0, g_lastHint = 0; uint64_t g_lastHintGuid = 0;

		struct Watch { float hp0, hpLast; DWORD seen; int64_t x, y, z; int race; };
		std::map<uint64_t, Watch> g_watch;
		std::map<uint32_t, uint64_t> g_boss;  // Quest-ID -> GUID des gesetzten Anfuehrers

		// ---- Spielzugriffe (SEH, ohne Objekte mit Destruktor) ----------------------------------------------------------
		void Chat(cube::GameController* gc, const std::wstring& t, float r = 1.0f, float g = 0.85f, float b = 0.35f) {
			if (gc) Cw::Spiel::Chat(gc, t.c_str(), r, g, b);
		}
		bool RewardRaw(cube::GameController* gc, int copper, int xp, int plat) {
			CW_TRY {
				cube::Creature* p = gc ? gc->local_player : nullptr; if (!p) return false;
				p->money += copper; p->platinum_coins += plat; p->entity_data.experience += xp; return true;
			} CW_EXCEPT { return false; }
		}
		// ---- Ziele aus der echten Welt (2026-11-02, 2. Fassung) -------------------------------------------------------
		// Frueher: feste Versaetze zu erfundenen Orten ("Vergessener Bergtempel") -- landeten im Meer, dort war nichts.
		// Jetzt: Orte = aktive native Orte der Ortstabelle (BiomeMod::NativeSites: Ruinen, Hoehlen, Burgen, Lager ...),
		// Jagd = eine feindliche Rasse, die gerade in der Naehe lebt. Texte englisch, ASCII (Schrift des Spiels).
		// 2026-12-01: Die frueher erfundenen Namen mit Titel ("Captain Alrik" ...) gibt es nicht mehr. Sie stehen nur noch
		// hier, damit alte Speicherstaende beim Laden auf den echten Namen umgestellt werden.
		const wchar_t* kAltNamen[] = { L"Captain Alrik", L"Ranger Elenya", L"Master Doran", L"Chronicler Lyra", L"Scout Torben", L"Guildmaster Vael", L"Warden Mira", L"Old Bram" };
		bool AlterName(const std::wstring& n) { for (const wchar_t* a : kAltNamen) if (n == a) return true; return false; }
		std::wstring OhneChief(std::wstring n) { const std::wstring t = L" Chief"; if (n.size() > t.size() && n.compare(n.size() - t.size(), t.size(), t) == 0) n.resize(n.size() - t.size()); return n; }
		const wchar_t* SiteName(int k) {
			switch (k) {
			case 1: return L"the Village";      case 2: return L"the Mountain Lair"; case 3: return L"the Forest Lair";
			case 4: return L"the Lake Lair";    case 5: return L"the Old Ruins";     case 6: return L"the Canyon Lair";
			case 7: return L"the Valley Lair";  case 8: return L"the Crater";        case 9: return L"the Cave";
			case 10: return L"the Portal";      case 11: return L"the Rock Lair";    case 12: return L"the Tree Lair";
			case 13: return L"the Peak";        case 14: return L"the Castle";       case 15: return L"the Island";
			default: return L"the marked place";
			}
		}
		bool LairKind(int k) { return k == 2 || k == 3 || k == 4 || k == 6 || k == 7 || k == 8 || k == 9 || k == 11 || k == 12 || k == 14; }

		uint32_t H32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
		double Dist2D(int64_t x1, int64_t y1, int64_t x2, int64_t y2) { double dx = (x1 - x2) / kU, dy = (y1 - y2) / kU; return std::sqrt(dx * dx + dy * dy); }
		const wchar_t* Compass(int64_t fx, int64_t fy, int64_t tx, int64_t ty) {   // wie BiomeMod::Compass: +X = Ost, +Y = Nord
			static const wchar_t* n[8] = { L"E", L"NE", L"N", L"NW", L"W", L"SW", L"S", L"SE" };
			const double a = std::atan2((double)(ty - fy), (double)(tx - fx)) * 57.2957795;
			return n[(int)std::floor((a + 22.5 + 360.0) / 45.0) % 8];
		}
		std::wstring Money(int copper) {
			std::wstringstream s; int g = copper / 10000, si = (copper / 100) % 100, c = copper % 100;
			if (g) s << g << L" gold "; if (si) s << si << L" silver "; if (c || (!g && !si)) s << c << L" copper";
			std::wstring r = s.str(); while (!r.empty() && r.back() == L' ') r.pop_back(); return r;
		}
		std::wstring Wide(const std::string& a) { wchar_t b[96]; int n = MultiByteToWideChar(CP_UTF8, 0, a.c_str(), -1, b, 96); return n > 0 ? std::wstring(b) : std::wstring(); }
		// 2026-11-10: Name des Questgebers = der Name, den das Spiel dem NPC gegeben hat (EntityData::name, Kreatur+0x1168,
		// char[16]; so spricht das Spiel ihn im Chat an, Infinite-Cubes GameController.cpp:6567). Nur wenn das Feld leer ist
		// oder der NPC nicht geladen ist, gilt der zuletzt gesehene Name bzw. die alte Namensliste.
		std::map<uint64_t, std::wstring> g_npcNames;
		bool LiveNpcName(uint64_t guid, std::wstring& out) {
			cube::GameController* gc = cube::GetGameController(); if (!gc || !guid) return false;
			cube::Creature* c = MobLab::CreatureByGuid(gc, guid); if (!c) return false;
			// SDK: so, wie das Namensschild des Spiels das Wesen nennt (Eigenname, sonst erzeugter Name aus GUID und Rasse)
			const std::string n = Cw::Wesen::Name(gc, c); if (n.empty()) return false;
			out = Wide(n); if (out.empty()) return false;
			g_npcNames[guid] = out; return true;
		}
		std::wstring NpcName(uint64_t guid) {
			std::wstring w; if (LiveNpcName(guid, w)) return w;
			auto it = g_npcNames.find(guid); if (it != g_npcNames.end()) return it->second;
			// ohne Eigennamen: so, wie das Spiel ihn nennt (Rassenname), sonst neutral
			cube::GameController* gc = cube::GetGameController();
			cube::Creature* c = gc ? MobLab::CreatureByGuid(gc, guid) : nullptr;
			const std::string n = c ? Cw::Wesen::Name(gc, c) : std::string();
			return n.empty() ? std::wstring(L"the quest giver") : Wide(n);
		}
		std::wstring Plural(const std::wstring& n) {
			if (n.empty()) return L"monsters";
			const wchar_t e = n.back();
			if (e == L's' || e == L'x') return n + L"es";
			if (e == L'y' && n.size() > 1 && wcschr(L"aeiou", n[n.size() - 2]) == nullptr) return n.substr(0, n.size() - 1) + L"ies";
			if (n.size() > 2 && n.compare(n.size() - 2, 2, L"an") == 0 && n.size() > 3 && n.compare(n.size() - 3, 3, L"man") == 0) return n.substr(0, n.size() - 3) + L"men";
			return n + L"s";
		}

		void FillTexts(QuestData& q) {
			const std::wstring loc = q.targetLocationName, mob = q.targetMobName.empty() ? std::wstring(L"monsters") : q.targetMobName;
			switch (q.type) {
			case QuestType::KillMobs:
				q.title = L"Hunt: " + std::to_wstring(q.requiredCount) + L" " + mob;
				q.description = L"The " + mob + L" are getting bold. Defeat " + std::to_wstring(q.requiredCount) + L" of them.";
				break;
			case QuestType::ExploreLocation:
				q.title = L"Explore " + loc;
				q.description = L"Travel to " + loc + L" and see what is there. Follow the mark on your map.";
				break;
			case QuestType::ClearLocation:
				q.title = L"Clear " + loc;
				q.description = L"Monsters gather at " + loc + L". Defeat " + std::to_wstring(q.requiredCount) + L" of them there and come back.";
				break;
			default:
				q.title = L"Bounty: " + mob;
				q.description = L"A " + mob + L" leads the creatures at " + loc + L". Go there, defeat it and come back.";
				break;
			}
		}
		// Ziel festlegen: gibt false zurueck, wenn es fuer diese Art gerade nichts Echtes gibt
		bool PickTarget(cube::GameController* gc, QuestData& q, int64_t gx, int64_t gy, int64_t gz, uint32_t s) {
			const int bx = (int)(gx >> 16), by = (int)(gy >> 16);
			if (q.type == QuestType::KillMobs || q.type == QuestType::KillBoss) {
				// feindliche Rassen, die gerade in der Naehe leben (keine friedlichen Tiere)
				static MobLab::CreatureInfo buf[256];
				int n = gc ? MobLab::ListCreaturesNear(gc, bx, by, gz >> 16, 160, 80, buf, 256) : 0;
				std::vector<int> races;
				for (int i = 0; i < n; i++) {
					if (buf[i].hostility != 1 || buf[i].hp <= 0.0f) continue;
					uint8_t* cr = (uint8_t*)MobLab::CreatureByGuid(gc, buf[i].guid); uint16_t fl = 0;
					if (!cr || !Cw::Lies(cr + 0x7E, fl) || MobLab::PassiveOf(fl, buf[i].race)) continue;
					if (std::find(races.begin(), races.end(), buf[i].race) == races.end()) races.push_back(buf[i].race);
				}
				if (q.type == QuestType::KillMobs) {
					if (races.empty()) { q.targetRace = -1; q.targetMobName = L"monsters"; }
					else { q.targetRace = races[s % races.size()]; std::string rn = MobLab::RaceNameInGame(gc, q.targetRace); if (rn.empty()) rn = MobLab::RaceName(q.targetRace); q.targetMobName = Plural(Wide(rn)); }
					q.targetX = gx; q.targetY = gy; q.targetZ = gz;
					q.targetLocationName = L"nearby";
					return true;
				}
			}
			// Orte aus der Ortstabelle (150..900 Bloecke vom Questgeber)
			std::vector<BiomeMod::NativeSite> sites;
			if (gc) BiomeMod::NativeSites(gc, bx, by, 900, sites);
			std::vector<BiomeMod::NativeSite> ok;
			for (const BiomeMod::NativeSite& t : sites) {
				long long dx = t.x - bx, dy = t.y - by; const double d = std::sqrt((double)(dx * dx + dy * dy));
				if (d < 150.0) continue;
				if (q.type == QuestType::ExploreLocation ? t.kind == 1 : !LairKind(t.kind)) continue;
				ok.push_back(t);
			}
			if (ok.empty()) return false;
			const BiomeMod::NativeSite& t = ok[s % ok.size()];
			q.targetX = (int64_t)t.x << 16; q.targetY = (int64_t)t.y << 16; q.targetZ = gz;
			q.targetLocationName = SiteName(t.kind);
			if (q.type == QuestType::KillBoss) {
				const char* bosses[] = { "Ogre", "Troll", "Minotaur", "Cyclops", "Golem" };
				q.targetRace = -1;
				for (int k = 0; k < 5 && q.targetRace < 0; k++) {
					const char* want = bosses[(s + k) % 5];
					for (int r = 0; r < MobLab::kRaceCount; r++) if (_stricmp(MobLab::RaceName(r), want) == 0) { q.targetRace = r; break; }
				}
				if (q.targetRace < 0) return false;
				std::string rn = MobLab::RaceNameInGame(gc, q.targetRace); if (rn.empty()) rn = MobLab::RaceName(q.targetRace);
				q.targetMobName = Wide(rn);                                       // 2026-12-01: ohne erfundenen Titel
			}
			return true;
		}
		int XpFor(const QuestData& q, int level);
		QuestData MakeQuest(cube::GameController* gc, uint64_t giver, int64_t gx, int64_t gy, int64_t gz, int level, uint32_t seqIndex) {
			QuestData q;
			q.id = g_nextId++;
			q.giverNpcGuid = giver; q.giverX = gx; q.giverY = gy; q.giverZ = gz; q.giverName = NpcName(giver);
			q.seq = H32((uint32_t)giver ^ (seqIndex * 7919U) ^ GetTickCount());
			const uint32_t s = q.seq; const int lvl = (std::max)(1, level);
			// Art waehlen; gibt es dafuer kein echtes Ziel, die naechste Art (Jagd geht immer)
			for (int k = 0; k < 4; k++) {
				q.type = (QuestType)(((s >> 3) + k) % 4);
				if (PickTarget(gc, q, gx, gy, gz, s >> 5)) break;
				q.type = QuestType::KillMobs;
			}
			if (q.type == QuestType::KillMobs && q.targetMobName.empty()) PickTarget(gc, q, gx, gy, gz, s >> 5);
			switch (q.type) {
			case QuestType::KillMobs: q.requiredCount = 4 + (int)(s % 5); q.requireReturnToNpc = false; break;
			case QuestType::ExploreLocation: q.requiredCount = 1; q.targetRadiusBlocks = 40.0f; q.requireReturnToNpc = false; break;
			case QuestType::ClearLocation: q.requiredCount = 3 + (int)(s % 4); q.targetRadiusBlocks = 90.0f; q.requireReturnToNpc = true; break;
			default: q.requiredCount = 1; q.targetRadiusBlocks = 90.0f; q.requireReturnToNpc = true; break;
			}
			// Belohnung (2026-11-03, Wunsch: ~1 Silber je 10 Gegner): 10 Kupfer je Gegner, Erkundung 30, Anfuehrer 60,
			// Rueckweg zum Questgeber +10. Kein Platin. Erfahrung bleibt levelabhaengig.
			switch (q.type) {
			case QuestType::KillMobs: q.rewardCopper = 10 * q.requiredCount; break;
			case QuestType::ExploreLocation: q.rewardCopper = 30; break;
			case QuestType::ClearLocation: q.rewardCopper = 10 * q.requiredCount + 10; break;
			default: q.rewardCopper = 60 + 10; break;
			}
			q.rewardXp = XpFor(q, lvl);                                     // beim Abschluss neu (aktuelles Level)
			q.rewardPlatinum = 0;
			FillTexts(q);
			return q;
		}

		// ---- Speichern (Save\AdventureMod.db, je Welt + Charakter) -------------------------------------------------------
		std::string W2U(const std::wstring& w) { char b[512]; int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, b, sizeof(b), nullptr, nullptr); return n > 0 ? std::string(b) : std::string(); }
		std::wstring U2W(const std::string& s) { wchar_t b[512]; int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, b, 512); return n > 0 ? std::wstring(b) : std::wstring(); }
		std::string KeyFor(cube::GameController* gc) {
			char b[64]; snprintf(b, sizeof(b), "AdventureMod_quests_%08X_", Cw::Spiel::ErzeugungsSamenGc(gc));
			return std::string(b) + Cw::Ablage::CharName(gc) + ".txt";
		}

		// Erfahrung (2026-11-03): als Anteil EINER Stufe, berechnet beim Abschluss mit dem aktuellen Level. Das Spiel braucht
		// je Stufe maxExperience = (1 - 1/((L-1)*0.05+1)) * 1000 + 50 (Infinite-Cubes CreatureStats.cpp:2974, ab ~Stufe 100
		// fast konstant ~1050); ein Gegner bringt nativ levelBonus*20 <= 20 (World.cpp:893). Frueher 80*Level+ -> auf Stufe
		// 1000 rund 100.000 XP = ~100 Stufen. Jetzt: Jagd 1 % je Gegner, Erkundung 10 %, Saeuberung 1,2 % je Gegner + 4 %,
		// Kopfgeld 20 % einer Stufe.
		int XpFor(const QuestData& q, int level) {
			const double L = (std::max)(1, level);
			const double perLevel = (1.0 - 1.0 / ((L - 1.0) * 0.05 + 1.0)) * 1000.0 + 50.0;
			double f = 0.0;
			switch (q.type) {
			case QuestType::KillMobs: f = 0.01 * q.requiredCount; break;
			case QuestType::ExploreLocation: f = 0.10; break;
			case QuestType::ClearLocation: f = 0.012 * q.requiredCount + 0.04; break;
			default: f = 0.20; break;
			}
			return (std::max)(1, (int)std::lround(perLevel * f));
		}
		void Award(cube::GameController* gc, QuestData& q) {
			q.state = QuestState::Completed;
			if (Cw::Spiel::Spieler(gc)) q.rewardXp = XpFor(q, Cw::Spiel::SpielerLevel(gc));
			RewardRaw(gc, q.rewardCopper, q.rewardXp, q.rewardPlatinum);
			Chat(gc, L"[Quest complete] " + q.title, 0.4f, 1.0f, 0.5f);
			Chat(gc, L"Reward: " + Money(q.rewardCopper) + L", " + std::to_wstring(q.rewardXp) + L" XP" +
				(q.rewardPlatinum ? L", " + std::to_wstring(q.rewardPlatinum) + L" platinum" : std::wstring()), 1.0f, 0.9f, 0.3f);
			SaveQuests();
		}
		void CheckDone(cube::GameController* gc, QuestData& q) {
			if (q.state != QuestState::Active || q.currentCount < q.requiredCount) return;
			if (q.requireReturnToNpc) {
				q.state = QuestState::ReadyToTurnIn;
				Chat(gc, L"[Quest] " + q.title + L" done - return to " + q.giverName + L".", 0.4f, 1.0f, 0.5f);
				SaveQuests();
			} else Award(gc, q);
		}
		void OnKill(cube::GameController* gc, uint64_t guid, int race, int64_t mx, int64_t my, int64_t px, int64_t py) {
			bool any = false;
			for (QuestData& q : g_quests) {
				if (q.state != QuestState::Active) continue;
				bool count = false;
				if (q.type == QuestType::KillMobs) count = q.targetRace < 0 || q.targetRace == race;
				else if (q.type == QuestType::ClearLocation) count = Dist2D(mx, my, q.targetX, q.targetY) <= q.targetRadiusBlocks || Dist2D(px, py, q.targetX, q.targetY) <= q.targetRadiusBlocks;
				else if (q.type == QuestType::KillBoss) { auto it = g_boss.find(q.id); count = it != g_boss.end() && it->second == guid; }
				if (!count) continue;
				q.currentCount = (std::min)(q.requiredCount, q.currentCount + 1); any = true;
				Chat(gc, L"[Quest] " + q.title + L": " + std::to_wstring(q.currentCount) + L"/" + std::to_wstring(q.requiredCount), 0.95f, 0.8f, 0.35f);
				CheckDone(gc, q);
			}
			if (any) SaveQuests();
		}
		// Kopfgeld: der Anfuehrer erscheint, sobald man am Ort ist -- neben dem Spieler (der steht auf festem Boden),
		// Feindlichkeit 1, Level +3, groesser. Verliert man ihn (entladen), erscheint er beim naechsten Besuch neu.
		void SpawnBossIfNear(cube::GameController* gc, QuestData& q, int64_t px, int64_t py, int64_t pz, int level) {
			if (q.type != QuestType::KillBoss || q.state != QuestState::Active || q.targetRace < 0) return;
			auto it = g_boss.find(q.id);
			if (it != g_boss.end()) { int64_t x, y, z; if (MobLab::CreaturePos(gc, it->second, &x, &y, &z)) return; if (NetSpawn::Pending(it->second)) return; g_boss.erase(it); }   // 2026-11-16: im Mehrspieler Antwort des Servers abwarten (sonst zweiter Anfuehrer)
			if (Dist2D(px, py, q.targetX, q.targetY) > 50.0) return;
			const int64_t U = 65536; const double dx = (double)(q.targetX - px), dy = (double)(q.targetY - py), d = (std::max)(1.0, std::sqrt(dx * dx + dy * dy));
			const int64_t x = px + (int64_t)(dx / d * 10.0 * U), y = py + (int64_t)(dy / d * 10.0 * U), z = pz + 2 * U;
			uint64_t g = MobLab::SpawnRaceAt(gc, q.targetRace, 1, level + 3, x, y, z, true, true, 1.4f);
			if (g) {
				g_boss[q.id] = g;
				// Name des erschienenen Anfuehrers so, wie das Spiel ihn nennt (SDK: Eigenname, sonst Rassenname)
				cube::Creature* bc = MobLab::CreatureByGuid(gc, g); const std::string bn = bc ? Cw::Wesen::Name(gc, bc) : std::string();
				if (!bn.empty() && Wide(bn) != q.targetMobName) { q.targetMobName = Wide(bn); FillTexts(q); SaveQuests(); }
				Chat(gc, L"[Bounty] " + q.targetMobName + L" appears!", 1.0f, 0.5f, 0.35f);
			}
		}

		void Interact(cube::GameController* gc, const MobLab::CreatureInfo& npc, int64_t px, int64_t py, int level) {
			const int64_t U = 65536, nx = npc.x * U, ny = npc.y * U, nz = npc.z * U;
			// Abgabe: gleicher Questgeber (GUID) oder jemand am selben Ort (Stadtbewohner bekommen beim Laden neue GUIDs)
			for (QuestData& q : g_quests)
				if (q.state == QuestState::ReadyToTurnIn && (q.giverNpcGuid == npc.guid || Dist2D(nx, ny, q.giverX, q.giverY) < 40.0)) {
					q.giverName = NpcName(npc.guid);                                           // Name des Gegenuebers (GUID kann neu sein)
					Chat(gc, q.giverName + L": \"Well done! Here is your reward.\"", 0.5f, 1.0f, 0.6f);
					Award(gc, q); return;
				}
			for (const QuestData& q : g_quests)
				if (q.state == QuestState::Active && q.giverNpcGuid == npc.guid) {
					Chat(gc, q.giverName + L": \"Still open: " + q.title + L" (" + std::to_wstring(q.currentCount) + L"/" + std::to_wstring(q.requiredCount) + L")" +
						(q.type == QuestType::KillMobs ? std::wstring() : L", " + std::to_wstring((int)Dist2D(px, py, q.targetX, q.targetY)) + L" blocks " + Compass(px, py, q.targetX, q.targetY)) + L".\"", 0.85f, 0.9f, 1.0f);
					return;
				}
			int active = 0, done = 0;
			for (const QuestData& q : g_quests) { if (q.state == QuestState::Active || q.state == QuestState::ReadyToTurnIn) active++; if (q.giverNpcGuid == npc.guid && q.state == QuestState::Completed) done++; }
			if (active >= kMaxActive) { Chat(gc, NpcName(npc.guid) + L": \"You already have enough to do (" + std::to_wstring(kMaxActive) + L" quests).\"", 0.85f, 0.85f, 0.85f); return; }
			QuestData q = MakeQuest(gc, npc.guid, nx, ny, nz, level, (uint32_t)done);
			q.state = QuestState::Active;
			g_quests.push_back(q);
			Chat(gc, q.giverName + L": \"" + q.description + L"\"", 1.0f, 0.9f, 0.3f);
			Chat(gc, L"[New quest] " + q.title + (q.type == QuestType::KillMobs ? std::wstring() :
				L" - " + std::to_wstring((int)Dist2D(px, py, q.targetX, q.targetY)) + L" blocks " + Compass(px, py, q.targetX, q.targetY) + L" (map: M)"), 0.8f, 0.9f, 1.0f);
			SaveQuests();
		}

		bool QuestGiver(cube::GameController* gc, const MobLab::CreatureInfo& c) {
			if (c.hostility != 3 || c.hp <= 0.0f) return false;
			if (c.race < 0 || c.race > 16) return false;                          // Voelker 0..16 (Elf..UndeadFemale, RaceIds.h)
			if (c.cls >= 0x80) return false;                                       // Haendler/Berufe (0x80..)
			if (City::IsStoryNpc(c.guid)) return false;                            // Hochelfenkoenig, Tempelhueterin
			(void)gc; return true;
		}

		// ---- Lupe ueber Questzielen (2026-11-03) -----------------------------------------------------------------------
		// Das Spiel zeichnet Zeichen ueber dem Kopf nur fuer Feindlichkeit 3 (GameControllerRender.cpp:1846; Original
		// 0x4B72CB: cmp byte [esi+0x60],3 / jne 0x4B7685), Klasse 0x89 bekommt das Missions-Symbol 0xA00 (mission.cub, die
		// Lupe; 0x4B7355: cmp al,0x89 / jne / push 0xA00). Zwei Hoehlen: (1) auch ein Questziel darf in den Zeichen-Block,
		// (2) ein Questziel bekommt dort das Missions-Symbol. Ziele: Rasse einer Jagd, Gegner im Umkreis einer Saeuberung,
		// der gesetzte Anfuehrer. Die Tabelle schreibt Tick, gelesen wird im selben Spielthread beim Zeichnen.
		struct TgtCircle { int64_t x, y; float r; };
		static int g_tgtRace[8]; static int g_tgtRaceN = 0;
		static TgtCircle g_tgtCircle[4]; static int g_tgtCircleN = 0;
		static uint64_t g_tgtBoss[4]; static int g_tgtBossN = 0;
		static volatile LONG g_signPatched = 0;
		int __cdecl IsQuestTargetC(const uint8_t* c) {
			CW_TRY {
				if (!c || c[0x60] != 1) return 0;
				const uint64_t g = *(const uint64_t*)(c + 0x08);
				for (int i = 0; i < g_tgtBossN; i++) if (g_tgtBoss[i] == g) return 1;
				if (*(const float*)(c + 0x16C) <= 0.0f) return 0;
				const int race = *(const int*)(c + 0x64);
				for (int i = 0; i < g_tgtRaceN; i++) if (g_tgtRace[i] == race) return 1;
				const int64_t x = *(const int64_t*)(c + 0x10), y = *(const int64_t*)(c + 0x18);
				for (int i = 0; i < g_tgtCircleN; i++) {
					const double dx = (x - g_tgtCircle[i].x) / 65536.0, dy = (y - g_tgtCircle[i].y) / 65536.0;
					if (dx * dx + dy * dy <= (double)g_tgtCircle[i].r * g_tgtCircle[i].r) return 1;
				}
			} CW_EXCEPT {}
			return 0;
		}
		void UpdateTargets() {
			int nr = 0, nc = 0, nb = 0;
			for (const QuestData& q : g_quests) {
				if (q.state != QuestState::Active) continue;
				if (q.type == QuestType::KillMobs && q.targetRace >= 0 && nr < 8) g_tgtRace[nr++] = q.targetRace;
				else if (q.type == QuestType::ClearLocation && nc < 4) g_tgtCircle[nc++] = { q.targetX, q.targetY, q.targetRadiusBlocks };
				else if (q.type == QuestType::KillBoss && nb < 4) { auto it = g_boss.find(q.id); if (it != g_boss.end()) g_tgtBoss[nb++] = it->second; }
			}
			g_tgtRaceN = nr; g_tgtCircleN = nc; g_tgtBossN = nb;
		}
		// 2026-11-03 (2): Lupe NUR ueber Questgebern (nicht ueber Gegnern). Questgeber wie QuestGiver(): Feindlichkeit 3,
		// Volk 0..16, keine Haendler/Berufe (Klasse < 0x80), nicht Koenig/Hueterin. Native Missions-NPCs (Heimatzone mit
		// Mission) behalten danach ihr Sprech-Symbol (0x4B736D..0x4B7407 ueberschreibt das Zeichen).
		int __cdecl IsQuestGiverC(const uint8_t* c) {
			CW_TRY {
				if (!c || c[0x60] != 3) return 0;
				const int race = *(const int*)(c + 0x64); if (race < 0 || race > 16) return 0;
				if (c[0x140] >= 0x80) return 0;
				if (*(const float*)(c + 0x16C) <= 0.0f) return 0;
				return City::IsStoryNpc(*(const uint64_t*)(c + 0x08)) ? 0 : 1;
			} CW_EXCEPT { return 0; }
		}
		void InstallSignPatch() {
			if (g_signPatched) return;
			uint8_t* a = (uint8_t*)(uintptr_t)Cw::Adr(0x4B72CB); uint8_t* b = (uint8_t*)(uintptr_t)Cw::Adr(0x4B7355);
			static const uint8_t oa[10] = { 0x80, 0x7E, 0x60, 0x03, 0x0F, 0x85, 0xB0, 0x03, 0x00, 0x00 };
			static const uint8_t ob[9] = { 0x3C, 0x89, 0x75, 0x14, 0x68, 0x00, 0x0A, 0x00, 0x00 };
			if (!a || !b || memcmp(a, oa, 10) != 0 || memcmp(b, ob, 9) != 0) { InterlockedExchange(&g_signPatched, -1); std::cout << "[Quest] Lupe: Bytes an 0x4B72CB/0x4B7355 passen nicht -- keine Lupe." << std::endl; return; }
			uint8_t* c = (uint8_t*)VirtualAlloc(nullptr, 128, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!c) return;
			auto rel = [](uint8_t* at, uint32_t to) { *(int32_t*)at = (int32_t)(to - ((uint32_t)(uintptr_t)at + 4)); };
			const uint32_t natA = Cw::Adr(0x4B72D5), skipA = Cw::Adr(0x4B7685), yesB = Cw::Adr(0x4B735E), noB = Cw::Adr(0x4B736D);
			int k = 0;
			// Hoehle 1 (bei c+0)
			uint8_t* c1 = c;
			c[k++] = 0x80; c[k++] = 0x7E; c[k++] = 0x60; c[k++] = 0x03;           // cmp byte [esi+0x60],3
			c[k++] = 0x0F; c[k++] = 0x84; int jeA = k; k += 4;                      // je native
			c[k++] = 0x60; c[k++] = 0x56;                                           // pushad; push esi
			c[k++] = 0xE8; rel(c + k, (uint32_t)(uintptr_t)&IsQuestTargetC); k += 4;
			c[k++] = 0x83; c[k++] = 0xC4; c[k++] = 0x04;                           // add esp,4
			c[k++] = 0x85; c[k++] = 0xC0; c[k++] = 0x61;                           // test eax,eax; popad
			c[k++] = 0x0F; c[k++] = 0x85; int jnzA = k; k += 4;                     // jnz native
			c[k++] = 0xE9; rel(c + k, skipA); k += 4;                               // jmp 0x4B7685
			const int natAt = k; c[k++] = 0xE9; rel(c + k, natA); k += 4;           // native: jmp 0x4B72D5
			*(int32_t*)(c + jeA) = natAt - (jeA + 4); *(int32_t*)(c + jnzA) = natAt - (jnzA + 4);
			// Hoehle 2
			uint8_t* c2 = c + k;
			c[k++] = 0x3C; c[k++] = 0x89;                                           // cmp al,0x89
			c[k++] = 0x0F; c[k++] = 0x84; int jeB = k; k += 4;                      // je yes
			c[k++] = 0x60; c[k++] = 0x56;
			c[k++] = 0xE8; rel(c + k, (uint32_t)(uintptr_t)&IsQuestGiverC); k += 4;
			c[k++] = 0x83; c[k++] = 0xC4; c[k++] = 0x04;
			c[k++] = 0x85; c[k++] = 0xC0; c[k++] = 0x61;
			c[k++] = 0x0F; c[k++] = 0x85; int jnzB = k; k += 4;                     // jnz yes
			c[k++] = 0xE9; rel(c + k, noB); k += 4;                                 // jmp 0x4B736D
			const int yesAt = k; c[k++] = 0x68; *(uint32_t*)(c + k) = 0xA00; k += 4; // push 0xA00 (Lupe)
			c[k++] = 0xE9; rel(c + k, yesB); k += 4;                                // jmp 0x4B735E
			*(int32_t*)(c + jeB) = yesAt - (jeB + 4); *(int32_t*)(c + jnzB) = yesAt - (jnzB + 4);
			uint8_t pa[10]; memset(pa, 0x90, 10); pa[0] = 0xE9; *(int32_t*)(pa + 1) = (int32_t)((uint32_t)(uintptr_t)c1 - ((uint32_t)(uintptr_t)a + 5));
			uint8_t pb[9]; memset(pb, 0x90, 9); pb[0] = 0xE9; *(int32_t*)(pb + 1) = (int32_t)((uint32_t)(uintptr_t)c2 - ((uint32_t)(uintptr_t)b + 5));
			(void)pa; (void)c1;                                                     // Hoehle 1 (Gegner in den Zeichen-Block) bleibt aus
			Cw::Hook::WritePtr("Quests", "Lupe ueber Questgebern: Sprung 0x4B7355 in Hoehle", b, pb, 9, Cw::Hook::K_JMP);
			InterlockedExchange(&g_signPatched, 1);
			std::cout << "[Quest] Lupe ueber Questgebern aktiv (Hoehle an 0x4B7355, Symbol 0xA00)." << std::endl;
		}

		// Chatbefehle: der gemeinsame Verteiler Cw::Befehle (Hook auf handleKeyDown 0x47E1B0, frueher hier) fragt diesen Behandler bei Enter.
		// Verhalten wie zuvor: "/quest...", "/q" und "/q ..." gehoeren dem Questsystem; die Zeile wird verschluckt.
		bool QuestBefehl(cube::GameController* gc, const wchar_t* buf) {
			if (_wcsnicmp(buf, L"/quest", 6) == 0 || _wcsicmp(buf, L"/q") == 0 || _wcsnicmp(buf, L"/q ", 3) == 0) {
				HandleChatCommand(gc, std::wstring(buf));
				return true;
			}
			return false;
		}
	} // namespace
}
namespace Quests {
	cube::GameController* GetGameController() { return cube::GetGameController(); }

	void Init() {
		if (g_hooked) return;
		g_hooked = true;
		const wchar_t* syn = L"/quest [list | cancel | test]  (kurz: /q)";
		bool ok = Cw::Befehle::Melde(L"/quest", syn, &QuestBefehl);
		ok = Cw::Befehle::Melde(L"/q", syn, &QuestBefehl) && ok;
		std::cout << "[Quest] Chatbefehle /quest: " << (ok ? "aktiv (Verteiler Cw::Befehle)" : "FEHLT (Hook handleKeyDown 0x47E1B0 nicht gesetzt)") << std::endl;
		std::cout << "[Quest] Selbsttest: " << (RunSelfTests() ? "ok" : "FEHLER") << std::endl;
		InstallSignPatch();
	}

	void Tick(cube::GameController* gc) {
		if (!gc || !gc->local_player) return;
		Init();
		int64_t px, py, pz;
		if (!Cw::Spiel::SpielerPos(gc, &px, &py, &pz)) return;
		const int level = Cw::Spiel::SpielerLevel(gc);
		{   // Welt/Charakter gewechselt -> deren Stand laden
			std::string k = KeyFor(gc);
			if (k != g_key && !Cw::Ablage::CharName(gc).empty()) { g_key = k; g_watch.clear(); g_boss.clear(); LoadQuests(); }
		}
		const DWORD now = GetTickCount();
		{   // Namen der Questgeber auf den Namen aus dem Spiel bringen (auch bei alten Quests), alle 2 s
			static DWORD lastName = 0; bool changed = false;
			if (now - lastName > 2000) {
				lastName = now;
				for (QuestData& q : g_quests) { std::wstring w; if (LiveNpcName(q.giverNpcGuid, w) && w != q.giverName) { q.giverName = w; changed = true; } }
				if (changed) SaveQuests();
			}
		}
		// Ort erreicht (Erkundung), Anfuehrer setzen
		for (QuestData& q : g_quests) {
			if (q.state != QuestState::Active) continue;
			if (q.type == QuestType::ExploreLocation && Dist2D(px, py, q.targetX, q.targetY) <= q.targetRadiusBlocks) {
				q.currentCount = q.requiredCount;
				Chat(gc, L"[Quest] You reached " + q.targetLocationName + L".", 0.4f, 0.95f, 1.0f);
				CheckDone(gc, q);
			}
			SpawnBossIfNear(gc, q, px, py, pz, level);
		}
		// Wesen in der Naehe: Siege zaehlen, Questgeber finden (alle 250 ms)
		static MobLab::CreatureInfo s_near{}; static bool s_have = false;
		if (now - g_lastScan >= 250) {
			MobLab::CreatureInfo nearest{}; bool haveNpc = false;
			g_lastScan = now;
			static MobLab::CreatureInfo buf[256];
			int n = MobLab::ListCreaturesNear(gc, px >> 16, py >> 16, pz >> 16, 64, 40, buf, 256);
			double best = kNpcRadius;
			for (int i = 0; i < n; i++) {
				const MobLab::CreatureInfo& c = buf[i];
				if (c.hostility == 1) {
					uint8_t* cr = (uint8_t*)MobLab::CreatureByGuid(gc, c.guid); uint16_t fl = 0;
					if (!cr || !Cw::Lies(cr + 0x7E, fl) || MobLab::PassiveOf(fl, c.race)) continue;   // friedliche Tiere zaehlen nicht
					auto it = g_watch.find(c.guid);
					if (c.hp <= 0.0f) { if (it != g_watch.end()) { g_watch.erase(it); OnKill(gc, c.guid, c.race, c.x << 16, c.y << 16, px, py); } }
					else if (it == g_watch.end()) g_watch[c.guid] = { c.hp, c.hp, now, c.x << 16, c.y << 16, c.z << 16, c.race };
					else { it->second.seen = now; it->second.hpLast = c.hp; it->second.x = c.x << 16; it->second.y = c.y << 16; }
				}
			}
			// Questgeber getrennt im engen Umkreis suchen (Tierdichte x4: die Liste oben ist in Doerfern schnell voll)
			static MobLab::CreatureInfo nb[64];
			const int nn = MobLab::ListCreaturesNear(gc, px >> 16, py >> 16, pz >> 16, 8, 8, nb, 64);
			for (int i = 0; i < nn; i++) {
				const MobLab::CreatureInfo& c = nb[i];
				if (!QuestGiver(gc, c)) continue;
				const double d = std::sqrt((double)(c.x - (px >> 16)) * (c.x - (px >> 16)) + (double)(c.y - (py >> 16)) * (c.y - (py >> 16)) + (double)(c.z - (pz >> 16)) * (c.z - (pz >> 16)));
				if (d < best) { best = d; nearest = c; haveNpc = true; }
			}
			// verschwunden nach deutlichem Lebensverlust = besiegt (Leichen werden oft sofort entfernt)
			for (auto it = g_watch.begin(); it != g_watch.end(); ) {
				const DWORD age = now - it->second.seen;
				if (age > 600 && it->second.hpLast < it->second.hp0 * 0.6f) { const uint64_t g = it->first; const Watch w = it->second; it = g_watch.erase(it); OnKill(gc, g, w.race, w.x, w.y, px, py); }
				else if (age > 5000) it = g_watch.erase(it);
				else ++it;
			}
			if (haveNpc && (nearest.guid != g_lastHintGuid || now - g_lastHint > 60000)) {
				g_lastHintGuid = nearest.guid; g_lastHint = now;
				Chat(gc, NpcName(nearest.guid) + L" might have a task for you. [R]", 0.75f, 0.95f, 1.0f);
			}
			s_near = nearest; s_have = haveNpc;
		}
		{   // [R] -- je Bild, nur im Spiel (kein Chat, kein Menue)
			const bool r = NativeUi::PlayInputCached() && (GetAsyncKeyState('R') & 0x8000) != 0;
			if (r && !g_rWas) {
				if (s_have) Interact(gc, s_near, px, py, level);
				else {   // Fehlersuche: wer steht da, und warum gibt er nichts? (hoechstens 8 Meldungen je Sitzung)
					static int logs = 0;
					if (logs < 8) {
						logs++;
						static MobLab::CreatureInfo nb[32];
						const int nn = MobLab::ListCreaturesNear(gc, px >> 16, py >> 16, pz >> 16, 8, 8, nb, 32);
						std::cout << "[Quest] R ohne Questgeber, " << nn << " Wesen in 8 Bloecken:";
						for (int i = 0; i < nn && i < 8; i++)
							std::cout << " [Feindl. " << nb[i].hostility << ", Rasse " << nb[i].race << ", Klasse 0x" << std::hex << nb[i].cls << std::dec
							          << ", Abstand " << (int)std::sqrt((double)(nb[i].x - (px >> 16)) * (nb[i].x - (px >> 16)) + (double)(nb[i].y - (py >> 16)) * (nb[i].y - (py >> 16))) << "]";
						std::cout << std::endl;
					}
				}
			}
			g_rWas = r;
		}
		// Testtasten nur mit Schalter quest_testtasten=1
		static DWORD lastSw = 0; static bool testKeys = false;
		if (now - lastSw > 3000) { lastSw = now; testKeys = Cw::Schalter::Get("quest_testtasten", false); }
		if (testKeys && NativeUi::PlayInputCached()) {
			static bool f6 = false, f7 = false, f8 = false;
			const bool k6 = (GetAsyncKeyState(VK_F6) & 0x8000) != 0, k7 = (GetAsyncKeyState(VK_F7) & 0x8000) != 0, k8 = (GetAsyncKeyState(VK_F8) & 0x8000) != 0;
			if (k6 && !f6) HandleChatCommand(gc, L"/quest new");
			if (k7 && !f7) HandleChatCommand(gc, L"/quest tp");
			if (k8 && !f8) HandleChatCommand(gc, L"/quest simkill");
			f6 = k6; f7 = k7; f8 = k8;
		}
	}

	std::vector<QuestMarkerInfo> GetActiveQuestMarkers() {
		std::vector<QuestMarkerInfo> out;
		for (const QuestData& q : g_quests) {
			QuestMarkerInfo m;
			if (q.state == QuestState::Active && q.type != QuestType::KillMobs) {
				m.worldX = q.targetX; m.worldY = q.targetY; m.worldZ = q.targetZ;
				m.label = q.targetLocationName; m.colorRgb = q.type == QuestType::ExploreLocation ? 0x00E5FF : 0xFFAA00;
				out.push_back(m);
			} else if (q.state == QuestState::ReadyToTurnIn) {
				m.worldX = q.giverX; m.worldY = q.giverY; m.worldZ = q.giverZ;
				m.label = L"Turn in: " + q.giverName; m.colorRgb = 0x33FF55; m.isReturnNpc = true;
				out.push_back(m);
			}
		}
		return out;
	}

	std::wstring GetHudOverlayText(cube::Creature* player) {
		std::wstringstream ss;
		int64_t px = 0, py = 0;
		if (player) { px = player->entity_data.position.X; py = player->entity_data.position.Y; }
		for (const QuestData& q : g_quests) {
			if (q.state == QuestState::Active) {
				ss << q.title << L"  " << q.currentCount << L"/" << q.requiredCount;
				if (player && q.type != QuestType::KillMobs) ss << L"  " << (int)Dist2D(px, py, q.targetX, q.targetY) << L"m " << Compass(px, py, q.targetX, q.targetY);
				ss << L"\n";
			} else if (q.state == QuestState::ReadyToTurnIn) {
				ss << q.title << L"  -> " << q.giverName;
				if (player) ss << L"  " << (int)Dist2D(px, py, q.giverX, q.giverY) << L"m " << Compass(px, py, q.giverX, q.giverY);
				ss << L"\n";
			}
		}
		return ss.str();
	}

	void DrawHud(cube::GameController* gc, int w, int h) {
		(void)h;
		if (!gc || !gc->local_player) return;
		std::wstring t = GetHudOverlayText(gc->local_player);
		if (t.empty()) return;
		// 2026-11-10: Zeilenumbruch -- je Quest hoechstens ~40 Zeichen je Zeile (Breite der Minikarte 300 px, ~7 px je
		// Zeichen), an Leerzeichen umbrechen, Folgezeilen eingerueckt; so bleiben auch lange Titel ganz lesbar.
		const size_t kMax = 40;
		std::wstring out; size_t a = 0;
		while (a < t.size()) {
			size_t b = t.find(L'\n', a); if (b == std::wstring::npos) b = t.size();
			std::wstring line = t.substr(a, b - a), cur; bool first = true;
			size_t p = 0;
			while (p <= line.size()) {
				size_t q = line.find(L' ', p); if (q == std::wstring::npos) q = line.size();
				std::wstring word = line.substr(p, q - p);
				while (word.size() > kMax) { if (!cur.empty()) { out += cur + L"\n"; cur.clear(); first = false; } out += word.substr(0, kMax) + L"\n"; word = word.substr(kMax); first = false; }
				const size_t lim = first ? kMax : kMax - 2;
				if (!cur.empty() && cur.size() + 1 + word.size() > lim) { out += cur + L"\n"; cur.clear(); first = false; }
				if (!word.empty()) { if (cur.empty() && !first) cur = L"  "; else if (!cur.empty() && cur != L"  ") cur += L' '; cur += word; }
				p = q + 1;
			}
			if (!cur.empty()) out += cur + L"\n";
			a = b + 1;
		}
		std::string u = W2U(out);
		// mittig unter der Minikarte des Spiels (Schere 320..20 px vom rechten Rand, 20..320 px von oben; WorldMap.cpp:222)
		NativeUi::HudText(gc, u, (float)(w - 170), 334.0f, 1);
	}

	static std::wstring NormCmd(const std::wstring& in) {
		std::wstring o; bool sp = false;
		for (wchar_t ch : in) {
			if (ch == L'\r' || ch == L'\n') continue;
			if (ch == L' ' || ch == L'\t') { sp = !o.empty(); continue; }
			if (sp) { o += L' '; sp = false; }
			o += (wchar_t)towlower(ch);
		}
		if (o.rfind(L"/q ", 0) == 0 || o == L"/q") o = L"/quest" + o.substr(2);
		if (o == L"/quests") o = L"/quest";
		return o;
	}
	bool HandleChatCommand(cube::GameController* gc, const std::wstring& raw) {
		const std::wstring msg = NormCmd(raw);
		if (msg.rfind(L"/quest", 0) != 0) return false;
		int64_t px = 0, py = 0, pz = 0; const bool havePlayer = Cw::Spiel::SpielerPos(gc, &px, &py, &pz); const int level = Cw::Spiel::SpielerLevel(gc);
		if (msg == L"/quest" || msg == L"/quest list") {
			bool any = false;
			for (const QuestData& q : g_quests) {
				if (q.state != QuestState::Active && q.state != QuestState::ReadyToTurnIn) continue;
				any = true;
				const bool back = q.state == QuestState::ReadyToTurnIn;
				const int64_t tx = back ? q.giverX : q.targetX, ty = back ? q.giverY : q.targetY;
				Chat(gc, L"#" + std::to_wstring(q.id) + L" " + q.title + L" [" + std::to_wstring(q.currentCount) + L"/" + std::to_wstring(q.requiredCount) + L"]" +
					(back ? L" done, return to " + q.giverName : std::wstring()) +
					(havePlayer ? L" - " + std::to_wstring((int)Dist2D(px, py, tx, ty)) + L" blocks " + Compass(px, py, tx, ty) : std::wstring()), 0.6f, 0.95f, 1.0f);
			}
			if (!any) Chat(gc, L"No quests. Talk to villagers and townsfolk with [R].", 0.8f, 0.8f, 0.8f);
			return true;
		}
		if (msg == L"/quest abbrechen" || msg == L"/quest cancel") {
			int n = 0; for (QuestData& q : g_quests) if (q.state == QuestState::Active) { q.state = QuestState::Completed; q.rewardCopper = q.rewardXp = q.rewardPlatinum = 0; n++; }
			SaveQuests(); Chat(gc, std::to_wstring(n) + L" quest(s) cancelled.", 1.0f, 0.6f, 0.4f); return true;
		}
		if (msg == L"/quest test") { Chat(gc, RunSelfTests() ? L"[Quest self-test] ok" : L"[Quest self-test] FAILED", 0.6f, 1.0f, 0.6f); return true; }
		// Testbefehle nur mit Schalter quest_testtasten=1
		if (Cw::Schalter::Get("quest_testtasten", false) && havePlayer) {
			if (msg == L"/quest new") {
				QuestData q = MakeQuest(gc, 9000ULL + g_quests.size(), px, py, pz, level, (uint32_t)g_quests.size());
				q.state = QuestState::Active; g_quests.push_back(q); SaveQuests();
				Chat(gc, L"[Test] " + q.title + L" - " + q.description, 0.4f, 1.0f, 0.5f); return true;
			}
			if (msg == L"/quest simkill") { OnKill(gc, 0, -1, px, py, px, py); return true; }
			if (msg == L"/quest tp") {
				for (const QuestData& q : g_quests) {
					if (q.state != QuestState::Active && q.state != QuestState::ReadyToTurnIn) continue;
					const bool back = q.state == QuestState::ReadyToTurnIn;
					cube::Creature* p = gc->local_player;
					p->entity_data.position.X = back ? q.giverX : q.targetX; p->entity_data.position.Y = back ? q.giverY : q.targetY;
					p->entity_data.position.Z = (back ? q.giverZ : q.targetZ) + (int64_t)(40 * kU);
					Chat(gc, L"[Test] Teleport to " + (back ? q.giverName : q.targetLocationName), 0.5f, 1.0f, 0.8f); return true;
				}
				return true;
			}
		}
		Chat(gc, L"Unknown: '" + msg + L"'. Commands: /quest list | /quest cancel | /quest test", 0.9f, 0.9f, 0.9f);
		return true;
	}

	bool SaveQuests() {
		if (g_key.empty()) return false;
		std::ostringstream o;
		o << "# Quests v2: id giver typ zustand ziel stand gx gy gz tx ty tz radius kupfer xp platin zurueck seq rasse\tgeber\twesen\tort\n";
		for (const QuestData& q : g_quests) {
			if (q.state == QuestState::Completed) continue;                        // Erledigtes nicht ewig mitschleppen
			o << q.id << ' ' << q.giverNpcGuid << ' ' << (int)q.type << ' ' << (int)q.state << ' ' << q.requiredCount << ' ' << q.currentCount << ' '
			  << q.giverX << ' ' << q.giverY << ' ' << q.giverZ << ' ' << q.targetX << ' ' << q.targetY << ' ' << q.targetZ << ' '
			  << q.targetRadiusBlocks << ' ' << q.rewardCopper << ' ' << q.rewardXp << ' ' << q.rewardPlatinum << ' ' << (q.requireReturnToNpc ? 1 : 0) << ' ' << q.seq << ' ' << q.targetRace
			  << '\t' << W2U(q.giverName) << '\t' << W2U(q.targetMobName) << '\t' << W2U(q.targetLocationName) << '\n';
		}
		Cw::Ablage::WriteText(g_key, o.str());
		return true;
	}

	bool LoadQuests() {
		g_quests.clear();
		if (g_key.empty()) return false;
		std::istringstream in(Cw::Ablage::Txt(g_key)); std::string line;
		while (std::getline(in, line)) {
			if (line.empty() || line[0] == '#') continue;
			size_t tab = line.find('\t'); std::string nums = line.substr(0, tab);
			std::istringstream s(nums); QuestData q; int ty = 0, st = 0, ret = 0;
			if (!(s >> q.id >> q.giverNpcGuid >> ty >> st >> q.requiredCount >> q.currentCount >> q.giverX >> q.giverY >> q.giverZ
				>> q.targetX >> q.targetY >> q.targetZ >> q.targetRadiusBlocks >> q.rewardCopper >> q.rewardXp >> q.rewardPlatinum >> ret >> q.seq)) continue;
			if (!(s >> q.targetRace)) continue;                                    // alter Stand (v1, deutsche Orte) -> verwerfen
			q.type = (QuestType)ty; q.state = (QuestState)st; q.requireReturnToNpc = ret != 0;
			q.giverName = NpcName(q.giverNpcGuid);
			if (tab != std::string::npos) {
				std::vector<std::string> f; size_t a = tab + 1;
				while (a <= line.size()) { size_t b = line.find('\t', a); if (b == std::string::npos) b = line.size(); f.push_back(line.substr(a, b - a)); a = b + 1; }
				if (f.size() >= 1 && !f[0].empty()) q.giverName = U2W(f[0]);
				if (f.size() >= 2) q.targetMobName = OhneChief(U2W(f[1]));
				if (AlterName(q.giverName)) q.giverName = NpcName(q.giverNpcGuid);          // alter erfundener Name -> echter Name
				if (f.size() >= 3) q.targetLocationName = U2W(f[2]);
			}
			FillTexts(q);
			if (q.id >= g_nextId) g_nextId = q.id + 1;
			g_quests.push_back(q);
		}
		std::cout << "[Quest] " << g_quests.size() << " offene Auftraege geladen (" << g_key << ")." << std::endl;
		return true;
	}

	bool RunSelfTests() {
		const auto keep = g_quests; const uint32_t keepId = g_nextId; const std::string keepKey = g_key;
		g_key.clear(); g_quests.clear();
		bool ok = true;
		QuestData q = MakeQuest(nullptr, 12345ULL, 100 * 65536LL, 200 * 65536LL, 10 * 65536LL, 5, 0);
		q.type = QuestType::KillMobs; q.state = QuestState::Active; q.requiredCount = 3; q.currentCount = 0; q.requireReturnToNpc = false;
		g_quests.push_back(q);
		OnKill(nullptr, 1, -1, 0, 0, 0, 0); OnKill(nullptr, 2, -1, 0, 0, 0, 0);
		if (g_quests[0].currentCount != 2 || g_quests[0].state != QuestState::Active) ok = false;
		OnKill(nullptr, 3, -1, 0, 0, 0, 0);
		if (g_quests[0].state != QuestState::Completed) ok = false;
		QuestData c = MakeQuest(nullptr, 777ULL, 0, 0, 0, 5, 1);
		c.type = QuestType::ClearLocation; c.state = QuestState::Active; c.requiredCount = 1; c.requireReturnToNpc = true; c.targetX = 0; c.targetY = 0;
		g_quests.push_back(c);
		OnKill(nullptr, 4, -1, 5 * 65536LL, 0, 0, 0);
		if (g_quests[1].state != QuestState::ReadyToTurnIn) ok = false;
		if (std::fabs(Dist2D(0, 0, 10 * 65536LL, 0) - 10.0) > 0.01) ok = false;
		g_quests = keep; g_nextId = keepId; g_key = keepKey;
		return ok;
	}

	std::string Status() {
		int a = 0, r = 0; for (const QuestData& q : g_quests) { if (q.state == QuestState::Active) a++; if (q.state == QuestState::ReadyToTurnIn) r++; }
		return "Quests: " + std::to_string(a) + " aktiv, " + std::to_string(r) + " zur Abgabe (" + (g_key.empty() ? std::string("kein Spielstand") : g_key) + ")";
	}
}
