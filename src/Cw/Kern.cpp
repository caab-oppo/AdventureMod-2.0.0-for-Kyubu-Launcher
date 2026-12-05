#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Kern.cpp -- siehe Kern.h.
#include "Kern.h"
#include <string>
#include <sstream>
#include <fstream>
#include "Seh.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <streambuf>
#include <mutex>

namespace Cw {
	namespace {
		kyubu::Mod* g_mod = nullptr;          // Griff des Prozesses
		kyubu::Mod* g_server = nullptr;       // Server-Seite (falls vorhanden)
		int g_isServer = -1;
		HANDLE g_logFile = INVALID_HANDLE_VALUE;
		void (*g_tee)(const char*, size_t) = nullptr;

		bool ErmittleServer() {
			char path[MAX_PATH] = {};
			GetModuleFileNameA(NULL, path, MAX_PATH);
			const char* name = strrchr(path, '\\'); name = name ? name + 1 : path;
			if (_stricmp(name, "Server.exe") == 0) return true;
			if (_stricmp(name, "Cube.exe") == 0) return false;
			// umbenannte Programme: Groesse des Codeabschnitts (Cube 0x2FAABF, Server 0x156665)
			volatile bool srv = false;
			uint8_t* b = (uint8_t*)GetModuleHandleA(NULL);
			CW_TRY {
				IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew);
				IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
				srv = sec->Misc.VirtualSize == 0x156665;
			} CW_EXCEPT { srv = false; }
			return srv;
		}

		// std::cout -> Logdatei + kyubu-Protokoll (zeilenweise)
		class LogPuffer : public std::streambuf {
		public:
			std::mutex m;
			std::string zeile;
		protected:
			int overflow(int c) override {
				if (c == EOF) return 0;
				char ch = (char)c; xsputn(&ch, 1); return c;
			}
			std::streamsize xsputn(const char* s, std::streamsize n) override {
				std::lock_guard<std::mutex> l(m);
				LogDatei(s, (size_t)n);
				if (g_tee) g_tee(s, (size_t)n);
				if (HANDLE con = GetStdHandle(STD_OUTPUT_HANDLE); con && con != INVALID_HANDLE_VALUE && GetConsoleWindow()) {
					DWORD w = 0; WriteConsoleA(con, s, (DWORD)n, &w, nullptr);
				}
				for (std::streamsize i = 0; i < n; i++) {
					if (s[i] == '\n') { Ausgeben(); zeile.clear(); }
					else if (s[i] != '\r') zeile += s[i];
				}
				if (zeile.size() > 4000) { Ausgeben(); zeile.clear(); }
				return n;
			}
			void Ausgeben() {
				if (g_mod && !zeile.empty()) g_mod->api()->log(g_mod->handle(), KY_LOG_INFO, zeile.c_str());
			}
		};
		LogPuffer g_puffer;

		void OeffneLog() {
			if (g_logFile != INVALID_HANDLE_VALUE) return;
			// 2026-12-05: im Datenordner des Mods (kyubu mod_data_dir), nicht mehr im Spielordner
			const std::string ordner = DatenOrdner(); OrdnerAnlegen(ordner);
			const std::string name = ordner + (IstServer() ? "AdventureMod_server_log.txt" : "AdventureMod_log.txt");
			// alte Logdatei aufheben (AdventureMod_log_vorher.txt)
			if (!IstServer()) MoveFileExA(name.c_str(), (ordner + "AdventureMod_log_vorher.txt").c_str(), MOVEFILE_REPLACE_EXISTING);
			g_logFile = CreateFileA(name.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			std::cout.rdbuf(&g_puffer);
			std::cerr.rdbuf(&g_puffer);
		}

		void InSpielOrdner() {
			char p[MAX_PATH] = "";
			if (!GetModuleFileNameA(NULL, p, MAX_PATH)) return;
			char* s = strrchr(p, '\\'); if (s) { *s = 0; SetCurrentDirectoryA(p); }
		}
	}

