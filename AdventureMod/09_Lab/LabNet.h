#pragma once
//
// LabNet.h -- LAB-Bauten im Mehrspieler (SERVER_PLAN.md Stufe 4, 2026-11-16)
// ---------------------------------------------------------------
// Im Einzelspieler stempelt das LAB eine Struktur (LabBridge::PlaceNative) in die Zonen des eigenen Rechners. Im Mehrspieler
// waere das nur lokal. Mit Mod-Server laeuft es jetzt so:
//   1. Der Client des Spielers (TryOrder) kodiert die Struktur (Lauflaengen, siehe LabNet.cpp), schickt sie in Stuecken
//      (CH_BUILD_PUT) und danach den Auftrag (CH_BUILD_ORDER: Kennung, Ort, Drehung).
//   2. Der Server prueft alles, merkt den Bau (Datei AdventureMod_netbauten_<Seed>.txt, Strukturen in Strukturen\Netz\<Kennung>.nb),
//      stempelt ihn in SEINE Zonen (LabBridge::StampIntoZone ueber World::GetZone) und meldet ihn ALLEN Clients (CH_BUILD_LIST).
//   3. Jeder Client holt sich fehlende Strukturdaten (CH_BUILD_GET -> CH_BUILD_DATA) und stempelt den Bau lokal
//      (LabBridge::AddNetPlacement, danach bei jeder Zonenerzeugung neu). Spaeter verbundene Clients bekommen die ganze Liste.
// Grenzen: nur typ 0 (Bloecke; Markerobjekte und Funktionsbloecke setzt jeder Client selbst lokal wie im Einzelspieler),
// Gebaeude-Funktionen (.funk) werden nicht uebertragen, kein Entfernen/Rueckgaengig im Netz. Alles nur mit Mod-Server
// (Cw::Netz::ClientLinked) bzw. im Server; Schalter "netz_lab_bauten" (Vorgabe an).
//
#include "Cw.h"
#include "LabStructure.h"
#include <string>

namespace LabNet {
	void Install();                                     // Kanaele anmelden (Client und Server)
	void ClientTick(cube::GameController* gc);          // Client, Spielthread: Verbindung beobachten, Liste und Strukturdaten anfordern
	// Client: Auftrag an den Server statt lokal zu stempeln. true = Auftrag geschickt (PlaceNative ist damit fertig),
	// false = nicht zustaendig oder nicht moeglich (report nennt den Grund; PlaceNative faehrt dann fort bzw. sperrt).
	bool TryOrder(const Lab::Structure& s, int x, int y, int z, int rot, int typ, int fundament, bool markers, std::string& report);
	std::string Status();
}
