#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// BatchActions.cpp -- Mehrfach kaufen / herstellen (Beschreibung: BatchActions.h)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Cw.h"
#include "BatchActions.h"
#include "10_Zusatzmods/Zusatzmods.h"
#include <windows.h>
#include <cstring>
#include <algorithm>
#include <climits>
#include <string>
#include <iostream>
#include <cstdio>

namespace BatchActions {
	static const uint32_t G_PLAYER = 0x8006D0, G_BAGW = 0x800954, G_SHOPW = 0x80095C, G_SHOPSTOCK = 0x800C0C, G_EQHINT = 0x8008F0;
	static const uint32_t G_MERCHANT = 0x8008D8, G_SHOPNODE = 0x8008C4, G_NET = 0x8009B0;
	static const uint32_t G_PROGRESS = 0x1000E78, G_OUTPUT = 0x1000E7C;
	static const uint32_t G_CRAFTNODE = 0x800AD4, G_CRAFTW = 0x800964, W_RECIPE = 0x16C;
	static const uint32_t A_BUY = 0x47B600, A_COPYREC = 0x4685E0, A_KNOWN = 0x444A90;
	static const uint32_t C_INV = 0x11DC, C_HELD = 0x11E8, C_COINS = 0x1304, kItem = 0x118, kCell = 0x11C;
	typedef void(__fastcall* Buy_t)(void* gc, void* edx, int button);
	typedef void* (__fastcall* CopyRec_t)(void* dst, void* edx, const void* src);
	typedef unsigned char(__fastcall* Known_t)(void* player, void* edx, const void* item);
	// Grenze je Gegenstand: nativ 50; mit der Zusatzmod UnlimitedItemStacks (Option zusatz_unlimitedstacks, g_an[kStapel]) fehlt die Grenze im
	// Spiel -- dann gilt hier 999 je Aufruf als Obergrenze der Serie (Schutz vor Endlosschleife und Rucksack-Ueberlauf).
	int Limit() { return Zusatzmods::g_an[Zusatzmods::kStapel] ? 999 : 50; }
	static std::string GrenzeText() { return "Tragegrenze (" + std::to_string(Limit()) + ") erreicht"; }

