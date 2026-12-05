#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Symbole.cpp -- siehe Symbole.h
#include "Symbole.h"
#include <windows.h>
#include <d3d9.h>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <vector>
#include "Kern.h"
#include "Hilfen.h"

namespace Cw {
	namespace Symbole {
		namespace {
			Sperre g_sperre;
			std::vector<Eintrag> g_liste;          // Kopie fuer den Zeichen-Rueckruf
			DWORD g_stempel = 0;
			const DWORD kFrisch = 300;
			bool g_angelegt = false, g_imKnoten = false, g_mitGroesse = false;
			DWORD g_versuch = 0;
			std::string g_knotenName;
			float g_l = 0, g_t = 0, g_w = 0, g_h = 0;  // Ecke und Groesse des Elternknotens (seine Einheiten)
			float g_pxL = 0, g_pxU = 0, g_pxH = 0;    // zuletzt gezeichnet: linke Kante, Unterkante, Balkenhoehe (Pixel)

			void Zeichne(const KyubuUiDraw* d, void*) {
				if (!d || !d->device || d->screen_width < 64 || d->screen_height < 64) return;
				std::vector<Eintrag> liste;
				{
					Sperre::Halter h(g_sperre);
					if (GetTickCount() - g_stempel < kFrisch) liste = g_liste;
				}
				if (liste.empty()) return;
				// Lage: unter dem Elternknoten (Pixelrahmen aus seiner Ecke und Groesse), sonst fest oben links
				float links = 14.0f, oben = (float)d->screen_height * 0.2f, balken = 18.0f;
				if (g_imKnoten && g_mitGroesse) {
					// Ecke und Groesse des Elternknotens sind bereits Fensterpixel (Messung 2026-12-01: Erfahrungsbalken Ecke 95/75,
					// 130 x 40 = Kasten im Bild). Die Verschiebung des Widget-Rahmens (m[4], m[5]) kommt dazu nicht mehr hinzu,
					// nur sein Massstab (Oberflaechengroesse des Spiels).
					float sc = std::fabs(d->transform[0]); if (sc < 0.25f || sc > 4.0f) sc = 1.0f;
					links = g_l * sc + 2.0f; oben = (g_t + g_h) * sc + 4.0f; balken = g_h * sc;
					if (balken < 6.0f || balken > 80.0f) balken = 18.0f;
				}
				g_pxL = links; g_pxU = oben; g_pxH = balken;
				IDirect3DDevice9* dev = (IDirect3DDevice9*)d->device;
				float x = links;
				for (const Eintrag& e : liste) {
					if (!e.bild || !e.bild->zeilen || e.bild->hoehe <= 0) continue;
					const int zeilen = e.bild->hoehe, spalten = (int)strlen(e.bild->zeilen[0]);
					const int ps = (std::max)(2, (int)std::lround(balken * 0.45f / (float)zeilen));  // Pixelgroesse (Symbol etwa halb so hoch wie der Kasten)
					// Rechtecke je Farbe sammeln, dann ein Clear je Farbe
					for (int f = 1; f <= 9; f++) {
						D3DRECT r[256]; int n = 0;
						for (int zy = 0; zy < zeilen; zy++) {
							const char* z = e.bild->zeilen[zy];
							for (int zx = 0; zx < spalten && z[zx]; zx++) {
								if (z[zx] != '0' + f) continue;
								const LONG ax = (LONG)x + zx * ps, ay = (LONG)oben + zy * ps;
								if (n < 256) r[n++] = D3DRECT{ ax, ay, ax + ps, ay + ps };
							}
						}
						if (n) {
							const uint32_t c = e.bild->farben[f - 1];
							dev->Clear((DWORD)n, r, D3DCLEAR_TARGET, D3DCOLOR_ARGB(255, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF), 1.0f, 0);
						}
					}
					const float breite = (float)(spalten * ps), unten = oben + (float)(zeilen * ps);
					if (e.anteil >= 0.0f) {                                   // Restzeit als duenner Balken
						const LONG bx = (LONG)x, by = (LONG)(unten + 3.0f), bw = (LONG)breite, bh = (std::max)(2L, (LONG)(ps / 2 + 1));
						D3DRECT rb = { bx, by, bx + bw, by + bh };
						dev->Clear(1, &rb, D3DCLEAR_TARGET, D3DCOLOR_ARGB(255, 20, 20, 20), 1.0f, 0);
						const LONG fw = (LONG)std::lround(breite * (std::min)(1.0f, e.anteil));
						if (fw > 0) { D3DRECT rf = { bx, by, bx + fw, by + bh }; dev->Clear(1, &rf, D3DCLEAR_TARGET, D3DCOLOR_ARGB(255, 235, 235, 235), 1.0f, 0); }
					}
					if (!e.text.empty()) {
						KyubuUiText t{};
						t.size = sizeof(t); t.flags = KY_UI_CENTRE_X | KY_UI_CENTRE_Y;
						t.text = e.text.c_str();
						t.text_size = (std::max)(8.0f, balken * 0.25f);
						t.x = x + breite * 0.5f; t.y = unten + 5.0f + t.text_size * 0.7f;
						t.outline = 3.0f; t.rgba = 0xFFFFFFFFu;
						Mod().ui_text_draw(t);
					}
					x += (std::max)(breite, 26.0f) + (float)ps * 3.0f;
				}
			}

