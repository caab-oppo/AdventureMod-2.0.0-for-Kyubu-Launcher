#pragma once
// ============================================================================
// Cw/Hilfen.h -- kleine, oft gebrauchte Bausteine ohne eigenes Thema:
//   Sperre        kritischer Abschnitt mit Halter (statt eigener Cs()/Lock je Baustein)
//   Lies/Schreib  absturzsichere Speicherzugriffe auf Spielspeicher
//   Dateien       Dateinamen eines Ordners, Ordnerbaum durchlaufen, Schluessel=Wert-Dateien lesen, Text zerlegen
//   Drossel       "hoechstens alle n ms" fuer Takte
//   Spieler       lokaler Spieler, Position (Weltpunkte und Bloecke), Chat mit std::string
// ============================================================================
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include <windows.h>
#include "Seh.h"

namespace cube { class GameController; }

namespace Cw {
	// ---- Sperre ----
	// static Cw::Sperre g_sperre;  ...  { Cw::Sperre::Halter h(g_sperre); ... }
	class Sperre {
	public:
		Sperre() { InitializeCriticalSection(&m_cs); }
		~Sperre() {}   // bewusst nicht freigegeben: Fensterthreads koennen beim Beenden noch sperren
		Sperre(const Sperre&) = delete;
		Sperre& operator=(const Sperre&) = delete;
		void Lock() { EnterCriticalSection(&m_cs); }
		void Unlock() { LeaveCriticalSection(&m_cs); }
		struct Halter {
			Sperre& s;
			explicit Halter(Sperre& x) : s(x) { s.Lock(); }
			~Halter() { s.Unlock(); }
		};
	private:
		CRITICAL_SECTION m_cs;
	};

	// ---- Speicher (absturzsicher) ----
	bool LiesRoh(const void* adresse, void* ziel, size_t n);           // false = nicht lesbar
	bool SchreibRoh(void* adresse, const void* quelle, size_t n);      // false = nicht schreibbar (kein Seitenschutz-Wechsel)
	template <class T> inline bool Lies(const void* adresse, T& out) { return LiesRoh(adresse, &out, sizeof(T)); }
	template <class T> inline T LiesOder(const void* adresse, T vorgabe) { T v; return LiesRoh(adresse, &v, sizeof(T)) ? v : vorgabe; }
	template <class T> inline T LiesFeld(const void* basis, uint32_t versatz, T vorgabe) {
		return basis ? LiesOder<T>((const uint8_t*)basis + versatz, vorgabe) : vorgabe;
	}
	template <class T> inline bool Schreib(void* adresse, const T& v) { return SchreibRoh(adresse, &v, sizeof(T)); }
	// Zeiger im Feld (basis + versatz) lesen; nullptr bei basis nullptr oder unlesbarem Speicher. Mit Absturzschutz je Aufruf.
	inline uint8_t* LiesZeiger(const void* basis, uint32_t versatz) { return LiesFeld<uint8_t*>(basis, versatz, nullptr); }

	// ---- Dateien und Text ----
	std::vector<std::string> Dateien(const std::string& ordner, const char* muster = "*.*");   // nur Namen, ohne Unterordner
	std::vector<std::string> Teile(const std::string& s, char trenner);                        // leere Teile bleiben erhalten
	std::wstring Breit(const std::string& s);                                                  // Systemcodepage -> UTF-16
	// Wie MultiByteToWideChar(CP_ACP, 0, s, -1, puffer, maxZeichen) in einen mit 0 gefuellten Puffer von maxZeichen + 1 Zeichen:
	// zu langer Text wird vom System gekuerzt (oder bleibt leer, wenn es nichts schreibt); das Ergebnis endet am ersten 0-Zeichen.
	std::wstring Breit(const std::string& s, int maxZeichen);
	// Endet der Dateiname (ohne Gross/Klein) auf endung (z. B. ".mob")? Nur wahr, wenn er LAENGER als die Endung ist.
	bool EndetAuf(const std::string& name, const char* endung);
	// Ordnerbaum durchlaufen, in der Reihenfolge des Dateisystems (FindFirstFile): Dateien werden f(pfad, name) uebergeben
	// (pfad = ordner + "\\" + Unterordner ... + "\\" + name), ein Unterordner wird sofort beim Antreffen durchlaufen.
	// Ordner in ohneOrdner (ohne Gross/Klein) werden ausgelassen; Ordner tiefer als maxTiefe (Start = 0) werden nicht gelesen.
	// f liefert false = Durchlauf sofort beenden. Rueckgabe: false, wenn f den Durchlauf beendet hat. Kein Absturzschutz.
	bool DateienRekursiv(const std::string& ordner, int maxTiefe, const std::vector<std::string>& ohneOrdner,
		const std::function<bool(const std::string& pfad, const std::string& name)>& f);
	// Datei Zeile fuer Zeile als Schluessel=Wert lesen. false = Datei nicht lesbar (f wird dann nie gerufen).
	// trimmen = false: Zeilenende '\r' wird entfernt, Zeilen ohne '=' oder mit '#' an erster Stelle entfallen, Schluessel und Wert
	//   bleiben unveraendert. trimmen = true: Zeile wird zuerst mit Cw::Trim bereinigt, leere und '#'-Zeilen entfallen, Schluessel
	//   und Wert werden ebenfalls getrimmt.
	bool SchluesselWerte(const std::string& datei, const std::function<void(const std::string& schluessel, const std::string& wert)>& f, bool trimmen);

	// Drossel fuer Takte: static Cw::Drossel d;  if (!d.Bereit(1000)) return;   (hoechstens einmal je 1000 ms; GetTickCount, Start bei 0)
	struct Drossel {
		DWORD letzte = 0;
		bool Bereit(DWORD abstandMs) { const DWORD jetzt = GetTickCount(); if (jetzt - letzte < abstandMs) return false; letzte = jetzt; return true; }
	};

	namespace Spiel {
		// Lokaler Spieler (GameController::local_player), nullptr ohne Spieler (Server, Menue) oder bei unlesbarem Speicher.
		uint8_t* Spieler(const cube::GameController* gc);
		// Position des lokalen Spielers in Weltpunkten (65536 je Block, Kreatur +0x10/+0x18/+0x20).
		bool SpielerPos(const cube::GameController* gc, int64_t* x, int64_t* y, int64_t* z);
		// Position in Bloecken (Weltpunkte >> 16).
		bool SpielerBlock(const cube::GameController* gc, int* x, int* y, int* z);
		// Chatzeile aus std::string (Systemcodepage), Farbe r/g/b.
		void ChatText(cube::GameController* gc, const std::string& s, float r, float g, float b);
	}
}
