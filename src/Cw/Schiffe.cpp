#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Schiffe.cpp -- siehe Schiffe.h.
#include "Schiffe.h"
#include "Adresse.h"
#include "Seh.h"
#include "Welt.h"
#include "Wesen.h"
#include <cmath>
#include <cstring>

namespace Cw {
	namespace Schiffe {
		namespace {
			typedef void*  (__cdecl*    FnNeu)(unsigned int);
			typedef void*  (__thiscall* FnKonstruktor)(void*);
			typedef void** (__thiscall* FnIndex)(void*, const void*);

			const double kEinheit = 65536.0;         // Weltpunkte je Block

			void Fuelle(uint8_t* obj, const Schiffskern* c) {
				memcpy(obj, c, 0x78);
				memcpy(obj + 0x80, &c->posX, 24);
				*(float*)(obj + 0x98) = c->rot;
			}
			int OberflaecheZ(void* welt, int bx, int by, int topZ, int botZ, int step) {
				return Cw::Welt::ObersterBlock(welt, bx, by, topZ, botZ, step, -2000000000);
			}
		}

		// ---- Luftschiff-Map ----
		uint8_t* Finde(const void* welt, uint64_t guid) {
			// Gleiche Mapbauart wie die Wesen-Map (World+4): die Map bei World+0xC ist die Wesen-Suche ab World+8.
			// Wie bisher: Welt nullptr -> Lesefehler bei Adresse 0xC -> nullptr.
			return Cw::Wesen::Finde((const uint8_t*)welt + (kWeltMap - 4), guid);
		}

		bool Verfuegbar(void** neu, void** konstruktor, void** operatorIndex) {
			void* n = (void*)(uintptr_t)Cw::Adr(0x68D668);
			void* c = (void*)(uintptr_t)Cw::Adr(0x466510);
			void* s = (void*)(uintptr_t)Cw::Adr(0x468AD0);
			if (neu) *neu = n;
			if (konstruktor) *konstruktor = c;
			if (operatorIndex) *operatorIndex = s;
			return n && c && s;
		}

		int Einfuegen(void* welt, const Schiffskern* k) {
			FnNeu fnNeu = nullptr; FnKonstruktor fnKon = nullptr; FnIndex fnIdx = nullptr;
			Verfuegbar((void**)&fnNeu, (void**)&fnKon, (void**)&fnIdx);
			CW_TRY {
				uint8_t* obj = (uint8_t*)fnNeu(kObjektGroesse);
				if (!obj) return -1;
				obj = (uint8_t*)fnKon(obj);
				if (!obj) return -1;
				Fuelle(obj, k);
				int64_t key = (int64_t)k->GUID;
				void** slot = fnIdx((uint8_t*)welt + kWeltMap, &key);
				if (!slot) return -2;
				*slot = obj;
				return 0;
			} CW_EXCEPT { return -3; }
		}

		int Aktualisieren(uint8_t* obj, const Schiffskern* k) {
			CW_TRY { Fuelle(obj, k); return 0; }
			CW_EXCEPT { return -4; }
		}

		int Eintragen(void* welt, const Schiffskern* k) {
			uint8_t* obj = Finde(welt, k->GUID);
			if (obj) return Aktualisieren(obj, k);
			const int rc = Einfuegen(welt, k);
			return rc == 0 ? 1 : rc;
		}

		bool MapGueltig(const void* welt) {
			CW_TRY {
				uint32_t mapObj = *(uint32_t*)((const uint8_t*)welt + kWeltMap);
				if (mapObj < 0x10000 || mapObj == 0xffffffff) return false;
				uint32_t root = *(uint32_t*)(mapObj + 4);
				if (root < 0x10000 || root == 0xffffffff) return false;
				volatile unsigned char probe = *(unsigned char*)(root + 0xd);
				(void)probe;
				return true;
			} CW_EXCEPT { return false; }
		}

		void Durchlauf(const void* welt, const std::function<void(uint64_t, uint8_t*)>& f) {
			CW_TRY {
				uint8_t* head = *(uint8_t**)((const uint8_t*)welt + kWeltMap);
				if (!head) return;
				uint8_t* stack[64]; int sp = 0;
				uint8_t* root = *(uint8_t**)(head + 4);
				if (root && !root[0xD]) stack[sp++] = root;
				int visited = 0;
				while (sp > 0 && visited < 512) {
					uint8_t* nd = stack[--sp]; visited++;
					f(*(uint64_t*)(nd + 0x10), *(uint8_t**)(nd + 0x18));
					uint8_t* l = *(uint8_t**)(nd + 0);
					uint8_t* rr = *(uint8_t**)(nd + 8);
					if (l && !l[0xD] && sp < 64) stack[sp++] = l;
					if (rr && !rr[0xD] && sp < 64) stack[sp++] = rr;
				}
			} CW_EXCEPT {}
		}

		// ---- Flug der Taxi-Luftschiffe ----
		Schiffskern AmDock(uint64_t guid, int64_t dockX, int64_t dockY, int64_t dockZ) {
			Schiffskern a;
			memset(&a, 0, sizeof(a));
			a.GUID = guid;
			a.posX = dockX; a.posY = dockY; a.posZ = dockZ + (int64_t)(kStarthoeheBlk * kEinheit);
			a.velX = a.velY = a.velZ = 0.0f;
			a.rot = 0.0f; a.pathrot = 0.0f; a.flight_stage = 3;
			a.stX = a.tgX = a.posX; a.stY = a.tgY = a.posY; a.stZ = a.tgZ = a.posZ;
			return a;
		}

