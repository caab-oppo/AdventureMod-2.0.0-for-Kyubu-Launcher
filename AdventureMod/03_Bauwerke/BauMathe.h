#pragma once
// Kleine Rechenhilfen, die City.cpp und CityModels.cpp gemeinsam brauchen (vorher in beiden Dateien gleichlautend).
#include <cmath>
#include <cstdint>

namespace BauMathe {
	inline constexpr float kPi = 3.14159265358979f, kTau = 6.28318530717959f;
	inline float U(uint32_t h) { return (float)(h & 0xFFFFFF) / 16777215.0f; }                          // Hash -> 0..1
	inline float Wrap(float a) { a = std::fmod(a, kTau); return a < 0 ? a + kTau : a; }                // Winkel nach 0..2pi
	inline float AngDiff(float a, float b) { float d = Wrap(a - b); return d > kPi ? kTau - d : d; }   // kleinster Winkelabstand
}
