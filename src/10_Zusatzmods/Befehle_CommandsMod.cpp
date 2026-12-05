#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Befehle_CommandsMod.cpp -- Nachbau von CommandsMod.dll samt CallbackManager.dll, Chat-Teil
// (Doku/ZUSATZ_CommandsMod.md, Abschnitte 3.3 bis 3.6).
//
// Originale:    CallbackManager.dll (Hook 1 bei 0x47E61A in handleKeyDown, Chat-Rueckruf) und CommandsMod.dll (HandleMessage,
//               PrintMessage). Hier ersetzt der Verteiler Cw::Befehle (Hook auf handleKeyDown 0x47E1B0) den CallbackManager;
//               jeder Befehl ist ein eigener Behandler, angemeldet in genau der Reihenfolge, in der HandleMessage prueft:
//               /help, /coords, /chunks (wcscmp, Gross/Klein zaehlt, keine Argumente), dann /tp, /tpch, /move, /settime
//               (swscanf mit den woertlichen Formaten). "/tp" vor "/tpch" ist wichtig: "/tpch 1 2" scheitert an %llu, weil
//               auf "/tp" ein 'c' folgt. Erkannte Zeilen werden verschluckt, alles andere laeuft als normaler Chat weiter.
//               Keine Fehlermeldungen, keine Syntaxhilfe bei falscher Eingabe.
// Daten:        GC = GameController (der ecx von handleKeyDown), Spieler = *(Creature**)(GC + 0x39C), Position als drei
//               int64 bei Spieler+0x10/+0x18/+0x20 (65536 je Block, 2^24 je Zone), Tageszeit = *(int32*)(GC + 0x800440) in ms.
// Ausgabe:      Wie PrintMessage: jeder Teil ist ein eigener Aufruf (hier Cw::Befehle::ChatRoh, ohne angehaengtes '\n') und
//               hoechstens 255 Zeichen; die Teile eines Satzes stehen in derselben Chatzeile. Farbe (r,g,b) je 0..255, im Spiel
//               als r/255.0 (float). PrintPrefixed: "[" weiss, "CommandsMod" (255,140,0), "] " weiss, Text weiss.
//               PrintHelpLine: Befehl (50,255,127), " - " weiss, Beschreibung weiss, "\n" weiss.
// swscanf:      Das Original benutzt swscanf der msvcrt.dll. MinGW-g++ lenkt "swscanf" unter _GNU_SOURCE auf
//               __mingw_swscanf um (eigene Umsetzung mit eigenem Verhalten). Deshalb wird hier ausdruecklich __ms_swscanf
//               gerufen, das die swscanf der msvcrt.dll ist (die Importtabelle der DLL nennt "swscanf" aus msvcrt.dll).
//               Verhalten der msvcrt, auf das es ankommt: %llu liest Vorzeichen '+'/'-' und ueberspringt fuehrende
//               Leerzeichen; ein negativer Wert wird als Zweierkomplement 2^64 - n gespeichert (deshalb wirkt "/move -5 0 0"
//               als Subtraktion); ein Leerzeichen im Format steht fuer beliebig viele (auch null) Leerzeichen, also gilt
//               "/tp5 6 7"; Text nach der letzten Zahl wird ignoriert; %d:%d erlaubt "6:0", "06:00", "-1:5", aber nicht "6 : 00".
//               Beim Start prueft Install die Zweierkomplement-Eigenschaft einmal und schreibt das Ergebnis ins Protokoll
//               (Linux-Wine lief hier nicht, ein Lauf unter Windows steht aus).
// Formate:      Die Ausgaben ("%llu", "%u", "%d", "%02d") entsprechen dem swprintf der msvcrt; hier std::swprintf mit
//               Puffergroesse, gleiche Texte.
// Abweichungen: * Fehlt der Spieler (Zeiger 0, z. B. im Menue), tun /coords /chunks /tp /tpch /move nichts und verschlucken die
//                 Zeile (das Original stuerzte ab). * Kein Stackueberlauf bei langen Zeilen (der Verteiler kuerzt auf 1023 Zeichen).
//                 * Das Original-Stackleck von Hook 1 (EBX/ESI/EDI) entfaellt.
//               * Die vier eingebauten Spielbefehle /name /connect /disconnect /namepet erreichten die Rueckrufe nie; hier
//                 pruefen die Behandler sie gar nicht (keiner passt zu diesen Namen), sie laufen also wie immer.
//               * Die Mod-eigene Hilfe /quest steht nicht in /help (nur die Originalliste).
#include "Zusatzmods.h"
#include "Cw.h"
#include <cstdio>
#include <cwchar>
#include <iostream>