	static bool Same(const uint8_t* a, const uint8_t* b) {
		auto I = [](const uint8_t* p, int o) { int v; memcpy(&v, p + o, 4); return v; };
		auto S = [](const uint8_t* p, int o) { short v; memcpy(&v, p + o, 2); return v; };
		return a[0] == b[0] && a[1] == b[1] && I(a, 4) == I(b, 4) && I(a, 8) == I(b, 8) && a[0xC] == b[0xC] && a[0xD] == b[0xD]
			&& (a[0xE] & 0xFE) == (b[0xE] & 0xFE) && S(a, 0x10) == S(b, 0x10) && I(a, 0x114) == 0 && I(b, 0x114) == 0;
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
		for (int i = 0; i < n && i < Limit(); i++) {
			Shop s; if (!ShopRaw(G, s0.row, s0.col, &s) || !Same(s.item, s0.item)) { r.why = "Ware hat sich geaendert"; break; }
			const int before = CountRaw(s.player, s.item); if (before < 0 || before >= Limit()) { r.why = GrenzeText(); break; }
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
		const int owned = CountRaw(s.player, s.item); return owned < 0 ? -1 : std::max(0, Limit() - owned);   // Preis kennt erst der erste Kauf
	}

	// ---- Herstellen: Serie ---------------------------------------------------------------------------------------------
	// Was das Spiel beim Herstellen tut (Cube.exe, am 2026-12-01 disassembliert):
	//   * Je Bild (0x48F183..0x48F229, Teil von GameController::update): Ist das Herstellfenster sichtbar (Knoten GC+0x800AD4) und das
	//     Rezept-Widget GC+0x800964 hat die Herstelltaste "gedrueckt" (Byte +0x3C4, vom Widget je Bild neu berechnet: Rezept bekannt
	//     (0x444A90), alle Zutaten da, Ergebnis passt in den Rucksack, Taste unter der Maus), und laeuft keine Runde (Fortschritt
	//     GC+0x1000E78 < 0), so wird der Fortschritt auf 0 gesetzt und das gewaehlte Rezept (Widget+0x16C: Gegenstand 0x118, Anzahl,
	//     vector der Zutaten ab +0x11C) mit 0x4685E0 nach GC+0x1000E7C kopiert. Ab da wird der Fortschritt je Bild um dt[ms] * 0.001 erhoeht.
	//   * Erreicht er 1,0 (also nach 1 s), wird er auf -1 gesetzt und 0x4709C0 aufgerufen: Der schliesst EINE Runde ab (prueft Platz mit
	//     0x43E4A0, zieht die Zutaten aus dem Rucksack ab, legt das Ergebnis mit 0x46EBE0 hinein, Ton, Meldung, Fensteraktualisierung).
	//   * Ist das Fenster zu, steht der Fortschritt still. 0x4709C0 tut also nichts "sofort": Ein Aufruf in einer Schleife im selben Bild
	//     (alte Fassung CraftRepeat) umging die Pruefungen des Widgets, las bei der ersten Serie ein veraltetes Rezept (GC+0x1000E7C
	//     enthaelt das Rezept der LETZTEN fertigen Runde, nicht das gewaehlte; vor der ersten Runde ist es leer) und verglich den
	//     Bestand mit einem Gegenstand ohne das Flag +0xE Bit 0, das 0x4709C0 bei Ausruestung setzt.
	// Neu: Zustandsautomat im Spieltakt. Er macht je Runde genau den "Taste gedrueckt"-Schritt des Spiels nach (Fortschritt 0 und
	// Rezept kopieren) und laesst Fortschrittsbalken, Ton, Zutatenabzug und Gutschrift vom Spiel selbst erledigen. Danach wartet er,
	// bis der Fortschritt wieder -1 ist, vergleicht den Bestand und startet die naechste Runde.
	//
	// Mehrspieler (Regel 14): KEIN Einzelspieler-Vorbehalt. Das Herstellen ist nativ reine Clientsache: weder die Bildschirmlogik
	// (0x48F183..0x48F224) noch das Widget (0x431F2F..0x431FFB) noch 0x4709C0 fragen einen Netzzustand ab, und das Inventar der Figur
	// liegt im Client (Kreatur+0x11DC; der Server kennt es nicht, siehe Doku, Abbild ohne Inventar). Wo das Spiel im Mehrspieler
	// herstellen kann, kann es die Serie ebenso, weil sie nur die native Runde wiederholt. Auch "nichts in der Hand" ist nicht noetig
	// (das Spiel prueft es nicht). Deshalb gilt die Serie in beiden Betriebsarten.
	static const int kMaxIn = 8;
	struct Recipe { uint8_t* player; uint8_t out[0x118]; int nIn; uint8_t in[kMaxIn][0x118]; int need[kMaxIn]; };
	enum Rc { kRcOk = 0, kRcKeinSpieler, kRcKeinFenster, kRcKeinRezept, kRcUnbekannt, kRcLesefehler };

	static bool WindowShownRaw(uint8_t* G) {                          // wie 0x47FA10 auf GC+0x800AD4
		CW_TRY {
			uint8_t* n = *(uint8_t**)(G + G_CRAFTNODE); if (!n) return false;
			uint8_t* t = *(uint8_t**)(n + 0x3C); if (!t) return false;
			int i = *(int*)(t + 0x68); int* a = *(int**)(t + 0x94);
			return a && i >= 0 && i < 64 && a[i] != 0;
		} CW_EXCEPT { return false; }
	}
	static float ProgressRaw(uint8_t* G) { CW_TRY { return *(float*)(G + G_PROGRESS); } CW_EXCEPT { return 1e9f; } }
	// Das im Widget gewaehlte Rezept lesen und pruefen, ob das Spiel es herstellen liesse (Fenster offen, Rezept bekannt).
	static int RecipeRaw(uint8_t* G, Recipe* r) {
		CW_TRY {
			r->player = *(uint8_t**)(G + G_PLAYER); if (!r->player) return kRcKeinSpieler;
			if (!WindowShownRaw(G)) return kRcKeinFenster;
			uint8_t* w = *(uint8_t**)(G + G_CRAFTW); if (!w) return kRcKeinFenster;
			const uint8_t* rec = w + W_RECIPE;
			if (rec[0] == 0) return kRcKeinRezept;
			memcpy(r->out, rec, kItem);
			const uint8_t* b = *(uint8_t**)(rec + 0x11C); const uint8_t* e = *(uint8_t**)(rec + 0x120);
			if (!b || e < b || (e - b) % kCell || (e - b) / kCell > kMaxIn) return kRcLesefehler;
			r->nIn = (int)((e - b) / kCell);
			if (r->nIn <= 0) return kRcKeinRezept;
			for (int i = 0; i < r->nIn; i++) { memcpy(r->in[i], b + i * kCell, kItem); r->need[i] = *(const int*)(b + i * kCell + kItem); if (r->need[i] <= 0) return kRcLesefehler; }
			if (!((Known_t)Cw::Adr(A_KNOWN))(r->player, nullptr, rec)) return kRcUnbekannt;
			return kRcOk;
		} CW_EXCEPT { return kRcLesefehler; }
	}
	// Ist eine (weitere) Runde moeglich? Leer = ja (rounds = so viele Runden passen insgesamt), sonst der Grund.
	static std::string Check(uint8_t* G, Recipe* r, int gain, int* rounds) {
		*rounds = 0;
		switch (RecipeRaw(G, r)) {
			case kRcOk: break;
			case kRcKeinSpieler: return "kein Spieler";
			case kRcKeinFenster: return "kein Herstellfenster offen (Ofen, Amboss, Werkbank ... oeffnen)";
			case kRcKeinRezept: return "kein Rezept gewaehlt";
			case kRcUnbekannt: return "Rezept ist dir noch nicht bekannt";
			default: return "Rezept nicht lesbar";
		}
		const int owned = CountRaw(r->player, r->out);
		if (owned < 0) return "Rucksack nicht lesbar";
		int m = (Limit() - owned) / std::max(1, gain);
		if (m <= 0) return GrenzeText();
		for (int i = 0; i < r->nIn; i++) {
			const int have = CountRaw(r->player, r->in[i]);
			if (have < 0) return "Rucksack nicht lesbar";
			m = std::min(m, have / r->need[i]);
		}
		if (m <= 0) return "Zutaten reichen nicht";
		*rounds = m;
		return std::string();
	}
	// Der "Taste gedrueckt"-Schritt des Spiels (0x48F1CD..0x48F1DD): Fortschritt 0, Rezept nach GC+0x1000E7C kopieren.
	static bool StartRoundRaw(uint8_t* G) {
		CW_TRY {
			uint8_t* w = *(uint8_t**)(G + G_CRAFTW); if (!w) return false;
			if (*(float*)(G + G_PROGRESS) >= 0.0f) return false;
			((CopyRec_t)Cw::Adr(A_COPYREC))(G + G_OUTPUT, nullptr, w + W_RECIPE);
			*(float*)(G + G_PROGRESS) = 0.0f;
			return true;
		} CW_EXCEPT { return false; }
	}
	static void CancelRoundRaw(uint8_t* G) { CW_TRY { *(float*)(G + G_PROGRESS) = -1.0f; } CW_EXCEPT {} }

	struct Series { bool active; bool running; int target, done, gained, gain, before; DWORD t0; uint8_t out[0x118];
	                int gross;            // -1: normale Serie; sonst Cw::Grossstationen::Art (Stapel zu je kStapel Runden, schnelle Runden)
	                int imStapel, stapel; DWORD pauseBis; };
	static Series S;
	static const DWORD kRoundTimeoutMs = 8000;   // eine Runde dauert 1 s Spielzeit; haengt sie laenger (Fenster zu, Stillstand), Abbruch

	// Jede Meldung: Chatzeile und Protokollzeile "[Serie] ...".
	static void Say(cube::GameController* gc, const std::string& text, bool warn) {
		const std::string line = "[Serie] " + text;
		std::cout << line << std::endl;
		std::wstring w(line.begin(), line.end());
		if (gc) Cw::Spiel::Chat(gc, w.c_str(), warn ? 1.0f : 0.5f, warn ? 0.8f : 1.0f, warn ? 0.4f : 0.5f);
	}
	static std::string Fmt(const char* f, int a = 0, int b = 0, int c = 0, int d = 0, int e = 0) { char buf[256]; snprintf(buf, sizeof(buf), f, a, b, c, d, e); return buf; }
	static void Stop(cube::GameController* gc, const std::string& why, bool warn) {
		uint8_t* G = (uint8_t*)gc;
		if (S.running && ProgressRaw(G) >= 0.0f) { CancelRoundRaw(G); std::cout << "[Serie] laufende Runde verworfen (Zutaten werden erst am Rundenende verbraucht)" << std::endl; }
		S.active = false; S.running = false;
		if (S.gross >= 0) { std::cout << "[Serie] " << Cw::Grossstationen::Name(S.gross) << " Ende: " << (why.empty() ? "fertig" : why) << " (" << S.gained << " Stueck)" << std::endl; return; }   // grosse Station: still wie die kleinen
		Say(gc, Fmt("%d von %d Runden hergestellt (+%d Stueck). ", S.done, S.target, S.gained) + (why.empty() ? std::string("Fertig.") : "Ende: " + why), warn);
	}
	bool SeriesActive() { return S.active; }

	int MaxCraft(cube::GameController* gc) {
		Recipe r; int rounds = 0; if (!gc) return -1;
		const std::string why = Check((uint8_t*)gc, &r, 1, &rounds);
		return why.empty() ? rounds : (rounds == 0 && (why == GrenzeText() || why == "Zutaten reichen nicht") ? 0 : -1);
	}

	void CraftSeries(cube::GameController* gc, int n) {
		if (!gc) return;
		uint8_t* G = (uint8_t*)gc;
		if (S.active) { Say(gc, Fmt("laeuft schon (%d von %d Runden); mit /serie stop abbrechen", S.done, S.target), true); return; }
		if (ProgressRaw(G) >= 0.0f) { Say(gc, "abgelehnt: eine Herstellrunde laeuft noch, bitte abwarten (Herstelltaste loslassen)", true); return; }
		Recipe r; int rounds = 0;
		const std::string why = Check(G, &r, 1, &rounds);
		if (!why.empty()) { Say(gc, "abgelehnt: " + why, true); return; }
		const int req = n;
		if (n <= 0 || n > rounds) n = rounds;
		if (n > Limit()) n = Limit();
		memset(&S, 0, sizeof(S)); S.gross = -1;
		memcpy(S.out, r.out, kItem);
		S.target = n; S.gain = 1; S.active = true;
		if (req > 0 && req > n) Say(gc, Fmt("gewuenscht %d, moeglich nur %d (Zutaten, Tragegrenze %d)", req, n, Limit()), true);
		std::cout << Fmt("[Serie] Rezept: Art %d/%d, Material %d, Stufe %d, %d Zutat(en)", r.out[0], r.out[1], r.out[0xD], *(short*)(r.out + 0x10), r.nIn) << std::endl;
		Say(gc, Fmt("Start: %d Runden (hoechstens %d moeglich, Grenze %d je Gegenstand); Strg+Umschalt+H oder /serie stop bricht ab", n, rounds, Limit()), false);
	}

	void SeriesTick(cube::GameController* gc) {
		if (!gc || !S.active) return;
		uint8_t* G = (uint8_t*)gc;
		if (!WindowShownRaw(G)) { Stop(gc, "Herstellfenster geschlossen", true); return; }
		const float pr = ProgressRaw(G);
		if (S.running) {
			// Runde zu Ende: Fortschritt wieder -1 (das Spiel hat 0x4709C0 gerufen) ODER der Bestand ist gestiegen. Das zweite gilt, wenn die
			// native Herstelltaste noch gehalten wird: dann startet das Spiel im selben Bild die naechste Runde (Fortschritt >= 0), und
			// der Wert -1 ist nie zu sehen.
			uint8_t* player = *(uint8_t**)(G + G_PLAYER);
			const int after = player ? CountRaw(player, S.out) : -1;
			if (pr >= 0.0f && !(after > S.before)) { if (GetTickCount() - S.t0 > kRoundTimeoutMs) Stop(gc, "Runde kommt nicht zum Ende (Zeitueberschreitung)", true); return; }
			if (after < 0) { Stop(gc, "Rucksack nicht lesbar", true); return; }
			if (after <= S.before) { Stop(gc, "das Spiel hat nichts gutgeschrieben (Rucksack voll oder Zutaten fehlten)", true); return; }
			S.gain = after - S.before; S.gained += S.gain; S.done++; S.running = false;
			std::cout << Fmt("[Serie] Runde %d von %d fertig (+%d, Bestand %d)", S.done, S.target, S.gain, after) << std::endl;
			if (S.done >= S.target) { Stop(gc, std::string(), false); return; }
			if (S.gross >= 0) {
				if (++S.imStapel >= Cw::Grossstationen::kStapel) {
					S.imStapel = 0; S.stapel++; S.pauseBis = GetTickCount() + 1000;
					std::cout << "[Serie] " << Cw::Grossstationen::Name(S.gross) << ": Stapel " << S.stapel << " fertig (" << S.gained << " Stueck)" << std::endl;   // 2026-12-01: keine Texte im Spiel
				}
			}
			else if (S.done % 10 == 0) Say(gc, Fmt("%d von %d Runden ...", S.done, S.target), false);
			if (pr >= 0.0f) { S.before = after; S.running = true; S.t0 = GetTickCount(); return; }   // native Taste gehalten: neue Runde uebernehmen
		}
		if (pr >= 0.0f) { if (GetTickCount() - S.t0 > kRoundTimeoutMs) Stop(gc, "fremde Herstellrunde laeuft", true); return; }   // z. B. Taste gehalten: abwarten
		Recipe r; int rounds = 0;
		const std::string why = Check(G, &r, S.gain, &rounds);
		if (!why.empty()) { Stop(gc, why, S.done < S.target && why != "Zutaten reichen nicht" && why != GrenzeText()); return; }
		if (!Same(r.out, S.out)) { Stop(gc, "anderes Rezept gewaehlt", true); return; }
		if (S.gross >= 0 && GetTickCount() < S.pauseBis) return;                 // grosse Station: kurze Pause zwischen zwei Stapeln
		S.before = CountRaw(r.player, r.out);
		if (!StartRoundRaw(G)) { Stop(gc, "Runde konnte nicht gestartet werden", true); return; }
		if (S.gross >= 0) { CW_TRY { *(float*)(G + G_PROGRESS) = 0.95f; } CW_EXCEPT {} }   // Stapel: Runden laufen in wenigen Bildern durch (Abschluss bleibt nativ)
		S.running = true; S.t0 = GetTickCount();
	}

	// ---- Tasten, Hinweiszeile, Umschalt + Herstellen (neu 2026-12-01, Beschreibung und Ursachenanalyse: Doku\\SERIE.md) ---------------
	// 2026-12-01 (Vorgabe Sim): beim normalen Herstellen keine Serie und kein Hinweistext mehr. Die Serie laeuft nur an den grossen
	// Stationen (Grosse Saege, Esse, Webeinheit, Braueinheit). true schaltet Umschalt + Herstellen, Strg+Umschalt+H, /serie und die
	// Hinweiszeile wieder ein.
	static const bool kNormaleSerie = false;
	static DWORD g_letzteAnnahme = 0, g_msgHStempel = 0, g_shiftStempel = 0;
	static volatile LONG g_msgH = 0;
	static float g_progPrev = -1.0f;
	static int g_winPrev = -1;
	static bool g_ersterTakt = true;

	static void* FocusRaw(uint8_t* G) { CW_TRY { uint8_t* e = *(uint8_t**)(G + 0x800710); return e ? *(void**)(e + 0xCC) : nullptr; } CW_EXCEPT { return nullptr; } }

	// Tastenhoerer im Hook auf handleKeyDown (WM_KEYDOWN des Spiels, Spielthread): nur Merker setzen. Selbstwiederholung der gehaltenen
	// Taste kommt als weitere Aufrufe; ein neuer Druck zaehlt erst nach 1,2 s ohne Meldung der Taste.
	static void OnKey(cube::GameController*, unsigned char key) {
		if (key != 'H') return;
		if (!((GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000))) return;
		const DWORD now = GetTickCount(), letzte = g_msgHStempel;
		g_msgHStempel = now;
		if (now - letzte > 1200) InterlockedExchange(&g_msgH, 1);
	}

	// Strg+Umschalt+H erkannt (quelle: Abfrage im Spieltakt oder Fensternachricht): protokollieren, dann Serie starten oder abbrechen.
	void Hotkey(cube::GameController* gc, const char* quelle) {
		if (!gc || !kNormaleSerie) return;
		uint8_t* G = (uint8_t*)gc;
		const DWORD now = GetTickCount();
		if (now - g_letzteAnnahme < 600) return;                  // derselbe Druck ueber beide Wege
		g_letzteAnnahme = now;
		const bool chat = Cw::Befehle::ChatOffen(gc);
		std::cout << "[Serie] Taste erkannt: Strg+Umschalt+H (" << quelle << "); Herstellfenster " << (WindowShownRaw(G) ? "offen" : "zu")
			<< ", Chatzeile " << (chat ? "offen" : "zu") << ", Serie " << (S.active ? "laeuft" : "aus") << std::endl;
		if (chat) { std::cout << "[Serie] Taste ignoriert: Chatzeile ist offen" << std::endl; return; }
		if (S.active) Stop(gc, "abgebrochen (Taste)", true); else CraftSeries(gc, 0);
	}

	// Der Spieler hat mit gehaltener Umschalttaste die native Herstellrunde gestartet (Fortschritt -1 -> 0): diese Runde wird die erste der Serie.
	static void AdoptNative(cube::GameController* gc, uint8_t* G) {
		Recipe r; int rounds = 0;
		const std::string why = Check(G, &r, 1, &rounds);
		std::cout << "[Serie] Umschalt + Herstellen erkannt (Fortschritt -1 -> 0 bei gehaltener Umschalttaste); " << (why.empty() ? Fmt("%d Runden moeglich", rounds) : "keine Serie: " + why) << std::endl;
		if (!why.empty()) { if (why != "Zutaten reichen nicht" && why != GrenzeText()) Say(gc, "Umschalt: keine Serie moeglich: " + why, true); return; }
		if (rounds <= 1) return;                                  // nur diese eine Runde moeglich: nichts zu tun
		const int n = std::min(rounds, Limit());
		memset(&S, 0, sizeof(S)); S.gross = -1;
		memcpy(S.out, r.out, kItem);
		S.target = n; S.gain = 1; S.active = true; S.running = true; S.t0 = GetTickCount();
		S.before = CountRaw(r.player, r.out);
		Say(gc, Fmt("Start (Umschalt + Herstellen): %d Runden (Grenze %d je Gegenstand); Strg+Umschalt+H oder /serie stop bricht ab", n, Limit()), false);
	}

	// ---- Grosse Stationen (Cw/Grossstationen.h, 2026-12-01) ---------------------------------------------------------------------
	// Steht der Spieler bei offenem Herstellfenster an einer grossen Station (Grosse Saege, Esse, Webeinheit, Braueinheit), wird die
	// erste native Runde (Fortschritt -1 -> 0, ohne Umschalt) zur Serie in Stapeln zu je kStapel Runden: die Runden eines Stapels laufen
	// in wenigen Bildern durch (Abschluss, Zutatenabzug und Gutschrift bleiben nativ), zwischen zwei Stapeln 1 s Pause. Ende: [Entf],
	// Fenster zu, Station verlassen (Abstand > kReichweite), Zutaten oder Tragegrenze. Nach [Entf] startet erst ein erneutes Oeffnen wieder.
	static bool g_grossGestoppt = false;
	static int g_grossArt = -1;              // grosse Station, an der der Spieler gerade steht (nur bei offenem Fenster), sonst -1
	static bool g_entfPrev = false;
	static bool PlayerPosRaw(uint8_t* G, float* x, float* y, float* z) {
		CW_TRY {
			uint8_t* pl = *(uint8_t**)(G + G_PLAYER); if (!pl) return false;
			*x = (float)((double)*(int64_t*)(pl + 0x10) / 65536.0); *y = (float)((double)*(int64_t*)(pl + 0x18) / 65536.0); *z = (float)((double)*(int64_t*)(pl + 0x20) / 65536.0);
			return true;
		} CW_EXCEPT { return false; }
	}
	static int GrossAn(uint8_t* G) { float x, y, z; return PlayerPosRaw(G, &x, &y, &z) ? Cw::Grossstationen::Finde(x, y, z) : -1; }
	static void AdoptGross(cube::GameController* gc, uint8_t* G, int art) {
		Recipe r; int rounds = 0;
		const std::string why = Check(G, &r, 1, &rounds);
		std::cout << "[Serie] " << Cw::Grossstationen::Name(art) << ": Herstellen erkannt; " << (why.empty() ? Fmt("%d Runden moeglich", rounds) : "keine Serie: " + why) << std::endl;
		if (!why.empty()) return;
		memset(&S, 0, sizeof(S));
		memcpy(S.out, r.out, kItem);
		S.target = std::min(rounds, Limit()); S.gain = 1; S.active = true; S.running = true; S.t0 = GetTickCount();
		S.gross = art; S.imStapel = 0; S.stapel = 0; S.pauseBis = 0;
		S.before = CountRaw(r.player, r.out);
	}

	// Hinweiszeile unten Mitte, solange das Herstellfenster offen ist; waehrend einer Serie darueber der Stand "Serie 12/50".
	static void Hinweis(bool fensterOffen) {
		if (!kNormaleSerie || !fensterOffen || g_grossArt >= 0 || (S.active && S.gross >= 0)) { Cw::Anzeige::Aus(Cw::Anzeige::Ecke::UntenMitte); return; }   // grosse Station: keine Hinweiszeile
		Cw::Anzeige::Stil st; st.groesse = 12.0f; st.rand = 96.0f; st.maxBreite = 0.9f; st.kopfzeile = S.active;
		std::string t;
		if (S.active && S.gross >= 0) t = std::string(Cw::Grossstationen::Name(S.gross)) + Fmt(": Stapel %d, %d Stueck hergestellt  |  [Entf] = Stopp", S.stapel + 1, S.gained) + "\n";
		else if (S.active) t = Fmt("Serie %d/%d (+%d Stueck)  |  Strg+Umschalt+H oder /serie stop = Abbruch", S.done, S.target, S.gained) + "\n";
		if (g_grossArt >= 0 && !S.active) t += std::string(Cw::Grossstationen::Name(g_grossArt)) + Fmt(": Herstellen = Serie in Stapeln zu je %d, bis [Entf] oder Weggehen", Cw::Grossstationen::kStapel) + (g_grossGestoppt ? "  (gestoppt: Fenster neu oeffnen)" : "");
		else t += Fmt("Serie: Umschalt halten + Herstellen = alles auf einmal (max. %d)  |  Strg+Umschalt+H  |  Chat: /serie 20", Limit());
		Cw::Anzeige::Block(Cw::Anzeige::Ecke::UntenMitte, t, st);
	}

	// Je Bild im Spieltakt (statt SeriesTick allein). umschalt = Umschalttaste laut Tastaturabfrage des Spieltakts.
	void Frame(cube::GameController* gc, bool umschalt) {
		if (!gc) return;
		uint8_t* G = (uint8_t*)gc;
		const bool win = WindowShownRaw(G);
		const float pr = ProgressRaw(G);
		const DWORD now = GetTickCount();
		if (g_ersterTakt) { g_ersterTakt = false; std::cout << "[Serie] Takt laeuft (Spieler vorhanden); Tasten: Abfrage im Takt + Fensternachricht, Umschalt + Herstellen" << std::endl; }
		if ((int)win != g_winPrev) {
			g_winPrev = (int)win;
			std::cout << "[Serie] Herstellfenster " << (win ? "geoeffnet" : "geschlossen") << " (Takt aktiv, Fokus-Widget " << FocusRaw(G)
				<< ", Chatzeile " << (Cw::Befehle::ChatOffen(gc) ? "offen" : "zu") << ", Fortschritt " << pr << ")" << std::endl;
		}
		const bool sh = umschalt || (GetKeyState(VK_SHIFT) & 0x8000) != 0;
		if (sh) g_shiftStempel = now;
		if (InterlockedExchange(&g_msgH, 0)) Hotkey(gc, "Fensternachricht WM_KEYDOWN, Hook handleKeyDown");
		// Grosse Station: wo steht der Spieler? Stopp mit [Entf], Verlassen beendet, erste Runde startet die Stapelserie
		g_grossArt = win ? GrossAn(G) : -1;
		if (!win) g_grossGestoppt = false;
		const bool entf = (GetAsyncKeyState(VK_DELETE) & 0x8000) != 0 && !Cw::Befehle::ChatOffen(gc);
		if (entf && !g_entfPrev && S.active && S.gross >= 0) { Stop(gc, "Stopp ([Entf])", false); g_grossGestoppt = true; }
		g_entfPrev = entf;
		if (S.active && S.gross >= 0 && g_grossArt < 0 && win) Stop(gc, std::string(Cw::Grossstationen::Name(S.gross)) + " verlassen", false);
		if (win && !S.active && g_grossArt >= 0 && !g_grossGestoppt && g_progPrev < 0.0f && pr >= 0.0f && pr < 0.5f) AdoptGross(gc, G, g_grossArt);
		else if (kNormaleSerie && win && !S.active && g_progPrev < 0.0f && pr >= 0.0f && pr < 0.5f && (sh || now - g_shiftStempel <= 150)) AdoptNative(gc, G);
		SeriesTick(gc);
		Hinweis(win);
		g_progPrev = ProgressRaw(G);
	}

	// ---- Chatbefehl ---------------------------------------------------------------------------------------------------
	// /serie [n] | /serie stop; Aliase /batch, /herstellen. Wird im Verteiler Cw::Befehle (Hook handleKeyDown 0x47E1B0) angemeldet; Enter
	// fragt den Behandler, dieser nimmt die Zeile an (true) und schliesst damit die Chatzeile.
	static bool BefSerie(cube::GameController* gc, const wchar_t* zeile) {
		const wchar_t* names[3] = { L"/serie", L"/batch", L"/herstellen" };
		for (const wchar_t* nm : names) {
			const size_t l = wcslen(nm);
			if (_wcsnicmp(zeile, nm, l) != 0 || (zeile[l] != 0 && zeile[l] != L' ')) continue;
			const wchar_t* arg = zeile + l; while (*arg == L' ') arg++;
			if (!_wcsicmp(arg, L"stop") || !_wcsicmp(arg, L"abbrechen") || !_wcsicmp(arg, L"aus")) {
				if (S.active) Stop(gc, "abgebrochen (Befehl)", true); else Say(gc, "keine Serie aktiv", true);
				return true;
			}
			wchar_t* end = nullptr; const long v = *arg ? wcstol(arg, &end, 10) : 0;
			if (*arg && (end == arg || *end != 0 || v <= 0)) { Say(gc, "Benutzung: /serie [Anzahl] oder /serie stop", true); return true; }
			CraftSeries(gc, (int)std::min<long>(v, 100000));
			return true;
		}
		return false;
	}
	bool InstallCommands() {
		if (!kNormaleSerie) { std::cout << "[Serie] nur an grossen Stationen (normale Serie, /serie und Strg+Umschalt+H aus)" << std::endl; return true; }
		bool ok = Cw::Befehle::Melde(L"/serie", L"/serie [count|stop]", &BefSerie);
		ok = Cw::Befehle::Melde(L"/batch", L"/batch [count|stop]", &BefSerie) && ok;
		ok = Cw::Befehle::Melde(L"/herstellen", L"/herstellen [count|stop]", &BefSerie) && ok;
		std::cout << "[Serie] Chatbefehle /serie, /batch, /herstellen " << (ok ? "angemeldet" : "NICHT angemeldet (Verteiler nicht verfuegbar)") << std::endl;
		const bool tk = Cw::Befehle::MeldeTaste(&OnKey);
		std::cout << "[Serie] Tastenhoerer Strg+Umschalt+H (WM_KEYDOWN) " << (tk ? "angemeldet" : "NICHT angemeldet") << std::endl;
		ok = ok && tk;
		return ok;
	}
}
