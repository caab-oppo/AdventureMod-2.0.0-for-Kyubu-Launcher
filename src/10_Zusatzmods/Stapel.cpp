#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Stapel.cpp -- Nachbau von UnlimitedItemStacks.dll (Doku/ZUSATZ_KleineMods.md, Abschnitt 2).
//
// Original-DLL: UnlimitedItemStacks.dll (MinGW, Basis 0x6CD80000, nur DllMain).
// Stelle:       Cube.exe 0x43E4A0, die Funktion "kann der Spieler noch mehr davon tragen?"
//               (im Pflichtenheft player_can_hold_item, thiscall, ecx = Spieler, ein Stapelargument ItemData*, ret 4).
// Originalbytes: 55 8B EC 83 EC (push ebp / mov ebp,esp / sub esp,8).
// Wirkung:      Die ganze Funktion liefert immer wahr (Stub "mov eax,1 / ret 4"). Ohne den Patch lehnt sie ab, wenn vom
//               gleichen Gegenstand (Typ 1, 0x0B, 0x14) schon 50 Stueck (Typ 0x14: schon 1 Stueck) getragen werden.
//               Betroffene Aufrufer: craft_item 0x470A15, 0x47DAAA, Aufheben 0x497605, 0x49973E. Es gibt keine neue
//               Obergrenze, die Pruefung entfaellt vollstaendig.
// Technik:      Cw::Hook::Funktion (kyubu hook_function) mit einem Ersatz, der das Original nur bei abgeschalteter Option aufruft. Die Aufrufkonvention
//               (thiscall + 1 Stapelargument, ret 4) wird als __fastcall mit einem Stapelargument nachgebildet.
//               Die Funktionsanfangsbytes werden vorher geprueft.
// Abweichungen: keine im Verhalten. Das Original patchte ohne Bytepruefung; hier ist sie vorhanden.
#include "Zusatzmods.h"
#include "Cw.h"
#include <iostream>

namespace Zusatzmods {
	namespace {
		const uint32_t kStelle = 0x43E4A0;
		typedef uint32_t (__fastcall* Original_t)(void* self, void* edx, const void* item);
		void* o_Stapel = nullptr;                      // Weg zum Original (von kyubu); gerufen, wenn die Option abgeschaltet ist
		uint32_t __fastcall Ersatz(void* self, void* edx, const void* item) {   // ret 4
			if (!g_an[kStapel] && o_Stapel) return ((Original_t)o_Stapel)(self, edx, item);
			return 1;
		}
	}

	bool InstallStapel() {
		static const uint8_t orig[5] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC };
		if (!Cw::Hook::Verify(kStelle, orig, sizeof(orig))) {
			std::cout << "[Zusatz] UnlimitedItemStacks: Bytes an 0x43E4A0 passen nicht, nichts geaendert." << std::endl;
			return false;
		}
		return Cw::Hook::Funktion("Zusatzmods", "UnlimitedItemStacks: canHoldItem 0x43E4A0 immer wahr", kStelle, (void*)&Ersatz, &o_Stapel);
	}
}
