#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// ModelIds.cpp -- feste Modellnummern (Beschreibung: ModelIds.h)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "Cw.h"
#include "ModelIds.h"
#include <algorithm>
#include <atomic>
#include <map>
#include <vector>
#include <cstdio>
#include <iostream>

namespace ModelIds {
	struct Table { std::map<std::string, int> ids; std::vector<std::string> byIdx; uint32_t hash = 0; std::string root; };
	static std::atomic<Table*> g_tab{ nullptr };
	static volatile LONG g_building = 0;

	static std::string Lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); return s; }
	static std::string GameDir() {
		char p[MAX_PATH] = ""; GetModuleFileNameA(NULL, p, MAX_PATH);
		char* s = strrchr(p, '\\'); if (s) *s = 0;
		return Lower(p);
	}
	// absoluter Pfad -> relativ zum Spielordner, klein, '\'
	static std::string Key(const std::string& path, const std::string& root) {
		char full[MAX_PATH] = "";
		if (!GetFullPathNameA(path.c_str(), MAX_PATH, full, nullptr)) return std::string();
		std::string f = Lower(full);
		for (char& c : f) if (c == '/') c = '\\';
		if (f.size() > root.size() + 1 && f.compare(0, root.size(), root) == 0 && f[root.size()] == '\\') return f.substr(root.size() + 1);
		return f;
	}
	static void Scan(const std::string& dir, const std::string& root, std::vector<std::string>& out) {
		Cw::DateienRekursiv(dir, 6, { "Vorschau" }, [&](const std::string& p, const std::string& n) {
			if (Cw::EndetAuf(n, ".cub")) { std::string k = Key(p, root); if (!k.empty()) out.push_back(k); }
			return true;
		});
	}
	void Build() {
		if (g_tab.load() || InterlockedExchange(&g_building, 1)) { while (!g_tab.load()) Sleep(1); return; }
		Table* t = new Table(); t->root = GameDir();
		std::vector<std::string> files; Scan(t->root + "\\strukturen\\mobs", t->root, files);
		std::sort(files.begin(), files.end()); files.erase(std::unique(files.begin(), files.end()), files.end());
		uint32_t h = 2166136261u;
		const int maxN = 0x7FFF - kBase;
		for (size_t i = 0; i < files.size() && (int)i < maxN; i++) {
			t->ids[files[i]] = kBase + (int)i; t->byIdx.push_back(files[i]);
			for (char c : files[i]) { h ^= (uint8_t)c; h *= 16777619u; }
			h ^= 0xFF; h *= 16777619u;
		}
		t->hash = h;
		g_tab.store(t);
		std::cout << "[Modelle] Feste Nummern: " << t->ids.size() << " Teile (Strukturen\\Mobs) ab 0x" << std::hex << kBase
		          << ", Hash " << h << std::dec << "." << std::endl;
	}
	// 2026-11-17: Teile ausserhalb von Strukturen\Mobs (z. B. Hochelfenkoenig-Kopf Strukturen\elfking.cub, Kopie in Teile\Elfen --
	// LAB_ANLEITUNG.md) hatten keine feste Nummer -> der Server liess "Teil der Basisrasse bleibt" (normaler Elfenkopf). Fallback:
	// Dateiname eindeutig unter den Teilen in Strukturen\Mobs -> deren Nummer (Server und Client rechnen gleich).
	static int ByBaseName(const Table* t, const std::string& key) {
		const size_t s = key.find_last_of('\\'); const std::string name = s == std::string::npos ? key : key.substr(s + 1);
		int found = -1;
		for (size_t i = 0; i < t->byIdx.size(); i++) {
			const std::string& k = t->byIdx[i]; const size_t s2 = k.find_last_of('\\');
			if ((s2 == std::string::npos ? k : k.substr(s2 + 1)) != name) continue;
			if (found >= 0) return -1;                                  // mehrdeutig -> keine Nummer raten
			found = kBase + (int)i;
		}
		return found;
	}
	int Get(const std::string& path) {
		Table* t = g_tab.load(); if (!t) { Build(); t = g_tab.load(); }
		const std::string key = Key(path, t->root);
		auto it = t->ids.find(key);
		if (it != t->ids.end()) return it->second;
		const int b = key.empty() ? -1 : ByBaseName(t, key);
		static int logged = 0;
		if (b >= 0 && logged++ < 20) std::cout << "[Modelle] " << key << " nicht unter Strukturen\\Mobs -- gleichnamiges Teil 0x" << std::hex << b << std::dec << " genommen." << std::endl;
		return b;
	}
	std::string PathOf(int idx) {
		Table* t = g_tab.load(); if (!t || idx < kBase || idx >= kBase + (int)t->byIdx.size()) return std::string();
		const std::string& k = t->byIdx[idx - kBase];
		return (k.size() > 1 && k[1] == ':') ? k : t->root + "\\" + k;
	}
	int Count() { Table* t = g_tab.load(); return t ? (int)t->ids.size() : 0; }
	bool InFixedRange(int idx) { return idx >= kBase && idx < kBase + Count(); }
	uint32_t Hash() { Table* t = g_tab.load(); return t ? t->hash : 0; }
	std::string Status() {
		char b[160]; snprintf(b, sizeof(b), "Feste Modellnummern: %d Teile ab 0x%X, Hash %08X.", Count(), kBase, Hash());
		return b;
	}
}
