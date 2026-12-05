#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Takt.cpp -- siehe Takt.h.
#include "Takt.h"
#include "Kern.h"
#include "Adresse.h"
#include "Hook.h"
#include "Seh.h"
#include "Leistung.h"
#include "Wesen.h"
#include "../Spiel/cwsdk.h"
#include <windows.h>
#include <iostream>
#include <cxxabi.h>
#include <cstdlib>

namespace Cw {
	namespace {
		std::vector<Baustein*> g_mods;
		std::vector<double> g_tickMs;
		bool g_initialized = false;
		volatile int g_current = -1;
		std::vector<void (*)(void*, uint32_t, uint32_t)> g_bild;

		std::string Klartext(const Baustein* b) {
			const char* n = b->Name();
			if (n && strcmp(n, "Baustein") != 0) return n;
			int st = 0;
			char* d = abi::__cxa_demangle(typeid(*b).name(), nullptr, nullptr, &st);
			std::string s = (st == 0 && d) ? d : typeid(*b).name();
			free(d);
			return s;
		}

		// ---- Zonenmeldung: Aufrufstelle 0x46ACD1 (call World::GenerateZone 0x5E4850) ----
		typedef void(__thiscall* GenerateZone_t)(void* world, uint32_t x, uint32_t y);
		GenerateZone_t o_GenerateZone = nullptr;

		bool RufeGenerateZone(void* w, uint32_t x, uint32_t y) {
			volatile bool ok = false;
			CW_TRY { o_GenerateZone(w, x, y); ok = true; } CW_EXCEPT { ok = false; }
			return ok;
		}
		cube::Zone* HoleZone(cube::World* w, int x, int y) {
			cube::Zone* volatile z = nullptr;
			CW_TRY { w->Lock(); z = w->GetZone(x, y); w->Unlock(); } CW_EXCEPT { z = nullptr; }
			return z;
		}
		void __fastcall Hooked_GenerateZone(void* world, void*, uint32_t x, uint32_t y) {
			LARGE_INTEGER t0, t1, fq; QueryPerformanceCounter(&t0);
			Leistung::Herzschlag(Leistung::BEAT_ZONE);
			const bool ok = RufeGenerateZone(world, x, y);
			QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&fq);
			Leistung::ZonenErzeugung((double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)fq.QuadPart);
			if (!ok) return;
			cube::GameController* gc = cube::GetGameController();
			if (!gc) return;
			cube::World* w = (cube::World*)world;
			cube::Zone* zone = HoleZone(w, (int)x, (int)y);
			for (Baustein* m : g_mods) m->OnZoneGenerated(gc, w, (int)x, (int)y, zone);
		}

		// ---- Server-Takt ----
		typedef void(__fastcall* Update_t)(void* world, void* edx, int dt, void* out, void* in);
		Update_t o_Update = nullptr;
		std::vector<Takt::ServerFn> g_ticks;
		volatile LONG c_ticks = 0, c_tickErr = 0;
		int g_hook = 0, g_lastCreatures = 0;
		void* volatile g_world = nullptr;

		void TickSicher(Takt::ServerFn f, void* w, int dt) { CW_TRY { f(w, dt); } CW_EXCEPT { InterlockedIncrement(&c_tickErr); } }
		void __fastcall Hook_Update(void* world, void* edx, int dt, void* out, void* in) {
			o_Update(world, edx, dt, out, in);
			g_world = world;
			InterlockedIncrement(&c_ticks);
			for (Takt::ServerFn f : g_ticks) TickSicher(f, world, dt);
		}
		void ZaehleTakt(void* world, int) {                 // Lebenszeichen im Server-Log (jede Minute)
			static DWORD last = 0; const DWORD now = GetTickCount();
			if (now - last < 60000) return; last = now;
			int n = 0; Wesen::Jedes(world, [&](int64_t, uint8_t*) { n++; });
			g_lastCreatures = n;
			std::cout << "[Server] Takt " << c_ticks << ", Wesen " << n << ", Fehler im Takt " << c_tickErr << "." << std::endl;
		}

