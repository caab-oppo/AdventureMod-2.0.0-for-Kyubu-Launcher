#pragma once
// ============================================================================
// Cw/Wesen.h -- Zugriffe auf Wesen (cube::Creature) und die Wesen-Map einer Welt.
//
// Die Wesen einer Welt liegen in einer std::map<int64 GUID, Creature*> (MSVC 2012,
// Kopfknoten bei World+4). Knoten: +0 links, +4 Eltern, +8 rechts, +0xD Nil,
// Schluessel +0x10 (VORZEICHENBEHAFTET, Vergleich 0x477D90), Wert +0x18.
// Mod-GUIDs 0xCAFECAFE........ sind deshalb negativ.
// Alle Zugriffe sind absturzsicher und liefern bei unlesbarem Speicher einen
// neutralen Wert. Nur im Spielthread bzw. im Server-Takt benutzen.
// Kreaturfelder: +0x08 GUID, +0x10/+0x18/+0x20 Position (int64, 65536 je Block),
// +0x34/+0x38/+0x3C Geschwindigkeit, +0x16C Leben, +0x170 Mana (0..1).
// ============================================================================
#include <cstdint>
#include <functional>
#include <string>

namespace Cw {
	namespace Wesen {
		// ---- Wesen-Map einer Welt ----
		// Wesen per GUID (binaere Suche, hoechstens 64 Ebenen); nullptr = nicht gefunden oder Map unlesbar.
		uint8_t* Finde(const void* welt, uint64_t guid);
		// Alle Wesen der Welt der Reihe nach (aufsteigende GUIDs, ueber die Elternzeiger). c kann nullptr sein.
		void Jedes(void* welt, const std::function<void(int64_t id, uint8_t* creature)>& f);
		// Alle Wesen der Welt der Reihe nach mit festem Stapel (hoechstens maxKnoten Knoten); f liefert false = Durchlauf beenden.
		// Eine Ausnahme im Speicher oder in f beendet den Durchlauf, bisherige Ergebnisse bleiben.
		void Durchlauf(void* welt, const std::function<bool(int64_t id, uint8_t* creature)>& f, int maxKnoten = 8192);

		// ---- Position und Zustand eines Wesens ----
		// Position in Weltpunkten lesen (65536 je Block). false = Wesen nullptr oder unlesbar.
		bool Pos(const void* c, int64_t* x, int64_t* y, int64_t* z);
		// Position schreiben. false = Wesen nullptr oder nicht schreibbar.
		bool SetzePos(void* c, int64_t x, int64_t y, int64_t z);
		// Position schreiben und die Geschwindigkeit (+0x34/+0x38/+0x3C) auf 0 setzen (Versetzen, auch des Spielers).
		bool Versetze(void* c, int64_t x, int64_t y, int64_t z);
		// Leben auf das Maximum (Spielfunktion 0x444DB0, nur bei Maximum > 0) und Mana auf 1.0 setzen.
		bool LebenManaVoll(void* c);

		// ---- einfache Felder (vorgabe bei nullptr oder unlesbarem Speicher) ----
		uint64_t Guid(const void* c, uint64_t vorgabe = 0);        // +0x08
		float Hp(const void* c, float vorgabe = 0.0f);             // +0x16C
		int Rasse(const void* c, int vorgabe = -1);                // +0x64

		// ---- Namen (2026-12-01) ----
		// Eigenname des Wesens, so wie ihn das Spiel speichert und im Chat benutzt (EntityData::name, Kreatur+0x1168,
		// char[16]). Leer, wenn das Wesen keinen Eigennamen hat (die meisten Monster) oder der Speicher unlesbar ist.
		std::string Eigenname(const void* c);
		// Rassenname aus der Namenstabelle des Spiels (GameController+0x2E4+0x800104, std::map<int, wstring>; dieselbe
		// Tabelle liest die Anzeige "Wesen anschauen" ueber 0x59AA60). Enthaelt auch Namen eigener Rassen. Leer = unbekannt.
		std::string Rassenname(const void* gc, int rasse);
		// Vom Spiel erzeugter Name eines NPC oder Bosses (Cube.exe 0x5A0ED0 aus GUID und Rasse), nur Client.
		std::string ErzeugterName(const void* gc, uint32_t guidLow, int rasse);
		// Name, wie ihn das Namensschild des Spiels zeigt: Eigenname; sonst bei Bossen und ansprechbaren NPCs der erzeugte
		// Name; sonst der Rassenname. Leer, wenn nichts davon lesbar ist.
		std::string Name(const void* gc, const void* c);
		// Dasselbe ueber die GUID in der Welt des Spielers (GameController+0x2E4 = Welt). Leer = Wesen nicht geladen.
		std::string NameVonGuid(const void* gc, uint64_t guid);
	}
}
