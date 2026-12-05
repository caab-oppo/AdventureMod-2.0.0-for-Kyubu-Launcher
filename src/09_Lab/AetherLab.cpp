#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// AetherLab.cpp -- LAB-Reiter "Aether" (2026-11-03). Siehe AetherLab.h.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "AetherLab.h"
#include "02_Welt/Aether.h"
#include "LabBridge.h"
#include "LabStructure.h"
#include <shellapi.h>
#include <string>
#include <vector>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <algorithm>

namespace AetherLab {
	static HFONT g_font = NULL, g_bold = NULL;
	void SetFonts(HFONT normal, HFONT bold) { g_font = normal; g_bold = bold; }
	static void Say(const std::string& s) { LabBridge::Log("[LAB] " + s); }

	enum {
		ID_TIMER = 1,
		ID_TO_REALM = 100, ID_TO_DUNGEON, ID_TO_PORTAL, ID_BACK, ID_TEST_PORTAL, ID_RESET, ID_CLEAR, ID_OPEN_MOBS, ID_OPEN_CFG,
		ID_APPLY = 200, ID_SAVE, ID_RELOAD, ID_TEST_MOB, ID_MOBLIST, ID_ON, ID_LOOT,
		ID_TI_GOTO = 400, ID_TI_BUILD, ID_TI_SPAWN, ID_TI_LOOT, ID_TI_TYPE,
		ID_FIELD0 = 300,
	};
	struct Field { const char* label; int Aether::Settings::* m; };
	static const Field kFields[] = {
		{ "Portal-Raster (Zonen)", &Aether::Settings::portalGrid }, { "Portal-Anteil (%)", &Aether::Settings::portalPct },
		{ "Insel-Groesse (Bloecke)", &Aether::Settings::isleScale }, { "Insel-Anteil (%)", &Aether::Settings::isleDensity },
		{ "Insel-Hoehe min", &Aether::Settings::isleTopMin },        { "Insel-Hoehe max", &Aether::Settings::isleTopMax },
		{ "Insel-Dicke max", &Aether::Settings::isleThick },         { "Huegel", &Aether::Settings::hill },
		{ "Baeume (% der Felder)", &Aether::Settings::treePct },                { "Wolken je Zone (%)", &Aether::Settings::cloudPct },
		{ "Wolken-Hoehe min", &Aether::Settings::cloudZMin },        { "Wolken-Hoehe max", &Aether::Settings::cloudZMax },
		{ "Ankunftsinsel Hoehe", &Aether::Settings::arriveTop },     { "Dungeon-Insel Hoehe", &Aether::Settings::dungeonTop },
		{ "Wolkenboden (Hoehe)", &Aether::Settings::floorZ },        { "Fall-Hoehe (zurueck)", &Aether::Settings::fallZ },
		{ "Tiere gleichzeitig", &Aether::Settings::animalMax },       { "Feinde gleichzeitig", &Aether::Settings::enemyMax },
		{ "Waechter im Dungeon", &Aether::Settings::sentryCount },   { "Boss: Level +", &Aether::Settings::bossLvlPlus },
		{ "Titanen-Inseln (%)", &Aether::Settings::titanPct },       { "Titanen je Insel", &Aether::Settings::titanMax },
		{ "Titanen: Level +", &Aether::Settings::titanLvlPlus },     { "Titanen-Truhen: Level +", &Aether::Settings::lootPlus },
		{ "Titanen-Bauart (-1..2)", &Aether::Settings::titanType },  { "Titanen-Bau Groesse (%)", &Aether::Settings::titanBuildPct },
		{ "Saeulenhoehe (0 = auto)", &Aether::Settings::titanColH }, { "Tuerhoehe (0 = auto)", &Aether::Settings::titanDoorH },
		{ "Gras/Blumen (Promille)", &Aether::Settings::plantPermille },
		{ "Titanen: Leben x", &Aether::Settings::titanHpMul },       { "Titanen: Schaden %", &Aether::Settings::titanDmgPct },
		{ "Schnelle Erzeugung (1/0)", &Aether::Settings::fastGen },
	};

	static const int kFieldCount = (int)(sizeof(kFields) / sizeof(kFields[0]));
	static HWND g_status = NULL, g_edit[kFieldCount] = {}, g_bossSize = NULL, g_animals = NULL, g_enemies = NULL, g_sentries = NULL, g_boss = NULL;
	static HWND g_on = NULL, g_loot = NULL, g_mobList = NULL, g_tiType = NULL;

