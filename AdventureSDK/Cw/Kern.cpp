// Cw/Kern.cpp -- siehe Kern.h.
#include "Kern.h"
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
			const char* name = IstServer() ? "AdventureMod_server_log.txt" : "AdventureMod_log.txt";
			// alte Logdatei aufheben (wie bisher: AdventureMod_log_vorher.txt)
			if (!IstServer()) MoveFileExA("AdventureMod_log.txt", "AdventureMod_log_vorher.txt", MOVEFILE_REPLACE_EXISTING);
			g_logFile = CreateFileA(name, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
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
		if (g_mod && g_mod->api()->mod_data_dir(g_mod->handle(), b, sizeof(b)) == KY_OK) return b;
		return SpielOrdner() + "kyubu\\data\\adventuremod\\";
	}
	std::string ModOrdner() { return SpielOrdner() + "mods\\adventuremod\\"; }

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
