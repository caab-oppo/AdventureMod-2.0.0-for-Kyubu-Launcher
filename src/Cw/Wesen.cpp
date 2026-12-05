#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Wesen.cpp -- siehe Wesen.h.
#include "Wesen.h"
#include "Adresse.h"
#include "Hilfen.h"
#include "Seh.h"
#include "Kern.h"
#include <cstring>
#include <windows.h>

namespace Cw {
	namespace Wesen {
		namespace {
			// In-Order ueber die Elternzeiger (wie std::map::iterator, MSVC 2012), ab dem kleinsten Knoten (Kopf+0)
			void LaufeBaum(uint8_t* head, void (*cb)(int64_t, uint8_t*, void*), void* ctx) {
				CW_TRY {
					if (!head) return;
					uint8_t* n = *(uint8_t**)(head + 0);
					for (int guard = 0; n && n != head && !n[0xD] && guard < 100000; guard++) {
						cb(*(int64_t*)(n + 0x10), *(uint8_t**)(n + 0x18), ctx);
						uint8_t* r = *(uint8_t**)(n + 8);
						if (!r[0xD]) { n = r; while (!(*(uint8_t**)(n + 0))[0xD]) n = *(uint8_t**)(n + 0); }
						else { uint8_t* p = *(uint8_t**)(n + 4); while (!p[0xD] && n == *(uint8_t**)(p + 8)) { n = p; p = *(uint8_t**)(p + 4); } n = p; }
					}
				} CW_EXCEPT {}
			}
			void Weiter(int64_t id, uint8_t* c, void* ctx) { (*(const std::function<void(int64_t, uint8_t*)>*)ctx)(id, c); }
		}

		uint8_t* Finde(const void* welt, uint64_t guid) {
			CW_TRY {
				uint8_t* head = *(uint8_t**)((const uint8_t*)welt + 4);
				if (!head) return nullptr;
				uint8_t* n = *(uint8_t**)(head + 4);
				for (int guard = 0; n && !n[0xD] && guard < 64; guard++) {
					// Schluessel sind VORZEICHENBEHAFTET (siehe Wesen.h): mit unsigned-Vergleich fand man Mod-GUIDs nie
					int64_t k = *(int64_t*)(n + 0x10);
					if (k == (int64_t)guid) return *(uint8_t**)(n + 0x18);
					n = ((int64_t)guid < k) ? *(uint8_t**)(n + 0) : *(uint8_t**)(n + 8);
				}
				return nullptr;
			} CW_EXCEPT { return nullptr; }
		}

		void Jedes(void* welt, const std::function<void(int64_t, uint8_t*)>& f) {
			if (!welt) return;
			uint8_t* volatile head = nullptr;
			CW_TRY { head = *(uint8_t**)((uint8_t*)welt + 4); } CW_EXCEPT { return; }
			LaufeBaum(head, &Weiter, (void*)&f);
		}

		void Durchlauf(void* welt, const std::function<bool(int64_t, uint8_t*)>& f, int maxKnoten) {
			CW_TRY {
				uint8_t* head = *(uint8_t**)((uint8_t*)welt + 4);
				if (!head) return;
				uint8_t* stack[96]; int sp = 0, visited = 0;
				uint8_t* nd = *(uint8_t**)(head + 4);
				while ((nd && !nd[0xD]) || sp > 0) {
					while (nd && !nd[0xD]) { if (sp >= 96) return; stack[sp++] = nd; nd = *(uint8_t**)(nd + 0); }
					nd = stack[--sp];
					if (++visited > maxKnoten) break;
					if (!f(*(int64_t*)(nd + 0x10), *(uint8_t**)(nd + 0x18))) return;
					nd = *(uint8_t**)(nd + 8);
				}
			} CW_EXCEPT {}
		}

		bool Pos(const void* c, int64_t* x, int64_t* y, int64_t* z) {
			int64_t p[3];
			if (!c || !LiesRoh((const uint8_t*)c + 0x10, p, sizeof(p))) return false;
			if (x) *x = p[0]; if (y) *y = p[1]; if (z) *z = p[2];
			return true;
		}
		bool SetzePos(void* c, int64_t x, int64_t y, int64_t z) {
			if (!c) return false;
			const int64_t p[3] = { x, y, z };
			return SchreibRoh((uint8_t*)c + 0x10, p, sizeof(p));
		}
		bool Versetze(void* c, int64_t x, int64_t y, int64_t z) {
			if (!SetzePos(c, x, y, z)) return false;
			const float v[3] = { 0.0f, 0.0f, 0.0f };
			return SchreibRoh((uint8_t*)c + 0x34, v, sizeof(v));
		}
		bool LebenManaVoll(void* c) {
			typedef float (__fastcall* MaxHp_t)(void* c, void* edx);
			CW_TRY {
				if (!c) return false;
				float mx = ((MaxHp_t)Adr(0x444DB0))(c, nullptr);
				if (mx > 0.0f) *(float*)((uint8_t*)c + 0x16C) = mx;
				*(float*)((uint8_t*)c + 0x170) = 1.0f;
				return true;
			} CW_EXCEPT { return false; }
		}

