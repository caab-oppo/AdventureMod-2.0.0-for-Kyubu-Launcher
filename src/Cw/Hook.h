#pragma once
// ============================================================================
// Cw/Hook.h -- die EINE Stelle, ueber die der AdventureMod fremden Code veraendert.
//
// Regel: Kein Baustein ruft VirtualProtect oder schreibt selbst in Cube.exe /
// Server.exe. Jede Aenderung laeuft hierueber und damit ueber kyubu:
//   Funktion   -> kyubu hook_function (Kette: mehrere Mods duerfen dieselbe Funktion haken)
//   Mitte      -> kyubu hook_mid (Register lesen/aendern an einem Befehl)
//   Write/Bytes/Call/Jmp -> kyubu patch_bytes (Konfliktpruefung gegen andere Mods)
// Speicher ausserhalb des Hauptprogramms (Funktionstabellen von Direct3D/DirectInput,
// eigene Hoehlen) wird direkt geschrieben.
// Jede Stelle steht mit Baustein, Zweck, Adresse, Laenge und Originalbytes in
// einer Liste (LAB, Protokoll).
//
// Adressen: Die Fassungen ohne "Ptr" nehmen Cube.exe-Adressen und rechnen ueber
// Cw::Adr um (Client und Server). Die "Ptr"-Fassungen nehmen Laufzeitadressen.
// ============================================================================
#include <cstdint>
#include <cstddef>
#include <string>
#include "kyubu_api.h"

namespace Cw {
namespace Hook {
	enum Art : uint8_t { K_HOOK = 1, K_BYTES = 2, K_CALL = 3, K_JMP = 4, K_VTABLE = 5, K_EXTERN = 6, K_MID = 7 };
	enum Zustand : uint8_t {
		S_DECLARED = 0,   // angemeldet
		S_ACTIVE = 1,     // geschrieben bzw. eingehaengt
		S_MISMATCH = 2,   // Bytes waren nicht die erwarteten -> NICHT veraendert
		S_MISSING = 3,    // Adresse gibt es im laufenden Programm nicht (Server)
		S_FAILED = 4,     // Schreiben/Hook fehlgeschlagen
		S_RESTORED = 5,   // Originalbytes wieder hergestellt
		S_CONFLICT = 6    // kyubu: ein anderer Mod belegt die Stelle
	};
	enum Merker : uint8_t { F_FOREIGN = 1, F_OVERLAP = 2, F_TAMPERED = 4, F_INTERNAL = 8 };
	struct Entry {
		char     owner[24];
		char     name[72];
		uint32_t cubeVa, hostVa, runtime;
		uint16_t len;
		uint8_t  kind, state, flags, origLen;
		uint8_t  orig[32];
		uint8_t  cur[32];
		char     other[48];
		KyubuId  id;
	};

	// ---- Funktionen umleiten (kyubu hook_function) ----
	// detour muss genau die Aufrufkonvention und Signatur des Ziels haben; *orig ist danach der Weg zum Original.
	bool Funktion(const char* owner, const char* name, uint32_t cubeVa, void* detour, void** orig);
	bool FunktionPtr(const char* owner, const char* name, void* target, void* detour, void** orig);
	bool FunktionSymbol(const char* owner, const char* name, const char* symbol, void* detour, void** orig);
	bool Remove(void* target);
	bool RemoveVa(uint32_t cubeVa);

	// ---- Mitten in einer Funktion (kyubu hook_mid) ----
	typedef void (*MitteFn)(KyubuCpuContext* ctx, void* user);
	bool Mitte(const char* owner, const char* name, uint32_t cubeVa, MitteFn fn, void* user = nullptr);
	bool MittePtr(const char* owner, const char* name, void* site, MitteFn fn, void* user = nullptr);

	// ---- Bytes ----
	bool Verify(uint32_t cubeVa, const void* expect, size_t n);
	bool VerifyPtr(const void* p, const void* expect, size_t n);
	bool Read(uint32_t cubeVa, void* out, size_t n);
	bool Original(const void* p, void* out, size_t n);   // Bytes aus der exe-Datei (vor allen Hooks)
	bool Write(const char* owner, const char* name, uint32_t cubeVa, const void* src, size_t n, uint8_t kind = K_BYTES);
	bool WritePtr(const char* owner, const char* name, void* p, const void* src, size_t n, uint8_t kind = K_BYTES);
	// Prueft expect (n Bytes) und ersetzt dann rn Bytes ab Versatz at durch repl.
	bool Bytes(const char* owner, const char* name, uint32_t cubeVa, const void* expect, size_t n, const void* repl, size_t rn = 0, size_t at = 0);
	bool BytesPtr(const char* owner, const char* name, void* p, const void* expect, size_t n, const void* repl, size_t rn = 0, size_t at = 0);

	// ---- Aufrufstellen ----
	// An siteVa steht "call rel32" auf expectVa (0 = Ziel nicht pruefen) -> Ziel wird target.
	bool Call(const char* owner, const char* name, uint32_t siteVa, uint32_t expectVa, void* target);
	bool CallPtr(const char* owner, const char* name, void* site, uint32_t expectRuntime, void* target);
	// n Bytes (>= 5) werden zu "jmp target" (asCall: "call target") + nop. expect = die n Originalbytes.
	bool Jmp(const char* owner, const char* name, uint32_t siteVa, const void* expect, size_t n, void* target, bool asCall = false);
	bool JmpPtr(const char* owner, const char* name, void* site, const void* expect, size_t n, void* target, bool asCall = false);

	// ---- Funktionstabellen (COM/vtable) ----
	bool VTable(const char* owner, const char* name, void** slot, void* detour, void** orig);

	// ---- Code-Hoehlen ----
	uint8_t* Cave(size_t n);                              // ausfuehrbarer Speicher (bleibt bis Prozessende)
	inline void Rel32(uint8_t* at, uint32_t target) { *(int32_t*)at = (int32_t)(target - ((uint32_t)(uintptr_t)at + 4)); }
	// Kleiner Schreiber fuer Hoehlen: c.B(0x60).Call(fn).B(0x61).Jmp(zurueck)
	struct Emit {
		uint8_t* p; int k;
		explicit Emit(uint8_t* cave) : p(cave), k(0) {}
		Emit& B(uint8_t b) { p[k++] = b; return *this; }
		Emit& Raw(const void* src, int n);
		Emit& U32(uint32_t v) { *(uint32_t*)(p + k) = v; k += 4; return *this; }
		Emit& Call(const void* fn) { p[k++] = 0xE8; Rel32(p + k, (uint32_t)(uintptr_t)fn); k += 4; return *this; }
		Emit& Jmp(uint32_t runtimeTarget) { p[k++] = 0xE9; Rel32(p + k, runtimeTarget); k += 4; return *this; }
	};

	// ---- Liste, Bericht ----
	int  Count();
	bool Get(int index, Entry* out);
	int  ConflictCount();
	std::string Report();
}
}
