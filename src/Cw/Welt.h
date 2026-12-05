#pragma once
// ============================================================================
// Cw/Welt.h -- Zugriffe auf die Welt (cube::World), ihre Zonen, Bloecke und Sperren.
//
// Aufbau einer Zone (32 Bit, gemessen): +0xA8 Zeiger auf 65536 Saeulen (Felder) zu je 0x20 Byte, Index x + y * 256.
//   Saeule: +0x10 Basis-Z, +0x14 Boden-Z, +0x18 Zeiger auf die Bloecke, +0x1C Anzahl. Block = 4 Byte (R, G, B, Typ).
//   Unter Basis-Z gilt die Saeule als fest, darueber bis z 0 als Wasser, sonst als Luft. Zone = 256 x 256 Bloecke.
// Weltsperren: World+0x8000C0 (allgemeine Weltsperre) und World+0x8000D8 (Blocksperre). Der Chunk-Thread nimmt erst die
//   Weltsperre, dann die Blocksperre; der Kartenthread erzeugt Kacheln nur unter der Blocksperre.
// Alle Funktionen laufen im Client und im Server (Spielfunktionen ueber Cw::Adr). Soweit nichts anderes steht, sind sie
// absturzsicher (CW_TRY) und liefern bei einem Fehler den genannten Ersatzwert. Nur im Spielthread bzw. im Server-Takt
// benutzen, Schreibzugriffe auf Zonen unter den Weltsperren.
// ============================================================================
#include <climits>
#include <cstdint>

namespace cube { struct Zone; class GameController; }

namespace Cw {
	namespace Welt {
		const uint32_t kWeltSperre = 0x8000C0;       // World: allgemeine Weltsperre (CRITICAL_SECTION)
		const uint32_t kBlockSperre = 0x8000D8;      // World: Blocksperre (CRITICAL_SECTION)
		const uint32_t kZoneFelder = 0xA8;           // Zone: Zeiger auf die Saeulen
		const uint32_t kSaeuleGroesse = 0x20;        // eine Saeule (Feld) in Byte

		// ---- Zonen und Saeulen ----
		// Zone der Welt holen (World::GetZone, Zonenkoordinaten). nullptr = nicht geladen, Welt nullptr oder Fehler.
		cube::Zone* HoleZone(void* welt, int zx, int zy);
		// Zeiger auf die 65536 Saeulen der Zone (Zone+0xA8); nullptr bei Zone nullptr oder unlesbarem Speicher.
		uint8_t* Felder(const void* zone);
		// Saeule an Weltblock (x, y) lesen (nur die unteren 8 Bit zaehlen): Basis-Z und Anzahl der Bloecke. false bei Fehler,
		// fehlendem Feld-Zeiger oder unlesbarem Speicher (die Ausgaben koennen dann teilweise geschrieben sein).
		bool SaeuleAn(const void* zone, int x, int y, int* basisZ, int* anzahl);
		// Oberkante der Saeule = Basis-Z + Anzahl. Der Wert wird immer geschrieben, wenn die Saeule lesbar ist; true nur,
		// wenn er in (-4096, 4096) liegt (sonst ist die Saeule unbrauchbar).
		bool Oberkante(const void* zone, int x, int y, int* h);
		// Saeule (Feld, 0x20 Byte) roh lesen: Basis-Z, Anzahl, Blockzeiger. true nur bei lesbarem Feld und 0 <= Anzahl < 8192.
		bool SaeuleLesen(const uint8_t* feld, int* basisZ, int* anzahl, const uint32_t** bloecke);
		// Saeule ersetzen: bloecke[0..n) ab basisZ (je 4 Byte R, G, B, Typ) in neuen Speicher des Spiels kopieren, Basis-Z,
		// Boden-Z, Zeiger, Anzahl setzen, dann den alten Puffer mit delete[] des Spiels freigeben. false bei erschoepftem
		// Speicher oder einem Fehler (dann bleibt die alte Saeule, ausser der Fehler trat nach dem Schreiben auf).
		bool SaeuleSetzen(uint8_t* feld, const uint32_t* bloecke, int n, int basisZ, int bodenZ);
		// Kuenstliches Gewaesser (Cw/Gewaesser.h): Saeule zu einem Kanalstueck machen. zg = Hoehe des obersten Bodenblocks.
		// Ergebnis: Bett (Typ 3, Fels) auf zg - 3, Wasser (Typ 2, Farbe Cw::Bauteile::kWasser) auf zg - 2 und zg - 1, darueber Luft.
		// Bloecke mit dem Bauwerksflag 0x40 (von placeStructure gesetzt, z. B. Muehlrad, Pfeiler, Stege) bleiben stehen, auch im
		// Wasserbereich; alles Natuerliche (Boden, Baeume) im Kanalbereich wird entfernt. Zu flache Saeulen werden bis zum Bett
		// aufgefuellt. Boden-Z der Saeule = Bett. false bei unlesbarer Saeule oder erschoepftem Speicher (Saeule bleibt dann).
		// Zonen-Thread, nach dem Stempeln der Bauwerke dieser Zone.
		bool KanalSaeule(uint8_t* feld, int zg);
		// Wasser in eine Saeule fuellen (Brunnenbecken): jede LEERE Zelle zlo..zhi wird Wasser (Typ 2, Farbe wie im Kanal, ohne Bauwerksflag);
		// feste Zellen bleiben. Die Saeule waechst bei Bedarf nach oben. Zonen-Thread, nach dem Stempeln der Bauwerke. false bei unlesbarer Saeule.
		bool WasserFuellen(uint8_t* feld, int zlo, int zhi);
		// Blockwert wie das Spiel ihn ablegt: R, G, B auf 1..254 begrenzt (0 und 255 sind Markerfarben), Typ in Bit 24..31.
		uint32_t BlockFarbe(int r, int g, int b, int t);
		// Zone leeren: Spawns mit dem Destruktor des Spiels abbauen (Zone+0x18/+0x1C, hoechstens 4096), Spawnzaehler +0xA0
		// auf 0, Pflanzenliste +0x04 und Vektoren +0x0C/+0x24/+0x30/+0x3C/+0x48/+0x88 leeren, 1024 Zellenlisten (+0xAC)
		// leeren. Liefert die Zahl der abgebauten Spawns, -2 bei einem Fehler.
		int ZoneLeeren(void* zone);

