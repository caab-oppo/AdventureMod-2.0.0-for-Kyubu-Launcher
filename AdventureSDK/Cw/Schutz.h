#pragma once
// ============================================================================
// Cw/Schutz.h -- Absturzschutz fuer das Spiel selbst (Client).
//   XAudio2 2.7 festnageln (DllCanUnloadNow meldet faelschlich "entladbar")
//   CoFreeUnusedLibraries[Ex] sperren (entlud COM-DLLs mit laufenden Threads)
//   ScalableFont::getBitmapGlyph 0x65E340: Steuerzeichen und unsinnige Groessen
// Herleitungen: GEHIRN.md (Absturzschutz, 2026-10-08 und 2026-11-03).
// ============================================================================
namespace Cw {
namespace Schutz {
	void Installiere();      // einmal beim Start im Client
}
}