		uint64_t Guid(const void* c, uint64_t vorgabe) { return LiesFeld<uint64_t>(c, 0x08, vorgabe); }
		float Hp(const void* c, float vorgabe) { return LiesFeld<float>(c, 0x16C, vorgabe); }
		int Rasse(const void* c, int vorgabe) { return LiesFeld<int>(c, 0x64, vorgabe); }

		std::string Eigenname(const void* c) {
			char n[17] = {};
			if (!c || !LiesRoh((const uint8_t*)c + 0x1168, n, 16) || !n[0]) return std::string();
			for (char ch : n) if (ch && (unsigned char)ch < 32) return std::string();   // kein Text
			return std::string(n);
		}
		std::string Rassenname(const void* gc, int rasse) {
			if (!gc || rasse < 0) return std::string();
			char out[64] = {};
			CW_TRY {
				uint8_t* head = *(uint8_t**)((const uint8_t*)gc + 0x2E4 + 0x800104); if (!head) return std::string();
				uint8_t* n = *(uint8_t**)(head + 4); int guard = 0;
				while (n && n != head && !n[0xD] && guard++ < 64) {
					const int k = *(int*)(n + 0x10);
					if (k == rasse) {
						uint32_t len = *(uint32_t*)(n + 0x24); const uint32_t capw = *(uint32_t*)(n + 0x28);
						const wchar_t* w = capw >= 8 ? *(const wchar_t**)(n + 0x14) : (const wchar_t*)(n + 0x14);
						if (len > 60) len = 60;
						const int m = WideCharToMultiByte(CP_UTF8, 0, w, (int)len, out, (int)sizeof(out) - 1, NULL, NULL);
						out[m > 0 ? m : 0] = 0;
						return std::string(out);
					}
					n = k < rasse ? *(uint8_t**)(n + 8) : *(uint8_t**)(n + 0);
				}
			} CW_EXCEPT {}
			return std::string();
		}
		// Erzeugter Name des Spiels (0x5A0ED0, thiscall auf der Welt GC+0x2E4: Ergebnis-wstring, GUID (untere 32 Bit), Rasse).
		// Ergebnis ist ein MSVC-2012-std::wstring (Puffer/Zeiger +0, Laenge +0x10, Kapazitaet +0x14), Freigabe mit 0x593E50.
		std::string ErzeugterName(const void* gc, uint32_t guidLow, int rasse) {
			if (!gc || rasse < 0 || IstServer()) return std::string();
			typedef void* (__thiscall* Gen_t)(void* welt, void* out, uint32_t guid, int rasse);
			typedef void (__thiscall* Frei_t)(void* s);
			alignas(8) uint8_t ws[32] = {};
			char out[64] = {};
			bool gebaut = false;
			CW_TRY {
				((Gen_t)Cw::Adr(0x5A0ED0))((uint8_t*)gc + 0x2E4, ws, guidLow, rasse); gebaut = true;
				uint32_t len = *(uint32_t*)(ws + 0x10); const uint32_t cap = *(uint32_t*)(ws + 0x14);
				const wchar_t* w = cap >= 8 ? *(const wchar_t**)ws : (const wchar_t*)ws;
				if (len > 60) len = 60;
				const int m = w && len ? WideCharToMultiByte(CP_UTF8, 0, w, (int)len, out, (int)sizeof(out) - 1, NULL, NULL) : 0;
				out[m > 0 ? m : 0] = 0;
			} CW_EXCEPT { out[0] = 0; }
			if (gebaut) { CW_TRY { ((Frei_t)Cw::Adr(0x593E50))(ws); } CW_EXCEPT {} }
			return std::string(out);
		}
		// Wie das Namensschild des Spiels (0x49A887..0x49AA02): Eigenname; sonst bei Bossen (Flags +0x7E & 0x200) und
		// ansprechbaren NPCs (Feindlichkeit +0x60 == 3) der erzeugte Name aus GUID und Rasse; sonst der Rassenname.
		std::string Name(const void* gc, const void* c) {
			std::string n = Eigenname(c);
			if (!n.empty()) return n;
			const int rasse = Rasse(c);
			const uint16_t fl = LiesFeld<uint16_t>(c, 0x7E, 0); const uint8_t feind = LiesFeld<uint8_t>(c, 0x60, 0);
			if ((fl & 0x200) || feind == 3) { n = ErzeugterName(gc, (uint32_t)Guid(c), rasse); if (!n.empty()) return n; }
			return Rassenname(gc, rasse);
		}
		std::string NameVonGuid(const void* gc, uint64_t guid) {
			if (!gc || !guid) return std::string();
			const uint8_t* c = Finde((const uint8_t*)gc + 0x2E4, guid);
			return c ? Name(gc, c) : std::string();
		}
	}
}
