#pragma once
//
// Bergdorf.h -- Bergdorf, das MIT DER ZONE entsteht (2026-11-09)
// ---------------------------------------------------------------
// Ersetzt den alten Live-Bau aus MountainVillage.cpp (SetBlock-Queue in der Naehe des Spielers: das Dorf "erschien").
// Jetzt wie die Elfenstadt (City.cpp): BiomeMod::Hook_SunCall -> ZonePlaceAll -> Bergdorf::ZoneStamp, im Zonen-Thread,
// in die noch unveroeffentlichte Zone, vor dem Sonnenlicht und vor dem nativen Ortsindex. Ablauf:
//   1. Standort: dasselbe Raster wie bisher (MountainVillage: 44 x 44 Zonen, +-2 Versatz), Dorfmitte = Zonenmitte.
//   2. Terrasse: Saeulen direkt neu geschrieben (Field +0x10 baseZ, +0x14 groundZ, +0x18 Bloecke, +0x1C Anzahl --
//      Infinite-Cubes include/cube/Field.h). Innen eben auf der Median-Hoehe, Stuetzmauer mit Bruestung, aussen
//      weicher Uebergang. Gassen und Platz als Strassenpflaster (Blocktyp 11, wie generateZone).
//   3. Eigene Haeuser (Lab::Structure, Markerfarben -> native Tueren/Fenster/Laternen/Moebel ueber placeStructure,
//      Kultur 1): Berghaeuser (Stein unten, Holz oben, Balkon, Satteldach), Gasthaus, Schmiede, Laden.
//   4. Grosse Landeplattform (36 x 36, 20 Bloecke ueber dem Dorf) auf Steinpfeilern, Treppe, Gelaender, Laternen,
//      Ankermast. Das Luftschiff-Taxi bekommt den Posten auf dem Deck (AirshipTaxi::AddLandingPost).
//   5. Objekte (Marktstaende, Strassenlaternen, Faesser, Kisten, Amboss/Esse/Werkbank), Blumen, Tannen, Brunnen.
//   Spielthread (Tick): Taxi-Posten, Bewohner, Haendler, feindliche Wesen fernhalten (City::AddGuardCircle).
//
#include "Cw.h"
#include "09_Lab/LabStructure.h"
#include <string>
#include <cstdint>

namespace Bergdorf {
	// Zonen-Thread. world = World*, allowed = Biom-Filter (BiomeMod VillageFilterFn). true = Dorf gestempelt.
	bool ZoneStamp(const void* world, void* zone, int zx, int zy, bool allowed);
	// Mitte der Landeplattform des Dorfs in Zone (vzx, vzy) -- nur aus dem Seed, ohne geladene Zone (Taxi-Ziel).
	void PlatformCenter(const void* world, int vzx, int vzy, int* x, int* y);
	bool Built(int cx, int cy);                       // in dieser Sitzung erzeugt (jeder Thread)
	// Testwelt 0033: Dorf ohne Raster-/Meer-/Ortspruefung in diese Zone; eigene Hausmodelle (Berghaus, Gasthaus, Schmiede ...)
	bool StampForced(const void* world, void* zone, int zx, int zy);
	int  ModelCount();
	std::string ModelAt(int i, Lab::Structure& out);
	void Tick(cube::GameController* gc);              // Spielthread
	std::string Status();
}
