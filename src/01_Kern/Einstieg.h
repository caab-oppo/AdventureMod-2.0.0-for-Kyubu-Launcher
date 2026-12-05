#pragma once
// Einstieg.h -- Start des AdventureMod (Einstieg.cpp) und gemeinsame Zustaende fuer den Spieltakt.
#include <cstdint>
bool Entwicklung();                                         // Option "entwicklung" (kyubu\config\adventuremod.toml)
void Spieltakt(void* device, uint32_t breite, uint32_t hoehe);   // Spieltakt.cpp, jedes Bild
void AdventureMain_ToggleTracking();                        // [F9]-Anzeige (auch vom LAB-Fenster)
