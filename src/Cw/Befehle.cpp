#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Befehle.cpp -- siehe Befehle.h.
//
// ===== Der Hook =====
// Funktions-Hook auf cube::GameController::handleKeyDown 0x47E1B0 (thiscall, ecx = GameController, [esp+4] = Taste, ret 4;
// Aufruf aus window_proc 0x4C83F0 bei WM_KEYDOWN ueber die Vtable 0x6FFDD0 Platz 2). Der Hook sieht die Taste VOR allen
// Pruefungen des Spiels. Bei Enter mit offener Chatzeile (ChatWidget GC+0x800A14, aktiv +0x180, Text std::wstring +0x168,
// Laenge +0x178 -- 0x47E28F..0x47E2C6) fragt er die Behandler; bei Tab mit offener Chatzeile vervollstaendigt er.
//
// 2026-11-03: Ursache der CommandsMod-Abstuerze (/settime, /coords -- ohne AdventureMod laufen sie).
// CallbackManager springt bei 0x47E61A (mitten in handleKeyDown) in seinen Code, ruft dort HandleChatEvent mit 2
// Argumenten (cdecl) und raeumt sie NICHT ab; dann springt es zurueck (0x47E6BF bei erkanntem Befehl). handleKeyDown
// endet mit "pop ecx; pop edi; pop esi; pop ebx; mov esp, ebp" (0x47E916..0x47E924): ESP steht 8 Byte zu tief ->
// EDI/ESI/EBX kommen falsch zurueck (in den Abstuerzen ESI = 0xD, EDI = 1 = die beiden Argumente, EBX = Muell).
// Ohne unseren Hook stand handleKeyDown direkt unter dem Aufrufer, dem die falschen Register zufaellig nicht schadeten;
// mit unserem Hook dazwischen springt der Aufrufer ueber das kaputte EBX ins Leere ("Ausfuehren an 0x3xxxxxxx").
// Abhilfe: der Hook-Einsprung sichert EBX/ESI/EDI selbst und stellt sie nach handleKeyDown wieder her -- danach
// sind die Register sogar richtiger als im Original.
// (Seit der Verlegung hierher gibt es den CallbackManager nicht mehr; der Einsprung bleibt, weil handleKeyDown dem
// Aufrufer EBX/ESI/EDI wie oben nie sicher zurueckgibt, wenn ein anderer Mod an 0x47E61A haengt.)
//
// ===== Tab: Ergebnisse der Disassembly (Cube.exe 0x51EA955E) =====
// (a) Taste 9 in handleKeyDown 0x47E1B0:
//     * Chatzeile OFFEN (ChatWidget+0x180 != 0, 0x47E28F): jede Taste ausser Enter (0x0D) geht an die Tastenbehandlung des
//       ChatWidgets 0x43A0D0 (0x47E6FA..0x47E703). Diese kennt nur Enter, Links 0x25, Rechts 0x27, Entf 0x2E, Rueck 0x08,
//       Pos1 0x24 und Ende 0x23; Taste 9 trifft keinen Zweig und endet wirkungslos (0x43A25D). Tab tut bei offener Zeile
//       im Spiel also NICHTS (kein Fokuswechsel).
//     * Chatzeile ZU: Controller::onKeyDown 0x43B5C0, dann Sprungtabelle (Byte-Index 0x47E95C, Tabelle 0x47E92C): Taste 9
//       -> 0x47E7AE: schaltet das Byte GC+0x800A40 um (ein Anzeigeschalter). Dieser Zweig bleibt unberuehrt, weil der Hook
//       Tab nur bei offener Chatzeile verschluckt.
// (b) Zeichen-Eingabe: WM_CHAR (0x102) in window_proc 0x4C83F0 -> GC-Vtable Platz 5 = 0x482A00: nur wenn kein Dialog offen ist
//     und die Chatzeile aktiv ist, geht das Zeichen (als vorzeichenerweitertes Byte) an ChatWidget::onChar 0x43A010. Dort
//     steht "cmp word [ebp+8], 0x20; jb ende" (0x43A040): Zeichen unter 0x20 werden NICHT eingefuegt. Das '\t' (9), das
//     Windows nach Tab als WM_CHAR schickt, landet also nie in der Zeile -- ein zweiter Hook ist nicht noetig.
// (c) Schreibmarke: ChatWidget+0x188 = Index der Schreibmarke (int, 0..Laenge; 0x43A4A0 begrenzt ihn auf 0..+0x178),
//     ChatWidget+0x18C = Laenge der Markierung (int, mit Umschalt; 0 = keine). Pos1 (0x24) setzt +0x188 = 0, Ende (0x23)
//     setzt +0x188 = +0x178 (Laenge), jeweils ohne Umschalt +0x18C = 0. Einfuegen eines Zeichens (0x43A010) loescht eine
//     Markierung (0x4396D0), fuegt bei +0x188 ein und zaehlt +0x188 hoch. +0x134 ist ein Merker, den jede Taste auf 1 setzt
//     (Anzeige neu). Chatzeile setzen = Text ersetzen, +0x188 = Laenge, +0x18C = 0, +0x134 = 1.
#include "Befehle.h"
#include "Hook.h"
#include "Adresse.h"
#include "Kern.h"
#include "Seh.h"
#include "Spiel.h"
#include "Hilfen.h"
#include <windows.h>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <iostream>