	bool IstServer() {
		if (g_isServer < 0) g_isServer = ErmittleServer() ? 1 : 0;
		return g_isServer == 1;
	}
	bool IstClient() { return !IstServer(); }
	bool IstVerbunden() {
		if (!g_mod || IstServer()) return false;
		KyubuHostInfo hi{}; hi.size = sizeof(hi);
		if (g_mod->api()->host_info(&hi) != KY_OK) return false;
		return hi.mode == KY_MODE_REMOTE_CLIENT;
	}
	const char* SeitenName() { return IstServer() ? "Server" : "Client"; }
	uint32_t Basis() { static uint32_t b = 0; if (!b) b = (uint32_t)(uintptr_t)GetModuleHandleA(NULL); return b; }

	kyubu::Mod& Mod() { return *g_mod; }
	kyubu::Mod* ServerSeite() { return g_server; }
	const KyubuApi* Api() { return g_mod ? g_mod->api() : nullptr; }
	bool Bereit() { return g_mod != nullptr; }

	bool OptionBool(const char* key, bool fallback) { return g_mod ? g_mod->config_bool(key, fallback) : fallback; }
	void BeiOptionGeaendert(void (*fn)(const char* key)) {
		if (!g_mod || !fn) return;
		g_mod->on("config.changed", [fn](KyubuEvent& ev) {
			const KyubuConfigChangedData* d = kyubu::Mod::data<KyubuConfigChangedData>(ev);
			if (!d || !d->mod || !d->key || strcmp(d->mod, "adventuremod") != 0) return;   // auch andere Mods melden Aenderungen
			fn(d->key);
		});
	}

