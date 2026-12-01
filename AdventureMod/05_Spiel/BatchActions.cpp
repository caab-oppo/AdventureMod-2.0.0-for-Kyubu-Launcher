// BatchActions.cpp -- Mehrfach kaufen / herstellen (Beschreibung: BatchActions.h)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Cw.h"
#include "BatchActions.h"
#include <windows.h>
#include <cstring>
#include <algorithm>
#include <climits>

namespace BatchActions {
	static const uint32_t G_PLAYER = 0x8006D0, G_BAGW = 0x800954, G_SHOPW = 0x80095C, G_SHOPSTOCK = 0x800C0C, G_EQHINT = 0x8008F0;
	static const uint32_t G_MERCHANT = 0x8008D8, G_SHOPNODE = 0x8008C4, G_NET = 0x8009B0;
	static const uint32_t G_PROGRESS = 0x1000E78, G_OUTPUT = 0x1000E7C, G_INPUTS = 0x1000F98;
	static const uint32_t A_BUY = 0x47B600, A_CRAFT = 0x4709C0;
	static const uint32_t C_INV = 0x11DC, C_HELD = 0x11E8, C_COINS = 0x1304, kItem = 0x118, kCell = 0x11C;
	typedef void(__fastcall* Buy_t)(void* gc, void* edx, int button);
	typedef void(__fastcall* Craft_t)(void* gc, void* edx);

	static bool Same(const uint8_t* a, const uint8_t* b) {
		auto I = [](const uint8_t* p, int o) { int v; memcpy(&v, p + o, 4); return v; };
		auto S = [](const uint8_t* p, int o) { short v; memcpy(&v, p + o, 2); return v; };
		return a[0] == b[0] && a[1] == b[1] && I(a, 4) == I(b, 4) && I(a, 8) == I(b, 8) && a[0xC] == b[0xC] && a[0xD] == b[0xD]
			&& a[0xE] == b[0xE] && S(a, 0x10) == S(b, 0x10) && I(a, 0x114) == 0 && I(b, 0x114) == 0;
	}
	static bool NodeVisibleRaw(uint8_t* node) { bool v = false; return Cw::Ui::KnotenSichtbar(node, &v) && v; }
	// Einzelspieler, nichts in der Hand
	static uint8_t* BaseRaw(uint8_t* G) {
		CW_TRY { uint8_t* p = *(uint8_t**)(G + G_PLAYER); if (!p || G[G_NET] || Cw::Netz::ClientLinked() || *(int*)(p + C_HELD) != 0) return nullptr; return p; }
		CW_EXCEPT { return nullptr; }
	}
	static int CountRaw(uint8_t* player, const uint8_t* want) {
		CW_TRY {
			uint8_t* ob = *(uint8_t**)(player + C_INV); uint8_t* oe = *(uint8_t**)(player + C_INV + 4);
			if (!ob || oe < ob || (oe - ob) / 12 > 32) return -1;
			int total = 0;
			for (uint8_t* pg = ob; pg < oe; pg += 12) {
				uint8_t* b = *(uint8_t**)pg; uint8_t* e = *(uint8_t**)(pg + 4);
				if (!b || e <= b) continue; if ((e - b) / kCell > 4096) return -1;
				for (uint8_t* c = b; c + kCell <= e; c += kCell) { int n = *(int*)c; if (n > 0 && Same(c + 4, want)) total += n; }
			}
			return total;
		} CW_EXCEPT { return -1; }
	}
	int CountLike(cube::GameController* gc, const void* item) {
		if (!gc || !item) return -1;
		uint8_t* p = Cw::Spiel::Spieler(gc);
		return p ? CountRaw(p, (const uint8_t*)item) : -1;
	}

