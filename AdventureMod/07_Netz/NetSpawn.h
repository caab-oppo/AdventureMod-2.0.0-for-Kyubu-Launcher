#pragma once
//
// NetSpawn.h -- Mod-Wesen im Mehrspieler vom Server (SERVER_PLAN.md Stufe 2, 2026-11-11)
// ---------------------------------------------------------------
// Viele Bausteine setzen ihre NPCs im Client (Haendler, Wachen, Bewohner, Taxi-NPC, Schmied, Piraten, Banditen ...).
// Mit Mod-Server verwirft der Client solche lokalen Wesen; die Bausteine setzten sie dann alle paar Sekunden neu
// (Log 2026-11-11, Tempelhueter). Statt jeden Baustein umzubauen: der Client schickt jedes NEUE lokale Mod-Wesen
// (GUID 0xCAFECAFE........, ohne Besitzer) als Abbild an den Server und versenkt die lokale Kopie. Der Server legt
// das Wesen an (cube::util::SpawnCreature in seiner Welt) und kopiert die Wesen-Daten (EntityData +0x10 .. +0x1178,
// nur Werte -- Infinite-Cubes alpha Creature.h: Position .. Name) und den Aggro-Radius (+0x1D2C). Doppelte Auftraege
// (Baustein setzt neu) erkennt der Server an Rasse + Ort (4-Block-Zelle) und laesst sie weg, solange das Wesen lebt.
// Server-eigene Wesen tragen GUIDs 0xCAFEBEEF........ -> der Client schickt sie nie zurueck.
// Grenzen: Begleiter (Besitzer != 0, Beschwoeren) bleiben lokal; Bausteine, die ihr Wesen danach per GUID steuern
// (Halten, Kataloge), finden es im Mehrspieler nicht -- dafuer eigene Server-Ticks (z. B. City::ServerStoryTick).
//
#include <string>
#include "Cw.h"

namespace NetSpawn {
	void Install();                                     // Kanal anmelden (Client und Server)
	void ClientTick(cube::GameController* gc);          // Spieltakt: neue lokale Mod-Wesen an den Server
	void MirrorNow(cube::GameController* gc);          // Client: sofort abtasten (direkt nach dem Setzen eines Wesens, bevor das Spiel es verwirft)
	// Client: lokale GUID / Auftragskennung -> GUID des Server-Wesens (nach Antwort des Servers). Ohne Eintrag: guid selbst.
	// MobLab::FindCreatureRaw und WanderingMerchant schlagen hierueber nach -> Bausteine finden "ihr" Wesen auf dem Server.
	uint64_t Remap(uint64_t guid);
	bool Pending(uint64_t tag);                         // Auftrag geschickt, Antwort fehlt noch (hoechstens 5 s)
	// Beschwoeren im Mehrspieler: Auftrag an den Server; Rueckgabe = Auftragskennung (wird per Remap zum Server-Wesen)
	uint64_t RequestSummon(int race, int level, int64_t x, int64_t y, int64_t z, uint64_t owner, uint32_t durationMs);
	// Client: Server-GUID eines Beschworenen, solange er lebt (Dauer + 15 s Nachlauf), unabhaengig vom Skill-Platz (2026-11-17)
	bool ClientIsSummon(uint64_t guid);
	// Server: Beschworene (Haustier-Patch im Server fragt hier)
	bool ServerIsSummon(uint64_t pet, uint64_t owner);  // owner 0 = egal
	void ServerTick(void* world, int dtMs);             // Dauer der Beschworenen (Ende, Tod: Wesen wird entlassen)
	std::string Status();
}
