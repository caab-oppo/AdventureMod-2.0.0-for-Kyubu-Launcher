#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Anzeige.cpp -- siehe Anzeige.h
#include "Anzeige.h"
#include <windows.h>
#include <vector>
#include "Kern.h"
#include "Hilfen.h"

namespace Cw {
	namespace Anzeige {
		namespace {
			struct Platz { std::string text; Stil stil; DWORD stempel = 0; bool an = false; };
			Sperre g_sperre;
			Platz g_platz[5];
			uintptr_t g_knoten = 0;
			KyubuId g_id = 0;
			bool g_angelegt = false;
			DWORD g_versuch = 0;
			const DWORD kFrisch = 300;             // so lange gilt ein Block ohne neuen Aufruf (ms)
			struct FreiText { float x, y, groesse; int ausrichtung; uint32_t farbe; std::string text; };
			std::vector<FreiText> g_freiNeu;       // Spielthread sammelt
			std::vector<FreiText> g_frei;          // veroeffentlicht (gesperrt)
			int g_freiW = 0, g_freiH = 0; DWORD g_freiStempel = 0;

			bool GueltigUtf8(const std::string& s) {
				int n = 0;
				for (unsigned char c : s) {
					if (n) { if ((c & 0xC0) != 0x80) return false; n--; }
					else if (c >= 0xF8) return false;
					else if (c >= 0xF0) n = 3;
					else if (c >= 0xE0) n = 2;
					else if (c >= 0xC0) n = 1;
					else if (c >= 0x80) return false;
				}
				return n == 0;
			}
			std::string NachUtf8(const std::string& s) {
				if (GueltigUtf8(s)) return s;
				std::wstring w = Breit(s);
				if (w.empty()) return s;
				int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
				if (n <= 0) return s;
				std::string o((size_t)n, '\0');
				WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &o[0], n, nullptr, nullptr);
				return o;
			}
			// Anfang des UTF-8-Zeichens bei Byte i?
			bool Zeichenanfang(const std::string& s, size_t i) { return i >= s.size() || ((unsigned char)s[i] & 0xC0) != 0x80; }

			float Breite(const std::string& s, float groesse) {
				float w = 0.0f;
				if (s.empty()) return 0.0f;
				if (Mod().ui_text_width(s.c_str(), groesse, &w) != KY_OK) return (float)s.size() * groesse * 0.6f;
				return w;
			}
			// Kuerzt auf hoechstens 255 Byte und maxB Pixel (mit "...").
			std::string Kuerzen(std::string s, float groesse, float maxB) {
				if (s.size() > 255) { size_t k = 252; while (k > 0 && !Zeichenanfang(s, k)) k--; s.resize(k); s += "..."; }
				if (Breite(s, groesse) <= maxB) return s;
				size_t lo = 0, hi = s.size();          // groesstes Praefix (in Bytes) mit Breite(Praefix + "...") <= maxB
				while (lo < hi) {
					size_t mid = (lo + hi + 1) / 2;
					size_t k = mid; while (k > 0 && !Zeichenanfang(s, k)) k--;
					if (Breite(s.substr(0, k) + "...", groesse) <= maxB) lo = mid; else hi = mid - 1;
				}
				size_t k = lo; while (k > 0 && !Zeichenanfang(s, k)) k--;
				return s.substr(0, k) + "...";
			}

