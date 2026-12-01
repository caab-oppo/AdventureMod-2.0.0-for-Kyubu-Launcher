#pragma once
//
// Showcase.h -- Testwelt "0033" (2026-11-10)
// ---------------------------------------------------------------
// Eine Welt mit dem Seed 33 (beim Erstellen "0033" eingeben) ist flach (Gras auf Hoehe 40, Wege an den Zonenraendern)
// und zeigt ALLE Bauwerke und Dungeons des Mods, jedes mit einem Namensschild davor (Buchstaben aus Bloecken, zwei
// Laternen). Am Weltspawn steht die Titeltafel, die Bauwerke liegen in Reihen zu fuenf Zonen nach Norden (+y).
// Entsteht mit der Zone (BiomeMod::Hook_SunCall, Zonen-Thread) -- also auch im Server. Ein Platz = eine Zone; grosse
// Bauwerke (Bergdorf, Dungeons, Mutterbaum, Festung, Titanen-Bauten) allein, kleine zu viert.
//
#include "Cw.h"
#include <string>
#include <vector>

namespace Showcase {
	bool IsShowcase(const void* world);                                   // Seed (World+0x800164) == 33
	void ZoneSEH(const void* world, void* zone, int zx, int zy);           // ganze Zone bauen (Zonen-Thread)
	struct Entry { std::string name; int zx, zy, x, y; };
	std::vector<Entry> List();                                            // Platz je Bauwerk (fuer LAB / Teleport)
	std::string Status();
}