namespace Cw {
	namespace Befehle {
		namespace {
			const uint32_t kGcChat = 0x800A14;       // GameController -> ChatWidget*
			const int kMax = 128;                    // Zahl der Befehle

			struct Eintrag { wchar_t name[40]; wchar_t syntax[160]; Behandler fn; const volatile bool* aktiv; };
			Eintrag g_e[kMax];
			int g_n = 0;
			Sperre g_sperre;
			bool g_hakt = false;

			typedef void (__fastcall* KeyDown_t)(void* gc, void* edx, unsigned char key);
			KeyDown_t o_KeyDown = nullptr;

			uint8_t* ChatWidget(const void* gc) { return gc ? LiesZeiger(gc, kGcChat) : nullptr; }

			// ---------- Tab-Zustand (nur Spielthread) ----------
			struct TabZustand {
				bool liste = false;                  // beim letzten Tab wurde die Trefferliste fuer listeZeile gezeigt
				wchar_t listeZeile[kZeileMax] = { 0 };
				bool zyklus = false;                 // Treffer werden durchgegangen
				bool zyklusOhneGross = false;
				int idx = 0;
				wchar_t basis[kZeileMax] = { 0 };    // Zeile, von der der Zyklus ausging
				wchar_t zeile[kZeileMax] = { 0 };    // Zeile, die der letzte Zyklusschritt gesetzt hat
			};
			TabZustand g_tab;

			bool Gleich(const wchar_t* a, const wchar_t* b, bool ohneGross) { return ohneGross ? _wcsicmp(a, b) == 0 : wcscmp(a, b) == 0; }
			bool Beginnt(const wchar_t* name, const wchar_t* p, bool ohneGross) {
				const size_t n = wcslen(p);
				return ohneGross ? _wcsnicmp(name, p, n) == 0 : wcsncmp(name, p, n) == 0;
			}
			// Indizes der verschiedenen Namen mit Praefix p, in Anmeldereihenfolge.
			int Treffer(const wchar_t* p, bool ohneGross, int* idx, int max) {
				int n = 0;
				Sperre::Halter h(g_sperre);
				for (int i = 0; i < g_n && n < max; i++) {
					if (!g_e[i].name[0] || (g_e[i].aktiv && !*g_e[i].aktiv) || !Beginnt(g_e[i].name, p, ohneGross)) continue;
					bool doppelt = false;
					for (int k = 0; k < n; k++) if (Gleich(g_e[idx[k]].name, g_e[i].name, ohneGross)) { doppelt = true; break; }
					if (!doppelt) idx[n++] = i;
				}
				return n;
			}
			void NameKopie(int i, wchar_t* out, int cap) {
				Sperre::Halter h(g_sperre);
				wcsncpy(out, g_e[i].name, cap - 1); out[cap - 1] = 0;
			}
			void Grau(cube::GameController* gc, const wchar_t* text) {
				wchar_t buf[kZeileMax + 8];
				const size_t n = wcslen(text) < (size_t)kZeileMax ? wcslen(text) : (size_t)kZeileMax - 1;
				wmemcpy(buf, text, n); buf[n] = L'\n'; buf[n + 1] = 0;
				ChatRoh(gc, buf, 0.7f, 0.7f, 0.7f);
			}
			void TabVergessen() { g_tab.liste = false; g_tab.zyklus = false; }

