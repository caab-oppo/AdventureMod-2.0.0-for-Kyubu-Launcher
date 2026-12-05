#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Stationen.cpp -- native Stationen (und andere 0x188-Objekte) in eine Zone haengen (Beschreibung: Stationen.h).
#include "Cw.h"
#include <cstring>

namespace Cw {
namespace Stationen {
	// Wie die Zaeune im Dorfgenerator (Chunk_generateObjects 0x5B214A..0x5B2206): 0x188-Satz mit Struct_InitDefaults 0x58EAA0
	// vorbelegen, +0x00 Typ, +0x08/+0x10 Mitte (int64, 1 Block = 0x10000), +0x18 Fuss, +0x20 Drehung, +0x24/+0x28/+0x2C Groesse,
	// anhaengen mit std_vector_pushBack_0x188 0x5A0E00 an Zone+0x0C, Temp mit Member_Destroy 0x593E80 freigeben.
	typedef void (__fastcall* ObjInit_t)(void* rec, void* edx);
	typedef void (__fastcall* ObjPush_t)(void* vec, void* edx, const void* rec);
	bool Setze(void* zone, int typ, float wx, float wy, int wz, int orient, float sx, float sy, float sz) {
		if (!zone) return false;
		CW_TRY {
			alignas(8) uint8_t rec[0x188]; memset(rec, 0, sizeof(rec));
			((ObjInit_t)Cw::Adr(0x58EAA0))(rec, nullptr);
			*(int*)(rec + 0x00) = typ;
			*(int64_t*)(rec + 0x08) = (int64_t)std::llround((double)wx * 65536.0);
			*(int64_t*)(rec + 0x10) = (int64_t)std::llround((double)wy * 65536.0);
			*(int64_t*)(rec + 0x18) = (int64_t)wz << 16;
			*(int*)(rec + 0x20) = orient;
			*(float*)(rec + 0x24) = sx; *(float*)(rec + 0x28) = sy; *(float*)(rec + 0x2C) = sz;
			((ObjPush_t)Cw::Adr(0x5A0E00))((uint8_t*)zone + 0x0C, nullptr, rec);
			((ObjInit_t)Cw::Adr(0x593E80))(rec, nullptr);                           // Member_Destroy (Temp)
			return true;
		} CW_EXCEPT { return false; }
	}
}
}
