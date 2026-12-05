#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Leistung.cpp -- siehe Leistung.h.
#include "Leistung.h"
#include <mutex>
#include <cstdio>

namespace Cw {
namespace Leistung {
	namespace {
		volatile LONG g_zaehler[PC_COUNT] = {};
		volatile DWORD g_schlag[BEAT_N] = {};
		double g_zoneMs = 0, g_setzMs = 0; long g_zonen = 0;
		std::mutex g_m; std::string g_bericht;
	}
	void Herzschlag(int w) { if (w >= 0 && w < BEAT_N) g_schlag[w] = GetTickCount(); }
	void Zaehle(int w, long n) { if (w >= 0 && w < PC_COUNT) g_zaehler[w] += n; }
	void ZonenErzeugung(double ms) { g_zoneMs = g_zoneMs * 0.9 + ms * 0.1; g_zonen++; }
	void ZonenSetzen(double ms) { g_setzMs = g_setzMs * 0.9 + ms * 0.1; }
	void Bericht(const char* t) { std::lock_guard<std::mutex> l(g_m); g_bericht = t ? t : ""; }
	std::string LetzterBericht() { std::lock_guard<std::mutex> l(g_m); return g_bericht; }
	std::string Zusammenfassung() {
		char b[300]; const DWORD now = GetTickCount();
		auto alter = [&](int w) { return g_schlag[w] ? (long)(now - g_schlag[w]) : -1L; };
		snprintf(b, sizeof(b), "Zonen %ld (Mittel %.1f ms, davon Mod %.1f ms) | Fluss %ld/%ld, Hoehe %ld | Herzschlag Spiel %ld ms, LAB %ld ms, Zone %ld ms",
		         g_zonen, g_zoneMs, g_setzMs, (long)g_zaehler[PC_RIVER_CALLS], (long)g_zaehler[PC_RIVER_MISSES], (long)g_zaehler[PC_HEIGHT_CALLS],
		         alter(BEAT_GAME), alter(BEAT_LAB), alter(BEAT_ZONE));
		return b;
	}

	Adressraum FrageAdressraum(HANDLE p, uintptr_t maxAddr) {
		Adressraum a;
		SYSTEM_INFO si; GetSystemInfo(&si);
		unsigned long long fr = 0, cm = 0, rs = 0, im = 0, big = 0;
		uintptr_t addr = (uintptr_t)si.lpMinimumApplicationAddress;
		const uintptr_t top = maxAddr ? maxAddr : (uintptr_t)si.lpMaximumApplicationAddress;
		MEMORY_BASIC_INFORMATION mbi;
		int guard = 0;
		while (guard++ < 200000) {
			SIZE_T r = VirtualQueryEx(p, (LPCVOID)addr, &mbi, sizeof(mbi));
			if (r == 0) break;
			unsigned long long sz = mbi.RegionSize;
			if ((uintptr_t)mbi.BaseAddress + mbi.RegionSize > top + 1) sz = top + 1 - (uintptr_t)mbi.BaseAddress;
			if (mbi.State == MEM_FREE) { fr += sz; if (sz > big) big = sz; }
			else if (mbi.State == MEM_RESERVE) rs += sz;
			else if (mbi.State == MEM_COMMIT) { cm += sz; if (mbi.Type == MEM_IMAGE) im += sz; }
			const uintptr_t next = (uintptr_t)mbi.BaseAddress + (uintptr_t)mbi.RegionSize;
			if (next <= addr) break;
			addr = next;
			if (addr > top) break;
		}
		a.freeMB = (unsigned)(fr >> 20); a.largestFreeMB = (unsigned)(big >> 20);
		a.committedMB = (unsigned)(cm >> 20); a.reservedMB = (unsigned)(rs >> 20); a.imageMB = (unsigned)(im >> 20);
		a.limitMB = (unsigned)(((unsigned long long)top + 1) >> 20);
		a.ok = guard > 1;
		return a;
	}
	int ExeHat4GB(const char* path) {
		if (!path || !*path) return -1;
		HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
		if (f == INVALID_HANDLE_VALUE) return -1;
		IMAGE_DOS_HEADER dos; DWORD rd = 0; int res = -1;
		if (ReadFile(f, &dos, sizeof(dos), &rd, NULL) && rd == sizeof(dos) && dos.e_magic == IMAGE_DOS_SIGNATURE) {
			IMAGE_FILE_HEADER fh; DWORD sig = 0;
			SetFilePointer(f, dos.e_lfanew, NULL, FILE_BEGIN);
			if (ReadFile(f, &sig, 4, &rd, NULL) && rd == 4 && sig == IMAGE_NT_SIGNATURE && ReadFile(f, &fh, sizeof(fh), &rd, NULL) && rd == sizeof(fh))
				res = (fh.Characteristics & IMAGE_FILE_LARGE_ADDRESS_AWARE) ? 1 : 0;
		}
		CloseHandle(f);
		return res;
	}
}
}