			bool TabTaste(cube::GameController* gc) {
				if (!ChatOffen(gc)) return false;                    // Chat zu: Tab gehoert dem Spiel
				wchar_t z[kZeileMax];
				if (!ChatZeileLesen(gc, z, kZeileMax)) return false;
				if (z[0] != L'/') { TabVergessen(); return true; }
				int idx[kMax];

				// Zeile mit Leerzeichen: Syntax des Befehls als graue Hinweiszeile
				if (const wchar_t* sp = wcschr(z, L' ')) {
					TabVergessen();
					wchar_t name[40]; size_t n = (size_t)(sp - z); if (n >= 40) return true;
					wmemcpy(name, z, n); name[n] = 0;
					for (int ohne = 0; ohne < 2; ohne++) {
						wchar_t syn[160]; syn[0] = 0; bool da = false;
						{
							Sperre::Halter h(g_sperre);
							for (int i = 0; i < g_n; i++) if (g_e[i].name[0] && !(g_e[i].aktiv && !*g_e[i].aktiv) && Gleich(g_e[i].name, name, ohne != 0)) {
								wcsncpy(syn, g_e[i].syntax, 159); syn[159] = 0; da = true; break;
							}
						}
						if (da) { if (syn[0]) Grau(gc, syn); break; }
					}
					return true;
				}

				// Zyklus laeuft: die Zeile ist noch die, die der letzte Schritt gesetzt hat -> naechster Treffer
				if (g_tab.zyklus && wcscmp(z, g_tab.zeile) == 0) {
					const int n = Treffer(g_tab.basis, g_tab.zyklusOhneGross, idx, kMax);
					if (n > 0) {
						g_tab.idx = (g_tab.idx + 1) % n;
						wchar_t name[40]; NameKopie(idx[g_tab.idx], name, 40);
						if (ChatZeileSetzen(gc, name)) wcscpy(g_tab.zeile, name);
						return true;
					}
				}
				g_tab.zyklus = false;

				bool ohne = false;
				int n = Treffer(z, false, idx, kMax);
				if (n == 0) { ohne = true; n = Treffer(z, true, idx, kMax); }
				if (n == 0) { g_tab.liste = false; return true; }

				if (n == 1) {                                         // genau ein Treffer: Name + Leerzeichen
					wchar_t name[48]; NameKopie(idx[0], name, 40);
					wcscat(name, L" ");
					ChatZeileSetzen(gc, name);
					TabVergessen();
					return true;
				}

				// mehrere: auf das laengste gemeinsame Praefix ergaenzen
				wchar_t gem[40]; NameKopie(idx[0], gem, 40);
				for (int k = 1; k < n; k++) {
					wchar_t nk[40]; NameKopie(idx[k], nk, 40);
					size_t m = 0;
					while (gem[m] && nk[m] && (ohne ? towlower(gem[m]) == towlower(nk[m]) : gem[m] == nk[m])) m++;
					gem[m] = 0;
				}
				if (wcslen(gem) > wcslen(z)) { ChatZeileSetzen(gc, gem); TabVergessen(); return true; }

				// nichts wird laenger: 1. Tab = Liste, 2. Tab hintereinander = Treffer der Reihe nach
				if (g_tab.liste && wcscmp(g_tab.listeZeile, z) == 0) {
					// Ist der erste Treffer schon die Zeile selbst (z. B. "/tp" bei "/tp" und "/tpch"), faengt der Zyklus beim zweiten an,
					// damit der Tastendruck sichtbar etwas aendert.
					wchar_t name[40]; NameKopie(idx[0], name, 40);
					int start = 0;
					if (wcscmp(name, z) == 0) { start = 1; NameKopie(idx[1], name, 40); }
					if (ChatZeileSetzen(gc, name)) {
						g_tab.zyklus = true; g_tab.zyklusOhneGross = ohne; g_tab.idx = start;
						wcscpy(g_tab.basis, z); wcscpy(g_tab.zeile, name);
						g_tab.liste = false;
					}
					return true;
				}
				wchar_t liste[kZeileMax]; liste[0] = 0; size_t used = 0;
				for (int k = 0; k < n; k++) {
					wchar_t nk[40]; NameKopie(idx[k], nk, 40);
					const size_t l = wcslen(nk);
					if (used + l + 3 >= (size_t)kZeileMax) break;
					if (k) { liste[used++] = L' '; liste[used++] = L' '; }
					wmemcpy(liste + used, nk, l); used += l; liste[used] = 0;
				}
				Grau(gc, liste);
				g_tab.liste = true; wcscpy(g_tab.listeZeile, z);
				return true;
			}

