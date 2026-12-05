#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// TierGelenke.cpp -- siehe TierGelenke.h
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "TierGelenke.h"
#include "Cw.h"
#include "MobLab.h"
#include <windows.h>
#include <fstream>
#include <iostream>
#include <cstring>
#include <cstdlib>

namespace TierGelenke {
	static const uint32_t A_ROTATE = 0x4241B0;
	static volatile uint8_t g_race[1024];                 // 1 = Rasse hat Gelenke
	static volatile uint8_t g_neck[1024];                 // 1 = Rasse hat einen langen Hals (.mob hals=1)
	static volatile LONG g_necks = 0, g_neckPatched = 0;
	static volatile LONG g_count = 0, g_patched = 0, g_calls = 0;
	typedef void (__fastcall* Rot_t)(void* m, void* edx, float a, float x, float y, float z);

	bool RaceHasJoints(int race) { return race >= 0 && race < 1024 && g_race[race] != 0; }

	// Kreatur aus der Matrix (Matrix liegt bei AnimationState + off, AnimationState+0 = Kreatur)
	static uint8_t* CreatureOf(void* m, uint32_t off) { return Cw::LiesOder<uint8_t*>((uint8_t*)m - off, nullptr); }
	static bool JointsRaw(uint8_t* c, float* feetRot) {
		CW_TRY { int r = *(int*)(c + 0x64); if (!RaceHasJoints(r)) return false; if (feetRot) *feetRot = *(float*)(c + 0xD0); return true; }
		CW_EXCEPT { return false; }
	}
	// ---- Langer Hals (2026-11-09) ----------------------------------------------------------------------------------
	// Kopf-Matrix (AnimationState+0x1AC, Infinite-Cubes Animation.cpp:2469ff., im Original 0x4204F0..0x4205BA):
	//   translate(m_headOffset + headPosition), translate(0,0,-3), rotateX(-Koerper[0] - chestRotation),
	//   rotateY(-Koerper[1]), rotateZ(Kopf[2] - Koerper[2]), rotateY(Kopf[1]), rotateX(Ziel - gezeichnet + Kopf[0]),
	//   translate(0,0,3) ...
	// Bei Kopfmodellen MIT Hals dreht und verschiebt das den Hals aus dem Koerper (Biss, Kopfstoss, Stampfen). Fuer
	// Rassen mit hals=1 wird der Kopf starr mit dem Koerper gefuehrt: keine Pose-Verschiebung (m_headOffset +0x78), keine
	// Pose-/Ziel-Drehung, keine Gegendrehung zum Koerper -- nur die feste Gegendrehung chestRotation bleibt (darauf ist
	// der Kopf in tierbild.py ausgerichtet). Kreatur = *(AnimationState+0), Koerperdrehung m_bodyRotation +0x54.
	static const uint32_t A_TRANSLATE = 0x424A60, A_ROTX = 0x4243D0, A_ROTY = 0x4244F0, A_ROTZ = 0x424610;
	typedef void (__fastcall* Tr_t)(void* m, void* edx, float x, float y, float z);
	typedef void (__fastcall* R1_t)(void* m, void* edx, float a);
	static const uint32_t kHeadM = 0x1AC;
	static bool NeckRaw(void* m, float* off, float* body) {
		CW_TRY {
			uint8_t* as = (uint8_t*)m - kHeadM; uint8_t* c = *(uint8_t**)as; if (!c) return false;
			int r = *(int*)(c + 0x64); if (r < 0 || r >= 1024 || !g_neck[r]) return false;
			if (off) { off[0] = *(float*)(as + 0x78); off[1] = *(float*)(as + 0x7C); off[2] = *(float*)(as + 0x80); }
			if (body) { body[0] = *(float*)(as + 0x54); body[1] = *(float*)(as + 0x58); body[2] = *(float*)(as + 0x5C); }
			return true;
		} CW_EXCEPT { return false; }
	}
	static void __fastcall HeadTranslate(void* m, void* edx, float x, float y, float z) {
		float o[3]; if (NeckRaw(m, o, nullptr)) { x -= o[0]; y -= o[1]; z -= o[2]; }
		((Tr_t)Cw::Adr(A_TRANSLATE))(m, edx, x, y, z);
	}
	static void __fastcall HeadRotXBody(void* m, void* edx, float a) {          // -Koerper[0] - chestRotation -> -chestRotation
		float b[3]; if (NeckRaw(m, nullptr, b)) a += b[0];
		((R1_t)Cw::Adr(A_ROTX))(m, edx, a);
	}
	static void __fastcall HeadRotYBody(void* m, void* edx, float a) { if (NeckRaw(m, nullptr, nullptr)) a = 0.0f; ((R1_t)Cw::Adr(A_ROTY))(m, edx, a); }
	static void __fastcall HeadRotZ(void* m, void* edx, float a) { if (NeckRaw(m, nullptr, nullptr)) a = 0.0f; ((R1_t)Cw::Adr(A_ROTZ))(m, edx, a); }
	static void __fastcall HeadRotYPose(void* m, void* edx, float a) { if (NeckRaw(m, nullptr, nullptr)) a = 0.0f; ((R1_t)Cw::Adr(A_ROTY))(m, edx, a); }
	static void __fastcall HeadRotXPose(void* m, void* edx, float a) { if (NeckRaw(m, nullptr, nullptr)) a = 0.0f; ((R1_t)Cw::Adr(A_ROTX))(m, edx, a); }