		void KYUBU_CALL BeiOverlay(KyubuEvent* ev, void*) {
			const KyubuRenderData* rd = (const KyubuRenderData*)ev->data;
			if (!rd) return;
			for (auto f : g_bild) f(rd->device, rd->width, rd->height);
		}
	}

	void Anmelden(Baustein* b) { if (b) g_mods.push_back(b); }

	namespace Takt {
		void InstalliereZonenMeldung() {
			if (IstServer()) return;           // die Aufrufstelle liegt in der Client-Hauptschleife
			static const uint8_t erwartet[5] = { 0xE8, 0x7A, 0x9B, 0x17, 0x00 };
			if (!Hook::Verify(0x46ACD1, erwartet, 5)) { std::cout << "[Takt] Zonenmeldung: Aufrufstelle 0x46ACD1 weicht ab." << std::endl; return; }
			o_GenerateZone = (GenerateZone_t)(uintptr_t)Adr(0x5E4850);
			Hook::Call("Takt", "GenerateZone-Aufrufstelle 0x46ACD1 (OnZoneGenerated)", 0x46ACD1, 0x5E4850, (void*)&Hooked_GenerateZone);
		}

		void Bild(cube::GameController* gc) {
			if (!gc) return;
			if (!g_initialized) {
				g_initialized = true;
				for (Baustein* m : g_mods) m->OnInitialize(gc);
			}
			static LARGE_INTEGER freq = { };
			if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
			if (g_tickMs.size() != g_mods.size()) g_tickMs.assign(g_mods.size(), 0.0);
			for (size_t i = 0; i < g_mods.size(); i++) {
				LARGE_INTEGER t0, t1;
				QueryPerformanceCounter(&t0);
				g_current = (int)i;
				g_mods[i]->OnGameTick(gc);
				QueryPerformanceCounter(&t1);
				const double ms = (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)freq.QuadPart;
				g_tickMs[i] = g_tickMs[i] * 0.95 + ms * 0.05;
			}
			g_current = -1;
		}
		void BeiBild(void (*fn)(void*, uint32_t, uint32_t)) {
			if (!fn) return;
			if (g_bild.empty() && Bereit()) Api()->subscribe(Mod().handle(), "render.overlay", KY_SIDE_CLIENT, 0, &BeiOverlay, nullptr, nullptr);
			g_bild.push_back(fn);
		}
		const char* AktuellerBaustein() {
			static std::string n;
			const int i = g_current;
			if (i < 0 || i >= (int)g_mods.size()) return "(kein Baustein / Initialisierung)";
			n = Klartext(g_mods[i]);
			return n.c_str();
		}
		void Zeiten(std::vector<std::pair<std::string, double>>& out) {
			out.clear();
			for (size_t i = 0; i < g_mods.size() && i < g_tickMs.size(); i++) out.push_back(std::make_pair(Klartext(g_mods[i]), g_tickMs[i]));
		}

		bool InstalliereServerTakt() {
			if (!IstServer()) return false;
			uint32_t a = Symbol("cube::World::update");
			if (!a) a = AdrSrv(0x5322D0);
			const bool ok = Hook::FunktionPtr("Takt", "cube::World::update (Server 0x5322D0): Welt-Takt", (void*)(uintptr_t)a,
			                                  (void*)&Hook_Update, (void**)&o_Update);
			g_hook = ok ? 1 : -1;
			std::cout << "[Server] Welt-Takt (cube::World::update): " << (ok ? "angemeldet" : "FEHLT") << std::endl;
			if (ok) ImServerTakt(&ZaehleTakt);
			return ok;
		}
		void ImServerTakt(ServerFn f) { if (f) g_ticks.push_back(f); }
		void* ServerWelt() { return g_world; }
		uint32_t ServerSamen() {
			void* w = g_world; if (!w) return 0;
			volatile uint32_t s = 0;
			CW_TRY { s = *(uint32_t*)((uint8_t*)w + 0x800164); } CW_EXCEPT { s = 0; }
			return s;
		}
		std::string ServerStatus() {
			char b[200];
			snprintf(b, sizeof(b), "Server-Takt %s (%ld Takte, %ld Fehler), Wesen %d.",
			         g_hook == 1 ? "aktiv" : g_hook < 0 ? "FEHLT" : "-", (long)c_ticks, (long)c_tickErr, g_lastCreatures);
			return b;
		}
		void JedesWesen(void* world, const std::function<void(int64_t, uint8_t*)>& f) { Wesen::Jedes(world, f); }   // Weiterleitung, siehe Cw/Wesen.h
	}
}
