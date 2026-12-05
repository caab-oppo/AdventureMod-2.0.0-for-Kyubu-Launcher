#pragma once
// ============================================================================
// Cw/Oberflaeche.h -- Widget-Knoten des Spiels (plasma::Node, Infinite-Cubes alpha/plasma) und ihre Aufrufe.
//
// Aufbau eines Knotens (32 Bit): Name (std::wstring) +0x0C, Kinder (std::list<Node*>) +0x2C, Lage-Objekt (Transformation) +0x38,
// Anzeige-Objekt +0x3C, Widget +0x40, Flags +0xC8 (Bit 2 = hidden).
//   Lage-Objekt t = *(Knoten+0x38): Index t+0x68, Tabelle t+0x94 (je Index 2 float x, y), Aktualisierung t->vtbl[1](1).
//   Anzeige-Objekt d = *(Knoten+0x3C): Index d+0x68, Sichtbarkeitstabelle d+0x94 (je Index ein int, 0 = unsichtbar).
//   Liste der Kinder: Kopf = *(Knoten+0x2C); Listenknoten: next +0, Wert +8; Ende = Kopf.
// Wo unten "ohne Absturzschutz" steht, laeuft der Aufruf wie die fruehere Einzelkopie ungeschuetzt; der Aufrufer schuetzt
// sich mit CW_TRY (ein Fehler bricht dann wie frueher den ganzen Schutzblock ab). Nur im Spielthread benutzen, nur Client.
// ============================================================================
#include <cstdint>

namespace Cw {
	namespace Ui {
		// ---- Knoten lesen ----
		// Zeiger auf die Position (2 float x, y) in der Tabelle des Lage-Objekts; nullptr bei fehlendem Lage-Objekt, fehlender Tabelle
		// oder Index ausserhalb 0..maxIndex. Ohne Absturzschutz.
		float* KnotenPos(const void* knoten, int maxIndex = 4095);
		// Position setzen und das Lage-Objekt aktualisieren (vtbl[1](1)). false = keine Position (dann nichts geschrieben).
		// Ohne Absturzschutz.
		bool KnotenSetzePos(void* knoten, float x, float y, int maxIndex = 4095);
		// Sichtbarkeit lesen (Anzeige-Objekt, Index 0..255). false = nicht lesbar oder kein Anzeige-Objekt (sichtbar bleibt dann
		// unveraendert); sonst *sichtbar = Tabellenwert != 0. Mit Absturzschutz.
		bool KnotenSichtbar(const void* knoten, bool* sichtbar);
		// Heisst der Knoten genau so (Laenge und Zeichen, mit Kurz- und Langform der MSVC-Zeichenkette)? Ohne Absturzschutz.
		bool NameIst(const void* knoten, const wchar_t* name);
		// Kinder eines Knotens in out (hoechstens maxN); liefert die Zahl, 0 ohne Liste. Ohne Absturzschutz.
		int Kinder(const void* knoten, uint8_t** out, int maxN);
		// Knoten mit Namen: erst der Knoten selbst, dann rekursiv seine Kinder (hoechstens 32 je Knoten, Tiefe bis maxTiefe).
		// Jede Ebene ist einzeln geschuetzt: ein Fehler beendet nur diese Ebene (die Suche geht bei den Geschwistern weiter).
		// nullptr = nicht gefunden.
		uint8_t* FindeKnoten(const void* knoten, const wchar_t* name, int maxTiefe = 5);

		// ---- Aufrufe des Spiels (alle ohne Absturzschutz und ohne Pruefung der Zeiger) ----
		// Klon einer Vorlage unter einem Eltern-Knoten (0x6326D0).
		void* Klon(void* vorlage, void* eltern);
		// Knoten ein-/ausblenden (0x411A90): v = 1 sichtbar, 0 unsichtbar.
		void SetzeSichtbar(void* knoten, int v);
		// Text des Knotens setzen (Node::setText 0x636AD0); die Zeichenkette baut und gibt das SDK frei.
		void SetzeText(void* knoten, const wchar_t* text);
		// Text eines benannten Kinds setzen (Node::setText mit Name 0x636A00, rekursiv). MIT Absturzschutz (bei einem Fehler
		// bleibt es dort stehen, die beiden Zeichenketten werden dann nicht freigegeben).
		void SetzeTextNamens(void* knoten, const wchar_t* name, const wchar_t* text);
		// Liegt die Maus auf dem Element (0x6294C0 am Widget bzw. Element)? element nicht nullptr.
		bool ElementUeber(void* element);
	}
}