			// Enter: Behandler in Anmeldereihenfolge fragen. true = Zeile verschluckt.
			bool EnterTaste(cube::GameController* gc) {
				wchar_t zeile[kZeileMax];
				if (!ChatZeileLesen(gc, zeile, kZeileMax) || !zeile[0]) return false;
				Behandler fns[kMax]; int nf = 0;
				{
					Sperre::Halter h(g_sperre);
					for (int i = 0; i < g_n; i++) {
						if (!g_e[i].fn || (g_e[i].aktiv && !*g_e[i].aktiv)) continue;   // abgeschaltet: Zeile geht normal durch
						bool schon = false;
						for (int k = 0; k < nf; k++) if (fns[k] == g_e[i].fn) { schon = true; break; }
						if (!schon) fns[nf++] = g_e[i].fn;
					}
				}
				bool schluck = false;
				for (int i = 0; i < nf && !schluck; i++) {
					volatile bool r = false;
					CW_TRY { r = fns[i](gc, zeile); } CW_EXCEPT { r = false; }
					schluck = r;
				}
				if (schluck) ChatZeileSchliessen(gc);
				return schluck;
			}

			TastenHoerer g_hoerer[8];
			int g_nHoerer = 0;

			void __fastcall Hook_KeyDownBody(void* gc, void* edx, unsigned char key) {
				for (int i = 0; i < g_nHoerer; i++) {
					TastenHoerer h = g_hoerer[i];
					if (!h) continue;
					CW_TRY { h((cube::GameController*)gc, key); } CW_EXCEPT {}
				}
				if (key == VK_RETURN || key == VK_TAB) {
					volatile bool verschluckt = false;
					CW_TRY {
						verschluckt = key == VK_RETURN ? EnterTaste((cube::GameController*)gc) : TabTaste((cube::GameController*)gc);
					} CW_EXCEPT { verschluckt = false; }
					if (verschluckt) return;
				}
				o_KeyDown(gc, edx, key);
			}
		}
	}
}

extern "C" { void* g_befehleKdBody = nullptr; void Cw_Befehle_KeyDown(); }
// Einsprung fuer handleKeyDown: sichert EBX/ESI/EDI (siehe Kommentar oben), reicht ecx (GameController), edx und die Taste
// an Hook_KeyDownBody (__fastcall, 1 Stapelargument) weiter und kehrt mit "ret 4" zurueck wie handleKeyDown.
asm(R"(
	.text
	.globl _Cw_Befehle_KeyDown
_Cw_Befehle_KeyDown:
	.intel_syntax noprefix
	push ebx
	push esi
	push edi
	mov eax, dword ptr [esp + 16]
	push eax
	call dword ptr [_g_befehleKdBody]
	pop edi
	pop esi
	pop ebx
	ret 4
	.att_syntax prefix
)");

namespace Cw {
	namespace Befehle {
		bool Installiere() {
			if (g_hakt) return true;
			if (!IstClient()) return false;
			uint8_t* p = (uint8_t*)(uintptr_t)Adr(0x47E1B0);
			static const uint8_t pro[6] = { 0x55, 0x8B, 0xEC, 0x6A, 0xFF, 0x68 };
			if (!p || !Hook::VerifyPtr(p, pro, 6)) {
				std::cout << "[Befehle] Chatbefehle: FEHLT (Bytes an 0x47E1B0 passen nicht)" << std::endl;
				return false;
			}
			g_befehleKdBody = (void*)&Hook_KeyDownBody;
			if (!Hook::FunktionPtr("Befehle", "GameController::handleKeyDown 0x47E1B0 (Chatbefehle, Tab)", p, (void*)&Cw_Befehle_KeyDown, (void**)&o_KeyDown))
				return false;
			g_hakt = true;
			std::cout << "[Befehle] Chatbefehle und Tab-Vervollstaendigung aktiv (Hook handleKeyDown 0x47E1B0)" << std::endl;
			return true;
		}

