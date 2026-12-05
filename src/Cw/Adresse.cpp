#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Adresse.cpp -- siehe Adresse.h.
#include "Adresse.h"
#include "Kern.h"
#include "Seh.h"
#include <windows.h>
#include <iostream>

namespace Cw {
	namespace {
		struct Paar { uint32_t c, s; };
		const Paar kTabelle[] = {
#include "AddrMap_Server.inc"
		};
		const int kN = (int)(sizeof(kTabelle) / sizeof(kTabelle[0]));

		uint32_t Suche(uint32_t a) {
			int lo = 0, hi = kN - 1;                  // Tabelle ist aufsteigend sortiert
			while (lo <= hi) {
				int m = (lo + hi) / 2;
				if (kTabelle[m].c == a) return kTabelle[m].s;
				if (kTabelle[m].c < a) lo = m + 1; else hi = m - 1;
			}
			return 0;
		}
		volatile LONG g_fehlZahl = 0;
		uint32_t g_fehlGesehen[64];
		void MeldeFehlend(uint32_t a) {
			LONG n = g_fehlZahl;
			for (LONG i = 0; i < n && i < 64; i++) if (g_fehlGesehen[i] == a) return;
			LONG k = InterlockedIncrement(&g_fehlZahl) - 1;
			if (k < 64) g_fehlGesehen[k] = a;
			std::cout << "[Adresse] Cube.exe-Adresse 0x" << std::hex << a << std::dec
			          << " hat im Server kein Gegenstueck -- Funktion bleibt dort aus." << std::endl;
		}
		uint32_t BildGroesse() {
			static uint32_t n = 0;
			if (!n) {
				uint8_t* b = (uint8_t*)(uintptr_t)Basis();
				volatile uint32_t v = 0;
				CW_TRY { v = ((IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew))->OptionalHeader.SizeOfImage; } CW_EXCEPT { v = 0; }
				n = v ? v : 0x400000;
			}
			return n;
		}
	}

	uint32_t Adr(uint32_t a) {
		if (!IstServer()) return Basis() + (a - 0x400000u);
		const uint32_t s = Suche(a);
		if (!s) { MeldeFehlend(a); return 0; }
		return Basis() + (s - 0x400000u);
	}
	uint32_t AdrSrv(uint32_t s) { return IstServer() ? Basis() + (s - 0x400000u) : 0; }
	bool HatAdr(uint32_t a) { return !IstServer() || Suche(a) != 0; }
	uint32_t HostAdr(uint32_t rt) {
		const uint32_t b = Basis();
		if (rt < b || rt - b >= BildGroesse()) return 0;
		return rt - b + 0x400000u;
	}
	uint32_t CubeAdr(uint32_t rt) {
		const uint32_t s = HostAdr(rt);
		if (!s || !IstServer()) return s;
		for (int i = 0; i < kN; i++) if (kTabelle[i].s == s) return kTabelle[i].c;
		return 0;
	}
	uint32_t Symbol(const char* name) {
		const KyubuApi* api = Api();
		uintptr_t a = 0;
		if (!api || !name || api->resolve_symbol(name, &a) != KY_OK) return 0;
		return (uint32_t)a;
	}
	int AdrTabelleBelegt() { int n = 0; for (int i = 0; i < kN; i++) if (kTabelle[i].s) n++; return n; }
	int AdrTabelleGroesse() { return kN; }
}
