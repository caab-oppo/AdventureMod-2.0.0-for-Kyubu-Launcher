#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Minimap.cpp -- siehe Minimap.h
#include "Minimap.h"
#include "Hook.h"
#include "Adresse.h"
#include "Hilfen.h"
#include "Seh.h"
#include "Kern.h"
#include <windows.h>
#include <d3d9.h>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <vector>

extern "C" {
	uint8_t  g_cwMiniPass = 0;          // 1 waehrend die Minimap zeichnet (Stub)
	uint32_t g_cwMiniRet = 0;           // Ruecksprung des Aufrufs 0x4BABAF (Stub)
	uint32_t g_cwMiniOrig = 0;          // 0x5FC1B0 (verschoben)
	uint32_t g_cwTileEsp = 0;           // esp beim Eintritt in den Kachel-Zeichner (Stub)
	uint32_t g_cwTileC = 0;             // C-Teil des Kachel-Hooks
	void CwMiniStub();
	void CwTileStub();
	void CwMiniNachher();
}
// Ersetzt "call 0x5FC1B0" bei 0x4BABAF. Die Argumente liegen schon auf dem Stapel, ecx = WorldMap. Der Stub nimmt den
// Ruecksprung ab, ruft das Original (es raeumt seine Argumente selbst ab), legt den Ruecksprung zurueck und ruft danach
// CwMiniNachher mit gesicherten Registern.
asm(R"(
	.text
	.globl _CwMiniStub
_CwMiniStub:
	.intel_syntax noprefix
	pop dword ptr [_g_cwMiniRet]
	mov byte ptr [_g_cwMiniPass], 1
	call dword ptr [_g_cwMiniOrig]
	mov byte ptr [_g_cwMiniPass], 0
	push dword ptr [_g_cwMiniRet]
	pushad
	call _CwMiniNachher
	popad
	ret
	.att_syntax prefix
)");
// Ersetzt "call 0x4482A0" bei 0x5FD602: merkt esp (Ruecksprung oben, darueber die drei Argumente, darueber der Rahmen des
// Aufrufers) und springt in den C-Teil (gleiche Aufrufkonvention wie das Original: ecx = this, drei Stapelargumente).
asm(R"(
	.text
	.globl _CwTileStub
_CwTileStub:
	.intel_syntax noprefix
	mov dword ptr [_g_cwTileEsp], esp
	jmp dword ptr [_g_cwTileC]
	.att_syntax prefix
)");

namespace Cw {
	namespace Minimap {
		namespace {
			const uint32_t A_MAP = 0x5FC1B0, A_MINI_SITE = 0x4BABAF, A_TILE_SITE = 0x5FD602, A_DRAW = 0x4482A0;
			typedef void (__fastcall* Draw_t)(void* self, void* edx, const float* w, const float* v, const float* p);
			Draw_t o_Draw = nullptr;
			struct Bild { float W[16], V[16], P[16]; double ox = 0, oy = 0; bool ok = false; };
			Bild g_bild;                       // erste Kachel des aktuellen Minimap-Durchgangs
			bool g_imRueckruf = false, g_installiert = false;
			float g_vpX = 0, g_vpY = 0, g_vpW = 0, g_vpH = 0, g_r0x = 0, g_r0y = 0, g_r1x = 0, g_r1y = 0;
			std::vector<std::pair<Fn, void*>> g_fn;
			long g_durchgaenge = 0, g_kacheln = 0;

			float E(const float* m, int r, int c) { return m[c * 4 + r]; }
			void Mal(const float* m, const float* in, float* out) {               // ohne Perspektivteilung, in[3] = w
				for (int r = 0; r < 4; r++) out[r] = E(m, r, 0) * in[0] + E(m, r, 1) * in[1] + E(m, r, 2) * in[2] + E(m, r, 3) * in[3];
			}
			// Kachel-Zeichner an der Aufrufstelle 0x5FD602. Der Rahmen des Aufrufers liegt 12 Byte ueber dem ersten Argument
			// (drei push vor dem call); dort steht bei +0x80 die Kachel.
			void __fastcall H_Tile(void* self, void* edx, const float* w, const float* v, const float* p) {
				if (g_cwMiniPass && !g_bild.ok) {
					CW_TRY {
						const uint8_t* E0 = (const uint8_t*)(uintptr_t)g_cwTileEsp + 16;   // Ruecksprung + 3 Argumente
						const uint8_t* kachel = *(const uint8_t* const*)(E0 + 0x80);
						if (kachel) {
							memcpy(g_bild.W, w, 64); memcpy(g_bild.V, v, 64); memcpy(g_bild.P, p, 64);
							g_bild.ox = (double)*(const int32_t*)(kachel + 0x20) * 256.0;
							g_bild.oy = (double)*(const int32_t*)(kachel + 0x24) * 256.0;
							g_bild.ok = true;
						}
					} CW_EXCEPT { g_bild.ok = false; }
				}
				if (g_cwMiniPass) g_kacheln++;
				o_Draw(self, edx, w, v, p);
			}
		}