		bool Melde(const wchar_t* name, const wchar_t* syntax, Behandler fn, const volatile bool* aktiv) {
			if (name && name[0]) {
				Sperre::Halter h(g_sperre);
				if (g_n < kMax) {
					Eintrag& e = g_e[g_n++];
					wcsncpy(e.name, name, 39); e.name[39] = 0;
					wcsncpy(e.syntax, syntax ? syntax : L"", 159); e.syntax[159] = 0;
					e.fn = fn;
					e.aktiv = aktiv;
				}
			}
			return Installiere();
		}
		int Anzahl() { Sperre::Halter h(g_sperre); return g_n; }
		bool MeldeTaste(TastenHoerer fn) {
			if (fn) {
				Sperre::Halter h(g_sperre);
				bool da = false;
				for (int i = 0; i < g_nHoerer; i++) if (g_hoerer[i] == fn) da = true;
				if (!da && g_nHoerer < 8) g_hoerer[g_nHoerer++] = fn;
			}
			return Installiere();
		}

		bool ChatOffen(const cube::GameController* gc) {
			const uint8_t* chat = ChatWidget(gc);
			return chat && LiesOder<uint8_t>(chat + 0x180, 0) != 0;
		}
		bool ChatZeileLesen(const cube::GameController* gc, wchar_t* out, int cap) {
			if (!out || cap < 1) return false;
			out[0] = 0;
			const uint8_t* chat = ChatWidget(gc);
			if (!chat || LiesOder<uint8_t>(chat + 0x180, 0) == 0) return false;
			const uint8_t* ws = chat + 0x168;
			const uint32_t len = LiesOder<uint32_t>(ws + 0x10, 0), kap = LiesOder<uint32_t>(ws + 0x14, 0);
			const wchar_t* p = kap >= 8 ? (const wchar_t*)LiesOder<uintptr_t>(ws, 0) : (const wchar_t*)ws;
			if (!p) return true;
			uint32_t n = len < (uint32_t)(cap - 1) ? len : (uint32_t)(cap - 1);
			if (n > 0x10000) n = 0;
			if (n && !LiesRoh(p, out, n * sizeof(wchar_t))) n = 0;
			out[n] = 0;
			return true;
		}
		bool ChatZeileSetzen(cube::GameController* gc, const wchar_t* text) {
			if (!text) return false;
			CW_TRY {
				uint8_t* chat = ChatWidget(gc); if (!chat) return false;
				Spiel::WStrSetzen(chat + 0x168, text);
				*(int32_t*)(chat + 0x188) = (int32_t)wcslen(text);     // Schreibmarke ans Ende (wie Taste Ende)
				*(int32_t*)(chat + 0x18C) = 0;                          // keine Markierung
				chat[0x134] = 1;
				return true;
			} CW_EXCEPT { return false; }
		}
		void ChatZeileSchliessen(cube::GameController* gc) {
			CW_TRY {
				uint8_t* chat = ChatWidget(gc); if (!chat) return;
				Spiel::WStrSetzen(chat + 0x168, L"");
				chat[0x134] = 1; chat[0x180] = 0;                       // wie 0x47E2A6 / Schliessen der Zeile
			} CW_EXCEPT {}
		}
		void ChatRoh(cube::GameController* gc, const wchar_t* text, float r, float g, float b) {
			typedef void (__fastcall* ChatPrint_t)(void* chat, void* edx, void* wstr, void* color);
			CW_TRY {
				uint8_t* chat = ChatWidget(gc);
				if (!chat || !text) return;
				const uint32_t print = Adr(0x43AB30);
				if (!Adr(0x40EB60) || !print || !Adr(0x593E50)) return;
				alignas(4) uint8_t w[0x18]; memset(w, 0, sizeof(w));
				Spiel::WStrBauen(w, text);
				float col[4] = { r, g, b, 1.0f };
				((ChatPrint_t)print)((void*)chat, nullptr, w, col);
				Spiel::WStrFreigeben(w);
			} CW_EXCEPT {}
		}
	}
}
