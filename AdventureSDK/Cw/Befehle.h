#pragma once
// ============================================================================
// Cw/Befehle.h -- gemeinsamer Chatbefehls-Verteiler des Clients.
//
// Ein einziger Hook auf GameController::handleKeyDown (0x47E1B0) liest bei Enter die offene Chatzeile und fragt die
// angemeldeten Behandler in der Reihenfolge der Anmeldung. Liefert einer true, ist die Zeile verschluckt: die Chatzeile
// wird geleert und geschlossen, das Spiel sieht die Eingabe nie (nichts wird gesendet, kein Spielbefehl wie /connect).
// Liefern alle false, laeuft die Zeile wie bisher durch das Spiel.
//
// Zusaetzlich (neu, nicht im Original): Tab vervollstaendigt Befehlsnamen. Siehe Befehle.cpp (dort auch die
// Disassembly-Ergebnisse zu Taste 9, Zeicheneingabe und Schreibmarke des ChatWidgets).
//
// Nur Client (Cube.exe). In Server.exe tut Installiere() nichts und liefert false.
// ============================================================================
#include <cstdint>

namespace cube { class GameController; }

namespace Cw {
	namespace Befehle {
		// Behandler: zeile = Text der Chatzeile (nullterminiert, hoechstens kZeileMax - 1 Zeichen). true = Zeile verschlucken.
		// Laeuft im Spielthread (Tastenbehandlung), unter Absturzschutz: ein Absturz im Behandler zaehlt als "nicht behandelt".
		typedef bool (*Behandler)(cube::GameController* gc, const wchar_t* zeile);

		const int kZeileMax = 1024;

		// Befehl anmelden. name z. B. L"/tp" (fuer Tab; Gross/Klein wie getippt), syntax = Hinweiszeile fuer Tab (z. B.
		// L"/tp <x> <y> <z>"), fn = Behandler (darf mehrfach unter verschiedenen Namen angemeldet werden: je Tastendruck wird
		// derselbe Behandler hoechstens einmal gefragt). fn = nullptr: nur Name und Syntax fuer Tab (Alias).
		// Die Reihenfolge der Anmeldung ist die Reihenfolge der Fragen. Installiert beim ersten Aufruf den Hook (Wiederholung
		// bis es gelingt). Rueckgabe: Hook steht.
		// aktiv (optional): Zeiger auf einen Schalter, der bei jedem Tastendruck gelesen wird. Steht er auf false, ist der
		// Befehl abgeschaltet: der Behandler wird nicht gefragt (die Zeile geht normal durch) und der Name fehlt in Tab
		// (Vervollstaendigung, Trefferliste, Syntaxhinweis). nullptr = immer aktiv. Der Zeiger muss bis Prozessende gelten.
		bool Melde(const wchar_t* name, const wchar_t* syntax, Behandler fn, const volatile bool* aktiv = nullptr);
		bool Installiere();                   // Hook setzen (mehrfach aufrufbar); false = nicht moeglich (Server, Bytes passen nicht)
		int  Anzahl();                        // Zahl der angemeldeten Befehle

		// Tastenhoerer (neu 2026-12-01): fn(gc, key) wird bei JEDEM WM_KEYDOWN des Spiels gerufen, im Hook auf handleKeyDown VOR allen
		// Pruefungen des Spiels, also auch bei offenem Herstellfenster, Menues, Fokus-Widget und Chatzeile. key = Windows-Tastencode (Byte,
		// wie das Spiel ihn bekommt; Selbstwiederholung der gehaltenen Taste kommt als weitere Aufrufe). Laeuft im Spielthread unter
		// Absturzschutz und muss kurz sein (nur Merker setzen, nichts am Spiel veraendern). Unabhaengig von GetAsyncKeyState. Hoechstens 8.
		typedef void (*TastenHoerer)(cube::GameController* gc, unsigned char key);
		bool MeldeTaste(TastenHoerer fn);     // legt den Hook bei Bedarf an; Rueckgabe: Hook steht

		// ---- Chatzeile (ChatWidget bei GC+0x800A14) ----
		// Aktiv = Chatzeile offen (ChatWidget+0x180 != 0). ChatZeileLesen liefert false, wenn sie nicht offen ist.
		bool ChatOffen(const cube::GameController* gc);
		bool ChatZeileLesen(const cube::GameController* gc, wchar_t* out, int cap);
		// Text setzen, Schreibmarke ans Ende (Position = Laenge, keine Markierung).
		bool ChatZeileSetzen(cube::GameController* gc, const wchar_t* text);
		// Zeile leeren und schliessen (wie das Spiel nach /connect: 0x47E6BF..0x47E6F5).
		void ChatZeileSchliessen(cube::GameController* gc);

		// Ausgabe OHNE angehaengtes '\n' (Cw::Spiel::Chat haengt eins an). Nachfolgende Teile stehen in derselben Chatzeile,
		// solange kein '\n' kommt. Farbe r, g, b je 0..1 (Alpha ignoriert das Spiel).
		void ChatRoh(cube::GameController* gc, const wchar_t* text, float r, float g, float b);
	}
}