		bool Anflug(Schiffskern& a, int64_t boardX, int64_t boardY, int64_t boardZ, double dts) {
			// Horizontal zum Anlegepunkt einschwenken (glatt gleiten + banken), vertikal annaehern.
			int64_t ddx = boardX - a.posX, ddy = boardY - a.posY;
			double dh = std::sqrt((double)ddx * (double)ddx + (double)ddy * (double)ddy);
			int64_t hstep = (int64_t)(kTempoBps * 0.6 * kEinheit * dts);
			if (hstep < 1) hstep = 1;
			if (dh > (double)hstep) {
				a.posX += (int64_t)((double)ddx / dh * (double)hstep);
				a.posY += (int64_t)((double)ddy / dh * (double)hstep);
				a.rot = (float)(std::atan2((double)ddy, (double)ddx) * 57.29577951308232) - 90.0f;
			} else { a.posX = boardX; a.posY = boardY; }
			int64_t vstep = (int64_t)(kSinkBps * kEinheit * dts);
			if (vstep < 1) vstep = 1;
			if (a.posZ - boardZ > vstep) a.posZ -= vstep;
			else if (boardZ - a.posZ > vstep) a.posZ += vstep;
			else a.posZ = boardZ;
			const bool angelegt = (dh <= (double)hstep) && (a.posZ == boardZ);
			a.velX = a.velY = a.velZ = 0.0f;
			return angelegt;
		}

		int64_t GelaendeZ(void* welt, int64_t posX, int64_t posY, int64_t posZ, double heading, int64_t fallbackZ) {
			int shipZb = (int)(posZ / 65536);
			int bx = (int)(posX / 65536), by = (int)(posY / 65536);
			int top = shipZb + kSpaehHochBlk, bot = shipZb - kSpaehTiefBlk;
			double ch = std::cos(heading), sh = std::sin(heading);
			// Flaechen-Abtaster: entlang der Flugrichtung UND seitlich (das Schiff ist breit).
			// pf = vorwaerts, pl = seitlich (senkrecht zur Fahrtrichtung), in Bloecken.
			static const double pf[10] = { 0, 0,  0, 15, 15, 34, 34, 34, 58, 82 };
			static const double pl[10] = { 0, 13,-13, 11,-11, 13,-13, 0, 0,  0 };
			int maxG = -2000000000;
			for (int k = 0; k < 10; k++) {
				int cx = bx + (int)(ch * pf[k] - sh * pl[k]);
				int cy = by + (int)(sh * pf[k] + ch * pl[k]);
				int g = OberflaecheZ(welt, cx, cy, top, bot, kSpaehSchritt);
				if (g > -1000000000 && g > maxG) maxG = g;
			}
			if (maxG <= -1000000000) return fallbackZ;
			return (int64_t)(maxG + kBodenFreiBlk) * 65536LL;
		}

		void Gelaendefolge(void* welt, Schiffskern& a, double heading, int64_t& zielZ, int64_t& rohZielZ,
			DWORD& letzteAbtastung, DWORD jetzt, double dts) {
			// Terrain-Following: Rohziel abtasten, dann WEICH annaehern -> kein Huepfen.
			if (jetzt - letzteAbtastung > 200) {
				letzteAbtastung = jetzt;
				rohZielZ = GelaendeZ(welt, a.posX, a.posY, a.posZ, heading, rohZielZ);
			}
			double cdts = dts; if (cdts > 0.1) cdts = 0.1;
			// Zielhoehe asymmetrisch glaetten: schnell HOCH (Gipfel freimachen), sehr langsam RUNTER (glatter Bogen).
			double dRaw = (double)(rohZielZ - zielZ);
			double tau = (dRaw > 0.0) ? kSteigTau : kSinkTau;
			double aT = 1.0 - std::exp(-cdts / tau);
			zielZ += (int64_t)(dRaw * aT);
			// Hoehe weich ans Ziel fuehren, Tempolimit gegen Spruenge.
			double aP = 1.0 - std::exp(-cdts / 0.45);
			int64_t dz = (int64_t)((double)(zielZ - a.posZ) * aP);
			int64_t cap = (int64_t)(kFolgeMaxBps * kEinheit * cdts);
			if (cap < 1) cap = 1;
			if (dz > cap) dz = cap;
			if (dz < -cap) dz = -cap;
			a.posZ += dz;
		}

		bool Ankunft(void* welt, int64_t tgtX, int64_t tgtY, const Schiffskern& a, int64_t* boardX, int64_t* boardY, int64_t* boardZ) {
			double adx = (double)(tgtX - a.posX) / kEinheit;
			double ady = (double)(tgtY - a.posY) / kEinheit;
			if (!(adx * adx + ady * ady < 40.0 * 40.0)) return false;
			int64_t sx = tgtX + (int64_t)31 * (int64_t)kEinheit;
			int64_t sy = tgtY;
			int bx = (int)(sx / 65536), by = (int)(sy / 65536);
			int shipZb = (int)(a.posZ / 65536);
			int surf = OberflaecheZ(welt, bx, by, shipZb + 50, shipZb - 150, 4);
			int64_t dockZ = (surf > -1000000000) ? (int64_t)(surf + 6) * 65536LL : (a.posZ - (int64_t)20 * (int64_t)kEinheit);
			*boardX = sx; *boardY = sy; *boardZ = dockZ;
			return true;
		}

		void Ruhig(Schiffskern& a) {
			a.pathrot = a.rot;
			a.flight_stage = 3;
			a.stX = a.tgX = a.posX; a.stY = a.tgY = a.posY; a.stZ = a.tgZ = a.posZ;
		}
	}
}
