#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Spiel.cpp -- siehe Spiel.h.
#include "Spiel.h"
#include "Adresse.h"
#include "Seh.h"
#include "../Spiel/cwsdk.h"
#include <cstring>

namespace Cw {
	std::string Trim(const std::string& s) {
		const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
		return a == std::string::npos ? "" : s.substr(a, b - a + 1);
	}
	int FloorDiv(int a, int b) { int q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) q--; return q; }
	const wchar_t* ChatZeilenEnde(const wchar_t* in, wchar_t* buf, size_t cap) {
		if (!in || !buf || cap < 2) return in;
		size_t n = wcslen(in);
		if (n > 0 && in[n - 1] == L'\n') return in;
		if (n > cap - 2) n = cap - 2;
		wmemcpy(buf, in, n); buf[n] = L'\n'; buf[n + 1] = 0;
		return buf;
	}

	namespace Spiel {
		void* Neu(size_t n) { return ((void* (__cdecl*)(size_t))Adr(0x68D668))(n); }
		void Loesche(void* p) { ((void (__cdecl*)(void*))Adr(0x68D66E))(p); }
		void LoescheFeld(void* p) { (*(void (__cdecl**)(void*))Adr(0x6FC450))(p); }
		void WStrBauen(void* ziel, const wchar_t* text) { ((void (__fastcall*)(void*, void*, const wchar_t*))Adr(0x40EB60))(ziel, nullptr, text); }
		void WStrFreigeben(void* ziel) { ((void (__fastcall*)(void*, void*))Adr(0x593E50))(ziel, nullptr); }
		void WStrSetzen(void* ziel, const wchar_t* text) { WStrFreigeben(ziel); WStrBauen(ziel, text); }

		void Chat(cube::GameController* gc, const wchar_t* text, float r, float g, float b) {
			typedef void  (__fastcall* ChatPrint_t)(void* chat, void* edx, void* wstr, void* color);
			CW_TRY {
				if (!gc || !gc->ChatWidget || !text) return;
				const uint32_t assign = Adr(0x40EB60), print = Adr(0x43AB30), release = Adr(0x593E50);
				if (!assign || !print || !release) return;
				wchar_t lb[512]; alignas(4) uint8_t w[0x18]; memset(w, 0, sizeof(w));
				WStrBauen(w, ChatZeilenEnde(text, lb, 512));
				float col[4] = { r, g, b, 1.0f };
				((ChatPrint_t)print)((void*)gc->ChatWidget, nullptr, w, col);
				WStrFreigeben(w);
			} CW_EXCEPT {}
		}
		int SpielerLevel(const cube::GameController* gc) {
			volatile int lv = 1;
			CW_TRY {
				if (gc && gc->local_player) lv = *(const int*)((const uint8_t*)gc->local_player + 0x190);
			} CW_EXCEPT { lv = 1; }
			return lv > 0 ? lv : 1;
		}
		uint32_t ErzeugungsSamen(const void* world) {
			volatile uint32_t s = 0;
			CW_TRY { if (world) s = *(const uint32_t*)((const uint8_t*)world + kWorldGenSeed); } CW_EXCEPT { s = 0; }
			return s;
		}
		uint32_t ErzeugungsSamenGc(const void* gc) { return gc ? ErzeugungsSamen((const uint8_t*)gc + kGcWorld) : 0; }
		uint32_t SpielerSamen(const void* world) {
			volatile uint32_t s = 0;
			CW_TRY { if (world) s = *(const uint32_t*)((const uint8_t*)world + kWorldUserSeed); } CW_EXCEPT { s = 0; }
			return s;
		}
	}
}
