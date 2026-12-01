#pragma once
// ============================================================================
// Cw/Anzeige.h -- Textbloecke an einer Fensterecke (kyubu ui_widgets, API 1.6).
//
// Ein Textblock (mehrzeilig, '\n') wird je Bild im Spielthread mit Block() gesetzt und von EINEM Widget des Mods
// (ui_widget_create unter der Wurzel) im Zeichen-Rueckruf mit ui_text_draw gezeichnet: Schrift der Menues, schwarze Kontur,
// rechtsbuendig an den rechten Ecken (Breite ueber ui_text_width), Position aus der Fenstergroesse des Rueckrufs (nicht aus dem
// Viewport des Geraets). Wird Block() ein Bild lang nicht gerufen (Menue, Ladebildschirm, Spieler fehlt), verschwindet der Block.
// Der Rueckruf liest keine Spielstrukturen, nur die hier uebergebenen Texte (gesperrte Variable).
// Nur Client, nur Spielthread. Faellt ui_widgets aus (Block() liefert false), nutzt der Aufrufer seinen alten Weg.
// ============================================================================
#include <cstdint>
#include <string>

namespace Cw {
	namespace Anzeige {
		enum class Ecke { ObenLinks = 0, ObenRechts = 1, UntenLinks = 2, UntenRechts = 3 };

		constexpr float kGroesse = 10.0f;          // Standard-Schriftgroesse in Pixeln (hier aendern)

		struct Stil {
			float    groesse = kGroesse;           // Schriftgroesse in Pixeln
			float    rand = 12.0f;                 // Abstand zu den Fensterraendern in Pixeln
			float    zeilenzusatz = 3.0f;          // Zeilenabstand = groesse + zeilenzusatz
			float    kontur = 3.0f;                // schwarze Kontur in Pixeln (die Menues des Spiels nutzen 3 oder 4)
			uint32_t farbe = 0xFFFFFFFFu;          // 0xRRGGBBAA
			uint32_t kopfFarbe = 0xFFF0A0FFu;      // Farbe der ersten Zeile, falls kopfzeile
			bool     kopfzeile = false;            // erste Zeile als Ueberschrift in kopfFarbe
			float    maxBreite = 0.45f;            // laengere Zeilen werden mit "..." gekuerzt (Anteil der Fensterbreite)
		};

		// Setzt den Block dieser Ecke fuer das aktuelle Bild (Text UTF-8, sonst Systemcodepage; leer = Ecke aus). Legt das Widget beim
		// ersten Aufruf an. false = Widget nicht verfuegbar (API < 1.6, Primitive ui_widgets fehlt, Spiel noch nicht bereit);
		// dann zeichnet nichts, der Aufrufer weicht aus.
		bool Block(Ecke ecke, const std::string& text, const Stil& stil = Stil());
		void Aus(Ecke ecke);                       // Block sofort ausblenden
		bool Verfuegbar();                         // Widget ist angelegt
	}
}
