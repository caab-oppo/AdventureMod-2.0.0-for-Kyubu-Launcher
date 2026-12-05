#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// LevelAnzeige.cpp -- Nachbau von CreatureLevelDisplay.dll (Doku/ZUSATZ_KleineMods.md, Abschnitt 3).
//
// Original-DLL: CreatureLevelDisplay.dll (MSVC, Basis 0x10000000, nur DllMain).
// Stelle:       Cube.exe 0x49AE36 = cube::GameController::lookAtNameSite in GameController::update (Namensschild des
//               angesehenen Wesens).
// Originalbytes: C6 84 24 70 47 00 00 E5 = mov byte [esp+0x4770],0xE5 (ein Befehl, 8 Byte).
// Umgebung:     Hier liegen zwei Stapelwerte fuer den Aufruf 0x424BA0 (operator<<(wostream&, const wstring&)):
//               [esp+0] = Ausgabestrom, [esp+4] = std::wstring* mit der Artzeile ("Wolf", schon uebersetzt), und
//               [esp+0x38] = Zeiger auf einen Zeiger auf die Creature.
// Wirkung:      Das Stapelargument [esp+4] wird durch einen neuen std::wstring ersetzt:
//                   "LV " + Dezimalzahl(Creature+0x190, int32) + " " + Artzeile        z. B. "LV 12 Wolf"
//               Keine Bedingung (jedes Wesen), negative Stufe mit '-', Stufe 0 als "LV 0".
// Technik:      Cw::Hook::Mitte: Die Rueckruffunktion schreibt den neuen Zeiger nach [ctx->esp + 4], kyubu fuehrt danach den
//               verdraengten Befehl aus und springt zurueck (der Original-Stub sicherte alle Register, das macht kyubu).
// Abweichung:   KEIN SPEICHERLECK. Das Original legte je Aufruf ein neues wstring-Objekt (operator new 0x18) samt Puffer an
//               und gab es nie frei (das Spiel gibt den gelieferten Zeiger nicht frei). Hier liefert der Hook jedes Mal
//               dasselbe statische Zeichenketten-Objekt (Aufbau und Freigabe mit den Funktionen des Spiels:
//               Cw::Spiel::WStrBauen/WStrSetzen, 0x40EB60/0x593E50), dessen Inhalt beim naechsten Aufruf ersetzt wird.
//               Ausgabe identisch ("LV n Art"). Die Zeichenkette des Spiels (Artzeile) wird nicht veraendert.
//               Laenge: hoechstens 1023 Zeichen (die Artzeile ist kurz, das Original kannte keine Grenze).
#include "Zusatzmods.h"
#include "Cw.h"
#include <cwchar>
#include <iostream>

namespace Zusatzmods {
	namespace {
		const uint32_t kStelle = 0x49AE36;
		const int kMax = 1024;

		alignas(4) uint8_t g_text[0x18];                // MSVC-2012-wstring des Spiels (24 Byte), wiederverwendet
		bool g_textDa = false;

		// Artzeile lesen (wstring des Spiels: Puffer/Zeiger, Laenge +0x10, Kapazitaet +0x14), bis zum ersten 0-Zeichen.
		bool ArtLesen(const uint8_t* ws, wchar_t* out, int cap) {
			const uint32_t len = Cw::LiesOder<uint32_t>(ws + 0x10, 0xFFFFFFFFu), kap = Cw::LiesOder<uint32_t>(ws + 0x14, 0);
			if (len == 0xFFFFFFFFu || len >= (uint32_t)cap) return false;
			const wchar_t* p = kap >= 8 ? (const wchar_t*)Cw::LiesOder<uintptr_t>(ws, 0) : (const wchar_t*)ws;
			if (!p) return false;
			if (len && !Cw::LiesRoh(p, out, len * sizeof(wchar_t))) return false;
			out[len] = 0;
			return true;
		}

		void MitteName(KyubuCpuContext* c, void*) {
			if (!g_an[kLevel]) return;                 // per Option abgeschaltet: Namensschild bleibt wie im Spiel
			CW_TRY {
				uint8_t* esp = (uint8_t*)c->esp;
				const uint8_t* art = (const uint8_t*)Cw::LiesOder<uintptr_t>(esp + 4, 0);
				const uint8_t* pp = (const uint8_t*)Cw::LiesOder<uintptr_t>(esp + 0x38, 0);       // Creature**
				const uint8_t* cr = pp ? (const uint8_t*)Cw::LiesOder<uintptr_t>(pp, 0) : nullptr;  // Creature*
				if (!art || !cr) return;
				wchar_t artText[kMax], neu[kMax + 16];
				if (!ArtLesen(art, artText, kMax)) return;
				const int stufe = Cw::LiesOder<int32_t>(cr + 0x190, 0);
				swprintf(neu, kMax + 16, L"LV %d %ls", stufe, artText);
				if (!g_textDa) { memset(g_text, 0, sizeof(g_text)); Cw::Spiel::WStrBauen(g_text, neu); g_textDa = true; }
				else Cw::Spiel::WStrSetzen(g_text, neu);
				*(uint32_t*)(esp + 4) = (uint32_t)(uintptr_t)g_text;
			} CW_EXCEPT {}
		}
	}

	bool InstallLevelAnzeige() {
		static const uint8_t orig[8] = { 0xC6, 0x84, 0x24, 0x70, 0x47, 0x00, 0x00, 0xE5 };
		if (!Cw::Hook::Verify(kStelle, orig, sizeof(orig))) {
			std::cout << "[Zusatz] CreatureLevelDisplay: Bytes an 0x49AE36 passen nicht, nichts geaendert." << std::endl;
			return false;
		}
		return Cw::Hook::Mitte("Zusatzmods", "CreatureLevelDisplay: Namensschild \"LV n Art\" 0x49AE36", kStelle, &MitteName);
	}
}