			bool Anlegen(const char* knoten) {
				if (g_angelegt) return true;
				if (!Bereit() || IstServer()) return false;
				const DWORD jetzt = GetTickCount();
				if (g_versuch && jetzt - g_versuch < 2000) return false;
				g_versuch = jetzt ? jetzt : 1;
				uintptr_t eltern = 0;
				if (knoten && *knoten) {
					KyubuUiNode n{}; n.size = sizeof(n);
					if (Mod().ui_node_find(knoten, 0, &n) == KY_OK && n.node) {
						eltern = n.node; g_imKnoten = true;
						KyubuUiTransform tr{}; tr.size = sizeof(tr);
						if (Mod().ui_node_transform_get(eltern, &tr) == KY_OK && (tr.fields & KY_UI_SIZE) && tr.width > 0 && tr.height > 0) {
							g_l = (tr.fields & KY_UI_CORNER) ? tr.left : 0.0f; g_t = (tr.fields & KY_UI_CORNER) ? tr.top : 0.0f;
							g_w = tr.width; g_h = tr.height; g_mitGroesse = true;
						}
					}
				}
				uintptr_t neu = 0; KyubuId id = 0;
				if (Mod().ui_widget_create(eltern, &Zeichne, nullptr, &neu, &id) != KY_OK) { g_imKnoten = false; return false; }
				g_knotenName = knoten ? knoten : "";
				g_angelegt = true;
				return true;
			}
		}

		bool Reihe(const char* knoten, const std::vector<Eintrag>& eintraege) {
			if (eintraege.empty()) { Sperre::Halter h(g_sperre); g_liste.clear(); return g_angelegt; }
			if (!Anlegen(knoten)) return false;
			Sperre::Halter h(g_sperre);
			g_liste = eintraege; g_stempel = GetTickCount();
			return true;
		}

		std::string Status() {
			char b[200];
			snprintf(b, sizeof(b), "Symbole: %s, Knoten '%s' %s, Rahmen %s (%.0f/%.0f %.0fx%.0f), Pixel links %.0f unten %.0f Balken %.0f",
				g_angelegt ? "angelegt" : "nicht angelegt", g_knotenName.c_str(), g_imKnoten ? "gefunden" : "fehlt",
				g_mitGroesse ? "ja" : "nein", g_l, g_t, g_w, g_h, g_pxL, g_pxU, g_pxH);
			return b;
		}
	}
}
