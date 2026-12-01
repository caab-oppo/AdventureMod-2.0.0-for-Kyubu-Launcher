#pragma once
// ============================================================================
// Cw/Minimap.h -- eigene Markierungen in der Minimap des Spiels (2026-12-01, nur Cube.exe).
//
// Die Minimap zeichnet cube::WorldMap 0x5FC1B0 (dieselbe Funktion wie die grosse Karte; Aufruf der Minimap bei
// 0x4BABAF, Rechteck oben rechts 240 x 170 Pixel). Je Kartenkachel (16384 x 16384 Bloecke) ruft sie bei 0x5FD602 den
// Zeichner 0x4482A0 mit drei Matrizen auf: Modell (Kachel), Sicht, Projektion (spaltenweise 4 x 4, wie plasma). Das Modell
// ist "Kachel-Ursprung - Spieler" in Zoneneinheiten (256 Bloecke), mal 32 (Konstante 0x702AA0); der Kachel-Ursprung steht in der
// Kachel bei +0x20/+0x24 (in 256 Bloecken). Daraus folgt fuer einen Weltpunkt b: Modellpunkt = (b - Ursprung) / 256.
//
// Zwei Eingriffe: (1) Aufrufstelle 0x5FD602 -> die Matrizen der ersten Kachel werden waehrend der Minimap mitgeschrieben;
// (2) Aufrufstelle 0x4BABAF -> unmittelbar nach dem Zeichnen der Minimap (im selben Bild, vor dem Rahmen und dem Rest der
// Oberflaeche) laufen die angemeldeten Rueckrufe. Darin rechnet Projiziere() Weltpunkte genau wie die Minimap um.
// Die grosse Karte bleibt unberuehrt.
// ============================================================================
#include <cstdint>
#include <string>

namespace Cw {
	namespace Minimap {
		typedef void (*Fn)(void* device, void* user);
		bool Installiere();                          // einmal im Spielthread; true = beide Eingriffe gesetzt
		void BeiMinimap(Fn fn, void* user = nullptr); // Rueckruf nach jedem Zeichnen der Minimap (Spielthread)
		// Nur im Rueckruf: Weltpunkt (Bloecke) -> Bildpunkt (Pixel). false = hinter der Kamera oder ausserhalb der Minimap.
		bool Projiziere(double bx, double by, double bz, float* sx, float* sy);
		// Nur im Rueckruf: Pixelrechteck der Minimap.
		bool Rechteck(float* x0, float* y0, float* x1, float* y1);
		std::string Status();
	}
}
