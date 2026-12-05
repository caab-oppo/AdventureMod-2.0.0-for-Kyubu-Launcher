#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Futternamen.cpp -- Nachbau von PetFoodNamesMod.dll (Doku/ZUSATZ_KleineMods.md, Abschnitt 4).
//
// Original-DLL: PetFoodNamesMod.dll (MinGW 13, Basis 0x6DB00000, nur DllMain, als einzige mit Build-Pruefung).
// Stelle:       Cube.exe 0x599FDD, gemeinsamer Epilog von item_name (buildObjectName, 0x598A50, thiscall, ret 8).
//               Dort gilt: eax = out (std::wstring*), [ebp+0xC] = item (ItemData*), [ebp-0x6A4] = this (World*).
// Originalbytes: 8B 4D F4 64 89 0D 00 00 00 00 = mov ecx,[ebp-0xC] / mov fs:[0],ecx (SEH-Kette abbauen), 10 Byte.
// Wirkung:      Bei Gegenstaenden vom Typ 0x14 (Byte item+0; Futter fuer Haustiere) wird dem Namen die Tierart angehaengt:
//                   <bisheriger Name> + " (" + Name zu sub_type (item+1) + ")"
//               Den Artnamen liefert World::entityTypeName 0x59AA60 (thiscall(World, std::wstring* out, int id), ret 8;
//               std::map<int, wstring> bei World+0x800104; Rohnamen wie "Wolf", "Pig", "SnowGolem", ohne Uebersetzung).
//               Fehlt der Eintrag (sub_type 95, 129, ab 156), bleibt der Name unveraendert. Der Ergebnistext ist auf 255
//               Zeichen begrenzt: es wird Zeichen fuer Zeichen angehaengt, solange weniger als 255 im Puffer stehen
//               (Name, dann ' ', '(', Artname, ')' -- passt ')' nicht mehr, entfaellt sie). Ein leerer Name wird zu " (Art)".
// Technik:      Cw::Hook::Mitte (kyubu hook_mid) an 0x599FDD. Die Rueckruffunktion laeuft vor den verdraengten Befehlen,
//               kyubu fuehrt diese (zwei Befehle, 10 Byte, kein relativer Sprung) danach aus. Die 10 Originalbytes werden
//               vorher geprueft (wie im Original). Der Neuaufbau von *out laeuft ueber die Zeichenketten-Funktionen des
//               Spiels (0x593E50 freigeben, 0x40EB60 bauen), also ohne Heap-Mischung und ohne Leck, wie im Original.
// Zusammenspiel mit BiomeMod: BiomeMod hakt buildObjectName 0x598A50 als GANZE Funktion (Hook_ObjName, Funktions-Hook auf
//               den ersten Bytes). Der Mitte-Hook hier sitzt 0x158D Byte weiter hinten im Rumpf, an einer anderen Adresse
//               (keine Ueberlappung, kyubu meldet keinen Konflikt). Ruft Hook_ObjName das Original (o_ObjName) auf, laeuft der
//               Rumpf samt Epilog und damit dieser Hook, genau wie ohne BiomeMod. Gegenstaende, deren Namen BiomeMod selbst
//               liefert (Items::Name, Recipes::ItemName, eigene Pflanzen), kommen nie bis zum Epilog und bekommen keinen
//               Zusatz -- auch nicht, wenn ein eigener Gegenstand den Typ 0x14 traegt (so soll es sein: der Name stammt dann
//               aus der .item-Datei). Gewaehlt wurde der Mitte-Hook statt einer Ergaenzung in Hook_ObjName nach o_ObjName,
//               weil das ohne Eingriff in BiomeMod geht, die Ergaenzung dort aber die Namen eigener Gegenstaende erreichen
//               koennte und dem Original (Epilog der Spielfunktion) weniger gleicht.
// Abweichung:   Keine im Verhalten.
#include "Zusatzmods.h"
#include "Cw.h"
#include <iostream>

