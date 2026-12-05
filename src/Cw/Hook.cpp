#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Hook.cpp -- siehe Hook.h.
#include "Hook.h"
#include "Kern.h"
#include "Adresse.h"
#include "Seh.h"
#include <windows.h>
#include <iostream>
#include <vector>
#include <string>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace Cw {
namespace Hook {
	namespace {
		std::recursive_mutex g_lock;
		std::vector<Entry> g_entries;
		struct Guard { Guard() { g_lock.lock(); } ~Guard() { g_lock.unlock(); } };

		bool ReadRaw(const void* p, void* out, size_t n) {
			if (!p) return false;
			volatile bool ok = false;
			CW_TRY { memcpy(out, p, n); ok = true; } CW_EXCEPT { ok = false; }
			return ok;
		}
		bool EqualRaw(const void* p, const void* want, size_t n) {
			if (!p) return false;
			volatile bool ok = false;
			CW_TRY { ok = memcmp(p, want, n) == 0; } CW_EXCEPT { ok = false; }
			return ok;
		}
		bool CopyRaw(void* p, const void* src, size_t n) {
			volatile bool ok = false;
			CW_TRY { memcpy(p, src, n); ok = true; } CW_EXCEPT { ok = false; }
			return ok;
		}
		void Text(char* dst, size_t cap, const char* s) { snprintf(dst, cap, "%s", s ? s : ""); }
		const char* KindName(uint8_t k) {
			switch (k) { case K_HOOK: return "hook"; case K_BYTES: return "bytes"; case K_CALL: return "call"; case K_JMP: return "jmp";
			             case K_VTABLE: return "vtable"; case K_EXTERN: return "extern"; case K_MID: return "mitte"; }
			return "?";
		}
		const char* StateName(uint8_t s) {
			switch (s) { case S_DECLARED: return "angemeldet"; case S_ACTIVE: return "aktiv"; case S_MISMATCH: return "abweichend";
			             case S_MISSING: return "fehlt"; case S_FAILED: return "fehlgeschlagen"; case S_RESTORED: return "original";
			             case S_CONFLICT: return "Konflikt"; }
			return "?";
		}
		std::string Hex(const uint8_t* b, int n) {
			static const char* d = "0123456789ABCDEF"; std::string s;
			for (int i = 0; i < n; i++) { s += d[b[i] >> 4]; s += d[b[i] & 15]; }
			return s;
		}
		std::string Where(const Entry& e) {
			char b[96];
			if (e.cubeVa) snprintf(b, sizeof(b), "0x%06X", e.cubeVa);
			else if (e.hostVa) snprintf(b, sizeof(b), "%s 0x%06X", SeitenName(), e.hostVa);
			else snprintf(b, sizeof(b), "extern 0x%08X", e.runtime);
			return b;
		}
		bool Overlaps(uint32_t a, uint32_t an, uint32_t b, uint32_t bn) { return a < b + bn && b < a + an; }
		const char* Fehler(KyubuResult r) {
			switch (r) {
			case KY_OK: return "ok"; case KY_E_INVALID_ARG: return "ungueltiges Argument"; case KY_E_PHASE: return "falsche Phase";
			case KY_E_SIDE: return "falsche Seite"; case KY_E_NOT_FOUND: return "nicht gefunden"; case KY_E_UNAVAILABLE: return "nicht verfuegbar";
			case KY_E_CONFLICT: return "Konflikt mit anderem Mod"; case KY_E_UNSAFE: return "unsicher (kyubu verweigert die Stelle)";
			default: break;
			}
			static char b[24]; snprintf(b, sizeof(b), "Fehler %d", (int)r); return b;
		}
		// Eintrag suchen/anlegen. Gleicher Baustein und Bereich innerhalb eines vorhandenen Eintrags -> dieser.
		int Register(const char* owner, const char* name, uint8_t kind, void* p, size_t n) {
			if (!p || !n) return -1;
			const uint32_t rt = (uint32_t)(uintptr_t)p;
			const uint16_t len = (uint16_t)(n > 0xFFFF ? 0xFFFF : n);
			Guard g;
			int other = -1;
			for (size_t i = 0; i < g_entries.size(); i++) {
				Entry& x = g_entries[i];
				if (!x.runtime || !Overlaps(x.runtime, x.len, rt, len)) continue;
				const bool same = strncmp(x.owner, owner ? owner : "", sizeof(x.owner)) == 0;
				if (same && rt >= x.runtime && rt + len <= x.runtime + x.len && x.kind == kind) return (int)i;
				if (!same) other = (int)i;
			}
			Entry e; memset(&e, 0, sizeof(e));
			Text(e.owner, sizeof(e.owner), owner); Text(e.name, sizeof(e.name), name);
			e.runtime = rt; e.len = len; e.kind = kind; e.state = S_DECLARED;
			e.hostVa = HostAdr(rt); e.cubeVa = CubeAdr(rt);
			if (!e.hostVa && kind == K_HOOK) e.kind = K_EXTERN;
			e.origLen = (uint8_t)(len > 32 ? 32 : len);
			if (!ReadRaw(p, e.orig, e.origLen)) e.origLen = 0;
			memcpy(e.cur, e.orig, sizeof(e.cur));
			if (other >= 0) {
				e.flags |= F_INTERNAL; g_entries[other].flags |= F_INTERNAL;
				std::cout << "[Hook] Hinweis: " << e.owner << " (" << e.name << ") und " << g_entries[other].owner << " ("
				          << g_entries[other].name << ") veraendern denselben Bereich bei " << Where(e) << "." << std::endl;
			}
			g_entries.push_back(e);
			return (int)g_entries.size() - 1;
		}
		void SetState(int idx, uint8_t state, uint8_t addFlags = 0) {
			if (idx < 0) return;
			Guard g;
			if (idx < (int)g_entries.size()) { g_entries[idx].state = state; g_entries[idx].flags |= addFlags; }
		}
		Entry Kopie(int idx) { Guard g; Entry e; memset(&e, 0, sizeof(e)); if (idx >= 0 && idx < (int)g_entries.size()) e = g_entries[idx]; return e; }
		void Mismatch(const char* owner, const char* name, uint8_t kind, void* p, size_t n) {
			const int idx = Register(owner, name, kind, p, n);
			uint8_t b[8] = {}; const int m = (int)(n > 8 ? 8 : n);
			const bool readable = ReadRaw(p, b, m);
			const bool jump = readable && (b[0] == 0xE9 || b[0] == 0xE8 || b[0] == 0xEB || (b[0] == 0xFF && b[1] == 0x25));
			SetState(idx, S_MISMATCH, jump ? F_FOREIGN : 0);
			const Entry e = Kopie(idx);
			std::cout << "[Hook] " << e.owner << " (" << e.name << ") bei " << Where(e) << ": dort steht "
			          << (readable ? Hex(b, m) : std::string("(nicht lesbar)"))
			          << (jump ? " -- ein Sprung/Aufruf, vermutlich von einem anderen Mod. " : " -- andere Programmfassung oder anderer Mod. ")
			          << "Stelle bleibt unveraendert." << std::endl;
		}