#ifdef __MINGW32__
#define ZM_SWSCANF __ms_swscanf          // swscanf der msvcrt.dll
extern "C" int __cdecl __ms_swscanf(const wchar_t*, const wchar_t*, ...);
#else
#define ZM_SWSCANF swscanf
#endif

namespace Zusatzmods {
	namespace {
		typedef cube::GameController GC;

		// ---- Ausgabeschicht (PrintMessage) ----
		void Teil(GC* gc, const wchar_t* text, int r, int g, int b) {
			wchar_t kopie[256];                                           // wcsncpy(.., 255): hoechstens 255 Zeichen
			size_t n = 0; while (text[n] && n < 255) { kopie[n] = text[n]; n++; }
			kopie[n] = 0;
			Cw::Befehle::ChatRoh(gc, kopie, (float)(r / 255.0), (float)(g / 255.0), (float)(b / 255.0));
		}
		void Weiss(GC* gc, const wchar_t* text) { Teil(gc, text, 255, 255, 255); }
		void PrintPrefixed(GC* gc, const wchar_t* msg) {
			Weiss(gc, L"[");
			Teil(gc, L"CommandsMod", 255, 140, 0);
			Weiss(gc, L"] ");
			Weiss(gc, msg);
		}
		void PrintHelpLine(GC* gc, const wchar_t* cmd, const wchar_t* desc) {
			Teil(gc, cmd, 50, 255, 127);
			Weiss(gc, L" - ");
			Weiss(gc, desc);
			Weiss(gc, L"\n");
		}

		// ---- Spielzugriffe ----
		uint8_t* Spieler(GC* gc) { return Cw::LiesZeiger(gc, 0x39C); }
		bool PosLesen(uint8_t* p, int64_t* x, int64_t* y, int64_t* z) {
			return Cw::Lies(p + 0x10, *x) && Cw::Lies(p + 0x18, *y) && Cw::Lies(p + 0x20, *z);
		}
		void PosSchreiben(uint8_t* p, int64_t x, int64_t y, int64_t z) {
			Cw::Schreib(p + 0x10, x); Cw::Schreib(p + 0x18, y); Cw::Schreib(p + 0x20, z);
		}

		// ---- Behandler (Reihenfolge wie HandleMessage) ----
		bool BefHelp(GC* gc, const wchar_t* msg) {
			if (wcscmp(msg, L"/help") != 0) return false;
			PrintPrefixed(gc, L"List of commands:\n");
			PrintHelpLine(gc, L"/help", L"displays this");
			PrintHelpLine(gc, L"/coords", L"displays your absolute coordinates");
			PrintHelpLine(gc, L"/chunks", L"displays your coordinates in terms of chunks");
			PrintHelpLine(gc, L"/tp <x> <y> <z>", L"teleports you in terms of absolute coordinates");
			PrintHelpLine(gc, L"/tpch <chunk x> <chunk y>", L"teleports you in terms of chunks");
			PrintHelpLine(gc, L"/move <x> <y> <z>", L"teleports you with relative coordinates");
			PrintHelpLine(gc, L"/settime <hour>:<minute>", L"Sets the time of day");
			return true;
		}
		bool BefCoords(GC* gc, const wchar_t* msg) {
			if (wcscmp(msg, L"/coords") != 0) return false;
			uint8_t* p = Spieler(gc); int64_t x, y, z;
			if (!p || !PosLesen(p, &x, &y, &z)) return true;
			wchar_t buf[261];
			std::swprintf(buf, 261, L"World coordinates:\nX: %llu\nY: %llu\nZ: %llu\n", (unsigned long long)x, (unsigned long long)y, (unsigned long long)z);
			PrintPrefixed(gc, buf);
			return true;
		}
		bool BefChunks(GC* gc, const wchar_t* msg) {
			if (wcscmp(msg, L"/chunks") != 0) return false;
			uint8_t* p = Spieler(gc); int64_t x, y, z;
			if (!p || !PosLesen(p, &x, &y, &z)) return true;
			wchar_t buf[261];
			std::swprintf(buf, 261, L"Chunk coordinates:\nX: Chunk %u\nY: Chunk %u\nZ: %llu\n",
				(unsigned)(uint32_t)((uint64_t)x >> 24), (unsigned)(uint32_t)((uint64_t)y >> 24), (unsigned long long)z);   // logische Verschiebung, 32 Bit
			PrintPrefixed(gc, buf);
			return true;
		}
		bool BefTp(GC* gc, const wchar_t* msg) {
			unsigned long long x = 0, y = 0, z = 0;
			if (ZM_SWSCANF(msg, L"/tp %llu %llu %llu", &x, &y, &z) != 3) return false;
			if (uint8_t* p = Spieler(gc)) { PosSchreiben(p, (int64_t)x, (int64_t)y, (int64_t)z); PrintPrefixed(gc, L"Teleporting.\n"); }
			return true;
		}
		bool BefTpch(GC* gc, const wchar_t* msg) {
			unsigned long long cx = 0, cy = 0;
			if (ZM_SWSCANF(msg, L"/tpch %llu %llu", &cx, &cy) != 2) return false;
			if (uint8_t* p = Spieler(gc)) {                               // x, y = Zonenecke (Index << 24), z bleibt
				Cw::Schreib(p + 0x10, (int64_t)(cx << 24)); Cw::Schreib(p + 0x18, (int64_t)(cy << 24));
				PrintPrefixed(gc, L"Teleporting.\n");
			}
			return true;
		}
		bool BefMove(GC* gc, const wchar_t* msg) {
			unsigned long long dx = 0, dy = 0, dz = 0;
			if (ZM_SWSCANF(msg, L"/move %llu %llu %llu", &dx, &dy, &dz) != 3) return false;
			uint8_t* p = Spieler(gc); int64_t x, y, z;
			if (p && PosLesen(p, &x, &y, &z)) {                           // 64-Bit-Addition mit Umlauf
				PosSchreiben(p, (int64_t)((uint64_t)x + dx), (int64_t)((uint64_t)y + dy), (int64_t)((uint64_t)z + dz));
				PrintPrefixed(gc, L"Teleporting.\n");
			}
			return true;
		}
		bool BefSettime(GC* gc, const wchar_t* msg) {
			int h = 0, m = 0;
			if (ZM_SWSCANF(msg, L"/settime %d:%d", &h, &m) != 2) return false;
			// h * 3 600 000 + m * 60 000 ms, ungekuerzt und ohne Bereichspruefung (32 Bit mit Umlauf)
			const int32_t t = (int32_t)((uint32_t)h * 0x36EE80u + (uint32_t)m * 0xEA60u);
			Cw::Schreib((uint8_t*)gc + 0x800440, t);
			wchar_t buf[261];
			std::swprintf(buf, 261, L"Changing time to %d:%02d.\n", h % 24, m % 60);   // Rest mit Vorzeichen wie idiv
			PrintPrefixed(gc, buf);
			return true;
		}