	// ---- Kaufen ----------------------------------------------------------------------------------------------------
	struct Shop { uint8_t* player; uint8_t* widget; uint8_t* bag; uint8_t item[0x118]; int row, col, owned, coins; };
	static bool ShopRaw(uint8_t* G, int row, int col, Shop* s) {
		CW_TRY {
			s->player = BaseRaw(G); if (!s->player) return false;
			if (!NodeVisibleRaw(*(uint8_t**)(G + G_SHOPNODE))) return false;
			uint8_t* m = *(uint8_t**)(G + G_MERCHANT); if (!m || m[0x140] != 0x80) return false;
			s->widget = *(uint8_t**)(G + G_SHOPW); if (!s->widget || *(int*)(s->widget + 0x1B4) != 0) return false;
			s->bag = *(uint8_t**)(G + G_BAGW); if (!s->bag) return false;
			if (row == INT_MIN) { row = *(int*)(s->widget + 0x184); col = *(int*)(s->widget + 0x188); }
			uint8_t* ob = *(uint8_t**)(G + G_SHOPSTOCK); uint8_t* oe = *(uint8_t**)(G + G_SHOPSTOCK + 4);
			if (!ob || row < 0 || row >= (int)((oe - ob) / 12)) return false;
			uint8_t* b = *(uint8_t**)(ob + row * 12); uint8_t* e = *(uint8_t**)(ob + row * 12 + 4);
			if (!b || col < 0 || col >= (int)((e - b) / kCell)) return false;
			uint8_t* cell = b + col * kCell; if (*(int*)cell <= 0) return false;
			memcpy(s->item, cell + 4, kItem); s->row = row; s->col = col; s->coins = *(int*)(s->player + C_COINS);
			return true;
		} CW_EXCEPT { return false; }
	}
	// Ein nativer Kauf: Maus-Zustand kurz auf die Ware setzen (Rucksack -1/-1, Laden Zeile/Spalte, Hinweis aus), danach zurueck.
	static bool BuyOnceRaw(uint8_t* G, const Shop& s) {
		int bag[2], shop[2]; uint8_t hint = 0;
		CW_TRY {
			memcpy(bag, s.bag + 0x184, 8); memcpy(shop, s.widget + 0x184, 8); hint = G[G_EQHINT];
			const int none[2] = { -1, -1 }, tgt[2] = { s.row, s.col };
			memcpy(s.bag + 0x184, none, 8); memcpy(s.widget + 0x184, tgt, 8); G[G_EQHINT] = 0;
			((Buy_t)Cw::Adr(A_BUY))(G, nullptr, 2);
			memcpy(s.bag + 0x184, bag, 8); memcpy(s.widget + 0x184, shop, 8); G[G_EQHINT] = hint;
			return true;
		} CW_EXCEPT { return false; }
	}
	static Result Buy(cube::GameController* gc, int row, int col, int n) {
		Result r; uint8_t* G = (uint8_t*)gc;
		if (!gc || n <= 0) { r.why = "nichts zu tun"; return r; }
		Shop s0; if (!ShopRaw(G, row, col, &s0)) { r.why = "kein Laden offen / keine Ware gewaehlt / Gegenstand in der Hand"; return r; }
		int price = -1;
		for (int i = 0; i < n && i < 50; i++) {
			Shop s; if (!ShopRaw(G, s0.row, s0.col, &s) || !Same(s.item, s0.item)) { r.why = "Ware hat sich geaendert"; break; }
			const int before = CountRaw(s.player, s.item); if (before < 0 || before >= 50) { r.why = "Tragegrenze (50) erreicht"; break; }
			if (price > 0 && s.coins < price) { r.why = "zu wenig Geld"; break; }
			if (!BuyOnceRaw(G, s)) { r.why = "Kauf abgestuerzt (abgefangen)"; break; }
			int after = CountRaw(s.player, s.item), coins = 0; Cw::Lies(s.player + C_COINS, coins);
			if (after != before + 1 || coins >= s.coins) { r.why = "Spiel hat den Kauf nicht ausgefuehrt"; break; }
			if (price < 0) price = s.coins - coins; else if (s.coins - coins != price) { r.why = "Preis hat sich geaendert"; r.done++; break; }
			r.done++;
		}
		return r;
	}
	Result BuyHovered(cube::GameController* gc, int n) { return Buy(gc, INT_MIN, 0, n); }
	Result BuyAt(cube::GameController* gc, int row, int col, int n) { return Buy(gc, row, col, n); }
	int MaxBuy(cube::GameController* gc, int row, int col) {
		Shop s; if (!gc || !ShopRaw((uint8_t*)gc, row, col, &s)) return -1;
		const int owned = CountRaw(s.player, s.item); return owned < 0 ? -1 : std::max(0, 50 - owned);   // Preis kennt erst der erste Kauf
	}