		// Bytes der exe-Datei (vor jedem Hook): fuer Pruefungen an Stellen, die kyubu oder ein anderer Mod schon umgeleitet hat
		std::vector<uint8_t> g_datei; bool g_dateiGelesen = false;
		struct Abschnitt { uint32_t rva, groesse, roh, rohGroesse; };
		std::vector<Abschnitt> g_abschnitte;
		void LiesDatei() {
			if (g_dateiGelesen) return;
			g_dateiGelesen = true;
			char pfad[MAX_PATH] = ""; GetModuleFileNameA(NULL, pfad, MAX_PATH);
			HANDLE f = CreateFileA(pfad, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
			if (f == INVALID_HANDLE_VALUE) return;
			const DWORD n = GetFileSize(f, NULL);
			if (n && n < 64u * 1024 * 1024) { g_datei.resize(n); DWORD rd = 0; if (!ReadFile(f, g_datei.data(), n, &rd, NULL) || rd != n) g_datei.clear(); }
			CloseHandle(f);
			if (g_datei.size() < 0x400) { g_datei.clear(); return; }
			const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*)g_datei.data();
			if ((size_t)dos->e_lfanew + sizeof(IMAGE_NT_HEADERS) > g_datei.size()) { g_datei.clear(); return; }
			const IMAGE_NT_HEADERS* nt = (const IMAGE_NT_HEADERS*)(g_datei.data() + dos->e_lfanew);
			const IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
			for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
				g_abschnitte.push_back({ s[i].VirtualAddress, s[i].Misc.VirtualSize, s[i].PointerToRawData, s[i].SizeOfRawData });
		}
		bool DateiBytes(const void* p, void* out, size_t n) {
			const uint32_t hv = HostAdr((uint32_t)(uintptr_t)p);
			if (!hv) return false;
			LiesDatei();
			const uint32_t rva = hv - 0x400000u;
			for (const Abschnitt& a : g_abschnitte)
				if (rva >= a.rva && rva + n <= a.rva + a.rohGroesse) {
					const size_t off = a.roh + (rva - a.rva);
					if (off + n > g_datei.size()) return false;
					memcpy(out, g_datei.data() + off, n); return true;
				}
			return false;
		}

