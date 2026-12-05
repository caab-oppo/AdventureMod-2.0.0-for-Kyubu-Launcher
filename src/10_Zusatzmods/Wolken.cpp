#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Wolken.cpp -- Nachbau von MovingClouds.dll (Doku/ZUSATZ_KleineMods.md, Abschnitt 5).
//
// Original-DLL: MovingClouds.dll (MinGW 4.8, Basis 0x68580000, DllMain; die fuenf cube::GameController::*-Exporte
//               fuer andere Mods gehoeren nicht zum Verhalten und fehlen hier).
// Stelle:       Cube.exe 0x4B1903 in der grossen Renderfunktion, in der Schleife ueber das Himmelsgitter (13 x 13 Kacheln je
//               Bild). Davor: LongVector3::operator+ 0x42C800 hat die Kachelposition berechnet, eax = Zeiger auf das
//               Ergebnis (3 x int64: x, y, z; 65536 je Block).
// Originalbytes: 50 8D 8C 24 50 0E 00 00 = push eax / lea ecx,[esp+0xE50] (zwei Befehle, 8 Byte), danach "call 0x42C4A0".
// Wirkung:      Je Aufruf (also je Kachel und Bild) wird die Position v[0..2] am Platz veraendert:
//                   dt    = timeGetTime() - letzter Aufruf (uint32, ms)
//                   D     = (double)(uint32)(dt * 500)                      500 Einheiten je ms = 7,63 Block/s
//                   rad   = (float)(3.1415926535 * winkel / 180.0)           winkel in Grad, Start 45.0f
//                   accX += (int64) trunc(cos(rad) * D);  accY += (int64) trunc(sin(rad) * D)
//                   z    += (int64)sqrt((double)(int64)(x*x + y*y)) / 100    (64-Bit mit Ueberlauf; NaN -> INT64_MIN)
//                   x     = (int64)(((uint64)(x + accX)) % 131072000) - 65536000      (2000 Block Umlauf, [-1000, +1000))
//                   y     = dasselbe mit accY
//                   winkel = (float)(winkel + (rand() / 32767.0 * dt) / 1000.0)       0..1 Grad je Sekunde, nie rueckwaerts
//               x und y in der Hoehenrechnung sind die Werte VOR der Verschiebung. Der Zeitgeber ist timeGetTime (WINMM).
// Technik:      Cw::Hook::Mitte (kyubu hook_mid): die Rueckruffunktion laeuft vor den verdraengten Befehlen, die kyubu danach
//               ausfuehrt; die Register bleiben unveraendert (der Original-Stub tat pusha/popa). Der Eingabezeiger ist
//               ctx->eax. Originalbytes werden vorher geprueft.
// Zufall:       Das Original rief rand() der msvcrt.dll (nie srand, also Startwert 1; Spiel und andere Mods benutzen die
//               msvcr110, beruehren diesen Zustand nicht). Hier ein eigener Erzeuger mit derselben Formel
//               (holdrand = holdrand * 214013 + 2531011; Ergebnis (holdrand >> 16) & 0x7FFF, Start 1): gleiche Zahlenfolge,
//               unabhaengig davon, wer sonst in diesem Prozess rand()/srand() der msvcrt aufruft.
// Rechnung:     Alle Zwischenwerte in double (die x87 des Originals rechnet unter Windows mit 53 Bit Genauigkeit), das
//               Abschneiden wie fistp mit Rundung gegen null; cos/sin aus der Laufzeit (Abweichung hoechstens eine Einheit
//               von 65536 je Block in seltenen Faellen, wenn die Bibliotheken sich im letzten Bit unterscheiden).
// Abweichung:   Der erste Aufruf sieht dt seit Install() (das Original: seit dem Laden der DLL).
#include "Zusatzmods.h"
#include "Cw.h"
#include <mmsystem.h>
#include <cmath>
#include <iostream>

namespace Zusatzmods {
	namespace {
		const uint32_t kStelle = 0x4B1903;

		float    g_winkel = 45.0f;       // Windrichtung in Grad
		uint32_t g_zuletzt = 0;          // timeGetTime des letzten Aufrufs
		int64_t  g_accX = 0, g_accY = 0; // aufgelaufene Verschiebung
		uint32_t g_zufall = 1;           // msvcrt-rand: Startwert 1

		int Zufall() { g_zufall = g_zufall * 214013u + 2531011u; return (int)((g_zufall >> 16) & 0x7FFF); }

		void Bewege(int64_t* v) {
			const uint32_t jetzt = timeGetTime();
			const uint32_t dt = jetzt - g_zuletzt; g_zuletzt = jetzt;
			const double D = (double)(uint32_t)(dt * 500u);
			const float rad = (float)((3.1415926535 * (double)g_winkel) / 180.0);
			g_accX += (int64_t)(cos((double)rad) * D);
			g_accY += (int64_t)(sin((double)rad) * D);

			const int64_t x = v[0], y = v[1];
			const uint64_t sq = (uint64_t)x * (uint64_t)x + (uint64_t)y * (uint64_t)y;      // Ueberlauf wie im Original
			const double w = sqrt((double)(int64_t)sq);
			const int64_t abstand = (w != w) ? INT64_MIN : (int64_t)w;                      // NaN: fistp liefert 0x8000...
			v[2] += abstand / 100;

			v[0] = (int64_t)(((uint64_t)x + (uint64_t)g_accX) % 131072000ULL) - 65536000;
			v[1] = (int64_t)(((uint64_t)y + (uint64_t)g_accY) % 131072000ULL) - 65536000;

			g_winkel = (float)((double)g_winkel + ((double)Zufall() / 32767.0 * (double)dt) / 1000.0);
		}

		// Abgeschaltet (Option zusatz_movingclouds): das Gitter bleibt unverschoben (Wolken stehen still, ein Sprung beim
		// Ausschalten ist unvermeidbar). Zeitgeber wird mitgefuehrt, damit beim Wiedereinschalten kein grosses dt entsteht;
		// die aufgelaufene Verschiebung (g_accX/Y) und der Winkel bleiben erhalten: die Wolken setzen dort fort, wo sie standen.
		void MitteGitter(KyubuCpuContext* c, void*) {
			if (!g_an[kWolken]) { g_zuletzt = timeGetTime(); return; }
			int64_t* v = (int64_t*)c->eax;
			if (v) { CW_TRY { Bewege(v); } CW_EXCEPT {} }       // ein Fehler hier darf nicht kyubus Schutz ausloesen (der alle Hooks des Mods entfernt)
		}
	}

	bool InstallWolken() {
		static const uint8_t orig[8] = { 0x50, 0x8D, 0x8C, 0x24, 0x50, 0x0E, 0x00, 0x00 };
		if (!Cw::Hook::Verify(kStelle, orig, sizeof(orig))) {
			std::cout << "[Zusatz] MovingClouds: Bytes an 0x4B1903 passen nicht, nichts geaendert." << std::endl;
			return false;
		}
		g_zuletzt = timeGetTime();
		return Cw::Hook::Mitte("Zusatzmods", "MovingClouds: Himmelsgitter-Position 0x4B1903", kStelle, &MitteGitter);
	}
}