	static std::string GetText(HWND h) { char b[1024] = {}; GetWindowTextA(h, b, sizeof(b)); return b; }
	static void FillFields() {
		const Aether::Settings s = Aether::Get();
		for (int i = 0; i < kFieldCount; i++) SetWindowTextA(g_edit[i], std::to_string(s.*(kFields[i].m)).c_str());
		char b[32]; snprintf(b, sizeof(b), "%.2f", s.bossSize); SetWindowTextA(g_bossSize, b);
		SetWindowTextA(g_animals, s.animals.c_str()); SetWindowTextA(g_enemies, s.enemies.c_str());
		SetWindowTextA(g_sentries, s.sentries.c_str()); SetWindowTextA(g_boss, s.boss.c_str());
		SendMessageA(g_on, BM_SETCHECK, s.on ? BST_CHECKED : BST_UNCHECKED, 0);
		SendMessageA(g_loot, BM_SETCHECK, s.loot ? BST_CHECKED : BST_UNCHECKED, 0);
	}
	static Aether::Settings ReadFields() {
		Aether::Settings s = Aether::Get();
		for (int i = 0; i < kFieldCount; i++) s.*(kFields[i].m) = atoi(GetText(g_edit[i]).c_str());
		s.bossSize = (float)atof(GetText(g_bossSize).c_str());
		s.animals = GetText(g_animals); s.enemies = GetText(g_enemies); s.sentries = GetText(g_sentries); s.boss = GetText(g_boss);
		s.on = SendMessageA(g_on, BM_GETCHECK, 0, 0) == BST_CHECKED; s.loot = SendMessageA(g_loot, BM_GETCHECK, 0, 0) == BST_CHECKED;
		return s;
	}
	// Mob-Liste aus Strukturen\Mobs\Aether\_aether.txt (aether_mobs.py)
	static void FillMobs() {
		SendMessageA(g_mobList, LB_RESETCONTENT, 0, 0);
		std::ifstream in(Lab::StructuresDir() + "\\Mobs\\Aether\\_aether.txt"); std::string l; int n = 0;
		while (std::getline(in, l)) {
			if (!l.empty() && l.back() == '\r') l.pop_back();
			if (l.empty() || l[0] == '#') continue;
			const std::vector<std::string> f = Cw::Teile(l, ';');
			if (f.size() < 4) continue;
			std::string row = f[0] + "   (" + f[1] + ", Rasse " + f[2] + ", " + f[3] + ")";
			SendMessageA(g_mobList, LB_ADDSTRING, 0, (LPARAM)row.c_str()); n++;
		}
		if (!n) SendMessageA(g_mobList, LB_ADDSTRING, 0, (LPARAM)"(keine _aether.txt -- python aether_mobs.py ausfuehren)");
		SendMessageA(g_mobList, LB_SETCURSEL, 0, 0);
	}
	static const char* Dir8(int deg) {
		static const char* n[8] = { "Ost (+X)", "Nordost", "Nord (+Y)", "Nordwest", "West (-X)", "Suedwest", "Sued (-Y)", "Suedost" };
		return n[((deg + 22) % 360) / 45];
	}
	static void RefreshStatus() {
		if (!g_status) return;
		const Aether::Info in = Aether::GetInfo();
		const Aether::Settings s = Aether::Get();
		std::string t;
		if (!in.game) t = "Nicht im Spiel. (Werte unten lassen sich trotzdem aendern und speichern.)\r\n";
		else {
			char b[600];
			if (in.switching) t += "WELTWECHSEL LAEUFT ...\r\n";
			if (in.inRealm) {
				snprintf(b, sizeof(b), "Welt: %s  --  HIMMELSWELT (eigene Welt, eigene Karte)  |  Ursprungswelt: %s\r\nSpieler: (%d, %d, %d)  |  Ankunftsinsel %d Bloecke Richtung %s (%d Grad)\r\n",
				          in.world.c_str(), in.origin.empty() ? "unbekannt" : in.origin.c_str(), in.px, in.py, in.pz, in.distRealm, Dir8(in.dirDeg), in.dirDeg);
			} else {
				snprintf(b, sizeof(b), "Welt: %s  --  Normalwelt%s  |  Spieler: (%d, %d, %d)\r\nPortal betreten oder \"Zur Himmelswelt\" -> Wechsel in die Welt 'Aether-...' (eigener Speicherstand + Karte)\r\n",
				          in.world.c_str(), s.on ? "" : " (Portale AUS)", in.px, in.py, in.pz);
			}
			t += b;
			snprintf(b, sizeof(b), "Bronze-Dungeon: %s%s  |  Rueckkehrpunkt: %s\r\n", in.bronzeDone ? "besiegt" : "offen", in.bossAlive ? " (Boss lebt)" : "", in.haveRet ? "gesetzt" : "keiner");
			t += b;
			snprintf(b, sizeof(b), "Mobs um dich: Tiere %d / %d, Feinde %d / %d, Waechter %d  |  Mob-Dateien %d  |  fremde Wesen entfernt %d  |  gebaute Himmelszonen %d\r\n",
			          in.animals, s.animalMax, in.enemies, s.enemyMax, in.sentries, in.mobFiles, in.foreign, in.zones);
			t += b;
		}
		t += "Portale (bekannt, sobald ihre Zone geladen wurde):";
		if (in.portals.empty()) t += " keine\r\n"; else t += "\r\n";
		for (const Aether::PortalInfo& p : in.portals) {
			char b[160]; snprintf(b, sizeof(b), "   (%d, %d, %d)  %d Bloecke  %s\r\n", p.x, p.y, p.z, p.dist, p.realm ? "[Rueckportal]" : "[in die Himmelswelt]"); t += b;
		}
		if (in.inRealm) {
			t += "Titanen-Inseln (bis 3000 Bloecke):"; t += in.titans.empty() ? " keine\r\n" : "\r\n";
			static const char* tn[3] = { "Tempel", "Rundtempel", "Halle" };
			for (const Aether::TitanInfo& ti : in.titans) {
				char b[200]; snprintf(b, sizeof(b), "   (%d, %d, %d)  %d Bloecke  %s%s\r\n", ti.x, ti.y, ti.z, ti.dist, tn[std::max(0, std::min(2, ti.type))],
				                      ti.titans ? (std::string("  -- ") + std::to_string(ti.titans) + " Titanen da").c_str() : ""); t += b;
			}
		}
		{ char b[80]; snprintf(b, sizeof(b), "Titanen-Truhen gefuellt seit Start: %d\r\n", in.titanChests); t += b; }
		if (!in.last.empty()) t += "Zuletzt: " + in.last + "\r\n";
		const std::string cur = GetText(g_status);
		if (cur != t) SetWindowTextA(g_status, t.c_str());
	}