		// Schreibvorgaenge ueber kyubu: je (Adresse, Laenge) eine kyubu-Kennung
		struct Schreib { uint32_t rt, n; KyubuId id; };
		std::vector<Schreib> g_writes;

		bool RohSchreiben(void* p, const void* src, size_t n) {
			DWORD old = 0;
			if (!VirtualProtect(p, n, PAGE_EXECUTE_READWRITE, &old)) return false;
			const bool ok = CopyRaw(p, src, n);
			DWORD d2; VirtualProtect(p, n, old, &d2);
			FlushInstructionCache(GetCurrentProcess(), p, n);
			return ok;
		}
	}

	// =====================================================================
	// Funktionen
	// =====================================================================
	bool FunktionPtr(const char* owner, const char* name, void* target, void* detour, void** orig) {
		if (!target || !detour || !Bereit()) return false;
		if (!orig) orig = new void*(nullptr);            // kyubu braucht einen Platz fuer den Weg zum Original
		const int idx = Register(owner, name, K_HOOK, target, 5);
		KyubuId id = 0;
		const KyubuResult r = Api()->hook_function(Mod().handle(), (uintptr_t)target, detour, 0, orig, &id);
		if (r != KY_OK) {
			SetState(idx, r == KY_E_CONFLICT ? S_CONFLICT : S_FAILED);
			std::cout << "[Hook] " << (owner ? owner : "?") << " (" << (name ? name : "") << "): Funktion nicht umgeleitet ("
			          << Fehler(r) << ")." << std::endl;
			return false;
		}
		{ Guard g; if (idx >= 0) { g_entries[idx].id = id; g_entries[idx].state = S_ACTIVE; ReadRaw(target, g_entries[idx].cur, 5); } }
		return true;
	}
	bool Funktion(const char* owner, const char* name, uint32_t cubeVa, void* detour, void** orig) {
		void* p = (void*)(uintptr_t)Adr(cubeVa);
		if (!p) {
			Guard g;
			Entry e; memset(&e, 0, sizeof(e));
			Text(e.owner, sizeof(e.owner), owner); Text(e.name, sizeof(e.name), name);
			e.cubeVa = cubeVa; e.len = 5; e.kind = K_HOOK; e.state = S_MISSING;
			g_entries.push_back(e);
			return false;
		}
		return FunktionPtr(owner, name, p, detour, orig);
	}
	bool FunktionSymbol(const char* owner, const char* name, const char* symbol, void* detour, void** orig) {
		const uint32_t a = Symbol(symbol);
		if (!a) { std::cout << "[Hook] " << owner << " (" << name << "): Symbol " << symbol << " unbekannt." << std::endl; return false; }
		return FunktionPtr(owner, name, (void*)(uintptr_t)a, detour, orig);
	}
	bool Remove(void* target) {
		if (!target || !Bereit()) return false;
		Guard g;
		for (Entry& e : g_entries) if (e.runtime == (uint32_t)(uintptr_t)target && e.id && (e.kind == K_HOOK || e.kind == K_EXTERN)) {
			const bool ok = Api()->unhook(Mod().handle(), e.id) == KY_OK;
			e.id = 0; e.state = S_RESTORED;
			return ok;
		}
		return false;
	}
	bool RemoveVa(uint32_t cubeVa) { return Remove((void*)(uintptr_t)Adr(cubeVa)); }

	// =====================================================================
	// Mitte
	// =====================================================================
	bool MittePtr(const char* owner, const char* name, void* site, MitteFn fn, void* user) {
		if (!site || !fn || !Bereit()) return false;
		const int idx = Register(owner, name, K_MID, site, 5);
		KyubuId id = 0;
		const KyubuResult r = Api()->hook_mid(Mod().handle(), (uintptr_t)site, (KyubuMidHookFn)fn, user, &id);
		if (r != KY_OK) {
			SetState(idx, r == KY_E_CONFLICT ? S_CONFLICT : S_FAILED);
			std::cout << "[Hook] " << owner << " (" << name << "): Mitten-Hook nicht gesetzt (" << Fehler(r) << ")." << std::endl;
			return false;
		}
		{ Guard g; if (idx >= 0) { g_entries[idx].id = id; g_entries[idx].state = S_ACTIVE; } }
		return true;
	}
	bool Mitte(const char* owner, const char* name, uint32_t cubeVa, MitteFn fn, void* user) {
		const uint32_t a = Adr(cubeVa);
		return a && MittePtr(owner, name, (void*)(uintptr_t)a, fn, user);
	}