			void Zeichne(const KyubuUiDraw* d, void*) {
				if (!d || d->screen_width < 64 || d->screen_height < 64) return;
				Platz kopie[5];
				{
					Sperre::Halter h(g_sperre);
					const DWORD jetzt = GetTickCount();
					for (int i = 0; i < 5; i++) if (g_platz[i].an && jetzt - g_platz[i].stempel < kFrisch) kopie[i] = g_platz[i];
				}
				const float W = (float)d->screen_width, H = (float)d->screen_height;
				{   // freie Texte
					std::vector<FreiText> frei; int rw = 0, rh = 0;
					{
						Sperre::Halter h(g_sperre);
						if (GetTickCount() - g_freiStempel < kFrisch) { frei = g_frei; rw = g_freiW; rh = g_freiH; }
					}
					const float sx = rw > 0 ? W / (float)rw : 1.0f, sy = rh > 0 ? H / (float)rh : 1.0f;
					for (const FreiText& f : frei) {
						KyubuUiText t{};
						t.size = sizeof(t);
						t.flags = KY_UI_CENTRE_Y | (f.ausrichtung == 1 ? KY_UI_CENTRE_X : 0u);
						t.text = f.text.c_str();
						t.text_size = f.groesse;
						t.x = f.x * sx - (f.ausrichtung == 2 ? Breite(f.text, f.groesse) : 0.0f);
						t.y = f.y * sy;
						t.outline = 3.0f;
						t.rgba = f.farbe;
						Mod().ui_text_draw(t);
					}
				}
				for (int e = 0; e < 5; e++) {
					const Platz& p = kopie[e];
					if (!p.an || p.text.empty()) continue;
					const Stil& st = p.stil;
					const bool rechts = (e == (int)Ecke::ObenRechts || e == (int)Ecke::UntenRechts);
					const bool mitte = (e == (int)Ecke::UntenMitte);
					const bool unten = (e == (int)Ecke::UntenLinks || e == (int)Ecke::UntenRechts || mitte);
					std::vector<std::string> zeilen;
					size_t a = 0;
					while (a <= p.text.size()) {
						size_t b = p.text.find('\n', a); if (b == std::string::npos) b = p.text.size();
						if (b > a) zeilen.push_back(Kuerzen(p.text.substr(a, b - a), st.groesse, W * st.maxBreite));
						a = b + 1;
					}
					if (zeilen.empty()) continue;
					const float schritt = st.groesse + st.zeilenzusatz;
					const float hoehe = (float)(zeilen.size() - 1) * schritt + st.groesse;
					const float oben = unten ? H - st.rand - hoehe : st.rand;
					for (size_t i = 0; i < zeilen.size(); i++) {
						KyubuUiText t{};
						t.size = sizeof(t);
						t.flags = KY_UI_CENTRE_Y;
						t.text = zeilen[i].c_str();
						t.x = mitte ? (W - Breite(zeilen[i], st.groesse)) * 0.5f : rechts ? W - st.rand - Breite(zeilen[i], st.groesse) : st.rand;
						t.y = oben + (float)i * schritt + st.groesse * 0.5f;
						t.text_size = st.groesse;
						t.outline = st.kontur;
						t.rgba = (i == 0 && st.kopfzeile) ? st.kopfFarbe : st.farbe;
						Mod().ui_text_draw(t);
					}
				}
			}

			bool Anlegen() {
				if (g_angelegt) return true;
				if (!Bereit() || IstServer()) return false;
				const DWORD jetzt = GetTickCount();
				if (g_versuch && jetzt - g_versuch < 2000) return false;   // Fehlschlag nicht jedes Bild wiederholen
				g_versuch = jetzt ? jetzt : 1;
				uintptr_t n = 0; KyubuId id = 0;
				const KyubuResult r = Mod().ui_widget_create(0, &Zeichne, nullptr, &n, &id);
				if (r != KY_OK) return false;
				g_knoten = n; g_id = id; g_angelegt = true;
				return true;
			}
		}

		bool Verfuegbar() { return g_angelegt; }

		bool Block(Ecke ecke, const std::string& text, const Stil& stil) {
			const int i = (int)ecke; if (i < 0 || i > 4) return false;
			if (text.empty()) { Aus(ecke); return Verfuegbar(); }
			if (!Anlegen()) return false;
			std::string u = NachUtf8(text);
			Sperre::Halter h(g_sperre);
			Platz& p = g_platz[i];
			if (p.text != u) p.text = std::move(u);
			p.stil = stil; p.stempel = GetTickCount(); p.an = true;
			return true;
		}

		void FreiBeginn() { g_freiNeu.clear(); }
		void Frei(float x, float y, const std::string& text, int ausrichtung, float groesse, uint32_t farbe) {
			if (text.empty() || g_freiNeu.size() >= 256) return;
			std::string u = NachUtf8(text); if (u.size() > 255) u.resize(255);
			g_freiNeu.push_back(FreiText{ x, y, groesse, ausrichtung, farbe, std::move(u) });
		}
		bool FreiEnde(int refW, int refH) {
			if (!Anlegen()) { g_freiNeu.clear(); return false; }
			Sperre::Halter h(g_sperre);
			g_frei.swap(g_freiNeu); g_freiNeu.clear(); g_freiW = refW; g_freiH = refH; g_freiStempel = GetTickCount();
			return true;
		}

		void Aus(Ecke ecke) {
			const int i = (int)ecke; if (i < 0 || i > 4) return;
			Sperre::Halter h(g_sperre);
			g_platz[i].an = false;
		}
	}
}
