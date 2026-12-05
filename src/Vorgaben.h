#pragma once
// ============================================================================
// Vorgaben.h -- steht als erste Zeile in jeder .cpp (2026-12-05).
//
// Der Katalogbau uebersetzt src/**/*.cpp nur mit -I src -I <sdk> und den kyubu-Koepfen, ohne -D. Die Vorgaben, die
// frueher CMake setzte, stehen deshalb hier, vor dem ersten Windows-Kopf:
//   NOMINMAX             keine min/max-Makros aus windows.h (sonst brechen std::min/std::max)
//   WIN32_LEAN_AND_MEAN  windows.h ohne winsock.h (das Netz nutzt winsock2.h)
//   _CRT_SECURE_NO_WARNINGS, WIN32, _WINDOWS  wie im Visual-Studio-Projekt
// Bibliotheken (Linker): d3d9 gdiplus ws2_32 user32 gdi32 comctl32 comdlg32 shell32 shlwapi ole32 winmm psapi dbghelp
// ============================================================================
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef WIN32
#define WIN32
#endif
#ifndef _WINDOWS
#define _WINDOWS
#endif
