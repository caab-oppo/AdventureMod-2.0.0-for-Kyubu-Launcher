#pragma once
//
// InventorySort.h -- Rucksack nach Art ordnen (2026-11-10)
// ---------------------------------------------------------------
// Beim OEFFNEN des Rucksacks werden die Gegenstaende jeder Seite nach Art gruppiert: Waffen, Brust, Haende, Fuesse,
// Schultern, Amulette, Ringe, danach alle uebrigen Arten; innerhalb einer Art nach Unterart, sonst bleibt die
// Reihenfolge (stabil). Leere Plaetze ans Ende. Anders als CubeWorld-Mods-TR inventory_sort (reine Anzeige mit
// Ueberschriften) ordnet dieser Baustein die ECHTEN Plaetze um -- nur beim Oeffnen, damit sich nichts unter dem
// Mauszeiger verschiebt. Nicht beim Handeln, nicht mit einem Gegenstand in der Hand, nicht im Mehrspielermodus.
// Belege (am eigenen Cube.exe / Infinite-Cubes, Fakten aus CubeWorld-Mods-TR SOURCES.md):
//   Inventar Kreatur+0x11DC = std::vector<std::vector<Zelle>> (je 12 Byte), Zelle 0x11C = { int Anzahl; Item 0x118 },
//   Gegenstand in der Hand: Kreatur+0x11E8 (Anzahl), Rucksack-Widget GC+0x800954 (Maus ueber +0x184/+0x188),
//   Rucksack-Knoten GC+0x8008BC (sichtbar: Knoten+0x3C -> +0x68 Index, +0x94 Tabelle), Haendlerfenster GC+0x8008C4,
//   Mehrspieler GC+0x8009B0. Schalter "inventar_sortieren" (Vorgabe an).
//
#include "Cw.h"
#include <string>

namespace InventorySort {
	void Tick(cube::GameController* gc);          // Spielthread (je Bild)
	int  SortNow(cube::GameController* gc);       // sofort ordnen; Rueckgabe: verschobene Plaetze (-1 = nicht moeglich)
	std::string Status();
}
