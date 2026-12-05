#pragma once
// ============================================================================
// Cw/Kern.h -- Verbindung des AdventureMod zu kyubu.
//
// kyubu ruft kyubu_mod_init einmal je logischer Seite auf (Client, Server).
// Der AdventureMod arbeitet aber je PROZESS:
//   Cube.exe   -> der ganze Mod (Welterzeugung, Oberflaeche, LAB ...), wie bisher
//   Server.exe -> der Server-Teil (Welterzeugung, Wesen, Mod-Kanal), wie bisher
// Die Server-Seite in Cube.exe (Einzelspieler) bleibt ohne eigenen Start,
// genau wie frueher. Cw::Kern waehlt dafuer den passenden kyubu-Griff
// ("Handle"), mit dem alle Hooks, Ereignisse und Kanaele angemeldet werden.
// ============================================================================
#include <cstdint>
#include <string>

#include "kyubu.hpp"

namespace Cw {
	// ---- Prozess und Seiten ----
	bool IstServer();                     // laeuft in Server.exe
	bool IstClient();                     // laeuft in Cube.exe
	bool IstVerbunden();                  // Cube.exe ist mit einem Server verbunden (nur Client-Seite aktiv)
	const char* SeitenName();             // "Client" / "Server"
	uint32_t Basis();                     // Ladeadresse des Hauptprogramms

	// ---- kyubu ----
	kyubu::Mod& Mod();                    // Griff des Prozesses (Client-Griff in Cube.exe, Server-Griff in Server.exe)
	kyubu::Mod* ServerSeite();            // Server-Griff (Cube.exe: die Server-Seite im Einzelspieler), nullptr wenn keiner
	const KyubuApi* Api();
	bool Bereit();                        // Mod() ist gesetzt

	// ---- Optionen (config.toml, kyubu\config\adventuremod.toml; im Mods-Menue des Spiels schaltbar) ----
	bool OptionBool(const char* key, bool fallback);                  // aktueller Wert einer bool-Option
	// fn(key) laeuft im Hauptthread, wenn eine Option dieses Mods nach dem Start geaendert wurde (Mods-Menue, Konsolenbefehl
	// "config adventuremod <key> <wert>", config reload). Im Einzelspieler kann dasselbe Ereignis je Seite einmal kommen:
	// fn muss wiederholbar sein. Einmal vor dem ersten Ereignis aufrufen (nur Client-Seite sinnvoll).
	void BeiOptionGeaendert(void (*fn)(const char* key));

	// ---- Ordner und Dateien ----
	// Arbeitsordner ist der Spielordner (Ordner der laufenden exe). Alle Mod-Dateien (Strukturen\, Save\AdventureMod.db,
	// AdventureMod_*.txt) liegen wie bisher relativ dazu.
	std::string SpielOrdner();
	std::string DatenOrdner();            // kyubu\data\adventuremod\ (fuer neue Dateien)
	std::string ModOrdner();              // Paketordner (Ordner ueber bin\ der eigenen DLL), mit '\' am Ende
	std::string InhaltOrdner();           // <Paket>\assets\strukturen, sonst "Strukturen" (alte Installation), ohne '\'
	void OrdnerAnlegen(const std::string& pfad);   // alle Ebenen anlegen

	// ---- Protokoll ----
	// std::cout geht in AdventureMod_log.txt (Client) bzw. AdventureMod_server_log.txt (Server)
	// und zeilenweise in das kyubu-Protokoll (kyubu\logs\latest.log).
	void LogDatei(const char* s, size_t n);   // direkt in die Logdatei (ohne kyubu)
	void SetzeLogAbzweig(void (*fn)(const char* s, size_t n));   // weitere Senke (LAB-Protokoll)

	// ---- Start (nur aus dem Einsprung) ----
	// Wird von kyubu_mod_init je Seite gerufen. Liefert true, wenn auf dieser Seite der Prozess-Start laufen soll.
	bool StarteSeite(kyubu::Mod& m);
}
