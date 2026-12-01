// RegionExplorer.cpp -- Regionen-Liste auf der Weltkarte (Beschreibung: RegionExplorer.h)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "RegionExplorer.h"
#include "MapMarkers.h"
#include "NativeUi.h"
#include "Cw.h"
#include <windows.h>
#include <d3d9.h>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <vector>
#include <string>
#include <algorithm>
#include <climits>

namespace RegionExplorer {
	static const uint32_t G_PLAYER = 0x8006D0, G_MAPOPEN = 0x8006E4, G_WORLDMAP = 0x800D44;
	static const uint32_t kRecSize = 0x68, kChunkPlaces = 0x34000; static const int kPerChunk = 64, kChunkBlocks = 16384;
	static const uint32_t kNameRva[40] = {
		3262332,3262340,3262348,3262356,3262364,3262372,3262384,3262392,3262404,3262416,
		3262504,3262512,3262520,3262528,3262536,3262548,3262560,3262568,3262580,3262588,
		3262424,3262432,3262440,3262448,3262456,3262464,3262472,3262480,3262488,3262496,
		3262596,3262604,3262612,3262620,3262632,3262640,3262648,3134054,3262668,3262676 };

	struct Place { int x, y; unsigned cat, sub, seed, level, mission, state; std::string name; };
	static std::vector<Place> g_places;
	static std::string g_syl[40]; static bool g_sylOk = false;
	static int g_tab = 0, g_page = 0; static DWORD g_nextScan = 0; static bool g_lWas = false;
	static int g_chunks = 0, g_scans = 0;

	// ---- Rohzugriffe ----------------------------------------------------------------------------------------------
	static bool ReadChunkRaw(uint8_t* G, int cx, int cy, uint8_t* out) {
		CW_TRY {
			uint8_t* chunk = *(uint8_t**)(G + G_WORLDMAP + 0xB0 + (uint32_t)(cx * 1024 + cy) * 4);
			if (!chunk) return false;
			memcpy(out, chunk + kChunkPlaces, kRecSize * kPerChunk);
			return true;
		} CW_EXCEPT { return false; }
	}
	static bool PlayerRaw(uint8_t* G, int64_t* pos, int* level, bool* open) {
		uint8_t* p = Cw::LiesZeiger(G, G_PLAYER); uint8_t offen = 0;
		if (!p || !Cw::Wesen::Pos(p, &pos[0], &pos[1], &pos[2]) || !Cw::Lies(p + 0x190, *level) || !Cw::Lies(G + G_MAPOPEN, offen)) return false;
		*open = offen != 0; return true;
	}
	static bool SyllableRaw(uint32_t rva, wchar_t* out, int cap) {
		CW_TRY {
			const wchar_t* s = (const wchar_t*)(uintptr_t)Cw::AdrOff(rva);
			if (!s) return false;
			int n = 0; for (; n < cap - 1 && s[n]; n++) out[n] = s[n];
			out[n] = 0; return n > 0 && n < cap - 1;
		} CW_EXCEPT { return false; }
	}
	static void LoadSyllables() {
		for (int i = 0; i < 40; i++) {
			wchar_t w[32]; if (!SyllableRaw(kNameRva[i], w, 32)) continue;
			char a[64]; WideCharToMultiByte(CP_UTF8, 0, w, -1, a, sizeof(a), nullptr, nullptr); g_syl[i] = a;
		}
		g_sylOk = true;
	}
	static std::string NameOf(unsigned s) {
		const std::string& a = g_syl[(s / 7u + s * 13u) % 20u]; const std::string& b = g_syl[20 + (s * 7u + s / 10u) % 20u];
		return a.empty() || b.empty() ? std::string() : a + b;
	}
	static const char* TypeOf(const Place& p) {
		if (p.cat == 5) return p.sub < 4 ? "Ruine" : p.sub == 4 ? "Grabstaette" : "Ort";
		if (p.cat == 9) return p.sub == 0 ? "Hoehle" : "Ort";
		if (p.cat == 14) { static const char* n[6] = { "Burg", "Ruinen", "Katakomben", "Palast", "Tempel", "Pyramide" }; return p.sub < 6 ? n[p.sub] : "Ort"; }
		if (p.sub > 9) return "Ort";
		switch (p.cat) {
			case 1: return "Stadt"; case 2: return "Berg"; case 3: return "Wald"; case 4: return "See"; case 6: return "Schlucht";
			case 7: return "Tal"; case 8: return "Krater"; case 11: return "Riesenfels"; case 12: return "Riesenbaum"; case 13: return "Gipfel";
			case 15: return "Insel"; default: return "Ort";
		}
	}
	static bool Challenge(const Place& p) { return p.mission != 0 || p.state == 1 || p.state == 2; }
	static float Curve(int L) { return 1.0f - 1.0f / ((float)(L - 1) * 0.05f + 1.0f); }
	// 0 weiss (leichter), 1 tuerkis (vergleichbar), 2 rot (staerker), -1 unbekannt
	static int Diff(int region, int player) {
		if (player < 1 || region < 1) return -1;
		const float c = Curve(region), cp = Curve(player);
		if (c <= cp - 0.1f) return 0; if (c <= cp + 0.1f) return 1; return 2;
	}

