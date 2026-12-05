#pragma once
// ============================================================================
// Cw/Spiel.h -- kleine, oft gebrauchte Zugriffe auf das Spiel und Hilfen ohne
// Spielbezug. Was mehrere Bausteine brauchen, steht EINMAL hier.
// Alle Zugriffe sind absturzsicher und liefern bei unlesbarem Speicher einen
// neutralen Wert.
// ============================================================================
#include <cstdint>
#include <string>
#include <cwchar>

namespace cube { class GameController; }

namespace Cw {
	// ---- ohne Spielbezug ----
	std::string Trim(const std::string& s);           // Leerzeichen, Tabulatoren, Zeilenenden an beiden Enden entfernen
	int FloorDiv(int a, int b);                       // ganzzahlige Division, rundet nach unten (auch negativ)
	// Mod-Chatzeilen enden mit '\n' (das Spiel haengt sonst die naechste Meldung an dieselbe Zeile).
	const wchar_t* ChatZeilenEnde(const wchar_t* in, wchar_t* buf, size_t cap);

	namespace Spiel {
		const uint32_t kGcWorld = 0x2E4;              // GameController -> World
		const uint32_t kWorldUserSeed = 0x800164;     // World::m_seed (eingegebener Samen)
		const uint32_t kWorldGenSeed = 0x800188;      // World::m_generationSeed (0..32767)

		// Zeile in Farbe (r, g, b) in den Chat des Spiels (ChatWidget::printMessage 0x43AB30). Nur Client.
		void Chat(cube::GameController* gc, const wchar_t* text, float r, float g, float b);
		// Level des lokalen Spielers (Kreatur +0x190), mindestens 1.
		int SpielerLevel(const cube::GameController* gc);
		// Samen der Welt: Erzeugungssamen (Dateien je Welt, Zufall der Bausteine) und eingegebener Samen.
		uint32_t ErzeugungsSamen(const void* world);
		uint32_t ErzeugungsSamenGc(const void* gc);
		uint32_t SpielerSamen(const void* world);

		// ---- Speicher des Spiels ----
		// Was das Spiel selbst wieder freigibt (Kataloge, Sprechblasen-Listen), muss mit DESSEN Allokator angelegt werden:
		// operator new 0x68D668 (Thunk auf MSVCR110 ??2) und operator delete 0x68D66E.
		// Keine Pruefung und kein Absturzschutz: fehlt die Adresse (Server), loest der Aufruf eine Ausnahme aus; der
		// Aufrufer schuetzt sich mit CW_TRY. Nullzeiger bei erschoepftem Speicher moeglich.
		void* Neu(size_t n);
		void Loesche(void* p);
		// delete[] des Spiels: Zeiger aus der Importtabelle (IAT 0x6FC450, msvcr110), fuer Puffer, die das Spiel mit new[] kennt.
		void LoescheFeld(void* p);

		// ---- Zeichenketten des Spiels (MSVC-2012-std::wstring, 0x18 Byte, hier als rohe Bytes) ----
		// Ohne Absturzschutz und ohne Pruefung der Adressen (wie die frueheren Einzelaufrufe); Aufrufer schuetzt mit CW_TRY.
		// WStrBauen: Konstruktor 0x40EB60 auf Speicher OHNE gueltige Zeichenkette (z. B. null gesetzter Puffer).
		// WStrFreigeben: Destruktor 0x593E50. WStrSetzen: erst Destruktor, dann Konstruktor (vorhandene Zeichenkette ersetzen).
		void WStrBauen(void* ziel, const wchar_t* text);
		void WStrFreigeben(void* ziel);
		void WStrSetzen(void* ziel, const wchar_t* text);
	}
}