	std::string SpielOrdner() {
		char p[MAX_PATH] = "";
		GetModuleFileNameA(NULL, p, MAX_PATH);
		char* s = strrchr(p, '\\'); if (s) s[1] = 0;
		return p;
	}
	std::string DatenOrdner() {
		char b[MAX_PATH] = "";
		std::string d;
		if (g_mod && g_mod->api()->mod_data_dir(g_mod->handle(), b, sizeof(b)) == KY_OK && b[0]) d = b;
		else d = SpielOrdner() + "kyubu\\data\\adventuremod\\";
		if (!d.empty() && d.back() != '\\' && d.back() != '/') d += '\\';
		return d;
	}
	// Paketordner = Ordner ueber bin\ der eigenen DLL (mods\adventuremod\, gleich wo der Katalog ihn anlegt)
	std::string ModOrdner() {
		static std::string pfad;
		if (!pfad.empty()) return pfad;
		HMODULE h = nullptr; char p[MAX_PATH] = "";
		if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)&SpielOrdner, &h) && GetModuleFileNameA(h, p, MAX_PATH)) {
			std::string s = p; size_t k = s.find_last_of('\\'); if (k != std::string::npos) s.resize(k);   // ...\bin
			k = s.find_last_of('\\'); if (k != std::string::npos && _stricmp(s.c_str() + k + 1, "bin") == 0) s.resize(k);
			pfad = s + "\\";
		} else pfad = SpielOrdner() + "mods\\adventuremod\\";
		return pfad;
	}
	// Inhalt (Biome, Staedte, Modelle, Mobs ...), 2026-12-05:
	//  1. <Paket>\\assets\\strukturen, wenn das Paket ein Ordner ist (Katalog, Release-Zip entpackt).
	//  2. Ist das Paket eine .zip in mods\\ (kyubu packt dann nur die DLL nach kyubu\\cache aus), wird der Inhalt ueber
	//     read_package_file in den Datenordner ausgepackt (<Daten>\\strukturen). Gesteuert wird das ueber die Liste
	//     assets/strukturen/_inhalt.txt (je Zeile "<Groesse> <CRC32> <Pfad>", erzeugt von Werkzeuge/strukturen_packen.py);
	//     nur wenn sie sich geaendert hat, wird neu ausgepackt.
	//  3. sonst der alte Ordner Strukturen\\ neben Cube.exe (Installationen bis 2.1).
	static bool PaketDatei(const std::string& rel, std::string& out) {
		if (!g_mod) return false;
		uint32_t n = 0; char probe[1];
		KyubuResult r = g_mod->api()->read_package_file(g_mod->handle(), rel.c_str(), probe, 0, &n);
		if (r != KY_OK && r != KY_E_BUFFER) return false;
		out.assign(n, '\0');
		if (n == 0) return true;
		return g_mod->api()->read_package_file(g_mod->handle(), rel.c_str(), &out[0], n, &n) == KY_OK && (out.resize(n), true);
	}
	static bool InhaltAuspacken(const std::string& ziel) {
		std::string liste;
		if (!PaketDatei("assets/strukturen/_inhalt.txt", liste) || liste.empty()) return false;
		std::string alt;
		{ std::ifstream f(ziel + "\\_inhalt.txt", std::ios::binary); if (f) { std::ostringstream o; o << f.rdbuf(); alt = o.str(); } }
		if (alt == liste) return true;                                         // schon ausgepackt, unveraendert
		size_t pos = 0; int n = 0, fehl = 0;
		while (pos < liste.size()) {
			size_t e = liste.find('\n', pos); if (e == std::string::npos) e = liste.size();
			std::string zeile = liste.substr(pos, e - pos); pos = e + 1;
			if (!zeile.empty() && zeile.back() == '\r') zeile.pop_back();
			const size_t a1 = zeile.find(' '), a2 = a1 == std::string::npos ? a1 : zeile.find(' ', a1 + 1);
			if (a2 == std::string::npos) continue;
			const std::string rel = zeile.substr(a2 + 1); if (rel.empty() || rel.find("..") != std::string::npos) continue;
			std::string daten;
			if (!PaketDatei("assets/strukturen/" + rel, daten)) { fehl++; continue; }
			std::string ausgabe = ziel + "\\" + rel; for (char& c : ausgabe) if (c == '/') c = '\\';
			OrdnerAnlegen(ausgabe.substr(0, ausgabe.find_last_of('\\')));
			std::ofstream o(ausgabe, std::ios::binary | std::ios::trunc); o.write(daten.data(), (std::streamsize)daten.size()); n++;
		}
		{ std::ofstream o(ziel + "\\_inhalt.txt", std::ios::binary | std::ios::trunc); o << liste; }
		std::cout << "[Inhalt] " << n << " Dateien aus dem Paket nach " << ziel << " ausgepackt" << (fehl ? " (" + std::to_string(fehl) + " fehlen)" : std::string()) << "." << std::endl;
		return n > 0;
	}
	std::string InhaltOrdner() {
		static std::string pfad;
		if (!pfad.empty()) return pfad;
		auto IstOrdner = [](const std::string& p) { const DWORD a = GetFileAttributesA(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); };
		const std::string paket = ModOrdner() + "assets\\strukturen";
		if (IstOrdner(paket)) return pfad = paket;
		if (!g_mod) return "Strukturen";                                       // vor dem Start: nicht festlegen
		const std::string ziel = DatenOrdner() + "strukturen";
		if (InhaltAuspacken(ziel)) return pfad = ziel;
		return pfad = "Strukturen";
	}
	void OrdnerAnlegen(const std::string& pfad) {
		std::string cur;
		for (size_t i = 0; i <= pfad.size(); i++) {
			if (i == pfad.size() || pfad[i] == '\\' || pfad[i] == '/') { if (!cur.empty() && cur.back() != ':') CreateDirectoryA(cur.c_str(), nullptr); }
			if (i < pfad.size()) cur += pfad[i];
		}
	}

	void LogDatei(const char* s, size_t n) {
		if (g_logFile == INVALID_HANDLE_VALUE || !s || !n) return;
		DWORD w = 0; WriteFile(g_logFile, s, (DWORD)n, &w, nullptr);
	}
	void SetzeLogAbzweig(void (*fn)(const char*, size_t)) { g_tee = fn; }

	bool StarteSeite(kyubu::Mod& m) {
		if (m.side() == KY_SIDE_SERVER) g_server = &m;
		const bool prozessSeite = IstServer() ? (m.side() == KY_SIDE_SERVER) : (m.side() == KY_SIDE_CLIENT);
		if (!prozessSeite) return false;
		g_mod = &m;
		InSpielOrdner();
		OeffneLog();
		return true;
	}
}
