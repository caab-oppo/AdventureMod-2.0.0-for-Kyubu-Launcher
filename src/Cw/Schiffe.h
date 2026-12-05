#pragma once
// ============================================================================
// Cw/Schiffe.h -- Luftschiffe: die Luftschiff-Map einer Welt und die gemeinsame Flugrechnung.
//
// Die Luftschiffe einer Welt liegen in einer std::map<int64 GUID, AirshipObj*> (MSVC 2012, Zeiger auf den Kopfknoten bei
// World+0xC; im Client ist das GameController+0x2F0, weil die Welt bei gc+0x2E4 liegt). Knoten: +0 links, +8 rechts,
// +0xD Nil, Schluessel +0x10 (VORZEICHENBEHAFTET), Wert +0x18. Das Schiffsobjekt ist 0xA0 Byte gross: der 0x78-Kern
// (Schiffskern) liegt bei +0, die Position als 3 x int64 bei +0x80, die Drehung (float) bei +0x98.
// Die Zugriffe sind absturzsicher (CW_TRY) und liefern bei unlesbarem Speicher den genannten Ersatzwert. Nur im
// Spielthread bzw. im Server-Takt (Weltsperre) benutzen.
// Der zweite Teil ist die Flug- und Gelaenderechnung der Taxi-Luftschiffe (frueher doppelt in AirshipSpawner und Ships).
// Positionen in Weltpunkten (65536 je Block).
// ============================================================================
#include <cstdint>
#include <functional>
#include <windows.h>

namespace Cw {
	namespace Schiffe {
		const uint32_t kWeltMap = 0xC;               // World: Zeiger auf die Luftschiff-Map
		const uint32_t kObjektGroesse = 0xA0;        // Schiffsobjekt in Byte

		// 0x78-Kern eines Luftschiffs (Anfang des Schiffsobjekts)
#pragma pack(push, 1)
		struct Schiffskern {
			uint64_t GUID;
			uint32_t b1;
			uint32_t field_c;
			int64_t  posX, posY, posZ;
			float    velX, velY, velZ;
			float    rot;
			int64_t  stX, stY, stZ;
			float    pathrot;
			uint32_t field_54;
			int64_t  tgX, tgY, tgZ;
			uint8_t  flight_stage;
			uint8_t  u1, u2, u3;
			uint32_t b2;
		};
#pragma pack(pop)
		typedef char pruefe_schiffskern_groesse[(sizeof(Schiffskern) == 0x78) ? 1 : -1];

		// ---- Luftschiff-Map ----
		// Schiff per GUID (binaere Suche, hoechstens 64 Ebenen); nullptr = nicht gefunden, Welt nullptr oder Map unlesbar.
		uint8_t* Finde(const void* welt, uint64_t guid);
		// Schiff anlegen wie das Spiel (Server.exe 0x535892..0x5358E7): Objekt 0xA0 Byte neu, Konstruktor, Kern + Position + Drehung
		// eintragen, dann ueber map operator[] unter k->GUID einhaengen. 0 = ok, -1 = Speicher 0, -2 = Map-Platz 0, -3 = Ausnahme.
		// Die Funktionen des Spiels muessen vorhanden sein (Verfuegbar), sonst -3. Prueft NICHT, ob die GUID schon vorkommt.
		int Einfuegen(void* welt, const Schiffskern* k);
		// Kern, Position (+0x80) und Drehung (+0x98) in ein lebendes Schiffsobjekt schreiben. 0 = ok, -4 = Ausnahme.
		int Aktualisieren(uint8_t* obj, const Schiffskern* k);
		// Aktualisieren, wenn das Schiff (GUID des Kerns) schon in der Map steht, sonst Einfuegen.
		// 0 = aktualisiert, 1 = neu eingefuegt, < 0 = Fehler von Aktualisieren/Einfuegen.
		int Eintragen(void* welt, const Schiffskern* k);
		// Sind new (0x68D668), Konstruktor (0x466510) und map operator[] (0x468AD0) im laufenden Programm vorhanden?
		// Die Laufzeitadressen werden (auch bei false) in die Ausgaben geschrieben, soweit diese nicht nullptr sind.
		bool Verfuegbar(void** neu = nullptr, void** konstruktor = nullptr, void** operatorIndex = nullptr);
		// Sieht die Map plausibel aus (Kopf und Wurzel gueltige Zeiger, Nil-Byte der Wurzel lesbar)? Kein Zugriff bei Fehler.
		bool MapGueltig(const void* welt);
		// Alle Schiffe der Map (Vorordnung, rechter Teilbaum vor dem linken; hoechstens 512 Knoten, Stapel 64). f bekommt
		// GUID (Schluessel) und Objektzeiger. Eine Ausnahme im Speicher oder in f beendet den Durchlauf, bisherige Aufrufe bleiben.
		void Durchlauf(const void* welt, const std::function<void(uint64_t guid, uint8_t* obj)>& f);

