#pragma once
//
// AetherLab.h -- LAB-Reiter "Aether" (2026-11-03)
// ---------------------------------------------------------------
// Verfolgen: Lage der Himmelswelt (Abstand, Richtung), bekannte Portale, Bronze-Dungeon, Mobs um den Spieler.
// Aendern: alle Werte aus Strukturen\Aether\aether.cfg (Uebernehmen = sofort, Speichern = in die Datei).
// Testen: Teleport zur Himmelswelt / zum Dungeon / zum naechsten Portal / zurueck, Testportal und Testmob 40 Bloecke
// vor dem Spieler, Dungeon zuruecksetzen, Mobs entfernen. Die Befehle laufen im naechsten Bild auf dem Spielthread.
//
#include <windows.h>

namespace AetherLab {
	void SetFonts(HFONT normal, HFONT bold);
	void RegisterClasses(HINSTANCE hi);              // "CWLabAether"
}
