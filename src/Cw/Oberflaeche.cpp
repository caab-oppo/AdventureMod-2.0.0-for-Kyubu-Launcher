#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Oberflaeche.cpp -- siehe Oberflaeche.h.
#include "Oberflaeche.h"
#include "Adresse.h"
#include "Seh.h"
#include "Spiel.h"
#include <cwchar>

namespace Cw {
	namespace Ui {
		namespace {
			typedef void  (__fastcall* Refresh_t)(void* obj, void* edx, int f);                 // Lage-Objekt vtbl[1]
			typedef void* (__fastcall* Clone_t)(void* tmpl, void* edx, void* parent);           // 0x6326D0
			typedef void  (__fastcall* SetVis_t)(void* node, void* edx, int v);                 // 0x411A90
			typedef void  (__fastcall* SetText_t)(void* node, void* edx, const void* ws);       // 0x636AD0
			typedef void  (__fastcall* SetText3_t)(void* node, void* edx, const void* name, const void* text, int rec);   // 0x636A00
			typedef char  (__fastcall* Hover_t)(void* el, void* edx);                           // 0x6294C0
		}

		float* KnotenPos(const void* knoten, int maxIndex) {
			uint8_t* t = *(uint8_t**)((const uint8_t*)knoten + 0x38); if (!t) return nullptr;
			int i = *(int*)(t + 0x68); float* a = *(float**)(t + 0x94);
			if (!a || i < 0 || i > maxIndex) return nullptr;
			return a + i * 2;
		}
		bool KnotenSetzePos(void* knoten, float x, float y, int maxIndex) {
			float* p = KnotenPos(knoten, maxIndex); if (!p) return false;
			p[0] = x; p[1] = y;
			uint8_t* t = *(uint8_t**)((uint8_t*)knoten + 0x38);
			((Refresh_t)(*(void***)t)[1])(t, nullptr, 1);
			return true;
		}
		bool KnotenSichtbar(const void* knoten, bool* sichtbar) {
			CW_TRY {
				if (!knoten) return false;
				uint8_t* st = *(uint8_t**)((const uint8_t*)knoten + 0x3C); if (!st) return false;
				int idx = *(int*)(st + 0x68); int* tab = *(int**)(st + 0x94);
				if (!tab || idx < 0 || idx >= 256) return false;
				*sichtbar = tab[idx] != 0; return true;
			} CW_EXCEPT { return false; }
		}
		bool NameIst(const void* knoten, const wchar_t* want) {
			const uint8_t* ws = (const uint8_t*)knoten + 0x0C; size_t len = *(const size_t*)(ws + 0x10), cap = *(const size_t*)(ws + 0x14);
			const wchar_t* p = cap >= 8 ? *(const wchar_t* const*)ws : (const wchar_t*)ws;
			return p && len == wcslen(want) && wcsncmp(p, want, len) == 0;
		}
		int Kinder(const void* knoten, uint8_t** out, int maxN) {
			uint8_t* head = *(uint8_t**)((const uint8_t*)knoten + 0x2C); if (!head) return 0;
			int k = 0; for (uint8_t* nd = *(uint8_t**)head; nd && nd != head && k < maxN; nd = *(uint8_t**)nd) out[k++] = *(uint8_t**)(nd + 8);
			return k;
		}
		namespace {
			uint8_t* Suche(const void* n, const wchar_t* want, int depth, int maxTiefe) {
				CW_TRY {
					if (NameIst(n, want)) return (uint8_t*)n;
					if (depth > maxTiefe) return nullptr;
					uint8_t* head = *(uint8_t**)((const uint8_t*)n + 0x2C); if (!head) return nullptr;
					int k = 0;
					for (uint8_t* nd = *(uint8_t**)head; nd && nd != head && k < 32; nd = *(uint8_t**)nd, k++)
						if (uint8_t* r = Suche(*(uint8_t**)(nd + 8), want, depth + 1, maxTiefe)) return r;
				} CW_EXCEPT {}
				return nullptr;
			}
		}
		uint8_t* FindeKnoten(const void* knoten, const wchar_t* name, int maxTiefe) { return Suche(knoten, name, 0, maxTiefe); }

		void* Klon(void* vorlage, void* eltern) { return ((Clone_t)Adr(0x6326D0))(vorlage, nullptr, eltern); }
		void SetzeSichtbar(void* knoten, int v) { ((SetVis_t)Adr(0x411A90))(knoten, nullptr, v); }
		void SetzeText(void* knoten, const wchar_t* text) {
			alignas(4) uint8_t s[32] = {};
			Spiel::WStrBauen(s, text);
			((SetText_t)Adr(0x636AD0))(knoten, nullptr, s);
			Spiel::WStrFreigeben(s);
		}
		void SetzeTextNamens(void* knoten, const wchar_t* name, const wchar_t* text) {
			alignas(8) uint8_t a[32] = {}, b[32] = {};
			CW_TRY {
				Spiel::WStrBauen(a, name); Spiel::WStrBauen(b, text);
				((SetText3_t)Adr(0x636A00))(knoten, nullptr, a, b, 1);
				Spiel::WStrFreigeben(a); Spiel::WStrFreigeben(b);
			} CW_EXCEPT {}
		}
		bool ElementUeber(void* element) { return ((Hover_t)Adr(0x6294C0))(element, nullptr) != 0; }
	}
}