		// ---- Flug der Taxi-Luftschiffe ----
		const double kTempoBps = 13.0;               // Reisetempo (Bloecke/Sekunde)
		const double kDrehRadProS = 0.6;             // Einlenken
		const double kFlughoeheBlk = 35.0;           // Flughoehe (relativ zum Dock bzw. Spieler)
		const double kStarthoeheBlk = 25.0;          // Starthoehe ueber dem Dock bzw. Spieler
		const double kAndockhoeheBlk = 5.0;          // Absinkziel ueber dem Dock (Deck ~ Spielerhoehe)
		const double kSinkBps = 8.0;                 // vertikales Anlegetempo
		const int    kBodenFreiBlk = 34;             // Freihoehe ueber dem Boden (der Rumpf haengt herunter)
		const int    kSpaehHochBlk = 80;             // Gipfel bis so weit UEBER dem Schiff suchen
		const int    kSpaehTiefBlk = 100;            // Boden bis so weit UNTER dem Schiff suchen
		const int    kSpaehSchritt = 5;              // Abtastschritt (Bloecke)
		const double kFolgeMaxBps = 22.0;            // groesstes Steig-/Sinktempo beim Folgen
		const double kSteigTau = 0.40;               // Zielhoehe steigt schnell (Gipfel freimachen)
		const double kSinkTau = 2.50;                // Zielhoehe sinkt langsam (glatter Bogen)

		// Kern eines frisch an ein Dock gesetzten Schiffes (alles 0 ausser GUID und Lage): Position = Dock + kStarthoeheBlk,
		// Drehung 0, flight_stage 3, Start- und Zielpunkt gleich der Position. Dock in Weltpunkten.
		Schiffskern AmDock(uint64_t guid, int64_t dockX, int64_t dockY, int64_t dockZ);
		// Ein Schritt des Anlegens: horizontal zum Anlegepunkt einschwenken (Tempo kTempoBps * 0.6, Drehung zur Fahrtrichtung),
		// vertikal mit kSinkBps annaehern, Geschwindigkeit 0. true = Anlegepunkt erreicht (horizontal und vertikal).
		bool Anflug(Schiffskern& a, int64_t boardX, int64_t boardY, int64_t boardZ, double dts);
		// Zielhoehe aus dem Gelaende: hoechster Boden unter dem Schiff und voraus (10 Abtastpunkte) + kBodenFreiBlk.
		// Kein Boden gefunden -> fallbackZ. heading in Radiant.
		int64_t GelaendeZ(void* welt, int64_t posX, int64_t posY, int64_t posZ, double heading, int64_t fallbackZ);
		// Ein Schritt der Geländefolge (nach dem Wegfinder-Schritt): Rohziel alle 200 ms neu abtasten (letzteAbtastung = Zeit
		// der letzten Abtastung, jetzt = GetTickCount()), Zielhoehe glaetten, a.posZ weich nachfuehren (dts hoechstens 0.1 s).
		void Gelaendefolge(void* welt, Schiffskern& a, double heading, int64_t& zielZ, int64_t& rohZielZ,
			DWORD& letzteAbtastung, DWORD jetzt, double dts);
		// Ankunft am Zieldorf (tgtX/tgtY in Weltpunkten): naeher als 40 Bloecke -> true und der Anlegepunkt am Steg auf der
		// +X-Seite des Zielturms (31 Bloecke) in boardX/Y/Z (Z = Oberflaeche + 6 Bloecke, ohne Boden 20 Bloecke unter dem Schiff).
		bool Ankunft(void* welt, int64_t tgtX, int64_t tgtY, const Schiffskern& a, int64_t* boardX, int64_t* boardY, int64_t* boardZ);
		// Kern fuer die native Interpolation ruhig halten: pathrot = rot, flight_stage 3, Start- und Zielpunkt = Position.
		void Ruhig(Schiffskern& a);
	}
}
