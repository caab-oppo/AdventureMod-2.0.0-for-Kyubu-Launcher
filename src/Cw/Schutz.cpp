#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Schutz.cpp -- siehe Schutz.h.
#include "Schutz.h"
#include "Kern.h"
#include "Adresse.h"
#include "Hook.h"
#include "Seh.h"
#include <windows.h>
#include <iostream>
#include <vector>
#include <algorithm>
#include <cstdio>

namespace Cw {
namespace Schutz {
// XAudio2 2.7 (DirectX SDK Juni 2010) meldet in DllCanUnloadNow faelschlich "entladbar". Ruft irgendein
// Teil des Prozesses CoFreeUnusedLibraries auf -- das tun z. B. die Windows-Dateidialoge des LAB
// (GetOpenFileName/GetSaveFileName) --, wird xaudio2_7.dll entladen, waehrend ihr Audio-Thread noch laeuft.
// Folge: "Ausfuehren an 0x5EBFA5E0 (kein Modul)" -- in beiden Minidumps vom 2026-10-08 liegt die Adresse
// in der ENTLADENEN xaudio2_7.dll (0x5EBC0000..0x5EC4E000). Abhilfe (bekannter Workaround): die DLL selbst
// laden und fuer die Prozessdauer festnageln.
static void PinXAudio27() {
	HMODULE h = LoadLibraryA("xaudio2_7.dll");
	HMODULE pinned = nullptr;
	BOOL ok = h && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_PIN, "xaudio2_7.dll", &pinned);
	std::cout << "[Audio] xaudio2_7.dll " << (ok ? "festgenagelt (Schutz gegen vorzeitiges Entladen)." : "nicht gefunden -- kein Schutz noetig/moeglich.") << std::endl;
}

// 2026-11-03: Grundsaetzlicher Schutz gegen dieselbe Absturzart ("Ausfuehren an ... (kein Modul)" in einem Thread ohne
// Spiel- oder Mod-Rahmen): CoFreeUnusedLibraries[Ex] entlaedt COM-DLLs, deren DllCanUnloadNow "ja" sagt -- auch wenn
// noch ein Thread von ihnen laeuft (xaudio2_7, Shell-Erweiterungen der Datei-/Ordnerdialoge des LAB, ShellExecute).
// Cube World braucht dieses Aufraeumen nicht; beide Funktionen kehren jetzt sofort zurueck (combase + ole32).
static void WINAPI H_CoFreeUnused() {}
static void WINAPI H_CoFreeUnusedEx(DWORD, DWORD) {}
static void BlockComUnload() {
	const char* mods[] = { "combase.dll", "ole32.dll" };
	std::vector<void*> done; int n = 0;
	for (const char* mn : mods) {
		HMODULE m = GetModuleHandleA(mn); if (!m) m = LoadLibraryA(mn); if (!m) continue;
		void* a = (void*)GetProcAddress(m, "CoFreeUnusedLibraries");
		void* b = (void*)GetProcAddress(m, "CoFreeUnusedLibrariesEx");
		if (a && std::find(done.begin(), done.end(), a) == done.end() && Cw::Hook::FunktionPtr("Absturzschutz", "CoFreeUnusedLibraries gesperrt", a, (void*)&H_CoFreeUnused, nullptr)) { done.push_back(a); n++; }
		if (b && std::find(done.begin(), done.end(), b) == done.end() && Cw::Hook::FunktionPtr("Absturzschutz", "CoFreeUnusedLibrariesEx gesperrt", b, (void*)&H_CoFreeUnusedEx, nullptr)) { done.push_back(b); n++; }
	}
	std::cout << "[Absturzschutz] COM-DLLs werden nicht mehr vorzeitig entladen (" << n << " Einsprung" << (n == 1 ? "" : "e") << " gesperrt)." << std::endl;
}

// 2026-11-03: Absturz bei Chatzeilen mit Zeilenumbruch (z. B. CommandsMod "/settime": "Changing time to 6:00.\n").
// Minidump 2026-11-03 19:51:27 (Spielthread): ChatWidget::printMessage zerlegt den Text in Woerter und misst JEDES Wort,
// auch "\n" (Infinite-Cubes ChatWidget.cpp:200..235, measure mit Kontur 2). Dafuer erzeugt ScalableFont die Kontur-Glyphe
// des Steuerzeichens (0x65E340: thiscall(Cache, Zeichen, Kontur), ret 0xC; Cache-Treffer sonst sofort zurueck). Der
// Graustufen-Rasterer von FreeType (0x69A7F0.. gray_record_cell/gray_find_cell) schreibt dabei ueber sein Zellfeld hinaus
// und springt mit zerstoertem jmp_buf zurueck: ESP zeigt in den FreeType-Speicher (FT_MemoryRec 0x6CC560/90/70), EIP
// auf eine Zelle im Heap -> "Ausfuehren an 0x3xxxxxxx (kein Modul)". Abhilfe: Steuerzeichen (< 0x20) bekommen die
// Glyphe des Leerzeichens. Zeilenumbrueche wertet das Spiel VOR der Glyphe aus (eigene Abfrage auf '\n'/'\r'), die
// Zeilenlogik bleibt also gleich; nur die nie sichtbare Glyphe des Steuerzeichens wird nicht mehr gerastert.
typedef void* (__fastcall* GetGlyph_t)(void* font, void* edx, void* cache, unsigned int ch, int stroke);
static GetGlyph_t o_GetGlyph = nullptr;
// 2026-11-03 (2): 0x65E340 ist ScalableFont::getBitmapGlyph (hinted; Infinite-Cubes ScalableFont.cpp:550ff.): bei einem
// Cache-Fehler FT_Set_Char_Size(face [+0xD8], 64*m_width [+0xE0], 64*m_height [+0xE4]), FT_Load_Char, bei Kontur
// FT_Glyph_Stroke (Stroker [+0xDC]), FT_Glyph_To_Bitmap. Der Rasterer stuerzt nur bei unsinnigen Groessen ab (riesig,
// NaN, unendlich: Zellen laufen ueber). Pruefung VOR dem Rastern: Groesse ausserhalb 0 < g < 512 -> keine Glyphe
// (die Aufrufer pruefen auf 0). Jede solche Abweisung wird mit Zeichen und Werten protokolliert (Ursachensuche).
static bool FontSizeRaw(void* font, float* w, float* h) {
	volatile bool ok = false;
	CW_TRY { *w = *(float*)((uint8_t*)font + 0xE0); *h = *(float*)((uint8_t*)font + 0xE4); ok = true; } CW_EXCEPT { ok = false; }
	return ok;
}
static volatile LONG g_glyphRejected = 0;
static void* __fastcall H_GetGlyph(void* font, void* edx, void* cache, unsigned int ch, int stroke) {
	if ((ch & 0xFFFF) < 0x20) ch = (ch & 0xFFFF0000u) | 0x20u;
	float w = 0, h = 0;
	if (font && FontSizeRaw(font, &w, &h) && !(w > 0.0f && w < 512.0f && h > 0.0f && h < 512.0f)) {
		if (InterlockedIncrement(&g_glyphRejected) <= 20) {
			char b[160]; snprintf(b, sizeof(b), "[Absturzschutz] Glyphe abgewiesen: Zeichen 0x%04X '%c', Groesse %g x %g, Kontur %d\n", ch & 0xFFFF,
			                       (ch & 0xFFFF) >= 0x20 && (ch & 0xFFFF) < 0x7F ? (char)ch : '?', w, h, stroke & 0xFF);
			std::cout << b;
		}
		return nullptr;
	}
	return o_GetGlyph(font, edx, cache, ch, stroke);
}
static bool BytesMatchRaw(const uint8_t* p, const uint8_t* pro, size_t n) { return Cw::Hook::VerifyPtr(p, pro, n); }
static void InstallGlyphGuard() {
	uint8_t* p = (uint8_t*)(uintptr_t)Cw::Adr(0x65E340);
	static const uint8_t pro[6] = { 0x55, 0x8B, 0xEC, 0x6A, 0xFF, 0x68 };
	bool ok = BytesMatchRaw(p, pro, 6);
	ok = ok && Cw::Hook::FunktionPtr("Absturzschutz", "ScalableFont::getBitmapGlyph 0x65E340 (Steuerzeichen, Groessenpruefung)", p, (void*)&H_GetGlyph, (void**)&o_GetGlyph);
	std::cout << "[Absturzschutz] Steuerzeichen-Glyphen (Chat mit Zeilenumbruch): " << (ok ? "geschuetzt (0x65E340)" : "FEHLT (Bytes passen nicht)") << std::endl;
}

// Patch-Liste (Patch.h): Kurzbericht ins Log, Manifest <DLL>.patches.json neben die DLL (fuer Mod-Launcher).
void Installiere() {
	if (IstServer()) return;
	PinXAudio27();
	BlockComUnload();
	InstallGlyphGuard();
}
}
}
