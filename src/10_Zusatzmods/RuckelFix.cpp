#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// RuckelFix.cpp -- Nachbau von StutterFix.dll (Doku/ZUSATZ_KleineMods.md, Abschnitt 1).
//
// Original-DLL: StutterFix.dll (MinGW, Basis 0x6EF40000, nur DllMain).
// Stelle:       Cube.exe 0x449A1C in cube::Database::set (0x4499F0, thiscall, ecx = Database, +4 = sqlite3*).
// Originalbytes: 56 8B 75 08 83 7E 14 10 = push esi / mov esi,[ebp+8] / cmp dword [esi+0x14],0x10 (davor: Aufruf von
//               sqlite3_prepare fuer "SELECT 1 FROM blobs WHERE key = ?"; danach "jb 0x449A2A").
// Wirkung:      Vor jedem Schreiben eines Schluessel-Wert-Paars (alle Database-Objekte: data*.db, characters.db, world_*.db,
//               map_*.db) wird "PRAGMA synchronous=OFF;" ausgefuehrt: sqlite3_exec(db, sql, 0, 0, 0) (0x520760, cdecl,
//               5 Argumente). SQLite wartet dann nicht mehr auf fsync, die Ruckler beim Speichern entfallen. Die Einstellung
//               gilt je Verbindung und wird nicht gespeichert, deshalb wird sie wie im Original bei jedem set erneut gesetzt.
//               Der Rueckgabewert von sqlite3_exec wird nicht ausgewertet.
// Technik:      Cw::Hook::Mitte (kyubu hook_mid): die Rueckruffunktion laeuft VOR den verdraengten Befehlen, kyubu fuehrt
//               diese danach selbst aus (8 Byte = drei ganze Befehle, kein relativer Sprung darunter) und springt zurueck.
//               Register und Flags bleiben erhalten (der Stub des Originals zerstoerte eax/ecx/edx, das ist unschaedlich).
//               Vorher wird die Stelle gegen die Originalbytes geprueft (Cw::Hook::Verify).
// Abweichungen: Das Original patchte blind (nur 5 Byte, ohne Pruefung, ohne Schutz gegen andere Mods); hier gibt es die
//               Bytepruefung und kyubus Konfliktpruefung. Nur Client: Server.exe wird nicht angefasst.
#include "Zusatzmods.h"
#include "Cw.h"
#include <iostream>

namespace Zusatzmods {
	namespace {
		const uint32_t kStelle = 0x449A1C;
		const uint32_t kSqliteExec = 0x520760;     // sqlite3_exec(db, sql, callback, arg, errmsg), cdecl
		const char kPragma[] = "PRAGMA synchronous=OFF;";

		void MitteSet(KyubuCpuContext* c, void*) {
			if (!g_an[kRuckelFix]) return;             // per Option abgeschaltet: keine Wirkung
			typedef int (__cdecl* Exec_t)(void* db, const char* sql, void* cb, void* arg, char** err);
			const uint32_t exec = Cw::Adr(kSqliteExec);
			if (!exec) return;
			void* db = (void*)Cw::LiesOder<uintptr_t>((const void*)(c->edi + 4), 0);   // edi = this (Database), +4 = sqlite3*
			if (!db) return;
			CW_TRY { ((Exec_t)exec)(db, kPragma, nullptr, nullptr, nullptr); } CW_EXCEPT {}   // kyubus Schutz wuerde sonst alle Hooks des Mods entfernen
		}
	}

	bool InstallRuckelFix() {
		static const uint8_t orig[8] = { 0x56, 0x8B, 0x75, 0x08, 0x83, 0x7E, 0x14, 0x10 };
		if (!Cw::Hook::Verify(kStelle, orig, sizeof(orig))) {
			std::cout << "[Zusatz] StutterFix: Bytes an 0x449A1C passen nicht, nichts geaendert." << std::endl;
			return false;
		}
		return Cw::Hook::Mitte("Zusatzmods", "StutterFix: PRAGMA synchronous=OFF in Database::set 0x449A1C", kStelle, &MitteSet);
	}
}