		// Einmalige Pruefung der msvcrt-Eigenschaft, auf die /move mit negativen Zahlen baut.
		bool PruefeSwscanf() {
			unsigned long long a = 0, b = 0, c = 0;
			const int n = ZM_SWSCANF(L"/move -5 6 +7 foo", L"/move %llu %llu %llu", &a, &b, &c);
			int h = 0, m = 0;
			const int n2 = ZM_SWSCANF(L"/settime 6:5", L"/settime %d:%d", &h, &m);
			unsigned long long t1 = 0, t2 = 0, t3 = 0;
			const int n3 = ZM_SWSCANF(L"/tp5 6 7", L"/tp %llu %llu %llu", &t1, &t2, &t3);
			return n == 3 && a == (0ULL - 5ULL) && b == 6 && c == 7 && n2 == 2 && h == 6 && m == 5 && n3 == 3 && t1 == 5;
		}
	}

	bool InstallBefehle() {
		const bool scan = PruefeSwscanf();
		std::cout << "[Zusatz] CommandsMod: swscanf-Pruefung (%llu mit '-5' = 2^64-5, 'tp5' gueltig, %d:%d): " << (scan ? "wie msvcrt" : "ABWEICHEND") << std::endl;
		// Alle sieben teilen den Schalter g_an[kCommands] (Option zusatz_commandsmod): aus = Behandler werden nicht gefragt
		// (Zeile geht normal durch) und die Namen fehlen in Tab. /quest (Quests.cpp) bleibt davon unberuehrt.
		const volatile bool* an = &g_an[kCommands];
		bool ok = Cw::Befehle::Melde(L"/help",    L"/help", &BefHelp, an);
		ok = Cw::Befehle::Melde(L"/coords",  L"/coords", &BefCoords, an) && ok;
		ok = Cw::Befehle::Melde(L"/chunks",  L"/chunks", &BefChunks, an) && ok;
		ok = Cw::Befehle::Melde(L"/tp",      L"/tp <x> <y> <z>", &BefTp, an) && ok;
		ok = Cw::Befehle::Melde(L"/tpch",    L"/tpch <chunk x> <chunk y>", &BefTpch, an) && ok;
		ok = Cw::Befehle::Melde(L"/move",    L"/move <x> <y> <z>", &BefMove, an) && ok;
		ok = Cw::Befehle::Melde(L"/settime", L"/settime <hour>:<minute>", &BefSettime, an) && ok;
		return ok;
	}
}
