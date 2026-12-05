#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Inventar.cpp -- siehe Inventar.h.
#include "Inventar.h"
#include "Adresse.h"
#include "Seh.h"

namespace Cw {
	namespace Inventar {
		namespace {
			typedef void  (__fastcall* AddInv_t)(void* inv, void* edx, const void* item, int slot);          // 0x46EBE0
			typedef void* (__fastcall* ItemGen_t)(const void* world, void* edx, void* out, int level, int strength);   // 0x5F7A60
			typedef void  (__fastcall* InvResize_t)(void* inv, void* edx, int n);                            // 0x487380
		}

		int Seiten(const uint8_t* kreatur, uint8_t** pb, uint8_t** pe, int maxP) {
			const int S = (int)kSeiteGroesse, Z = (int)kZelle;
			CW_TRY {
				uint8_t* ob = *(uint8_t**)(kreatur + kSeiten); uint8_t* oe = *(uint8_t**)(kreatur + kSeiten + 4);
				if (!ob || oe < ob || (oe - ob) % S || (oe - ob) / S > maxP) return -1;
				int n = (int)((oe - ob) / S);
				for (int i = 0; i < n; i++) {
					pb[i] = *(uint8_t**)(ob + i * S); pe[i] = *(uint8_t**)(ob + i * S + 4);
					if (pb[i] && (pe[i] < pb[i] || (pe[i] - pb[i]) % Z || (pe[i] - pb[i]) / Z > 4096)) return -1;
				}
				return n;
			} CW_EXCEPT { return -1; }
		}
		void Gib(void* inventar, const void* gegenstand, int platz) { ((AddInv_t)Adr(0x46EBE0))(inventar, nullptr, gegenstand, platz); }
		void* Erzeuge(const void* welt, void* out, int level, int staerke) { return ((ItemGen_t)Adr(0x5F7A60))(welt, nullptr, out, level, staerke); }
		void SeitenAnlegen(void* inventar, int n) { ((InvResize_t)Adr(0x487380))(inventar, nullptr, n); }
	}
}