	static void __fastcall RotHandL(void* m, void* edx, float a, float x, float y, float z) {
		uint8_t* c = CreatureOf(m, 0x32C); if (c && JointsRaw(c, nullptr)) { a = 0.0f; InterlockedIncrement(&g_calls); }
		((Rot_t)Cw::Adr(A_ROTATE))(m, edx, a, x, y, z);
	}
	static void __fastcall RotHandR(void* m, void* edx, float a, float x, float y, float z) {
		uint8_t* c = CreatureOf(m, 0x36C); if (c && JointsRaw(c, nullptr)) a = 0.0f;
		((Rot_t)Cw::Adr(A_ROTATE))(m, edx, a, x, y, z);
	}
	static void __fastcall RotFootL(void* m, void* edx, float a, float x, float y, float z) {
		float fr = 0; uint8_t* c = CreatureOf(m, 0x4AC); if (c && JointsRaw(c, &fr)) a = fr;      // nur feetRotation bleibt
		((Rot_t)Cw::Adr(A_ROTATE))(m, edx, a, x, y, z);
	}
	static void __fastcall RotFootR(void* m, void* edx, float a, float x, float y, float z) {
		uint8_t* c = CreatureOf(m, 0x4EC); if (c && JointsRaw(c, nullptr)) a = 0.0f;
		((Rot_t)Cw::Adr(A_ROTATE))(m, edx, a, x, y, z);
	}

	static int ScanDir(const std::string& dir) {
		int n = 0;
		Cw::DateienRekursiv(dir, 4, { "Teile", "Vorschau" }, [&](const std::string& p, const std::string& nm) {
			if (!Cw::EndetAuf(nm, ".mob")) return true;
			std::ifstream f(p); std::string l; int race = -1; bool setRace = true, joints = false, neck = false;
			while (std::getline(f, l)) {
				if (!l.empty() && l.back() == '\r') l.pop_back();
				if (l.compare(0, 13, "eigene_rasse=") == 0) race = atoi(l.c_str() + 13);
				else if (l.compare(0, 13, "rasse_setzen=") == 0) setRace = atoi(l.c_str() + 13) != 0;
				else if (l.compare(0, 7, "gelenk=") == 0) joints = true;
				else if (l.compare(0, 6, "hals=1") == 0 || l.compare(0, 12, "langer_hals=1") == 0) neck = true;   // langer_hals: nur Kopf starr, ohne tierbild-Ausrichtung
			}
			if (joints && setRace && race >= 200 && race < 1024) { g_race[race] = 1; n++; }
			if (neck && setRace && race >= 200 && race < 1024) { g_neck[race] = 1; InterlockedIncrement(&g_necks); }
			return true;
		});
		return n;
	}
	void Reload() {
		for (int i = 0; i < 1024; i++) { g_race[i] = 0; g_neck[i] = 0; }
		InterlockedExchange(&g_necks, 0);
		int n = ScanDir(MobLab::MobsDir());
		InterlockedExchange(&g_count, n);
		std::cout << "[Gelenke] " << n << " eigene Rassen mit Bein-Gelenken, " << g_necks << " mit langem Hals." << std::endl;
	}
	static bool PatchCall(uint32_t site, void* target, uint32_t expect = A_ROTATE, const char* what = "Bein-Drehung umgebogen") {
		return Cw::Hook::Call("TierGelenke", what, site, expect, target);
	}
	void Install() {
		if (g_patched) return;
		Reload();
		int ok = 0;
		ok += PatchCall(0x423059, (void*)&RotHandL);
		ok += PatchCall(0x423405, (void*)&RotHandR);
		ok += PatchCall(0x423957, (void*)&RotFootL);
		ok += PatchCall(0x423B83, (void*)&RotFootR);
		InterlockedExchange(&g_patched, ok);
		int nk = 0;                                                            // Kopf-Matrix (langer Hals)
		nk += PatchCall(0x4204F0, (void*)&HeadTranslate, A_TRANSLATE, "Kopf-Aufruf umgebogen (langer Hals)");
		nk += PatchCall(0x42053B, (void*)&HeadRotXBody, A_ROTX, "Kopf-Aufruf umgebogen (langer Hals)");
		nk += PatchCall(0x420557, (void*)&HeadRotYBody, A_ROTY, "Kopf-Aufruf umgebogen (langer Hals)");
		nk += PatchCall(0x420574, (void*)&HeadRotZ, A_ROTZ, "Kopf-Aufruf umgebogen (langer Hals)");
		nk += PatchCall(0x420589, (void*)&HeadRotYPose, A_ROTY, "Kopf-Aufruf umgebogen (langer Hals)");
		nk += PatchCall(0x4205BA, (void*)&HeadRotXPose, A_ROTX, "Kopf-Aufruf umgebogen (langer Hals)");
		InterlockedExchange(&g_neckPatched, nk);
		std::cout << "[Gelenke] Langer Hals: " << nk << "/6 Kopf-Aufrufe umgebogen." << std::endl;
		std::cout << "[Gelenke] " << ok << "/4 Bein-Drehungen umgebogen" << (ok == 4 ? "." : " -- Stellen weichen ab, Gelenke wirken nicht voll.") << std::endl;
	}
	std::string Status() {
		char b[240]; snprintf(b, sizeof(b), "Gelenke: %ld Rassen, %ld/4 Aufrufe umgebogen, %ld Vorderbein-Aufrufe mit Gelenk. Langer Hals: %ld Rassen, %ld/6 Kopf-Aufrufe.", g_count, g_patched, g_calls, g_necks, g_neckPatched);
		return b;
	}
}