	// ---- Herstellen ------------------------------------------------------------------------------------------------
	struct Craft { uint8_t* player; uint8_t out[0x118]; int nIn; uint8_t in[4][0x118]; int need[4]; };
	static bool CraftRaw(uint8_t* G, Craft* c) {
		CW_TRY {
			c->player = BaseRaw(G); if (!c->player) return false;
			if (*(float*)(G + G_PROGRESS) != -1.0f) return false;                          // Runde laeuft noch / keine Runde
			memcpy(c->out, G + G_OUTPUT, kItem); if (c->out[0] == 0) return false;
			uint8_t* b = *(uint8_t**)(G + G_INPUTS); uint8_t* e = *(uint8_t**)(G + G_INPUTS + 4);
			if (!b || e < b || (e - b) % kCell || (e - b) / kCell > 4) return false;
			c->nIn = (int)((e - b) / kCell);
			for (int i = 0; i < c->nIn; i++) { memcpy(c->in[i], b + i * kCell, kItem); c->need[i] = *(int*)(b + i * kCell + kItem); if (c->need[i] <= 0) return false; }
			return c->nIn > 0;
		} CW_EXCEPT { return false; }
	}
	static bool CraftOnceRaw(uint8_t* G) { CW_TRY { ((Craft_t)Cw::Adr(A_CRAFT))(G, nullptr); return true; } CW_EXCEPT { return false; } }
	int MaxCraft(cube::GameController* gc) {
		Craft c; if (!gc || !CraftRaw((uint8_t*)gc, &c)) return -1;
		int owned = CountRaw(c.player, c.out); if (owned < 0) return -1;
		int m = 50 - owned;
		for (int i = 0; i < c.nIn; i++) { int have = CountRaw(c.player, c.in[i]); if (have < 0) return -1; m = std::min(m, have / c.need[i]); }
		return std::max(0, m);
	}
	Result CraftRepeat(cube::GameController* gc, int n) {
		Result r; uint8_t* G = (uint8_t*)gc;
		if (!gc || n <= 0) { r.why = "nichts zu tun"; return r; }
		Craft c0; if (!CraftRaw(G, &c0)) { r.why = "keine fertige Runde / kein Rezept / Gegenstand in der Hand"; return r; }
		for (int i = 0; i < n && i < 50; i++) {
			Craft c; if (!CraftRaw(G, &c) || !Same(c.out, c0.out) || c.nIn != c0.nIn) { r.why = "Rezept hat sich geaendert"; break; }
			const int before = CountRaw(c.player, c.out); if (before < 0 || before >= 50) { r.why = "Tragegrenze (50) erreicht"; break; }
			int have[4]; bool ok = true;
			for (int k = 0; k < c.nIn; k++) { have[k] = CountRaw(c.player, c.in[k]); if (have[k] < c.need[k]) ok = false; }
			if (!ok) { r.why = "Zutaten reichen nicht"; break; }
			if (!CraftOnceRaw(G)) { r.why = "Herstellen abgestuerzt (abgefangen)"; break; }
			if (CountRaw(c.player, c.out) != before + 1) { r.why = "Spiel hat nichts hergestellt"; break; }
			r.done++;
			for (int k = 0; k < c.nIn; k++) if (CountRaw(c.player, c.in[k]) != have[k] - c.need[k]) { r.why = "Zutaten unerwartet verbraucht"; ok = false; }
			if (!ok) break;
		}
		return r;
	}
}
