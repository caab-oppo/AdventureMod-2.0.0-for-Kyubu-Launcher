#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "MapMarkers.h"
#include "NativeUi.h"
#include "05_Spiel/Skills.h"
#include "Cw.h"
#include "03_Bauwerke/City.h"
#include "05_Spiel/Quests.h"
#include <climits>
#include <windows.h>
#include <vector>
#include <string>
#include <sstream>
#include <cmath>
#include <cstring>
#include <iostream>


namespace MapMarkers {
	static const uint32_t G_PLAYER = 0x8006D0, G_MAPOPEN = 0x8006E4, G_PROJ = 0x800D48, G_VIEW = 0x800D88, G_MAPOFF = 0x1000E4C, G_SEED = 0x2E4 + 0x800188;
	struct Mark { int x, y, z; std::string name; };
	static std::vector<Mark> g_marks; static uint32_t g_seed = 0; static bool g_loaded = false;
	static bool g_mWas = false;

	static std::string File(uint32_t seed) { char b[64]; snprintf(b, sizeof(b), "AdventureMod_kartenmarker_%08X.txt", seed); return b; }
	static void Load(uint32_t seed) {
		g_marks.clear(); g_seed = seed; g_loaded = true;
		std::istringstream f(Cw::Ablage::Txt(File(seed))); std::string line;
		while (std::getline(f, line)) {
			Mark m; int n = 0;
			if (sscanf_s(line.c_str(), "%d %d %d %n", &m.x, &m.y, &m.z, &n) < 3) continue;
			m.name = line.substr((size_t)n); g_marks.push_back(m);
		}
	}
	static void Save() {
		std::ostringstream o;
		for (const Mark& m : g_marks) o << m.x << " " << m.y << " " << m.z << " " << m.name << "\n";
		Cw::Ablage::WriteText(File(g_seed), o.str());
	}
	static const char* kTargetPrefix = "Ziel: ";
	void SetTarget(int x, int y, int z, const std::string& name) {
		if (!g_loaded) return;
		for (size_t i = 0; i < g_marks.size(); ) { if (g_marks[i].name.rfind(kTargetPrefix, 0) == 0) g_marks.erase(g_marks.begin() + i); else i++; }
		g_marks.push_back(Mark{ x, y, z, kTargetPrefix + name });
		Save();
	}
	void ClearTarget() {
		if (!g_loaded) return;
		size_t n = g_marks.size();
		for (size_t i = 0; i < g_marks.size(); ) { if (g_marks[i].name.rfind(kTargetPrefix, 0) == 0) g_marks.erase(g_marks.begin() + i); else i++; }
		if (n != g_marks.size()) Save();
	}
	bool GetTarget(int* x, int* y, std::string* name) {
		for (const Mark& m : g_marks) if (m.name.rfind(kTargetPrefix, 0) == 0) { *x = m.x; *y = m.y; if (name) *name = m.name.substr(6); return true; }
		return false;
	}
	bool OrteAn() {
		static bool an = true; static DWORD zuletzt = 0;
		const DWORD jetzt = GetTickCount();
		if (!zuletzt || jetzt - zuletzt > 500) { zuletzt = jetzt ? jetzt : 1; an = Cw::OptionBool("karte_orte", true); }
		return an;
	}
	struct View { float P[16], V[16]; float off[3]; int64_t pos[3]; };
	static bool ReadRaw(cube::GameController* gc, View* v, uint32_t* seed, bool* open) {
		CW_TRY {
			uint8_t* G = (uint8_t*)gc;
			*open = G[G_MAPOPEN] != 0;
			uint8_t* p = *(uint8_t**)(G + G_PLAYER); if (!p) return false;
			memcpy(v->P, G + G_PROJ, 64); memcpy(v->V, G + G_VIEW, 64); memcpy(v->off, G + G_MAPOFF, 12);
			memcpy(v->pos, p + 0x10, 24); *seed = *(uint32_t*)(G + G_SEED);
			return true;
		} CW_EXCEPT { return false; }
	}
	static float E(const float* m, int r, int c) { return m[c * 4 + r]; }           // spaltenweise wie plasma::Matrix
	static bool Mul(const float* m, const float* in, float* out) {                      // mit Perspektivdivision
		float w = E(m, 3, 0) * in[0] + E(m, 3, 1) * in[1] + E(m, 3, 2) * in[2] + E(m, 3, 3);
		if (std::fabs(w) < 1e-12f) return false;
		for (int r = 0; r < 3; r++) out[r] = (E(m, r, 0) * in[0] + E(m, r, 1) * in[1] + E(m, r, 2) * in[2] + E(m, r, 3)) / w;
		return true;
	}
	static bool Project(const View& v, double wx, double wy, double wz, int W, int H, float* sx, float* sy) {
		// 2026-11-10: Ursprung = Spieler + m_mapOffset in ALLEN drei Achsen (auch z). Ohne off[2] schwebten die Punkte ueber
		// der Karte. Beleg: Cube.exe 0x4ADF13..0x4ADF51 (Schleife ueber 3 Achsen: trunc(GC+0x1000E4C[i] * 65536) + Spieler),
		// genauso CubeWorld-Mods-TR navigation/waypoint.cpp snapshotMap (als Hinweis gelesen, kein Code uebernommen).
		float p[3] = { (float)(wx - v.pos[0] / 65536.0 - v.off[0]), (float)(wy - v.pos[1] / 65536.0 - v.off[1]), (float)(wz - v.pos[2] / 65536.0 - v.off[2]) };
		float a[3], q[3];
		if (!Mul(v.V, p, a) || a[2] <= 0.0f || !Mul(v.P, a, q)) return false;
		if (q[0] < -1.0f || q[0] > 1.0f || q[1] < -1.0f || q[1] > 1.0f) return false;
		*sx = q[0] * W * 0.5f + W * 0.5f; *sy = -q[1] * H * 0.5f + H * 0.5f;
		return true;
	}
	// Bildpunkt -> Weltpunkt auf der Ebene z = Spielerhoehe + m_mapOffset.z (relativ 0): C = P * V; (C0 - nx C3).p = 0 und (C1 - ny C3).p = 0.
	static bool Unproject(const View& v, float sx, float sy, int W, int H, double* wx, double* wy) {
		float C[4][4];
		for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) { float s = 0; for (int k = 0; k < 4; k++) s += E(v.P, r, k) * E(v.V, k, c); C[r][c] = s; }
		float nx = (sx - W * 0.5f) / (W * 0.5f), ny = -(sy - H * 0.5f) / (H * 0.5f);
		float a1 = C[0][0] - nx * C[3][0], b1 = C[0][1] - nx * C[3][1], c1 = (C[0][2] - nx * C[3][2]) * 0.0f + (C[0][3] - nx * C[3][3]);
		float a2 = C[1][0] - ny * C[3][0], b2 = C[1][1] - ny * C[3][1], c2 = (C[1][2] - ny * C[3][2]) * 0.0f + (C[1][3] - ny * C[3][3]);
		float det = a1 * b2 - a2 * b1;
		if (std::fabs(det) < 1e-12f) return false;
		float x = (-c1 * b2 + c2 * b1) / det, y = (-a1 * c2 + a2 * c1) / det;
		*wx = x + v.pos[0] / 65536.0 + v.off[0]; *wy = y + v.pos[1] / 65536.0 + v.off[1];
		return true;
	}
	// Punkt: schwarzer Rand 10 x 10, innen 6 x 6 in der Farbe (Clear auf Rechtecke des Ziels, kein Text)
	static void Dot(IDirect3DDevice9* dev, float x, float y, D3DCOLOR c, bool weissRand = false) {
		D3DRECT o = { (LONG)x - 5, (LONG)y - 5, (LONG)x + 5, (LONG)y + 5 }, i = { (LONG)x - 3, (LONG)y - 3, (LONG)x + 3, (LONG)y + 3 };
		dev->Clear(1, &o, D3DCLEAR_TARGET, weissRand ? D3DCOLOR_ARGB(255, 255, 255, 255) : D3DCOLOR_ARGB(255, 0, 0, 0), 1.0f, 0);
		dev->Clear(1, &i, D3DCLEAR_TARGET, c, 1.0f, 0);
	}
	static bool GameFocus() {
		HWND fg = GetForegroundWindow(); DWORD pid = 0; if (!fg) return false;
		GetWindowThreadProcessId(fg, &pid); return pid == GetCurrentProcessId();
	}
	// ---- Minimap (2026-12-01, 2. Fassung) ---------------------------------------------------------------------------
	// Die Punkte entstehen im Zeichnen der Minimap selbst (SDK Cw::Minimap: Rueckruf direkt nach der Minimap, im selben Bild,
	// mit deren Matrizen). Frueher: im Present mit den Matrizen der grossen Karte -> falsche Lage und ein Bild zu spaet.
	// Rahmen: weiss um die gelben Markierungen (Vorgabe Sim 2026-12-01), sonst schwarz
	static void MiniPunkt(IDirect3DDevice9* dev, float x, float y, D3DCOLOR c, bool weissRand = false) {
		D3DRECT o = { (LONG)x - 3, (LONG)y - 3, (LONG)x + 3, (LONG)y + 3 }, i = { (LONG)x - 2, (LONG)y - 2, (LONG)x + 2, (LONG)y + 2 };
		dev->Clear(1, &o, D3DCLEAR_TARGET, weissRand ? D3DCOLOR_ARGB(255, 255, 255, 255) : D3DCOLOR_ARGB(255, 0, 0, 0), 1.0f, 0);
		dev->Clear(1, &i, D3DCLEAR_TARGET, c, 1.0f, 0);
	}
	static const float kMiniHoch = 17.0f;     // Messung im Spiel (Sim 2026-12-01): Punkte lagen ca. 10 % der Minimap-Hoehe (170 px) zu tief
	static void BeiMinimap(void* device, void*) {
		IDirect3DDevice9* dev = (IDirect3DDevice9*)device; if (!dev) return;
		for (const Mark& k : g_marks) {
			const bool tgt = k.name.rfind(kTargetPrefix, 0) == 0;
			const double z = k.z == INT_MIN ? 0.0 : (double)k.z;
			float sx, sy; if (!Cw::Minimap::Projiziere(k.x + 0.5, k.y + 0.5, z, &sx, &sy)) continue;
			sy -= kMiniHoch;
			MiniPunkt(dev, sx, sy, tgt ? D3DCOLOR_ARGB(255, 255, 140, 30) : D3DCOLOR_ARGB(255, 255, 220, 60), !tgt);
		}
		for (const Quests::QuestMarkerInfo& q : Quests::GetActiveQuestMarkers()) {
			float sx, sy; if (!Cw::Minimap::Projiziere(q.worldX / 65536.0 + 0.5, q.worldY / 65536.0 + 0.5, q.worldZ / 65536.0, &sx, &sy)) continue;
			sy -= kMiniHoch;
			MiniPunkt(dev, sx, sy, D3DCOLOR_ARGB(255, (q.colorRgb >> 16) & 0xFF, (q.colorRgb >> 8) & 0xFF, q.colorRgb & 0xFF));
		}
	}
	static void MinimapAnmelden() {
		static bool versucht = false; if (versucht) return; versucht = true;
		const bool ok = Cw::Minimap::Installiere();
		if (ok) Cw::Minimap::BeiMinimap(&BeiMinimap);
		std::cout << "[Karte] Markierungen in der Minimap: " << (ok ? "eingehakt (0x4BABAF, 0x5FD602)" : "FEHLT") << std::endl;
	}
	void Draw(cube::GameController* gc, IDirect3DDevice9* dev, int W, int H) {
		if (!gc || !dev) return;
		View v; uint32_t seed = 0; bool open = false;
		if (!ReadRaw(gc, &v, &seed, &open)) return;
		if (!g_loaded || seed != g_seed) Load(seed);
		const bool m = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
		const bool click = open && m && !g_mWas && GameFocus();
		g_mWas = m;
		MinimapAnmelden();
		{ static DWORD t0 = GetTickCount(); static bool gem = false; if (!gem && GetTickCount() - t0 > 20000) { gem = true; std::cout << "[Karte] " << Cw::Minimap::Status() << std::endl; } }
		if (!open) return;
		// Rechtsklick: vorhandene Markierung unter dem Zeiger entfernen, sonst neue setzen
		if (click) {
			POINT cp; GetCursorPos(&cp); HWND hw = GetForegroundWindow(); ScreenToClient(hw, &cp);
			RECT cr; GetClientRect(hw, &cr);
			float mx = (float)cp.x * W / (float)std::max(1L, cr.right), my = (float)cp.y * H / (float)std::max(1L, cr.bottom);
			int hit = -1; float best = 14.0f * 14.0f;
			for (int i = 0; i < (int)g_marks.size(); i++) {
				const double mz = g_marks[i].z == INT_MIN ? v.pos[2] / 65536.0 + v.off[2] : g_marks[i].z;
				float sx, sy; if (!Project(v, g_marks[i].x + 0.5, g_marks[i].y + 0.5, mz, W, H, &sx, &sy)) continue;
				float d = (sx - mx) * (sx - mx) + (sy - my) * (sy - my); if (d < best) { best = d; hit = i; }
			}
			if (hit >= 0) g_marks.erase(g_marks.begin() + hit);
			else {
				double wx, wy;
				if (Unproject(v, mx, my, W, H, &wx, &wy)) {
					int n = 1; for (const Mark& k : g_marks) if (k.name.rfind("Markierung ", 0) == 0) n = std::max(n, atoi(k.name.c_str() + 11) + 1);
					g_marks.push_back(Mark{ (int)std::floor(wx), (int)std::floor(wy), (int)std::floor(v.pos[2] / 65536.0 + v.off[2]), "Markierung " + std::to_string(n) });   // Ebene = Kartenursprung
				}
			}
			Save();
		}
		// Viertelnamen der Staedte (Text wie die Kartennamen des Spiels: weiss mit Schatten)
		if (OrteAn()) {   // 2026-10-29: Schrift des Spiels (NativeUi::HudText) statt D3DX; 2026-12-01: abschaltbar (Option karte_orte)
			static std::vector<City::MapLabel> labels; static DWORD last = 0;
			if (GetTickCount() - last > 2000) { last = GetTickCount(); labels.clear(); City::MapLabels(labels); }
			for (const City::MapLabel& lb : labels) {
				float sx, sy; double z = lb.z == INT_MIN ? v.pos[2] / 65536.0 + v.off[2] : lb.z;
				if (!Project(v, lb.x + 0.5, lb.y + 0.5, z, W, H, &sx, &sy)) continue;
				NativeUi::HudText(gc, lb.name, sx, sy, 1);
			}
		}
		// Runensteine (violett) und eigene Markierungen (gelb)
		for (const Skills::Stone& st : Skills::Stones()) {
			float sx, sy; if (Project(v, st.x + 0.5, st.y + 0.5, st.z, W, H, &sx, &sy)) Dot(dev, sx, sy, D3DCOLOR_ARGB(255, 190, 110, 255));
		}
		for (const Mark& k : g_marks) {
			const bool tgt = k.name.rfind(kTargetPrefix, 0) == 0;
			const double z = k.z == INT_MIN ? v.pos[2] / 65536.0 + v.off[2] : k.z;          // INT_MIN = Kartenebene
			float sx, sy; if (!Project(v, k.x + 0.5, k.y + 0.5, z, W, H, &sx, &sy)) continue;
			Dot(dev, sx, sy, tgt ? D3DCOLOR_ARGB(255, 255, 140, 30) : D3DCOLOR_ARGB(255, 255, 220, 60), !tgt);
			if (tgt) NativeUi::HudText(gc, k.name, sx, sy + 12.0f, 1);
		}
		// Quest-Ziele (2026-11-02): Punkt in der Questfarbe + Name (Schrift des Spiels)
		for (const Quests::QuestMarkerInfo& q : Quests::GetActiveQuestMarkers()) {
			float sx, sy;
			if (!Project(v, q.worldX / 65536.0 + 0.5, q.worldY / 65536.0 + 0.5, q.worldZ / 65536.0, W, H, &sx, &sy)) continue;
			Dot(dev, sx, sy, D3DCOLOR_ARGB(255, (q.colorRgb >> 16) & 0xFF, (q.colorRgb >> 8) & 0xFF, q.colorRgb & 0xFF));
			char lb[160]; WideCharToMultiByte(CP_UTF8, 0, q.label.c_str(), -1, lb, sizeof(lb), nullptr, nullptr);
			NativeUi::HudText(gc, lb, sx, sy + 12.0f, 1);
		}
	}
}
