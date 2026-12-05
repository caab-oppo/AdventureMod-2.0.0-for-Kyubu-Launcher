#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Handel.cpp -- siehe Handel.h.
#include "Handel.h"
#include "Spiel.h"
#include "Adresse.h"
#include "Seh.h"
#include "../Spiel/cwsdk.h"
#include <cstring>

namespace Cw {
	namespace Handel {
		static_assert(sizeof(::Item) == 0x118, "Item muss 0x118 Byte gross sein");

		namespace {
			// Slot-Puffer (n mal 0x11C) vom Spiel-Allokator, gefuellt; nullptr = Speicher erschoepft. Aufruf unter CW_TRY des Aufrufers.
			uint8_t* SlotPuffer(const uint8_t* waren, int n, const int* anzahl, int einheitlich) {
				uint8_t* buf = (uint8_t*)Spiel::Neu((size_t)(unsigned)(n * (int)kWareSlot));
				if (!buf) return nullptr;
				for (int i = 0; i < n; i++) {
					*(int32_t*)(buf + i * kWareSlot) = anzahl ? anzahl[i] : einheitlich;
					memcpy(buf + i * kWareSlot + 4, waren + (size_t)i * kWareGroesse, kWareGroesse);
				}
				return buf;
			}
			// Eintrag { Anfang, Ende, Ende } einer Kategorie
			void KategorieEintrag(uint8_t* e, uint8_t* buf, int n) {
				*(uint32_t*)(e + 0) = (uint32_t)(uintptr_t)buf;
				*(uint32_t*)(e + 4) = (uint32_t)(uintptr_t)(buf + n * kWareSlot);
				*(uint32_t*)(e + 8) = *(uint32_t*)(e + 4);
			}
		}

		bool HatWaren(const uint8_t* c) {
			CW_TRY { return c && *(const uint32_t*)(c + kKatalogAnfang) != 0 && *(const uint32_t*)(c + kKatalogEnde) > *(const uint32_t*)(c + kKatalogAnfang); }
			CW_EXCEPT { return true; }          // unlesbar -> nichts anfassen
		}

		bool KatalogBauen(const uint8_t* waren, int n, const int* anzahl, int einheitlich, uint32_t* katAnfang, uint32_t* katEnde) {
			CW_TRY {
				if (n <= 0 || !waren || !katAnfang || !katEnde) return false;
				uint8_t* buf = SlotPuffer(waren, n, anzahl, einheitlich);
				if (!buf) return false;
				uint8_t* cat = (uint8_t*)Spiel::Neu(kKategorieGroesse);
				if (!cat) return false;
				KategorieEintrag(cat, buf, n);
				*katAnfang = (uint32_t)(uintptr_t)cat;
				*katEnde = *katAnfang + kKategorieGroesse;
				return true;
			} CW_EXCEPT { return false; }
		}

		bool KatalogSetzen(void* kreatur, uint32_t katAnfang, uint32_t katEnde) {
			CW_TRY {
				uint8_t* c = (uint8_t*)kreatur;
				*(uint32_t*)(c + kKatalogAnfang) = katAnfang;
				*(uint32_t*)(c + kKatalogEnde) = katEnde;
				*(uint32_t*)(c + kKatalogKap) = katEnde;       // Kapazitaet
				return true;
			} CW_EXCEPT { return false; }
		}

		bool KatalogSchreiben(void* kreatur, const uint8_t* waren, int n, const int* anzahl, int einheitlich, bool anhaengen) {
			CW_TRY {
				if (n <= 0 || !waren) return false;
				uint8_t* c = (uint8_t*)kreatur;
				uint8_t* buf = SlotPuffer(waren, n, anzahl, einheitlich);
				if (!buf) return false;
				uint32_t oldB = *(uint32_t*)(c + kKatalogAnfang), oldE = *(uint32_t*)(c + kKatalogEnde);
				int oldN = (anhaengen && oldB && oldE > oldB) ? (int)((oldE - oldB) / kKategorieGroesse) : 0;
				uint8_t* cat = (uint8_t*)Spiel::Neu((size_t)(unsigned)((oldN + 1) * (int)kKategorieGroesse));
				if (!cat) return false;
				if (oldN) memcpy(cat, (void*)(uintptr_t)oldB, (size_t)oldN * kKategorieGroesse);   // alte Kategorien (Zeiger) uebernehmen
				KategorieEintrag(cat + oldN * kKategorieGroesse, buf, n);
				*(uint32_t*)(c + kKatalogAnfang) = (uint32_t)(uintptr_t)cat;
				*(uint32_t*)(c + kKatalogEnde) = (uint32_t)(uintptr_t)(cat + (oldN + 1) * kKategorieGroesse);
				*(uint32_t*)(c + kKatalogKap) = *(uint32_t*)(c + kKatalogEnde);
				return true;
			} CW_EXCEPT { return false; }
		}

		bool NativeWaren(cube::GameController* gc, uint8_t* c, int cls) {
			typedef void (__fastcall* VendGen_t)(void* world, void* edx, void* spawn, int a, int b);
			uint32_t fn = cls == 0x80 ? 0x5C9B30 : (cls == 0x82 ? 0x5C8390 : 0x5CA0A0);
			CW_TRY { ((VendGen_t)Adr(fn))((uint8_t*)gc + Spiel::kGcWorld, nullptr, c + (kKatalogAnfang - 0xF6C), 1, 0x14); return true; }
			CW_EXCEPT { return false; }
		}

		bool VendorEinrichten(cube::Creature* c, int klasse, uint32_t warenZahl) {
			CW_TRY {
				c->entity_data.hostility_flags = cube::util::Hostility::Talkable;  // ansprechbar ([R]-Ziel)
				c->entity_data.char_class = (char)klasse;                          // echter Vendor (0x80)
				c->entity_data.appearance.movement_flags &= (uint16_t)~0x0080;
				*(uint32_t*)((uint8_t*)c + 0x1b0) = 0x8024;         // Katalog-Sentinels
				*(uint32_t*)((uint8_t*)c + 0x1b4) = 0x8023;
				*(uint32_t*)((uint8_t*)c + 0x1b8) = warenZahl;      // Zahl der Waren
				return true;
			} CW_EXCEPT { return false; }
		}
	}
}