	static LRESULT CALLBACK PageProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
		switch (m) {
			case WM_CREATE: {
				HINSTANCE hi = GetModuleHandleA(NULL);
				auto C = [&](const char* cls, const char* txt, DWORD st, int x, int y, int w, int ht, int id, DWORD ex = 0) {
					HWND c = CreateWindowExA(ex, cls, txt, WS_CHILD | WS_VISIBLE | st, x, y, w, ht, h, (HMENU)(INT_PTR)id, hi, NULL);
					SendMessageA(c, WM_SETFONT, (WPARAM)g_font, TRUE); return c;
				};
				auto Bold = [&](const char* txt, int x, int y, int w) { HWND c = C("STATIC", txt, 0, x, y, w, 18, 0); SendMessageA(c, WM_SETFONT, (WPARAM)g_bold, TRUE); };
				Bold("Aether / Himmelswelt  (Strukturen\\Aether\\aether.cfg, Mobs: Strukturen\\Mobs\\Aether)", 12, 12, 860);
				g_status = C("EDIT", "", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL, 12, 36, 600, 230, 0, WS_EX_CLIENTEDGE);
				const char* bt[] = { "Zur Himmelswelt (Weltwechsel)", "Zum Bronze-Dungeon", "Zum naechsten Portal", "Zurueck in die Ursprungswelt",
				                     "Testportal 40 Bloecke vor mir", "Bronze-Dungeon zuruecksetzen", "Alle Aether-Mobs entfernen", "Mob-Ordner oeffnen", "aether.cfg oeffnen" };
				for (int i = 0; i < 9; i++) C("BUTTON", bt[i], BS_PUSHBUTTON, 624, 36 + i * 26, 250, 24, ID_TO_REALM + i);

				Bold("Einstellungen", 12, 280, 300);
				g_on = C("BUTTON", "Portale in der Normalwelt an", BS_AUTOCHECKBOX, 140, 278, 260, 20, ID_ON);
				g_loot = C("BUTTON", "Beute: lila Waffe", BS_AUTOCHECKBOX, 410, 278, 200, 20, ID_LOOT);
				for (int i = 0; i < kFieldCount; i++) {
					const int col = i % 2, row = i / 2, x = 12 + col * 300, y = 306 + row * 25;
					C("STATIC", kFields[i].label, 0, x, y + 3, 170, 18, 0);
					g_edit[i] = C("EDIT", "", ES_AUTOHSCROLL, x + 175, y, 90, 22, ID_FIELD0 + i, WS_EX_CLIENTEDGE);
				}
				int y = 306 + ((kFieldCount + 1) / 2) * 25;
				C("STATIC", "Boss-Groesse (0 = .mob)", 0, 12, y + 3, 170, 18, 0); g_bossSize = C("EDIT", "", ES_AUTOHSCROLL, 187, y, 90, 22, 0, WS_EX_CLIENTEDGE);
				C("STATIC", "Boss", 0, 312, y + 3, 170, 18, 0); g_boss = C("EDIT", "", ES_AUTOHSCROLL, 487, y, 125, 22, 0, WS_EX_CLIENTEDGE); y += 27;
				C("STATIC", "Tiere", 0, 12, y + 3, 80, 18, 0); g_animals = C("EDIT", "", ES_AUTOHSCROLL, 92, y, 520, 22, 0, WS_EX_CLIENTEDGE); y += 25;
				C("STATIC", "Feinde", 0, 12, y + 3, 80, 18, 0); g_enemies = C("EDIT", "", ES_AUTOHSCROLL, 92, y, 520, 22, 0, WS_EX_CLIENTEDGE); y += 25;
				C("STATIC", "Waechter", 0, 12, y + 3, 80, 18, 0); g_sentries = C("EDIT", "", ES_AUTOHSCROLL, 92, y, 520, 22, 0, WS_EX_CLIENTEDGE); y += 30;
				C("BUTTON", "Uebernehmen (sofort)", BS_PUSHBUTTON, 12, y, 190, 26, ID_APPLY);
				C("BUTTON", "Speichern (aether.cfg)", BS_PUSHBUTTON, 212, y, 190, 26, ID_SAVE);
				C("BUTTON", "Neu laden", BS_PUSHBUTTON, 412, y, 200, 26, ID_RELOAD); y += 34;
				C("STATIC", "Inseln, Wolken und Hoehen gelten fuer Zonen, die NEU erzeugt werden (weit weg fliegen oder Welt neu "
				            "laden). Portal-Werte gelten fuer neue Zonen der Normalwelt. Mob-Listen: Dateinamen ohne .mob, mit Komma; ein Name "
				            "mehrfach = haeufiger. Fehlt eine .mob, spawnt ein natives Ersatztier.", SS_LEFT, 12, y, 600, 64, 0);

				Bold("Aether-Mobs (Rassen 400..)", 624, 280, 250);
				g_mobList = C("LISTBOX", "", WS_BORDER | WS_VSCROLL | LBS_NOTIFY, 624, 304, 250, 330, ID_MOBLIST);
				C("BUTTON", "Testmob 40 Bloecke vor mir", BS_PUSHBUTTON, 624, 640, 250, 26, ID_TEST_MOB);
				C("STATIC", "Ansehen/Teile verschieben: Reiter Tier-Werkstatt. Neu bauen: Projekt\\Werkzeuge\\Mobs\\aether_mobs.py",
				  SS_LEFT, 624, 672, 250, 48, 0);
				Bold("Titanen-Inseln", 624, 724, 250);
				C("BUTTON", "Zur naechsten Titanen-Insel", BS_PUSHBUTTON, 624, 746, 250, 24, ID_TI_GOTO);
				g_tiType = C("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL, 624, 774, 120, 200, ID_TI_TYPE);
				for (const char* n : { "zufaellig", "Tempel", "Rundtempel", "Halle" }) SendMessageA(g_tiType, CB_ADDSTRING, 0, (LPARAM)n);
				SendMessageA(g_tiType, CB_SETCURSEL, 1, 0);
				C("BUTTON", "Testbau vor mir", BS_PUSHBUTTON, 750, 773, 124, 24, ID_TI_BUILD);
				C("BUTTON", "Titanen vor mir rufen", BS_PUSHBUTTON, 624, 802, 124, 24, ID_TI_SPAWN);
				C("BUTTON", "Truhen-Beute testen", BS_PUSHBUTTON, 750, 802, 124, 24, ID_TI_LOOT);
				C("STATIC", "Testbau: Mitte 120 Bloecke vor dir (+X), Groesse/Saeulen/Tuer aus den Feldern links (erst Uebernehmen).",
				  SS_LEFT, 624, 830, 250, 44, 0);
				FillFields(); FillMobs(); RefreshStatus();
				SetTimer(h, ID_TIMER, 500, NULL);
				return 0;
			}
			case WM_TIMER: if (wp == ID_TIMER && IsWindowVisible(h)) RefreshStatus(); return 0;
			case WM_COMMAND: {
				const int id = LOWORD(wp);
				switch (id) {
					case ID_TO_REALM:    Aether::Request(Aether::CMD_TO_REALM);     Say("Aether: Teleport zur Himmelswelt angefordert."); break;
					case ID_TO_DUNGEON:  Aether::Request(Aether::CMD_TO_DUNGEON);   Say("Aether: Teleport zum Bronze-Dungeon angefordert."); break;
					case ID_TO_PORTAL:   Aether::Request(Aether::CMD_TO_PORTAL);    Say("Aether: Teleport zum naechsten Portal angefordert."); break;
					case ID_BACK:        Aether::Request(Aether::CMD_BACK);         Say("Aether: zurueck angefordert."); break;
					case ID_TEST_PORTAL: Aether::Request(Aether::CMD_TEST_PORTAL);  Say("Aether: Testportal 40 Bloecke vor dir (+X) angefordert."); break;
					case ID_RESET:       Aether::Request(Aether::CMD_RESET_BRONZE); Say("Aether: Bronze-Dungeon zuruecksetzen angefordert."); break;
					case ID_CLEAR:       Aether::Request(Aether::CMD_CLEAR_MOBS);   Say("Aether: Mobs entfernen angefordert."); break;
					case ID_OPEN_MOBS:   ShellExecuteA(NULL, "open", (Lab::StructuresDir() + "\\Mobs\\Aether").c_str(), NULL, NULL, SW_SHOWNORMAL); break;
					case ID_OPEN_CFG:    ShellExecuteA(NULL, "open", Aether::SettingsPath().c_str(), NULL, NULL, SW_SHOWNORMAL); break;
					case ID_APPLY:       Aether::Set(ReadFields()); FillFields(); Say("Aether: Einstellungen uebernommen (noch nicht gespeichert)."); break;
					case ID_SAVE: {
						Aether::Set(ReadFields()); FillFields(); std::string err;
						Say(Aether::SaveSettings(err) ? "Aether: gespeichert in " + Aether::SettingsPath() : "Aether: " + err); break;
					}
					case ID_RELOAD:      Aether::ReloadSettings(); FillFields(); FillMobs(); Say("Aether: aether.cfg und Mob-Liste neu geladen."); break;
					case ID_TI_GOTO:  Aether::Request(Aether::CMD_TO_TITAN); Say("Aether: zur naechsten Titanen-Insel angefordert."); break;
					case ID_TI_BUILD: { const int sel = (int)SendMessageA(g_tiType, CB_GETCURSEL, 0, 0); Aether::Request(Aether::CMD_TITAN_BUILD, std::to_string(sel - 1)); Say("Aether: Titanen-Testbau angefordert."); break; }
					case ID_TI_SPAWN: Aether::Request(Aether::CMD_TITAN_SPAWN); Say("Aether: Titanen vor dir angefordert."); break;
					case ID_TI_LOOT:  Aether::Request(Aether::CMD_TITAN_LOOT); Say("Aether: Titanen-Beute (legendaer) angefordert."); break;
					case ID_TEST_MOB: {
						const int i = (int)SendMessageA(g_mobList, LB_GETCURSEL, 0, 0);
						char b[256] = {}; if (i >= 0) SendMessageA(g_mobList, LB_GETTEXT, i, (LPARAM)b);
						std::string n = b; const size_t sp = n.find(' '); if (sp != std::string::npos) n = n.substr(0, sp);
						if (n.empty() || n[0] == '(') { Say("Aether: kein Mob gewaehlt."); break; }
						Aether::Request(Aether::CMD_TEST_MOB, n); Say("Aether: Testmob '" + n + "' 40 Bloecke vor dir angefordert."); break;
					}
					default: break;
				}
				return 0;
			}
			case WM_DESTROY: KillTimer(h, ID_TIMER); return 0;
		}
		return DefWindowProcA(h, m, wp, lp);
	}

	void RegisterClasses(HINSTANCE hi) {
		WNDCLASSEXA wc = { sizeof(wc) };
		wc.lpfnWndProc = PageProc; wc.hInstance = hi; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
		wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE); wc.lpszClassName = "CWLabAether";
		RegisterClassExA(&wc);
	}
}
