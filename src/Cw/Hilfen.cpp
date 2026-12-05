#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Hilfen.cpp -- siehe Hilfen.h.
#include "Hilfen.h"
#include <fstream>
#include "Spiel.h"
#include "../Spiel/cwsdk.h"

namespace Cw {
	bool LiesRoh(const void* a, void* z, size_t n) {
		if (!a || !z) return false;
		volatile bool ok = false;
		CW_TRY { memcpy(z, a, n); ok = true; } CW_EXCEPT { ok = false; }
		return ok;
	}
	bool SchreibRoh(void* a, const void* q, size_t n) {
		if (!a || !q) return false;
		volatile bool ok = false;
		CW_TRY { memcpy(a, q, n); ok = true; } CW_EXCEPT { ok = false; }
		return ok;
	}
	std::vector<std::string> Dateien(const std::string& ordner, const char* muster) {
		std::vector<std::string> out;
		std::string o = ordner;
		if (!o.empty() && o.back() != '\\' && o.back() != '/') o += '\\';
		WIN32_FIND_DATAA fd;
		HANDLE h = FindFirstFileA((o + (muster ? muster : "*.*")).c_str(), &fd);
		if (h == INVALID_HANDLE_VALUE) return out;
		do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) out.push_back(fd.cFileName); } while (FindNextFileA(h, &fd));
		FindClose(h);
		return out;
	}
	std::vector<std::string> Teile(const std::string& s, char t) {
		std::vector<std::string> out; size_t a = 0;
		for (;;) { const size_t b = s.find(t, a); out.push_back(s.substr(a, b == std::string::npos ? std::string::npos : b - a)); if (b == std::string::npos) break; a = b + 1; }
		return out;
	}
	std::wstring Breit(const std::string& s) {
		if (s.empty()) return std::wstring();
		const int n = MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), nullptr, 0);
		std::wstring w((size_t)(n > 0 ? n : 0), L'\0');
		if (n > 0) MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), &w[0], n);
		return w;
	}
	std::wstring Breit(const std::string& s, int maxZeichen) {
		if (maxZeichen < 0) maxZeichen = 0;
		std::vector<wchar_t> w((size_t)maxZeichen + 1, L'\0');
		MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, w.data(), maxZeichen);
		return std::wstring(w.data());
	}
	bool EndetAuf(const std::string& n, const char* endung) {
		const size_t k = strlen(endung);
		return n.size() > k && _stricmp(n.c_str() + n.size() - k, endung) == 0;
	}
	static bool DateienRek(const std::string& dir, int tiefe, int maxTiefe, const std::vector<std::string>& ohne,
		const std::function<bool(const std::string&, const std::string&)>& f) {
		if (tiefe > maxTiefe) return true;
		WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
		if (h == INVALID_HANDLE_VALUE) return true;
		bool weiter = true;
		do {
			const std::string n = fd.cFileName; if (n == "." || n == "..") continue;
			const std::string p = dir + "\\" + n;
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
				bool aus = false; for (const std::string& o : ohne) if (_stricmp(n.c_str(), o.c_str()) == 0) aus = true;
				if (!aus && !DateienRek(p, tiefe + 1, maxTiefe, ohne, f)) { weiter = false; break; }
				continue;
			}
			if (!f(p, n)) { weiter = false; break; }
		} while (FindNextFileA(h, &fd));
		FindClose(h);
		return weiter;
	}
	bool DateienRekursiv(const std::string& ordner, int maxTiefe, const std::vector<std::string>& ohneOrdner,
		const std::function<bool(const std::string&, const std::string&)>& f) {
		return DateienRek(ordner, 0, maxTiefe, ohneOrdner, f);
	}
	bool SchluesselWerte(const std::string& datei, const std::function<void(const std::string&, const std::string&)>& f, bool trimmen) {
		std::ifstream in(datei); if (!in) return false;
		std::string line;
		while (std::getline(in, line)) {
			if (trimmen) {
				line = Trim(line); if (line.empty() || line[0] == '#') continue;
				const size_t eq = line.find('='); if (eq == std::string::npos) continue;
				f(Trim(line.substr(0, eq)), Trim(line.substr(eq + 1)));
			} else {
				if (!line.empty() && line.back() == '\r') line.pop_back();
				const size_t eq = line.find('='); if (eq == std::string::npos || line[0] == '#') continue;
				f(line.substr(0, eq), line.substr(eq + 1));
			}
		}
		return true;
	}
	namespace Spiel {
		uint8_t* Spieler(const cube::GameController* gc) {
			if (!gc) return nullptr;
			return (uint8_t*)LiesOder<void*>(&gc->local_player, nullptr);
		}
		bool SpielerPos(const cube::GameController* gc, int64_t* x, int64_t* y, int64_t* z) {
			uint8_t* c = Spieler(gc);
			int64_t p[3];
			if (!c || !LiesRoh(c + 0x10, p, sizeof(p))) return false;
			if (x) *x = p[0]; if (y) *y = p[1]; if (z) *z = p[2];
			return true;
		}
		bool SpielerBlock(const cube::GameController* gc, int* x, int* y, int* z) {
			int64_t p[3];
			if (!SpielerPos(gc, &p[0], &p[1], &p[2])) return false;
			if (x) *x = (int)(p[0] >> 16); if (y) *y = (int)(p[1] >> 16); if (z) *z = (int)(p[2] >> 16);
			return true;
		}
		void ChatText(cube::GameController* gc, const std::string& s, float r, float g, float b) {
			if (!gc) return;
			const std::wstring w = Breit(s);
			Chat(gc, w.c_str(), r, g, b);
		}
	}
}
