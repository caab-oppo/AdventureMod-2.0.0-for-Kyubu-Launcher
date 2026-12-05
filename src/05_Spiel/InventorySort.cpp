#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// InventorySort.cpp -- Rucksack nach Art ordnen (Beschreibung: InventorySort.h)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Cw.h"
#include "InventorySort.h"
#include <windows.h>
#include <vector>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <iostream>

namespace InventorySort {
	static const uint32_t G_PLAYER = 0x8006D0, G_BAGW = 0x800954, G_BAGNODE = 0x8008BC, G_SHOPNODE = 0x8008C4, G_NET = 0x8009B0;
	static const uint32_t C_INV = 0x11DC, C_HELD = 0x11E8, kCell = 0x11C;
	static bool g_wasOpen = false; static volatile LONG c_sorts = 0, c_moved = 0;

	struct State { uint8_t* player; uint8_t* bagW; bool bag, shop, net; int held; };
	static bool StateRaw(uint8_t* G, State* s) {
		CW_TRY {
			s->player = *(uint8_t**)(G + G_PLAYER); if (!s->player) return false;
			s->bagW = *(uint8_t**)(G + G_BAGW);
			s->bag = false; s->shop = false;
			Cw::Ui::KnotenSichtbar(*(uint8_t**)(G + G_BAGNODE), &s->bag);
			Cw::Ui::KnotenSichtbar(*(uint8_t**)(G + G_SHOPNODE), &s->shop);
			s->net = G[G_NET] != 0 || Cw::Netz::ClientLinked();   // GC+0x8009B0 allein reicht nicht (Test 2026-11-11: im Mehrspieler 0)
			s->held = *(int*)(s->player + C_HELD);              // 2026-11-15: stand seit 2026-11-11 versehentlich im Kommentar der Zeile darueber (held blieb uninitialisiert)
			return true;
		} CW_EXCEPT { return false; }
	}
	static bool ResetHoverRaw(uint8_t* bagW) { CW_TRY { if (bagW) { *(int*)(bagW + 0x184) = -1; *(int*)(bagW + 0x188) = -1; } return true; } CW_EXCEPT { return false; } }

	// Reihenfolge der Arten: Waffen, Brust, Haende, Fuesse, Schultern, Amulett, Ring, dann der Rest aufsteigend
	static int CatOrder(uint8_t cat) {
		switch (cat) { case 3: return 0; case 4: return 1; case 5: return 2; case 6: return 3; case 7: return 4; case 8: return 5; case 9: return 6; default: return 10 + cat; }
	}
	static int SortPage(uint8_t* b, uint8_t* e) {
		if (!b || e <= b) return 0;
		const size_t n = (size_t)(e - b) / kCell;
		std::vector<uint8_t> cells(n * kCell);
		if (!Cw::LiesRoh(b, cells.data(), cells.size())) return 0;
		std::vector<int> idx(n); for (size_t i = 0; i < n; i++) idx[i] = (int)i;
		auto key = [&](int i) -> long long {
			const uint8_t* c = cells.data() + (size_t)i * kCell; int cnt; memcpy(&cnt, c, 4);
			const uint8_t cat = c[4], sub = c[5];
			if (cnt <= 0 || cat == 0) return 1LL << 40;                        // leer -> ans Ende
			return ((long long)CatOrder(cat) << 16) | sub;
		};
		std::stable_sort(idx.begin(), idx.end(), [&](int a, int c) { return key(a) < key(c); });
		int moved = 0; for (size_t i = 0; i < n; i++) if (idx[i] != (int)i) moved++;
		if (!moved) return 0;
		std::vector<uint8_t> out(n * kCell);
		for (size_t i = 0; i < n; i++) memcpy(out.data() + i * kCell, cells.data() + (size_t)idx[i] * kCell, kCell);
		return Cw::SchreibRoh(b, out.data(), out.size()) ? moved : 0;
	}
	int SortNow(cube::GameController* gc) {
		if (!gc) return -1;
		State s; if (!StateRaw((uint8_t*)gc, &s) || s.net || s.held != 0 || s.shop) return -1;
		uint8_t* pb[32]; uint8_t* pe[32];
		const int np = Cw::Inventar::Seiten(s.player, pb, pe, 32); if (np < 0) return -1;
		int moved = 0;
		for (int i = 0; i < np; i++) moved += SortPage(pb[i], pe[i]);
		if (moved) { ResetHoverRaw(s.bagW); InterlockedIncrement(&c_sorts); InterlockedExchangeAdd(&c_moved, moved); }
		return moved;
	}
	void Tick(cube::GameController* gc) {
		if (!gc) return;
		State s; if (!StateRaw((uint8_t*)gc, &s)) { g_wasOpen = false; return; }
		const bool open = s.bag;
		if (open && !g_wasOpen && Cw::Schalter::Get("inventar_sortieren", true)) {
			const int m = SortNow(gc);
			static int logs = 0;
			if (m > 0 && logs++ < 5) std::cout << "[Rucksack] nach Art geordnet (" << m << " Plaetze verschoben)." << std::endl;
		}
		g_wasOpen = open;
	}
	std::string Status() {
		char b[128]; snprintf(b, sizeof(b), "Rucksack-Ordnung: %ld mal geordnet, %ld Plaetze verschoben.", c_sorts, c_moved); return b;
	}
}