	// =====================================================================
	// Bytes
	// =====================================================================
	// Stimmen die Bytes? Zuerst im Speicher; hat kyubu oder ein anderer Mod die Stelle schon umgeleitet, zaehlt die exe-Datei
	// (die Pruefung gilt der Programmfassung). Ein Hook haengt sich dann in kyubus Kette, ein Bytepatch meldet ggf. den Konflikt.
	bool VerifyPtr(const void* p, const void* expect, size_t n) {
		if (EqualRaw(p, expect, n)) return true;
		if (!p || n > 64) return false;
		uint8_t b[64];
		Guard g;
		return DateiBytes(p, b, n) && memcmp(b, expect, n) == 0;
	}
	bool Verify(uint32_t cubeVa, const void* expect, size_t n) { return VerifyPtr((const void*)(uintptr_t)Adr(cubeVa), expect, n); }
	bool Original(const void* p, void* out, size_t n) { Guard g; return DateiBytes(p, out, n); }
	bool Read(uint32_t cubeVa, void* out, size_t n) {
		const void* p = (const void*)(uintptr_t)Adr(cubeVa);
		return p && ReadRaw(p, out, n);
	}

	bool WritePtr(const char* owner, const char* name, void* p, const void* src, size_t n, uint8_t kind) {
		if (!p || !src || !n) return false;
		const int idx = Register(owner, name, kind, p, n);
		const uint32_t rt = (uint32_t)(uintptr_t)p;
		bool ok = false;
		Guard g;
		const bool imBild = HostAdr(rt) != 0 && Bereit();
		if (imBild) {
			// dieselbe Stelle schon einmal geschrieben: zuerst zuruecknehmen (kyubu stellt das Original her)
			for (size_t i = 0; i < g_writes.size(); i++) if (g_writes[i].rt == rt && g_writes[i].n == n) {
				Api()->unhook(Mod().handle(), g_writes[i].id);
				g_writes.erase(g_writes.begin() + (long)i);
				break;
			}
			if (EqualRaw(p, src, n)) ok = true;          // steht schon so da (z. B. Original wiederhergestellt)
			else {
				KyubuId id = 0;
				const KyubuResult r = Api()->patch_bytes(Mod().handle(), (uintptr_t)p, src, (uint32_t)n, &id);
				if (r == KY_OK) { g_writes.push_back({ rt, (uint32_t)n, id }); ok = true; }
				else if (r == KY_E_CONFLICT) {
					SetState(idx, S_CONFLICT);
					std::cout << "[Hook] " << owner << " (" << name << ") bei 0x" << std::hex << CubeAdr(rt) << std::dec
					          << ": kyubu meldet einen Konflikt mit einem anderen Mod. Stelle bleibt unveraendert." << std::endl;
					return false;
				}
				else ok = RohSchreiben(p, src, n);       // z. B. Datenbereich, den kyubu nicht annimmt
			}
		}
		else ok = RohSchreiben(p, src, n);               // ausserhalb des Hauptprogramms (Hoehlen, Funktionstabellen)
		if (idx >= 0 && idx < (int)g_entries.size()) {
			Entry& e = g_entries[idx];
			if (ok) {
				const uint32_t off = rt - e.runtime;
				for (size_t i = 0; i < n && off + i < e.origLen; i++) e.cur[off + i] = ((const uint8_t*)src)[i];
				e.state = (e.origLen && memcmp(e.cur, e.orig, e.origLen) == 0) ? S_RESTORED : S_ACTIVE;
			} else e.state = S_FAILED;
		}
		return ok;
	}
	bool Write(const char* owner, const char* name, uint32_t cubeVa, const void* src, size_t n, uint8_t kind) {
		return WritePtr(owner, name, (void*)(uintptr_t)Adr(cubeVa), src, n, kind);
	}
	bool BytesPtr(const char* owner, const char* name, void* p, const void* expect, size_t n, const void* repl, size_t rn, size_t at) {
		if (!p) return false;
		if (!rn) rn = n;
		if (at + rn > n) return false;
		if (!EqualRaw(p, expect, n)) { Mismatch(owner, name, K_BYTES, p, n); return false; }
		return WritePtr(owner, name, (uint8_t*)p + at, repl, rn, K_BYTES);
	}
	bool Bytes(const char* owner, const char* name, uint32_t cubeVa, const void* expect, size_t n, const void* repl, size_t rn, size_t at) {
		return BytesPtr(owner, name, (void*)(uintptr_t)Adr(cubeVa), expect, n, repl, rn, at);
	}