	static void Scan(uint8_t* G, int64_t px, int64_t py) {
		g_places.clear(); g_chunks = 0;
		const double X = px / 65536.0, Y = py / 65536.0;
		if (X < 0 || Y < 0 || X >= 16777216.0 || Y >= 16777216.0) return;
		const int cx = (int)(X / kChunkBlocks), cy = (int)(Y / kChunkBlocks);
		static uint8_t buf[kRecSize * kPerChunk];
		for (int x = std::max(0, cx - 3); x <= std::min(1023, cx + 3); x++)
			for (int y = std::max(0, cy - 3); y <= std::min(1023, cy + 3); y++) {
				if (!ReadChunkRaw(G, x, y, buf)) continue;
				g_chunks++;
				for (int i = 0; i < kPerChunk; i++) {
					const uint8_t* r = buf + i * kRecSize;
					Place p; memcpy(&p.cat, r + 0x18, 4);
					if (!p.cat || p.cat == 10 || p.cat > 64) continue;
					int64_t fx, fy; memcpy(&fx, r, 8); memcpy(&fy, r + 8, 8);
					const double wx = fx / 65536.0, wy = fy / 65536.0;
					if (wx < 0 || wy < 0 || wx >= 16777216.0 || wy >= 16777216.0) continue;
					const int bx = x * 8 + i / 8, by = y * 8 + i % 8;                 // Eintrag i gehoert zum 2048er-Feld (bx, by)
					if (std::fabs(std::floor(wx / 2048.0) - bx) > 1 || std::fabs(std::floor(wy / 2048.0) - by) > 1) continue;
					memcpy(&p.sub, r + 0x1C, 4); memcpy(&p.seed, r + 0x20, 4); memcpy(&p.level, r + 0x24, 4);
					memcpy(&p.mission, r + 0x34, 4); p.state = r[0x41];
					if (p.state > 2 || p.level > 100000) continue;
					p.x = (int)wx; p.y = (int)wy; p.name = NameOf(p.seed);
					g_places.push_back(p);
				}
			}
		g_scans++;
	}

	static bool GameFocus() { HWND fg = GetForegroundWindow(); DWORD pid = 0; if (!fg) return false; GetWindowThreadProcessId(fg, &pid); return pid == GetCurrentProcessId(); }
	static void Box(IDirect3DDevice9* dev, float x, float y, int s, D3DCOLOR c) {
		D3DRECT o = { (LONG)x - s - 1, (LONG)y - s - 1, (LONG)x + s + 1, (LONG)y + s + 1 }, i = { (LONG)x - s, (LONG)y - s, (LONG)x + s, (LONG)y + s };
		dev->Clear(1, &o, D3DCLEAR_TARGET, D3DCOLOR_ARGB(255, 0, 0, 0), 1.0f, 0);
		dev->Clear(1, &i, D3DCLEAR_TARGET, c, 1.0f, 0);
	}

