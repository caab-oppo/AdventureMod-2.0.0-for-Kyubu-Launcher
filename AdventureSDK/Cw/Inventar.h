#pragma once
// ============================================================================
// Cw/Inventar.h -- Inventar einer Kreatur (Spieler, Truhe): Aufbau lesen, Gegenstaende geben.
//
// Inventar der Kreatur bei +0x11DC (wie der Katalog eines Haendlers, siehe Cw/Handel.h): std::vector<Seite> mit je 12 Byte
// { Anfang, Ende, Kapazitaet } (Seite = Reiter); eine Seite ist ein Feld aus Zellen zu 0x11C Byte { int32 Anzahl; Gegenstand 0x118 }
// (Anzahl ZUERST, Gegenstand ab +4). Eine Truhe (Objekt der Zone) hat das Inventar bei Objekt+0x48 (gleiche Struktur).
// Wo unten "ohne Absturzschutz" steht, schuetzt der Aufrufer mit CW_TRY. Nur im Spielthread bzw. im Server-Takt benutzen.
// ============================================================================
#include <cstdint>

namespace Cw {
	namespace Inventar {
		const uint32_t kSeiten = 0x11DC;             // Kreatur: Vektor der Seiten
		const uint32_t kSeiteGroesse = 12;           // eine Seite im Vektor: Anfang, Ende, Kapazitaet
		const uint32_t kZelle = 0x11C;               // eine Zelle: Anzahl (4) + Gegenstand
		const uint32_t kGegenstand = 0x118;          // ein Gegenstand

		// Anfang und Ende jeder Seite der Kreatur lesen (hoechstens maxSeiten). Liefert die Zahl der Seiten, -1 bei unlesbarem
		// Speicher oder unplausiblem Aufbau (Vektor nicht in 12-Byte-Schritten oder mehr als maxSeiten Seiten; Seite mit Ende vor
		// Anfang, nicht in Zellenschritten oder mit mehr als 4096 Zellen). Eine Seite mit Anfang nullptr ist erlaubt. Mit Absturzschutz.
		int Seiten(const uint8_t* kreatur, uint8_t** anfang, uint8_t** ende, int maxSeiten);

		// Gegenstand (0x118 Byte) ins Inventar legen (addItemToInventory 0x46EBE0, thiscall(Inventar*, Gegenstand*, platz));
		// platz -1 = freien Platz suchen. Das Spiel nimmt bei stapelbaren Arten die Anzahl aus Gegenstand+0x10.
		// inventar = Kreatur + kSeiten bzw. Truhe + 0x48. Ohne Absturzschutz.
		void Gib(void* inventar, const void* gegenstand, int platz = -1);
		// Zufallsgegenstand erzeugen (Gegenstand-Erzeuger 0x5F7A60, thiscall(World, Gegenstand*, level, staerke)); out ist ein
		// auf 0 gesetzter Puffer von 0x118 Byte. Liefert den Zeiger des Spiels (nullptr bei Fehlschlag). Ohne Absturzschutz.
		void* Erzeuge(const void* welt, void* out, int level, int staerke);
		// Inventar auf n Seiten vergroessern (0x487380), z. B. frische Truhe: n = 5. Ohne Absturzschutz.
		void SeitenAnlegen(void* inventar, int n);
	}
}
