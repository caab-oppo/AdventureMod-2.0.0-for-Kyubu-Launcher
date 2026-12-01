#pragma once
// ============================================================================
// Cw/Handel.h -- Haendler: Katalog (Waren) einer Kreatur schreiben, Haendler einrichten.
//
// Katalog einer Kreatur (nativ wie im Spiel): std::vector<std::vector<Slot>> bei Kreatur+0x11DC
//   +0x11DC Anfang, +0x11E0 Ende, +0x11E4 Kapazitaet des aeusseren Vektors; je Kategorie 0xC Byte
//   { Anfang, Ende, Kapazitaet } der Slots; Slot = { int32 Anzahl; Item (0x118) } = 0x11C Byte
//   (Anzahl ZUERST, Item ab +4). Beide Puffer kommen vom Allokator des Spiels (Cw::Spiel::Neu), damit das Spiel sie selbst
//   freigeben darf. Beim [R]-Oeffnen kopiert das Spiel diesen Katalog in den Ladenbestand.
// Alle Funktionen sind absturzsicher (CW_TRY) und liefern bei einem Fehler false; Waren liegen als rohe Bytes
// (n mal 0x118) hintereinander, Zeiger auf ::Item-Felder gehen mit (const uint8_t*).
// Nur im Spielthread bzw. im Server-Takt benutzen.
// ============================================================================
#include <cstdint>

namespace cube { class Creature; class GameController; }

namespace Cw {
	namespace Handel {
		const uint32_t kKatalogAnfang = 0x11DC;      // Kreatur: Anfang der Kategorien
		const uint32_t kKatalogEnde = 0x11E0;        // Kreatur: Ende der Kategorien
		const uint32_t kKatalogKap = 0x11E4;         // Kreatur: Kapazitaet des aeusseren Vektors
		const uint32_t kWareGroesse = 0x118;         // ein Item
		const uint32_t kWareSlot = 0x11C;            // Anzahl (4) + Item
		const uint32_t kKategorieGroesse = 0xC;      // Anfang, Ende, Kapazitaet

		// Katalog (Kreatur+0x11DC .. +0x11E0) vorhanden? ACHTUNG: bei unlesbarem Speicher true ("nichts anfassen").
		bool HatWaren(const uint8_t* kreatur);

		// Waren als EINE Kategorie in neue Spielpuffer legen (Slots: Anzahl[i] bzw. einheitlich, wenn anzahl == nullptr).
		// Liefert Anfang und Ende des Kategorie-Puffers (0xC Byte): katAnfang = Zeiger, katEnde = katAnfang + 0xC.
		// Schreibt NICHT in eine Kreatur (dafuer KatalogSetzen). n <= 0 -> false.
		bool KatalogBauen(const uint8_t* waren, int n, const int* anzahl, int einheitlich, uint32_t* katAnfang, uint32_t* katEnde);
		// Kategorie-Puffer in die Kreatur eintragen: +0x11DC = katAnfang, +0x11E0 = katEnde, +0x11E4 = katEnde (in dieser Reihenfolge).
		bool KatalogSetzen(void* kreatur, uint32_t katAnfang, uint32_t katEnde);
		// Waren als Katalog der Kreatur schreiben. anhaengen = true: vorhandene Kategorien bleiben erhalten (Zeiger werden in den
		// neuen aeusseren Puffer uebernommen), die Waren kommen als ZUSAETZLICHE letzte Kategorie; sonst einzige Kategorie.
		// Slot-Anzahlen wie bei KatalogBauen. n <= 0 -> false. Die alten Puffer werden nicht freigegeben.
		bool KatalogSchreiben(void* kreatur, const uint8_t* waren, int n, const int* anzahl, int einheitlich, bool anhaengen);

		// Native Waren eines Haendlers der Klasse 0x80..0x83 erzeugen (Generatoren des Spiels aus Chunk_generateObjects:
		// 0x80 -> 0x5C9B30, 0x82 -> 0x5C8390, sonst 0x5CA0A0; thiscall(World = GC+0x2E4, Spawn*, 1, 0x14)). Sie fuellen nur
		// Spawn+0xF6C (Inventar-Reiter, gleiche Struktur wie Kreatur+0x11DC); Spawn* = Kreatur + 0x11DC - 0xF6C legt die Waren
		// direkt in den Katalog der Kreatur. Die Klasse wird nicht geprueft. false bei einem Fehler im Spiel.
		bool NativeWaren(cube::GameController* gc, uint8_t* kreatur, int klasse);

		// Kreatur zum ansprechbaren Haendler machen: Feindseligkeit Talkable (3), Klasse (0x80 Haendler, 0x81..0x84 andere),
		// Bewegungsbit 0x0080 loeschen, Katalog-Sentinels +0x1B0 = 0x8024 und +0x1B4 = 0x8023, Warenzahl +0x1B8 = warenZahl
		// (Taxi 4, Dorf- und Stadthaendler 6). false bei Fehler (Teile koennen dann schon geschrieben sein).
		bool VendorEinrichten(cube::Creature* kreatur, int klasse, uint32_t warenZahl);
	}
}
