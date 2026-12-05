#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
#include "Vendors.h"
#include "Cw.h"
#include "09_Lab/LabStructure.h"
#include "05_Spiel/Items.h"
#include "05_Spiel/Recipes.h"
#include "04_Wesen/MobLab.h"
#include "03_Bauwerke/City.h"
#include "WanderingMerchant.h"
#include "AirshipTaxi.h"
#include <windows.h>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <array>
#include <cstring>

// Herleitung: Vendors.h.

namespace Vendors {
	const char* RoleHelp() {
		return "Rollen: markt = eigener Haendler (Marktplatz, Mutterbaum, Festung, Bergdorf), alchemist = am Braustand, "
		       "huette1..huette5 = Haendlerhaeuser im Handelsviertel.";
	}
	std::string Dir() { return Lab::StructuresDir() + "\\Haendler"; }
	using Cw::Trim;
	static int Num(const std::string& v) { std::string t = Trim(v); return (int)strtol(t.c_str(), nullptr, (t.size() > 1 && t[0] == '0' && (t[1] == 'x' || t[1] == 'X')) ? 16 : 10); }
	bool Load(const std::string& path, VendorDef& d, std::string& err) {
		std::ifstream f(path); if (!f) { err = "Datei nicht lesbar: " + path; return false; }
		VendorDef r; std::string line;
		while (std::getline(f, line)) {
			line = Trim(line); if (line.empty() || line[0] == '#') continue;
			size_t eq = line.find('='); if (eq == std::string::npos) continue;
			std::string k = Trim(line.substr(0, eq)), v = Trim(line.substr(eq + 1));
			if (k == "rolle") r.role = v;
			else if (k == "name") r.name = v;
			else if (k == "klasse") r.cls = Num(v) & 0xFF;
			else if (k == "native_waren") r.nativeWares = Num(v) != 0;
			else if (k == "zutaten") r.ingredients = Num(v) != 0;
			else if (k == "traenke") r.potions = Num(v) != 0;
			else if (k == "gegenstaende") r.items = Num(v) != 0;
			else if (k == "anzahl") r.defaultCount = (std::max)(1, (std::min)(999, Num(v)));
			else if (k == "ware") {
				Ware w; w.count = r.defaultCount;
				if (v.compare(0, 5, "item:") == 0) {
					size_t sc = v.find(';'); w.item = Num(v.substr(5, sc == std::string::npos ? std::string::npos : sc - 5));
					if (sc != std::string::npos) w.count = Num(v.substr(sc + 1));
				} else {
					int t[6] = { 0x0B, 0, 0, 1, 0, r.defaultCount }; int n = 0; size_t p = 0;
					while (n < 6 && p <= v.size()) { size_t q = v.find(';', p); t[n++] = Num(v.substr(p, q == std::string::npos ? std::string::npos : q - p)); if (q == std::string::npos) break; p = q + 1; }
					w.type = t[0]; w.sub = t[1]; w.mat = t[2]; w.level = (std::max)(1, t[3]); w.rarity = (std::max)(0, (std::min)(4, t[4])); w.count = t[5];
				}
				w.count = (std::max)(1, (std::min)(999, w.count));
				if ((int)r.wares.size() < 120) r.wares.push_back(w);
			}
		}
		d = r; return true;
	}
	bool Save(const std::string& path, const VendorDef& d, std::string& err) {
		std::ofstream f(path); if (!f) { err = "Datei nicht schreibbar: " + path; return false; }
		char b[96];
		f << "# Haendler (LAB -> Haendler). " << RoleHelp() << "\n";
		f << "rolle=" << d.role << "\nname=" << d.name << "\n";
		snprintf(b, sizeof(b), "0x%02X", d.cls); f << "# klasse: 0x80 Haendler, 0x81..0x83 Dorf-NPC, 0x84 Gastwirt\nklasse=" << b << "\n";
		f << "# native_waren: Waren wie im Dorf (nur Klasse 0x80..0x83)\nnative_waren=" << (d.nativeWares ? 1 : 0) << "\n";
		f << "zutaten=" << (d.ingredients ? 1 : 0) << "\ntraenke=" << (d.potions ? 1 : 0) << "\ngegenstaende=" << (d.items ? 1 : 0) << "\nanzahl=" << d.defaultCount << "\n";
		f << "# ware: Typ;Unterart;Material;Level;Seltenheit;Anzahl  oder  item:<Kennung>;Anzahl\n";
		for (const Ware& w : d.wares) {
			if (w.item > 0) f << "ware=item:" << w.item << ";" << w.count << "\n";
			else { snprintf(b, sizeof(b), "0x%02X;0x%02X;0x%02X;%d;%d;%d", w.type, w.sub, w.mat, w.level, w.rarity, w.count); f << "ware=" << b << "\n"; }
		}
		return true;
	}
	std::vector<std::string> ListFiles() {
		std::vector<std::string> out = Cw::Dateien(Dir(), "*.haendler");
		std::sort(out.begin(), out.end()); return out;
	}
	static std::vector<VendorDef>* volatile g_set = nullptr;           // alte Saetze werden nie freigegeben
	static VendorDef Default(const std::string& role) {
		VendorDef d; d.role = role;
		if (role == "markt") { d.name = "Markthaendler"; d.cls = 0x80; d.potions = true; d.items = true; d.ingredients = true; }
		else if (role == "alchemist") { d.name = "Alchemist"; d.cls = 0x80; d.ingredients = true; d.potions = true; }
		else {
			int k = role.size() > 5 ? atoi(role.c_str() + 5) : 1; if (k < 1 || k > 5) k = 1;
			static const int cls[5] = { 0x80, 0x81, 0x82, 0x83, 0x84 };
			static const char* nm[5] = { "Haendlerhaus 1 (Waffen/Ruestung)", "Haendlerhaus 2", "Haendlerhaus 3", "Haendlerhaus 4", "Haendlerhaus 5 (Gastwirt)" };
			d.name = nm[k - 1]; d.cls = cls[k - 1]; d.nativeWares = k <= 4;
			if (k == 5) { d.potions = true; d.wares.push_back({ 0x01, 0x01, 0, 1, 0, 20, 0 }); d.wares.push_back({ 0x01, 0x02, 0, 1, 0, 20, 0 }); }   // Traenke, Essen
		}
		return d;
	}
	void Reload() {
		Lab::EnsureDir(Lab::StructuresDir()); Lab::EnsureDir(Dir());
		static const char* roles[7] = { "markt", "alchemist", "huette1", "huette2", "huette3", "huette4", "huette5" };
		for (const char* r : roles) {
			std::string p = Dir() + "\\" + r + ".haendler";
			if (GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES) continue;
			std::string e; if (Save(p, Default(r), e)) std::cout << "[Haendler] " << p << " angelegt (LAB -> Haendler)." << std::endl;
		}
		std::vector<VendorDef>* s = new std::vector<VendorDef>();
		for (const std::string& f : ListFiles()) { VendorDef d; std::string e; if (Load(Dir() + "\\" + f, d, e)) { d.file = f; s->push_back(d); } }
		InterlockedExchangePointer((PVOID volatile*)&g_set, s);
	}
	bool ForRole(const std::string& role, VendorDef* out) {
		if (!g_set) Reload();
		std::vector<VendorDef>* s = g_set; if (!s) return false;
		for (const VendorDef& d : *s) if (_stricmp(d.role.c_str(), role.c_str()) == 0) { *out = d; return true; }
		*out = Default(role); return true;
	}
	static void Add(std::vector<uint8_t>& items, std::vector<int>& counts, const uint8_t* it, int n) {
		for (size_t i = 0; i < counts.size(); i++) if (memcmp(&items[i * 0x118], it, 0x14) == 0) return;   // keine Doppelten
		items.insert(items.end(), it, it + 0x118); counts.push_back(n);
	}
	void BuildWares(const VendorDef& d, std::vector<uint8_t>& items, std::vector<int>& counts) {
		uint8_t it[0x118];
		for (const Ware& w : d.wares) {
			Items::ItemDef idf;
			if (w.item > 0) { if (!Items::ById(w.item, &idf)) continue; Items::FillItem(idf, it); }
			else { memset(it, 0, sizeof(it)); it[0] = (uint8_t)w.type; it[1] = (uint8_t)w.sub; it[0x0C] = (uint8_t)w.rarity; it[0x0D] = (uint8_t)w.mat; *(uint16_t*)(it + 0x10) = (uint16_t)(std::max)(1, (std::min)(65535, w.level)); }
			Add(items, counts, it, w.count);
		}
		if (d.items) for (const Items::ItemDef& idf : Items::All()) { if (!idf.enabled) continue; Items::FillItem(idf, it); Add(items, counts, it, d.defaultCount); }
		if (d.ingredients || d.potions) for (const std::string& f : Recipes::ListFiles()) {
			Recipes::RecipeDef r; std::string err;
			if (!Recipes::Load(Recipes::RecipesDir() + "\\" + f, r, err) || !r.enabled) continue;
			if (d.ingredients) for (const Recipes::Ingredient& ig : r.ing) {
				Items::ItemDef idf;
				if (ig.item > 0 && Items::ById(ig.item, &idf)) Items::FillItem(idf, it);
				else { memset(it, 0, sizeof(it)); it[0] = (uint8_t)ig.type; it[1] = (uint8_t)ig.sub; it[0x0D] = (uint8_t)ig.mat; *(uint16_t*)(it + 0x10) = 1; }
				Add(items, counts, it, d.defaultCount);
			}
			if (d.potions) {
				Items::ItemDef idf;
				if (r.outItem > 0 && Items::ById(r.outItem, &idf)) Items::FillItem(idf, it);
				else {
					memset(it, 0, sizeof(it)); it[0] = (uint8_t)r.outType; it[1] = (uint8_t)r.outSub; it[0x0C] = (uint8_t)r.outRarity; it[0x0D] = (uint8_t)r.outMat;
					*(uint16_t*)(it + 0x10) = (uint16_t)(std::max)(1, r.outLevel);
					if (Recipes::NeedsTag(r) && r.effectId > 0) *(uint32_t*)(it + 4) = Recipes::EffectModifier(r.effectId);
				}
				Add(items, counts, it, d.defaultCount);
			}
		}
		if (items.size() > 0x118 * 200) { items.resize(0x118 * 200); counts.resize(200); }
	}
	static bool NativeWaresRaw(cube::GameController* gc, uint8_t* c, int cls) { return Cw::Handel::NativeWaren(gc, c, cls); }
	// eigene Waren als ZUSAETZLICHE Kategorie anhaengen (native bleiben erhalten) bzw. als einzige Kategorie
	static bool WriteRaw(uint8_t* c, const std::vector<uint8_t>& items, const std::vector<int>& counts, bool append) {
		return Cw::Handel::KatalogSchreiben(c, items.data(), (int)counts.size(), counts.data(), 0, append);
	}
	bool HasWares(const uint8_t* c) { return Cw::Handel::HatWaren(c); }          // bei Lesefehler true (nichts anfassen)
	static volatile LONG c_applied = 0;
	bool ApplyTo(cube::GameController* gc, cube::Creature* cr, const VendorDef& d) {
		if (!gc || !cr) return false;
		uint8_t* c = (uint8_t*)cr;
		bool native = d.nativeWares && d.cls >= 0x80 && d.cls <= 0x83 && NativeWaresRaw(gc, c, d.cls);
		std::vector<uint8_t> items; std::vector<int> counts;
		BuildWares(d, items, counts);
		bool own = !counts.empty() && WriteRaw(c, items, counts, native);
		if (native || own) InterlockedIncrement(&c_applied);
		return native || own;
	}
	// ---- Laden-Absicherung (2026-11-30) -------------------------------------------------------------------------------------
	// Absturz 2026-11-30 im Mehrspieler: Cube.exe 0x4C5AF6 liest Reiter [+0x1B0] des Ladenbestands gc+0x800C0C (std::vector,
	// 12 Byte je Reiter) ohne Bereichspruefung; der Bestand war leer (Anfangszeiger 0). Ablauf: Oeffnen 0x4889E0 kopiert den
	// Katalog des angesprochenen Wesens (GUID gc+0x800A70, Kreatur+0x11DC) nach gc+0x800C0C und setzt nur [+0x1B4] = 0, der
	// gewaehlte Reiter [+0x1B0] bleibt vom letzten Laden stehen. Der Server-Haendler hatte im Client noch keinen Katalog (das
	// Abbild traegt das Inventar nicht; nachgetragen wurde nur je Durchgang, NetSpawn.h). Abhilfe:
	//  (1) Hook 0x4889E0: vor dem Kopieren Waren sofort nachtragen (Stadtposten, fester Posten, sonst Rolle "markt").
	//  (2) Hook 0x4C5A60 (Reiter-Klick des Ladenfensters gc+0x80095C): Bestand ohne Speicher (Anfangszeiger 0) -> Wechsel verwerfen.
	//      NICHT bei Reiter >= Anzahl: Der Rueckkauf ist Reiter 1 und wird erst NACH dem Klick angelegt (0x4A2300: bei [+0x1B4] == 1
	//      Bestand auf 2 Reiter, Reiter 1 aus der Rueckkaufliste gc+0x800D3C). Die erste Fassung verwarf ihn (Test 2026-11-30).
	//  Reihenfolge beim Oeffnen: Taxi-NPC (Richtungs-Waren) -> Stadtposten -> fester Posten -> Rolle "markt" nur fuer Mod-Wesen
	//  (GUID 0xCAFEBEEF........); native Haendler werden nie angefasst. Die erste Fassung machte den Taxi-NPC zum Markthaendler.
	typedef void (__fastcall* ShopFn_t)(void* self, void* edx);
	static ShopFn_t o_ShopOpen = nullptr, o_ShopTab = nullptr;
	static volatile LONG c_fillNow = 0, c_tabGuard = 0;
	static void FillBeforeOpen(cube::GameController* gc) {
		if (!gc || !Cw::Netz::ClientLinked()) return;                             // Einzelspieler: der Katalog ist schon da
		uint64_t guid = 0; if (!Cw::Lies((const uint8_t*)gc + 0x800A70, guid) || !guid) return;
		uint8_t* c = MobLab::CreatureInWorld(&gc->world, guid);
		if (!c || HasWares(c)) return;
		const int cls = Cw::LiesFeld<uint8_t>(c, 0x140, 0); if (cls < 0x80 || cls > 0x82) return;     // nur Laeden (wie 0x4889E0: 0x80..0x82)
		static uint64_t failGuid = 0; static DWORD failAt = 0;                    // 0x4889E0 = updateSelectedEntity, kann oft laufen
		if (guid == failGuid && GetTickCount() - failAt < 2000) return;
		const char* how = "Taxi-NPC";
		bool ok = AirshipTaxi::WaresForShop(gc, guid);
		if (!ok) { how = "Stadtposten"; ok = City::WaresForShop(gc, guid); }
		if (!ok) { how = "fester Posten"; ok = AdventureMod::WaresForShop(gc, guid); }
		if (!ok && (uint32_t)(guid >> 32) == 0xCAFEBEEFu) { how = "Rolle markt"; VendorDef d; ForRole("markt", &d); ok = ApplyTo(gc, (cube::Creature*)c, d); }
		if (!ok && (uint32_t)(guid >> 32) != 0xCAFEBEEFu) return;                 // natives Wesen ohne Posten: nichts tun, nichts melden
		if (!ok) { failGuid = guid; failAt = GetTickCount(); } else InterlockedIncrement(&c_fillNow);
		static int logged = 0;
		if (logged++ < 20) std::cout << "[Haendler] Laden geoeffnet, Server-Haendler 0x" << std::hex << guid << std::dec << " hatte keine Waren -> " << how << ": " << (ok ? "nachgetragen." : "NICHT moeglich.") << std::endl;
	}
	static void __fastcall Hook_ShopOpen(void* gc, void* edx) {
		CW_TRY { FillBeforeOpen((cube::GameController*)gc); } CW_EXCEPT {}
		o_ShopOpen(gc, edx);
	}
	// true = Reiterwechsel verwerfen: Der Bestand hat noch keinen Speicher (Anfangszeiger 0) -- dort las das Spiel an 0xC.
	static bool TabOutOfRange(uint8_t* w) {
		CW_TRY {
			const uint32_t st = *(uint32_t*)(w + 0x160); if (!st) return false;    // ohne Bestand prueft das Original selbst
			const int sel = *(int*)(w + 0x1B0), cur = *(int*)(w + 0x1B4);
			if (sel < 0 || sel == cur) return false;                                // das Original tut dann nichts
			if (*(uint32_t*)st != 0) return false;                                  // Speicher da: wie im Original (Rueckkauf!)
			*(int*)(w + 0x1B0) = cur;                                               // Auswahl zuruecknehmen
			return true;
		} CW_EXCEPT { return true; }
	}
	static void __fastcall Hook_ShopTab(void* w, void* edx) {
		if (TabOutOfRange((uint8_t*)w)) {
			const LONG k = InterlockedIncrement(&c_tabGuard);
			if (k <= 10) std::cout << "[Haendler] Laden: Reiterwechsel in leerem Warenbestand abgefangen (" << k << ". Mal)." << std::endl;
			return;
		}
		o_ShopTab(w, edx);
	}
	bool InstallShopGuard() {
		if (Cw::IstServer()) return false;
		static const uint8_t proOpen[] = { 0x55, 0x8B, 0xEC, 0x51, 0x53, 0x8B, 0xD9, 0x56 };   // push ebp; mov ebp,esp; push ecx; push ebx; mov ebx,ecx; push esi
		static const uint8_t proTab[]  = { 0x55, 0x8B, 0xEC, 0x51, 0x56, 0x8B, 0xF1 };         // push ebp; mov ebp,esp; push ecx; push esi; mov esi,ecx
		const bool a = Cw::Hook::Verify(0x4889E0, proOpen, sizeof(proOpen)) && Cw::Hook::Funktion("Vendors", "Laden oeffnen 0x4889E0: Waren des Server-Haendlers sofort nachtragen", 0x4889E0, (void*)&Hook_ShopOpen, (void**)&o_ShopOpen);
		const bool b = Cw::Hook::Verify(0x4C5A60, proTab, sizeof(proTab)) && Cw::Hook::Funktion("Vendors", "Laden-Reiter 0x4C5A60: Reiterwechsel in leerem Bestand abfangen", 0x4C5A60, (void*)&Hook_ShopTab, (void**)&o_ShopTab);
		std::cout << "[Haendler] Laden-Absicherung: Oeffnen " << (a ? "ok" : "FEHLT (Bytes weichen ab)") << ", Reiter " << (b ? "ok" : "FEHLT (Bytes weichen ab)") << "." << std::endl;
		return a && b;
	}
	std::string Status() {
		std::vector<VendorDef>* s = g_set;
		return "Haendler: " + std::to_string(s ? (int)s->size() : 0) + " Dateien (Strukturen\\Haendler), Kataloge gesetzt: " + std::to_string((long)c_applied)
		     + ", beim Oeffnen nachgetragen: " + std::to_string((long)c_fillNow) + ", Reiter abgefangen: " + std::to_string((long)c_tabGuard);
	}
}