		// ---- Oberflaeche aus der Zone ----
		// world_getColumnData 0x42F7E0 (stdcall): Zeiger auf den Block (x, y, z) einer Zone, Byte +3 = Typ; nullptr = nicht lesbar.
		// OHNE Absturzschutz (fehlt die Adresse im Server, loest der Aufruf eine Ausnahme aus); der Aufrufer schuetzt mit CW_TRY.
		uint8_t* VoxelDaten(void* zone, int x, int y, int z);
		// Oberste feste Lage einer Saeule direkt aus der Zone: ab Oberkante - 1 abwaerts (hoechstens 399 Bloecke) bis Typ & 0x1F != 0.
		// Wasser (Typ 2) oder nicht lesbar -> false. rgb (3 Byte) kann nullptr sein.
		bool ZoneOberflaeche(void* zone, int x, int y, int* z, uint8_t* typ, uint8_t* rgb);

		// ---- Bloecke der Welt (World::GetBlock / SetBlock ohne Zone) ----
		// Block lesen. false bei Luft (Typ 0), nicht geladen oder Fehler; sonst r, g, b und Typ gesetzt.
		bool BlockLesen(void* welt, int x, int y, int z, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& t);
		// Block setzen (Ergebnis des Spiels wird nicht ausgewertet). false nur bei einem Fehler.
		bool BlockSetzen(void* welt, int x, int y, int z, uint8_t r, uint8_t g, uint8_t b, uint8_t t);
		// Boden suchen: oberster Block mit Typ & typMaske != 0 in der Saeule (x, y), von zOben abwaerts bis zUnten (einschliesslich)
		// in Schritten von schritt. Liefert die Hoehe z, sonst keiner (auch bei einem Fehler).
		int ObersterBlock(void* welt, int x, int y, int zOben, int zUnten, int schritt = 1, int keiner = INT_MIN, int typMaske = 0xFF);

		// ---- Chunks (Mesh) ----
		// Chunks des Clients neu vermaschen lassen (needs_update = 1), deren Chunk-Koordinaten (Block / 32) im Bereich
		// cxLo..cxHi, cyLo..cyHi liegen (einschliesslich). Liefert die Zahl; 0 bei ungueltiger Chunkzahl (0 oder > 128) oder Fehler.
		int ChunksNeuMeshen(cube::GameController* gc, int cxLo, int cxHi, int cyLo, int cyHi);

		// ---- Weltsperren (jeweils mit Absturzschutz) ----
		void WeltSperren(void* welt);                // Weltsperre betreten (Fehler werden verschluckt)
		void WeltFreigeben(void* welt);              // Weltsperre verlassen
		void BlockSperren(void* welt);               // Blocksperre betreten
		void BlockFreigeben(void* welt);             // Blocksperre verlassen
		void BeideSperren(void* welt);               // erst Weltsperre, dann Blocksperre, in EINEM Schutzblock (Reihenfolge des Chunk-Threads)
		void BeideFreigeben(void* welt);             // erst Blocksperre, dann Weltsperre, in EINEM Schutzblock
		bool WeltBetreten(void* welt);               // Weltsperre betreten; false bei einem Fehler
		bool WeltVersuchen(void* welt);              // Weltsperre ohne Warten versuchen; true = erhalten, false = belegt oder Fehler
		void WeltVerlassen(void* welt);              // Weltsperre nach WeltBetreten/WeltVersuchen verlassen (Fehler werden verschluckt)

		// ---- Lage und Richtung ----
		// Modellpunkt (mx, my) eines Modells der Groesse sx x sy in Weltbloecke (Drehung wie placeStructure, rot & 3 = 0..3);
		// (ox, oy) ist die untere Ecke des gedrehten Modells in der Welt.
		void ModellZuWelt(int rot, int sx, int sy, int mx, int my, int ox, int oy, int* wx, int* wy);
		// Himmelsrichtung von (0, 0) nach (dx, dy) (+X = Ost, +Y = Nord) in 45-Grad-Sektoren: lang "Ost", "Nordost" ...,
		// kurz "O", "NO", "N", "NW", "W", "SW", "S", "SO".
		const char* Himmelsrichtung(int dx, int dy, bool kurz);
	}
}