	void Draw(cube::GameController* gc, IDirect3DDevice9* dev, int W, int H) {
		if (!gc || !dev || W < 640 || H < 480) return;
		uint8_t* G = (uint8_t*)gc;
		int64_t pos[3]; int plv = 0; bool open = false;
		if (!PlayerRaw(G, pos, &plv, &open)) return;
		if (!open) { g_lWas = false; return; }
		if (!Cw::Schalter::Get("regionen_liste", true)) return;
		if (!MapMarkers::OrteAn()) return;                                       // Option karte_orte (Mods-Menue)
		if (!g_sylOk) LoadSyllables();
		const DWORD now = GetTickCount();
		if ((int)(now - g_nextScan) >= 0) { g_nextScan = now + 2000; Scan(G, pos[0], pos[1]); }
		const double PX = pos[0] / 65536.0, PY = pos[1] / 65536.0;
		// Zeilen des Reiters
		std::vector<std::pair<double, int>> rows;
		for (int i = 0; i < (int)g_places.size(); i++) {
			const Place& p = g_places[i];
			const bool city = p.cat == 1, ch = Challenge(p);
			if ((g_tab == 0 && city) || (g_tab == 1 && ch && !city) || (g_tab == 2 && !city && !ch)) {
				double d = std::hypot(p.x - PX, p.y - PY);
				if (g_tab == 1 && p.state == 2) d += 1e9;                       // erledigte ans Ende
				rows.push_back(std::make_pair(d, i));
			}
		}
		std::sort(rows.begin(), rows.end());
		const int perPage = 14, pages = std::max(1, ((int)rows.size() + perPage - 1) / perPage);
		if (g_page >= pages) g_page = pages - 1;
		// Lage (Bildpunkte): linke Spalte
		const float x0 = 28.0f, y0 = std::max(110.0f, H * 0.16f), lh = 20.0f, wPanel = 380.0f;
		static const char* tabs[3] = { "Staedte", "Herausforderungen", "Orte" };
		const float tabX[3] = { x0, x0 + 90.0f, x0 + 260.0f }, tabW[3] = { 80.0f, 160.0f, 60.0f };
		int tx, ty; std::string tname; const bool haveTarget = MapMarkers::GetTarget(&tx, &ty, &tname);
		NativeUi::HudText(gc, "Regionen (Klick: Ziel setzen)", x0, y0, 0);
		for (int t = 0; t < 3; t++) NativeUi::HudText(gc, g_tab == t ? std::string("[") + tabs[t] + "]" : std::string(tabs[t]), tabX[t], y0 + lh, 0);
		const int first = g_page * perPage;
		for (int k = 0; k < perPage && first + k < (int)rows.size(); k++) {
			const Place& p = g_places[rows[first + k].second];
			const double d = std::hypot(p.x - PX, p.y - PY);
			char b[160];
			const char* st = p.cat == 1 ? "" : (!p.mission && p.state) ? (p.state == 2 ? "  (erledigt, alt)" : "  (begonnen, alt)")
				: Challenge(p) ? (p.state == 2 ? "  erledigt" : p.state == 1 ? "  laeuft" : "  offen") : "";
			const bool sel = haveTarget && std::abs(tx - p.x) < 2 && std::abs(ty - p.y) < 2;
			snprintf(b, sizeof(b), "%s%s %s  %.0f m  Lv %u%s", sel ? "> " : "", TypeOf(p), p.name.empty() ? "(ohne Namen)" : p.name.c_str(), d, p.level, st);
			const float ry = y0 + lh * (2.5f + k);
			NativeUi::HudText(gc, b, x0 + 14.0f, ry, 0);
			const int df = p.cat == 1 ? 0 : Diff((int)p.level, plv);
			const D3DCOLOR col = df < 0 ? D3DCOLOR_ARGB(255, 140, 140, 140) : df == 0 ? D3DCOLOR_ARGB(255, 240, 240, 240) : df == 1 ? D3DCOLOR_ARGB(255, 0, 230, 230) : D3DCOLOR_ARGB(255, 255, 60, 60);
			Box(dev, x0 + 4.0f, ry + 9.0f, 4, p.state == 2 ? D3DCOLOR_ARGB(255, 80, 210, 90) : col);
		}
		const float yp = y0 + lh * (2.5f + perPage) + 4.0f;
		char pb[96];
		if (rows.empty()) snprintf(pb, sizeof(pb), "%s", g_chunks ? "nichts geladen in diesem Reiter" : "Karte noch nicht geladen");
		else snprintf(pb, sizeof(pb), "<  Seite %d / %d  >      %d Eintraege", g_page + 1, pages, (int)rows.size());
		NativeUi::HudText(gc, pb, x0, yp, 0);
		if (haveTarget) NativeUi::HudText(gc, "Ziel: " + tname + "  [aufheben]", x0, yp + lh, 0);
		// Klicks (Linksklick, Kante)
		const bool l = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
		const bool click = l && !g_lWas && GameFocus();
		g_lWas = l;
		if (!click) return;
		POINT cp; GetCursorPos(&cp); HWND hw = GetForegroundWindow(); ScreenToClient(hw, &cp); RECT cr; GetClientRect(hw, &cr);
		const float mx = (float)cp.x * W / (float)std::max(1L, cr.right), my = (float)cp.y * H / (float)std::max(1L, cr.bottom);
		if (mx < x0 - 8 || mx > x0 + wPanel) return;
		if (my >= y0 + lh && my < y0 + 2 * lh) {
			for (int t = 0; t < 3; t++) if (mx >= tabX[t] && mx < tabX[t] + tabW[t]) { g_tab = t; g_page = 0; }
			return;
		}
		if (my >= yp && my < yp + lh) { if (mx < x0 + 40) g_page = std::max(0, g_page - 1); else if (mx < x0 + 170) g_page = std::min(pages - 1, g_page + 1); return; }
		if (haveTarget && my >= yp + lh && my < yp + 2 * lh) { MapMarkers::ClearTarget(); return; }
		const float ry0 = y0 + lh * 2.5f;
		if (my >= ry0 && my < ry0 + lh * perPage) {
			const int k = (int)((my - ry0) / lh);
			if (first + k < (int)rows.size()) {
				const Place& p = g_places[rows[first + k].second];
				if (haveTarget && std::abs(tx - p.x) < 2 && std::abs(ty - p.y) < 2) MapMarkers::ClearTarget();
				else MapMarkers::SetTarget(p.x, p.y, INT_MIN, std::string(TypeOf(p)) + " " + p.name);
			}
		}
	}

	std::string Status() {
		char b[160]; snprintf(b, sizeof(b), "Regionen-Liste: %d Orte im Speicher (%d Bloecke), %d Abfragen, Silben %s.", (int)g_places.size(), g_chunks, g_scans, g_sylOk ? "geladen" : "noch nicht");
		return b;
	}
}