namespace Zusatzmods {
	namespace {
		const uint32_t kStelle = 0x599FDD;
		const uint32_t kEntityTypeName = 0x59AA60;
		const int kMax = 255;                              // Zeichen im Ergebnispuffer (ohne Endnull)

		bool WStrText(const uint8_t* ws, wchar_t* out, int cap, uint32_t* laenge) {   // bis zum ersten 0-Zeichen, hoechstens cap-1
			const uint32_t kap = Cw::LiesOder<uint32_t>(ws + 0x14, 0);
			const wchar_t* p = kap >= 8 ? (const wchar_t*)Cw::LiesOder<uintptr_t>(ws, 0) : (const wchar_t*)ws;
			if (!p) return false;
			int n = 0;
			while (n < cap - 1) { wchar_t ch; if (!Cw::LiesRoh(p + n, &ch, sizeof(ch)) || ch == 0) break; out[n++] = ch; }
			out[n] = 0;
			if (laenge) *laenge = (uint32_t)n;
			return true;
		}

		void MitteName(KyubuCpuContext* c, void*) {
			if (!g_an[kFutter]) return;                // per Option abgeschaltet: Name bleibt wie im Spiel
			CW_TRY {
				uint8_t* out = (uint8_t*)c->eax;
				const uint8_t* item = (const uint8_t*)Cw::LiesOder<uintptr_t>((const void*)(c->ebp + 0xC), 0);
				void* welt = (void*)Cw::LiesOder<uintptr_t>((const void*)(c->ebp - 0x6A4), 0);
				if (!out || !item || !welt) return;
				if (Cw::LiesOder<uint8_t>(item, 0) != 0x14) return;
				const int art = Cw::LiesOder<uint8_t>(item + 1, 0);
				const uint32_t fn = Cw::Adr(kEntityTypeName);
				if (!fn) return;

				alignas(4) uint8_t tmp[0x18]; memset(tmp, 0, sizeof(tmp));
				typedef void* (__fastcall* ArtName_t)(void* world, void* edx, void* out, int id);
				((ArtName_t)fn)(welt, nullptr, tmp, art);                // baut tmp (ohne vorherige Zeichenkette)
				if (Cw::LiesOder<uint32_t>(tmp + 0x10, 0) == 0) { Cw::Spiel::WStrFreigeben(tmp); return; }   // Name unveraendert

				wchar_t buf[kMax + 1]; int n = 0;
				auto an = [&](wchar_t ch) { if (n < kMax) buf[n++] = ch; };
				wchar_t teil[kMax + 1];
				if (WStrText(out, teil, kMax + 1, nullptr)) for (int i = 0; teil[i]; i++) an(teil[i]);
				an(L' '); an(L'(');
				if (WStrText(tmp, teil, kMax + 1, nullptr)) {
					int i = 0;
					for (; teil[i]; i++) an(teil[i]);
					if (n < kMax) an(L')');                              // ')' nur, wenn noch Platz ist
				}
				buf[n] = 0;
				Cw::Spiel::WStrSetzen(out, buf);                         // alte Zeichenkette freigeben, neu aufbauen
				Cw::Spiel::WStrFreigeben(tmp);
			} CW_EXCEPT {}
		}
	}

	bool InstallFuttername() {
		static const uint8_t orig[10] = { 0x8B, 0x4D, 0xF4, 0x64, 0x89, 0x0D, 0x00, 0x00, 0x00, 0x00 };
		if (!Cw::Hook::Verify(kStelle, orig, sizeof(orig))) {
			std::cout << "[Zusatz] PetFoodNamesMod: Bytes an 0x599FDD passen nicht, nichts geaendert." << std::endl;
			return false;
		}
		return Cw::Hook::Mitte("Zusatzmods", "PetFoodNamesMod: item_name-Epilog 0x599FDD (Futter: Tierart anhaengen)", kStelle, &MitteName);
	}
}