		bool Projiziere(double bx, double by, double bz, float* sx, float* sy) {
			if (!g_imRueckruf || !g_bild.ok) return false;
			const float l[4] = { (float)((bx - g_bild.ox) / 256.0), (float)((by - g_bild.oy) / 256.0), (float)(bz / 256.0), 1.0f };
			float a[4], b[4], c[4];
			Mal(g_bild.W, l, a); Mal(g_bild.V, a, b); Mal(g_bild.P, b, c);
			if (c[3] <= 1e-6f) return false;
			const float nx = c[0] / c[3], ny = c[1] / c[3];
			*sx = g_vpX + (nx * 0.5f + 0.5f) * g_vpW; *sy = g_vpY + (0.5f - ny * 0.5f) * g_vpH;
			return *sx >= g_r0x && *sx <= g_r1x && *sy >= g_r0y && *sy <= g_r1y;
		}
		bool Rechteck(float* x0, float* y0, float* x1, float* y1) {
			if (!g_imRueckruf) return false;
			*x0 = g_r0x; *y0 = g_r0y; *x1 = g_r1x; *y1 = g_r1y; return true;
		}
		void BeiMinimap(Fn fn, void* user) { if (fn) g_fn.push_back({ fn, user }); }

		bool Installiere() {
			if (g_installiert) return true;
			if (IstServer()) return false;
			g_cwMiniOrig = (uint32_t)Cw::Adr(A_MAP);
			g_cwTileC = (uint32_t)(uintptr_t)&H_Tile;
			const bool a = Cw::Hook::Call("Cw::Minimap", "Kachel-Zeichner der Karte 0x5FD602", A_TILE_SITE, A_DRAW, (void*)&CwTileStub);
			if (a) o_Draw = (Draw_t)Cw::Adr(A_DRAW);
			const bool b = a && Cw::Hook::Call("Cw::Minimap", "Minimap zeichnen 0x4BABAF", A_MINI_SITE, A_MAP, (void*)&CwMiniStub);
			g_installiert = a && b;
			return g_installiert;
		}
		std::string Status() {
			char t[200];
			snprintf(t, sizeof(t), "Minimap: %s, %ld Durchgaenge, %ld Kacheln, Matrizen %s, Rechteck %.0f/%.0f..%.0f/%.0f",
				g_installiert ? "eingehakt" : "nicht eingehakt", g_durchgaenge, g_kacheln, g_bild.ok ? "ja" : "nein", g_r0x, g_r0y, g_r1x, g_r1y);
			return t;
		}
	}
}

// Nach dem Zeichnen der Minimap (Spielthread, Register gesichert)
extern "C" void CwMiniNachher() {
	using namespace Cw::Minimap;
	g_durchgaenge++;
	if (!g_bild.ok) return;
	if (!g_fn.empty()) {
		KyubuRenderData rd{};
		IDirect3DDevice9* dev = nullptr;
		if (Cw::Bereit() && Cw::Mod().render_get(&rd) == KY_OK) dev = (IDirect3DDevice9*)rd.device;
		if (dev) {
			D3DVIEWPORT9 vp; dev->GetViewport(&vp);
			g_vpX = (float)vp.X; g_vpY = (float)vp.Y; g_vpW = (float)vp.Width; g_vpH = (float)vp.Height;
			// Rechteck der Minimap: oben rechts 240 x 170 (Pixel des Fensters), etwas eingerueckt fuer den Rahmen
			const float W = (float)rd.width, H = (float)rd.height;
			g_r0x = W - 240.0f + 8.0f; g_r1x = W - 8.0f; g_r0y = 8.0f; g_r1y = 170.0f - 8.0f; (void)H;
			g_imRueckruf = true;
			for (auto& f : g_fn) { CW_TRY { f.first(dev, f.second); } CW_EXCEPT {} }
			g_imRueckruf = false;
		}
	}
	g_bild.ok = false;
}