	// =====================================================================
	// Aufrufstellen
	// =====================================================================
	bool CallPtr(const char* owner, const char* name, void* site, uint32_t expectRuntime, void* target) {
		uint8_t* p = (uint8_t*)site;
		if (!p || !target) return false;
		uint8_t b[5];
		if (!ReadRaw(p, b, 5)) return false;
		int32_t rel; memcpy(&rel, b + 1, 4);
		const uint32_t dst = (uint32_t)(uintptr_t)p + 5 + (uint32_t)rel;
		if (b[0] != 0xE8 || (expectRuntime && dst != expectRuntime)) { Mismatch(owner, name, K_CALL, p, 5); return false; }
		uint8_t nb[5]; nb[0] = 0xE8;
		rel = (int32_t)((uint32_t)(uintptr_t)target - ((uint32_t)(uintptr_t)p + 5)); memcpy(nb + 1, &rel, 4);
		return WritePtr(owner, name, p, nb, 5, K_CALL);
	}
	bool Call(const char* owner, const char* name, uint32_t siteVa, uint32_t expectVa, void* target) {
		const uint32_t want = expectVa ? Adr(expectVa) : 0;
		if (expectVa && !want) return false;
		return CallPtr(owner, name, (void*)(uintptr_t)Adr(siteVa), want, target);
	}
	bool JmpPtr(const char* owner, const char* name, void* site, const void* expect, size_t n, void* target, bool asCall) {
		uint8_t* p = (uint8_t*)site;
		if (!p || !target || n < 5 || n > 32) return false;
		if (expect && !EqualRaw(p, expect, n)) { Mismatch(owner, name, K_JMP, p, n); return false; }
		uint8_t nb[32]; memset(nb, 0x90, sizeof(nb));
		nb[0] = asCall ? 0xE8 : 0xE9;
		const int32_t rel = (int32_t)((uint32_t)(uintptr_t)target - ((uint32_t)(uintptr_t)p + 5)); memcpy(nb + 1, &rel, 4);
		return WritePtr(owner, name, p, nb, n, K_JMP);
	}
	bool Jmp(const char* owner, const char* name, uint32_t siteVa, const void* expect, size_t n, void* target, bool asCall) {
		return JmpPtr(owner, name, (void*)(uintptr_t)Adr(siteVa), expect, n, target, asCall);
	}

	// =====================================================================
	// Funktionstabellen
	// =====================================================================
	bool VTable(const char* owner, const char* name, void** slot, void* detour, void** orig) {
		if (!slot || !detour) return false;
		void* cur = nullptr;
		if (!ReadRaw(slot, &cur, sizeof(cur))) return false;
		if (cur == detour) return true;
		if (orig) *orig = cur;
		return WritePtr(owner, name, slot, &detour, sizeof(void*), K_VTABLE);
	}

	// =====================================================================
	// Hoehlen
	// =====================================================================
	uint8_t* Cave(size_t n) { return (uint8_t*)VirtualAlloc(nullptr, n, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); }
	Emit& Emit::Raw(const void* src, int n) { memcpy(p + k, src, (size_t)n); k += n; return *this; }

	// =====================================================================
	// Liste, Bericht
	// =====================================================================
	int Count() { Guard g; return (int)g_entries.size(); }
	bool Get(int index, Entry* out) {
		Guard g;
		if (!out || index < 0 || index >= (int)g_entries.size()) return false;
		*out = g_entries[index]; return true;
	}
	int ConflictCount() {
		Guard g; int n = 0;
		for (const Entry& e : g_entries) if (e.state == S_CONFLICT || e.state == S_MISMATCH || (e.flags & (F_FOREIGN | F_OVERLAP | F_TAMPERED))) n++;
		return n;
	}
	std::string Report() {
		Guard g;
		int act = 0, bad = 0;
		for (const Entry& e : g_entries) { if (e.state == S_ACTIVE) act++; else if (e.state != S_RESTORED && e.state != S_DECLARED) bad++; }
		char head[160];
		snprintf(head, sizeof(head), "%d Stellen (%s), %d aktiv, %d nicht gesetzt, %d Konflikte\r\n",
		         (int)g_entries.size(), SeitenName(), act, bad, ConflictCount());
		std::string s = head;
		for (const Entry& e : g_entries) {
			char line[256];
			snprintf(line, sizeof(line), "  %-14s %-7s %-12s %-11s %s%s\r\n", e.owner, KindName(e.kind), Where(e).c_str(), StateName(e.state),
			         e.name, (e.flags & F_INTERNAL) ? " [ueberschneidet eigene Stelle]" : "");
			s += line;
		}
		return s;
	}
}
}
