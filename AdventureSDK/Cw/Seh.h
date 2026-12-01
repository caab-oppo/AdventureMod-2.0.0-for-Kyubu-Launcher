#pragma once
// ============================================================================
// Cw/Seh.h -- Absturzschutz wie __try/__except, auch mit MinGW (GCC).
//
// GCC kennt __try/__except nicht. Dieser Schutz legt einen echten SEH-Rahmen
// (Windows "structured exception handling", Kette fs:[0]) in den Stackrahmen
// der Funktion, die ihn benutzt. Tritt im geschuetzten Block eine Ausnahme auf
// (Zugriffsverletzung usw.), werden die inneren Rahmen mit RtlUnwind
// abgebaut, und die Ausfuehrung setzt im Fehlerzweig fort.
// Das Verfahren entspricht kyubus guard.cpp (MIT-Lizenz), nur als Makro.
//
// Benutzung (ersetzt __try { A } __except (EXCEPTION_EXECUTE_HANDLER) { B }):
//     CW_TRY { A } CW_EXCEPT { B }
// "return", "break" und "continue" im Block A sind erlaubt (der Rahmen wird
// beim Verlassen des Blocks abgemeldet). Lokale Variablen, die in A geaendert
// und in B gelesen werden, sollen volatile sein (wie bei setjmp).
// Der Ausnahmecode steht im Fehlerzweig in CW_SEH_CODE.
// ============================================================================
#include <cstdint>

namespace Cw {
	struct Seh {
		Seh* next = nullptr;        // +0  EXCEPTION_REGISTRATION_RECORD.Next
		void* handler = nullptr;    // +4  EXCEPTION_REGISTRATION_RECORD.Handler
		uint32_t ebx = 0, esi = 0, edi = 0, ebp = 0, esp = 0, eip = 0;   // +8 .. +28
		uint32_t linked = 0;        // +32 1 = in fs:[0] eingetragen
		uint32_t code = 0;          // +36 Ausnahmecode nach einem Fehler
		uint32_t address = 0;       // +40 Fehleradresse
		Seh() = default;
		Seh(const Seh&) = delete;
		Seh& operator=(const Seh&) = delete;
		~Seh() { if (linked) Leave(); }
		void Leave();               // aus fs:[0] austragen (nur wenn dieser Rahmen oben liegt)
	};
	// Zahl der seit dem Start abgefangenen Ausnahmen (fuer das Protokoll).
	uint32_t SehCount();
}
// 0 beim Eintritt, 1 nach einer abgefangenen Ausnahme (wie setjmp).
extern "C" __attribute__((returns_twice)) int __cdecl Cw_SehEnter(::Cw::Seh* s);

#define CW_TRY if (::Cw::Seh _cw_seh; ::Cw_SehEnter(&_cw_seh) == 0)
#define CW_EXCEPT else
#define CW_SEH_CODE (_cw_seh.code)
