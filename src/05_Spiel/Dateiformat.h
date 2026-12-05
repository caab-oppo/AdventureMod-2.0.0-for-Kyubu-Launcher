#pragma once
// ============================================================================
// Dateiformat.h -- Kleinigkeiten, die Items.cpp und Recipes.cpp beim Lesen ihrer Textdateien teilen.
// ============================================================================
#include "Cw.h"
#include <cstdlib>
#include <string>
#include <vector>

namespace Dateiformat {
	// "0x0B, 0x16,3" -> { 11, 22, 3 }; leere Teile entfallen, Zahlen dezimal oder mit 0x.
	inline std::vector<int> Zahlen(const std::string& v) {
		std::vector<int> r;
		for (const std::string& p : Cw::Teile(v, ',')) { const std::string t = Cw::Trim(p); if (!t.empty()) r.push_back((int)strtol(t.c_str(), nullptr, 0)); }
		return r;
	}
}
