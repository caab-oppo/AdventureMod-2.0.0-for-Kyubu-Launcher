// stadttest.cpp -- Planpruefung der Stadt OHNE Spiel (nativ unter Linux). Bindet den Planungsteil der City.cpp (bis zu den nativen
// Objekten; Werkzeuge/stadttest.sh schneidet ihn heraus) als Quelltext ein, mit Stub-Kopfzeilen fuer Spiel und LabBridge, und schreibt
//   * eine Pruefsumme (FNV) ueber den ganzen Plan (alle Felder, die schon vor 2026-12 existierten) und ueber die Bodenschicht
//     mehrerer Zonen (Elfen: LayerElf + LayerBridges; Zwerge: LayerDwarf) -- gleiche Eingabe vor und nach dem Umbau = gleiche Summe,
//   * fuer Zwerge ein Bild der Bodenschicht (Stadtkarte) und eine Liste der Bauwerke.
// Bau und Ablauf: Werkzeuge/stadttest.sh
#include CITY_SRC
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include "Cw/Zugang.h"
namespace Cw { std::string InhaltOrdner() { return "Strukturen"; } std::string DatenOrdner() { return ""; } }   // fuer LabStructure.cpp (2026-12-05)

namespace City {
	struct H { uint64_t h = 1469598103934665603ull; void B(const void* p, size_t n) { const uint8_t* b = (const uint8_t*)p; for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ull; } }
	           void I(long v) { B(&v, sizeof(v)); } void F(float f) { B(&f, sizeof(f)); } };
	static uint64_t PlanSum(const Plan& p) {
		H h; h.I(p.kind); h.I(p.cx); h.I(p.cy); h.F(p.R); h.I(p.seed); h.I(p.biome);
		for (const Piece& q : p.pieces) { h.I(q.id); h.I(q.x); h.I(q.y); h.I(q.zoff); h.I(q.rot); h.I(q.culture); h.I(q.w); h.I(q.d); }
		h.F(p.av0); for (int i = 0; i < 6; i++) { h.F(p.avPh[i]); h.F(p.avPh2[i]); }
		for (const ERing& e : p.erings) { h.F(e.r); h.F(e.ph1); h.F(e.ph2); } h.F(p.lAx); h.F(p.lAy);
		for (const ETree& t : p.trees) { h.F(t.x); h.F(t.y); h.I(t.v); h.I(t.platZ); h.I(t.Rp); }
		for (const EPath& t : p.trails) { h.F(t.x0); h.F(t.y0); h.F(t.cxp); h.F(t.cyp); h.F(t.x1); h.F(t.y1); h.I(t.lamp); }
		for (const EBridge& b : p.bridges) { for (const BCell& c : b.deck) { h.I(c.x); h.I(c.y); h.I(c.z); } for (const BCell& c : b.lamps) { h.I(c.x); h.I(c.y); h.I(c.z); } h.I(b.bx0); h.I(b.by0); h.I(b.bx1); h.I(b.by1);
			for (const CityModels::FenceP& f : b.fences) { h.F(f.x); h.F(f.y); h.I(f.z); h.I(f.orient); } }
		for (const EBig& b : p.bigs) { h.F(b.x); h.F(b.y); h.I(b.id); h.I(b.rot); }
		for (const BCell& c : p.spawnPts) { h.I(c.x); h.I(c.y); h.I(c.z); }
		for (const auto& w : p.wells) { h.I(w.first); h.I(w.second); }
		h.F(p.Rw); for (float f : p.rings) h.F(f); for (float f : p.ringHalf) h.F(f); for (float f : p.towerA) h.F(f); h.I(p.landing);
		for (const EDist& d : p.dists) { h.I(d.kind); h.F(d.x); h.F(d.y); h.F(d.r); h.F(d.ra); h.F(d.rb); h.F(d.psi); h.F(d.ph1); h.F(d.ph2); h.F(d.lim0); h.F(d.lim1); h.F(d.plaza); }
		for (const NpcP& n : p.npcs) { h.I(n.kind); h.I(n.x); h.I(n.y); h.I(n.z); h.I(n.a); h.I(n.n); }
		for (const ObjP& o : p.objs) { h.I(o.type); h.F(o.x); h.F(o.y); h.I(o.z); h.I(o.orient); h.F(o.sx); h.F(o.sy); h.F(o.sz); }
		for (const CityModels::FenceP& f : p.penFences) { h.F(f.x); h.F(f.y); h.I(f.z); h.I(f.orient); }
		for (const PenR& g : p.pens) { h.I(g.x0); h.I(g.y0); h.I(g.x1); h.I(g.y1); }
		for (const FieldR& f : p.fields) { h.I(f.x0); h.I(f.y0); h.I(f.x1); h.I(f.y1); h.I(f.crop); h.I(f.alongX); }
		for (const EPath& t : p.dpaths) { h.F(t.x0); h.F(t.y0); h.F(t.cxp); h.F(t.cyp); h.F(t.x1); h.F(t.y1); h.I(t.lamp); }
		for (const EPath& t : p.roads) { h.F(t.x0); h.F(t.y0); h.F(t.cxp); h.F(t.cyp); h.F(t.x1); h.F(t.y1); h.I(t.lamp); }
		for (const auto& a : p.lampPosts) for (float f : a) h.F(f);
		for (const GardenR& g : p.gardens) { h.I(g.x0); h.I(g.y0); h.I(g.x1); h.I(g.y1); h.I(g.style); }
		for (int i : p.dpieces) h.I(i);
		return h.h;
	}
	static uint64_t LayerSum(const Layer& L) {
		H h; for (int z = 0; z < L.L.sz; z++) for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) { uint8_t r, g, b; if (L.L.Get(x, y, z, r, g, b)) { h.I(x); h.I(y); h.I(z); h.I(r); h.I(g); h.I(b); } }
		h.I(L.lanterns); return h.h;
	}
	// nur Belegung (ohne Farben): Plan und Form muessen bei reinen Farbaenderungen bitgleich bleiben
	static uint64_t LayerOcc(const Layer& L) {
		H h; for (int z = 0; z < L.L.sz; z++) for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) { uint8_t r, g, b; if (L.L.Get(x, y, z, r, g, b)) { h.I(x); h.I(y); h.I(z); } }
		h.I(L.lanterns); return h.h;
	}
	// Modell eines Stuecks (nur fuer die Vorschau DUMP): wie EnsureModels, gleicher Samen
	static const Plan* g_dumpPlan = nullptr;
	static bool StructureFor(int id, Lab::Structure& out) {
		if (id >= kTreeIdBase && g_dumpPlan && id - kTreeIdBase < (int)g_dumpPlan->treeM.size()) { out = g_dumpPlan->treeM[(size_t)(id - kTreeIdBase)].src; return true; }
		if (id >= M_DH0 && id < M_DH0 + 4) { out = CityModels::DwarfHouse(id - M_DH0, kModelSeed); return true; }
		if (id == M_FORT) { out = CityModels::Fortress(kModelSeed); return true; }
		if (id >= M_HUT_D && id < M_HUT_D + 4) { out = CityModels::MarketHut(1, id - M_HUT_D, kModelSeed); return true; }
		if (id == M_ALCH_D) { out = CityModels::AlchemyHouse(1, kModelSeed); return true; }
		if (id == M_TEMPLE_D) { out = CityModels::Temple(1, kModelSeed); return true; }
		if (id >= M_STATUE_D && id < M_STATUE_D + 3) { out = CityModels::Statue(id - M_STATUE_D, 1, kModelSeed); return true; }
		if (id >= M_FORGE && id < M_FORGE + 3) { out = RasterToStructure(Werkhoefe::Bauen(id - M_FORGE, kModelSeed).r, "w"); return true; }
		if (id >= M_HOF0 && id < M_HOF0 + Werkhoefe::HOF_ANZAHL) { out = RasterToStructure(Werkhoefe::Hof(id - M_HOF0, kModelSeed).r, "h"); return true; }
		if (id >= M_ZB0 && id < M_ZB0 + Zwergenbauten::ANZAHL) { out = RasterToStructure(Zwergenbauten::Bauen(id - M_ZB0, kModelSeed).r, "z"); return true; }
		if (id >= M_ZH0 && id < M_ZH0 + Zwergenhaeuser::ANZAHL) { out = RasterToStructure(Zwergenhaeuser::Bauen(id - M_ZH0, kModelSeed).r, "h"); return true; }
		if (id >= M_GS0 && id < M_GS0 + Cw::Grossstationen::ANZAHL) { out = RasterToStructure(Cw::Grossstationen::Bauen(id - M_GS0, kModelSeed).r, "g"); return true; }
		return false;
	}
	static void SetDims() {
		g_built = true; g_chestTried = true; g_firTried = true;
		auto D = [&](int id, const Lab::Structure& s) { MakeInfo(g_m[id], s, id == M_ORB); };
		for (int v = 0; v < 4; v++) { D(M_TH0 + v, CityModels::Treehouse(v, kModelSeed)); g_thFences[v] = CityModels::TreehouseFences(v); D(M_THS0 + v, CityModels::Treehouse(v, kModelSeed, true)); }
		D(M_MOTHER, CityModels::MotherTree(kModelSeed)); g_motherFences = CityModels::MotherTreeFences();
		for (int v = 0; v < 4; v++) D(M_DH0 + v, CityModels::DwarfHouse(v, kModelSeed));
		D(M_FORT, CityModels::Fortress(kModelSeed));
		for (int st = 0; st < 2; st++) { for (int v = 0; v < 4; v++) D((st ? M_HUT_D : M_HUT_E) + v, CityModels::MarketHut(st, v, kModelSeed)); D(st ? M_ALCH_D : M_ALCH_E, CityModels::AlchemyHouse(st, kModelSeed)); }
		D(M_TEMPLE_E, CityModels::Temple(0, kModelSeed)); D(M_TEMPLE_D, CityModels::Temple(1, kModelSeed)); D(M_ORB, CityModels::Orb(kModelSeed));
		for (int st = 0; st < 2; st++) for (int v = 0; v < 3; v++) D((st ? M_STATUE_D : M_STATUE_E) + v, CityModels::Statue(v, st, kModelSeed));
		g_m[M_SMITHY].sx = 20; g_m[M_SMITHY].sy = 20; g_m[M_CARPENTER].sx = 20; g_m[M_CARPENTER].sy = 20; g_m[M_WEAVER].sx = 20; g_m[M_WEAVER].sy = 20;
		for (int i = 0; i < 3; i++) g_m[M_SMITHY + 0].sz = 10, (void)i;
		g_m[M_LANDING].sx = 32; g_m[M_LANDING].sy = 32; g_m[M_LANDING].sz = 80; g_m[M_WELL].sx = 10; g_m[M_WELL].sy = 10; g_m[M_WELL].sz = 10;
#ifdef WERKHOEFE_OK
		for (int a = 0; a < Werkhoefe::ART_ANZAHL; a++) {
			Werkhoefe::Gebaeude wg = Werkhoefe::Bauen(a, kModelSeed);
			YardMeta& ym = g_yard[a]; ym.w = wg.r.sx; ym.d = wg.r.sy; ym.fz = wg.fz; ym.tuerX = wg.tuerX; ym.kanalY = wg.kanalY; ym.kanalHalb = wg.kanalHalb; ym.radX = wg.radX; ym.st = wg.stationen; ym.grossArt = wg.grossArt;
			D(M_FORGE + a, RasterToStructure(wg.r, "w"));
		}
		for (int h = 0; h < Werkhoefe::HOF_ANZAHL; h++) D(M_HOF0 + h, RasterToStructure(Werkhoefe::Hof(h, kModelSeed).r, "h"));
		for (int a = 0; a < Zwergenbauten::ANZAHL; a++) D(M_ZB0 + a, RasterToStructure(Zwergenbauten::Bauen(a, kModelSeed).r, "z"));
		for (int a = 0; a < Zwergenhaeuser::ANZAHL; a++) { Werkhoefe::Gebaeude zg = Zwergenhaeuser::Bauen(a, kModelSeed); g_zh[a].w = zg.r.sx; g_zh[a].d = zg.r.sy; g_zh[a].fz = zg.fz; g_zh[a].tuerX = zg.tuerX; D(M_ZH0 + a, RasterToStructure(zg.r, "h")); }
		for (int a = 0; a < Cw::Grossstationen::ANZAHL; a++) { Cw::Grossstationen::Modell gm = Cw::Grossstationen::Bauen(a, kModelSeed); g_gs[a] = gm.station; D(M_GS0 + a, RasterToStructure(gm.r, "g")); }
#endif
	}
	static int Run(int argc, char** argv) {
		const int kind = argc > 1 ? atoi(argv[1]) : ELF; const int cx = argc > 2 ? atoi(argv[2]) : 5000, cy = argc > 3 ? atoi(argv[3]) : -3000;
		const float R = argc > 4 ? (float)atof(argv[4]) : 1170.0f; const uint32_t seed = argc > 5 ? (uint32_t)strtoul(argv[5], nullptr, 10) : 4711u;
		const char* img = argc > 6 ? argv[6] : nullptr;
		printf("dims\n"); SetDims(); printf("dims ok\n");
		if (kind == DWARF) {                                                       // Ersatz fuer Biom-Baeume und Pflanzen (im Spiel: SetTreeProvider/SetPlantProvider)
			for (int v = 0; v < CityModels::kChestnutVariants; v++) g_chestnuts.push_back(CityModels::Chestnut(v, 0x5EED17u));
			SetPlantProvider([](int, std::vector<Lab::Structure>& out) -> bool {
				for (int v = 0; v < 4; v++) { Lab::Structure b; b.Create(5, 5, 4 + v % 2); b.name = "busch";
					for (int z = 0; z < b.sz; z++) for (int y = 0; y < 5; y++) for (int x = 0; x < 5; x++) { const int dx = x - 2, dy = y - 2; if (dx * dx + dy * dy + (z - 1) * (z - 1) * 2 > 5 + v || z == 0 && dx * dx + dy * dy > 1) continue; b.Set(x, y, z, 60 + 10 * v + (x * 7 + y * 3 + z * 5) % 17, 110 + (x * 5 + y * 11) % 30, 54); }
					out.push_back(b); }
				return true; });
		}
		Site s{ kind, cx, cy, R, seed, 3 };
		const clock_t t0 = clock(); const Plan* p = GetPlan(s); g_dumpPlan = p; printf("Planzeit %.2f s\n", (double)(clock() - t0) / CLOCKS_PER_SEC);
		printf("plan %s cx=%d cy=%d R=%d seed=%u: pieces=%zu dists=%zu npcs=%zu objs=%zu houses?  PLANSUM %016llx\n", KindName(kind), cx, cy, (int)R, seed, p->pieces.size(), p->dists.size(), p->npcs.size(), p->objs.size(), (unsigned long long)PlanSum(*p));
		// Bodenschicht: 3 x 3 Zonen um die Mitte
		uint64_t lsum = 1469598103934665603ull, osum = 1469598103934665603ull;
		static Layer L, S; const int zx0 = FloorDiv256(cx), zy0 = FloorDiv256(cy);
		for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
			L.x0 = (zx0 + dx) * 256; L.y0 = (zy0 + dy) * 256; L.any = false; L.lanterns = 0; L.L.Create(256, 256, kind == DWARF ? 40 : kSkyBase + 1);
			S.x0 = L.x0; S.y0 = L.y0; S.any = false; S.lanterns = 0; L.up = nullptr; L.upOff = 0;
			if (kind == ELF) { S.L.Create(256, 256, kSkyH); L.up = &S; L.upOff = kSkyBase + 1; LayerElf(*p, L); LayerBridges(*p, S, L); lsum = lsum * 1099511628211ull ^ LayerSum(S); osum = osum * 1099511628211ull ^ LayerOcc(S); }
			else LayerDwarf(*p, L);
			lsum = lsum * 1099511628211ull ^ LayerSum(L); osum = osum * 1099511628211ull ^ LayerOcc(L);
		}
		printf("LAYERSUM %016llx\nOCCSUM %016llx\n", (unsigned long long)lsum, (unsigned long long)osum);
#ifdef WERKHOEFE_OK
		if (kind == DWARF) {
			printf("dwNew=%d dwG=%.0f %.0f %.0f yards=%zu brooks=%zu labels=%zu\n", (int)p->dwNew, p->dwG[0], p->dwG[1], p->dwG[2], p->yards.size(), p->brooks.size(), p->dwLabels.size());
			int st[0x50] = {}; for (const ObjP& o : p->objs) if (o.type >= 0 && o.type < 0x50) st[o.type]++;
			printf("stations: Ofen %d Amboss %d Spinnrad %d Webstuhl %d Saege %d Werkbank %d Anpassung %d Lagerfeuer %d\n", st[0x47], st[0x48], st[0x49], st[0x4A], st[0x4B], st[0x4C], st[0x4D], st[0x41]);
			for (const Plan::DwYard& y : p->yards) printf("yard art=%d rot=%d lot=(%d,%d)-(%d,%d) piece=(%d,%d %dx%d)\n", y.art, y.rot, y.lx0, y.ly0, y.lx1, y.ly1, p->pieces[y.piece].x - cx, p->pieces[y.piece].y - cy, p->pieces[y.piece].w, p->pieces[y.piece].d);
			if (p->dwNet) {
				for (size_t i = 0; i < p->net.plaetze.size(); i++) { const auto& q = p->net.plaetze[i]; printf("plaza %zu art=%d at %d %d ra=%.0f rb=%.0f\n", i, q.art, (int)q.x, (int)q.y, q.ra, q.rb); }
				for (size_t i = 0; i < p->net.bruecken.size(); i++) { const auto& b = p->net.bruecken[i]; printf("bridge %zu at %d %d dir=%.2f %.2f L=%d B=%d stich=%d deckMax=%d\n", i, (int)b.x, (int)b.y, b.dx, b.dy, b.laenge, b.breite, b.stich, p->nbridges[i].info.deckMax); }
				{   // Pruefungen des Netzes: nichts auf Strassen, Plaetzen oder im Wasser; Tueren an Wegen; Baeume nicht auf Wegen; Bruecken ohne Fehler
					int bad = 0, onRoad = 0, inPlaza = 0, inWater = 0, doorFar = 0, treeRoad = 0, treeDoor = 0, brErr = 0;
					for (const Piece& q : p->pieces) {
						if (q.id >= kTreeIdBase) { const float x = q.x + q.w * 0.5f - cx, y = q.y + q.d * 0.5f - cy; if (p->net.Spalt(x, y) < 1.5f) treeRoad++; for (const auto& d : p->doors) if (std::fabs(d.first - x) < 3.0f && std::fabs(d.second - y) < 3.0f) { treeDoor++; break; } continue; }
						const bool haus = (q.id >= M_ZH0 && q.id < M_ZH0 + Zwergenhaeuser::MS0) || (q.id >= M_ZB0 && q.id < M_ZB0 + Zwergenbauten::ANZAHL);
						if (!haus) continue;
						for (int j = 0; j <= 4; j++) for (int i = 0; i <= 4; i++) {
							const float x = q.x - cx + (q.w - 1) * i / 4.0f + 0.5f, y = q.y - cy + (q.d - 1) * j / 4.0f + 0.5f;
							if (p->net.Spalt(x, y) < 0.0f) { onRoad++; if (onRoad <= 6) { uint8_t kl; const float sp = p->net.Spalt(x, y, &kl); printf("AUFSTRASSE id=%d at %d %d %dx%d sp=%.2f kl=%d\n", q.id, q.x - cx, q.y - cy, q.w, q.d, sp, (int)kl); } goto nextq; }
							if (p->net.PlatzSpalt(x, y) < 0.0f) { inPlaza++; goto nextq; }
							if (NetRiverGap(*p, x, y) < 0.0f) { inWater++; goto nextq; }
						}
						nextq:;
					}
					for (const auto& d : p->doors) if (p->net.Spalt(d.first, d.second) > 7.0f && p->net.PlatzSpalt(d.first, d.second) > 7.0f) doorFar++;
					for (size_t i = 0; i < p->nbridges.size(); i++) { std::vector<std::string> f; brErr += Cw::Bauteile::PruefeBruecke(p->nbridges[i].r, p->nbridges[i].info, f); brErr += Cw::Zugang::Pruefe(p->nbridges[i].r, f); for (const auto& e : f) printf("BRUECKE %zu: %s\n", i, e.c_str()); }
					bad = onRoad + inPlaza + inWater + doorFar + treeRoad + treeDoor + brErr;
					printf("NETZPRUEFUNG: Haeuser auf Strasse %d, im Platz %d, im Wasser %d, Tueren ohne Weg %d, Baeume auf Weg %d, Baeume an Tueren %d, Brueckenfehler %d -> %s\n", onRoad, inPlaza, inWater, doorFar, treeRoad, treeDoor, brErr, bad ? "FEHLER" : "ok");
				}
				int nm = 0, nv = 0; for (const NpcP& n2 : p->npcs) { if (n2.kind == NP_MERCHANT) nm++; if (n2.kind == NP_VENDOR) nv++; } printf("merchants %d vendors %d nprops %zu gardens %zu segs %zu\n", nm, nv, p->nprops.size(), p->gardens.size(), p->net.segs.size());
			}
			for (const Plan::DwLabel& l : p->dwLabels) printf("label %s %d %d\n", l.name, (int)l.x, (int)l.y);
			int cnt[200] = {}; for (const Piece& q : p->pieces) if (q.id >= 0 && q.id < 200) cnt[q.id]++;
			{ int ng = 0; for (const ObjP& o : p->objs) if (o.gross >= 0) { ng++; printf("GROSSSTATION %s bei (%d,%d)\n", Cw::Grossstationen::Name(o.gross), (int)o.x, (int)o.y); } printf("Grossstationen: %d\n", ng); }
			printf("pieces: houses %d, fort %d, wells %d, temples %d, huts %d, alch %d, statues %d, landing %d, forge %d, saw %d, weav %d, hof %d\n", cnt[M_DH0] + cnt[M_DH0 + 1] + cnt[M_DH0 + 2] + cnt[M_DH0 + 3], cnt[M_FORT], cnt[M_WELL], cnt[M_TEMPLE_D], cnt[M_HUT_D] + cnt[M_HUT_D + 1] + cnt[M_HUT_D + 2] + cnt[M_HUT_D + 3], cnt[M_ALCH_D], cnt[M_STATUE_D] + cnt[M_STATUE_D + 1] + cnt[M_STATUE_D + 2], cnt[M_LANDING], cnt[M_FORGE], cnt[M_SAWMILL], cnt[M_WEAVERY], cnt[M_HOF0] + cnt[M_HOF0 + 1] + cnt[M_HOF0 + 2] + cnt[M_HOF0 + 3] + cnt[M_HOF0 + 4] + cnt[M_HOF0 + 5]);
			{   // Kollisionen: Werkhof-Teile gegen alle anderen Bauwerke, Stationen gegen fremde Bauwerke
				int bad = 0;
				for (size_t i = 0; i < p->pieces.size(); i++) {
					const Piece& a = p->pieces[i]; if (!((a.id >= M_FORGE && a.id < M_COUNT))) continue;
					for (size_t j = 0; j < p->pieces.size(); j++) if (j != i && Overlap(a, p->pieces[j], 0)) { bad++; printf("UEBERLAPPUNG Stueck %d (%d,%d) mit Stueck %d (%d,%d)\n", a.id, a.x - cx, a.y - cy, p->pieces[j].id, p->pieces[j].x - cx, p->pieces[j].y - cy); }
				}
				for (const ObjP& o : p->objs) if (o.type >= 0x47 && o.type <= 0x4D && o.gross < 0) {
					const int wx = cx + (int)std::floor(o.x), wy = cy + (int)std::floor(o.y); bool inYard = false;
					for (const Plan::DwYard& y : p->yards) { const Piece& q = p->pieces[y.piece]; if (wx >= q.x && wx < q.x + q.w && wy >= q.y && wy < q.y + q.d) inYard = true; }
					if (!inYard) { bad++; printf("STATION AUSSERHALB (%d,%d)\n", wx - cx, wy - cy); }
				}
				{   // Fluss: kein Bauwerk (ausser Bruecken = keine) und keine Station im Wasser oder auf dem Ufer
					int imWasser = 0;
					for (const Piece& q : p->pieces) {
						bool hit = false;
						for (const Cw::Gewaesser::Lauf& l : p->brooks) {
							int a, b, c, d; Cw::Gewaesser::Huelle(l, &a, &b, &c, &d);
							if (q.x + q.w - 1 < cx + a || q.x > cx + c || q.y + q.d - 1 < cy + b || q.y > cy + d) continue;
							for (int y = q.y; y < q.y + q.d && !hit; y++) for (int x = q.x; x < q.x + q.w && !hit; x++) if (Cw::Gewaesser::KlasseAn(l, x - cx, y - cy) != Cw::Gewaesser::KEIN && !(q.id == M_SAWMILL)) hit = true;
						}
						if (hit) { imWasser++; printf("IM FLUSS Stueck %d (%d,%d) %dx%d\n", q.id, q.x - cx, q.y - cy, q.w, q.d); }
					}
					for (const Cw::Gewaesser::Lauf& l : p->brooks) for (size_t i = 0; i + 1 < l.pts.size(); i++) {
						const float a = std::sqrt(l.pts[i].x * l.pts[i].x + l.pts[i].y * l.pts[i].y), b = std::sqrt(l.pts[i + 1].x * l.pts[i + 1].x + l.pts[i + 1].y * l.pts[i + 1].y);
						if ((a - p->Rw) * (b - p->Rw) <= 0.0f) printf("FLUSS Mauerkreuzung bei (%d,%d) relativ\n", (int)l.pts[i].x, (int)l.pts[i].y);
					}
					bad += imWasser; printf("Fluss: %d Bauwerke im Wasser/Ufer\n", imWasser);
				}
				printf("Kollisionen: %d\n", bad);
			}
			if (const char* dmp = getenv("DUMP")) {                                 // DUMP="x0,y0,w,h,datei" (relativ zur Stadtmitte): Voxelausschnitt (RGB, z-Major, 48 Ebenen) mit Wasser/Bett des Flusses
				int rx = 0, ry = 0, rw = 0, rh = 0; char fn[512] = {}; if (sscanf(dmp, "%d,%d,%d,%d,%511s", &rx, &ry, &rw, &rh, fn) == 5) {
					const int ZH = 64, ZO = 4; std::vector<uint8_t> vox((size_t)rw * rh * ZH * 3, 0);
					for (int zy = FloorDiv256(cy + ry); zy <= FloorDiv256(cy + ry + rh); zy++) for (int zx = FloorDiv256(cx + rx); zx <= FloorDiv256(cx + rx + rw); zx++) {
						L.x0 = zx * 256; L.y0 = zy * 256; L.any = false; L.lanterns = 0; L.L.Create(256, 256, 40); L.up = nullptr; LayerDwarf(*p, L);
						for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) {
							const int wx = L.x0 + x - (cx + rx), wy = L.y0 + y - (cy + ry); if (wx < 0 || wy < 0 || wx >= rw || wy >= rh) continue;
							for (int z = 0; z < 40; z++) { uint8_t r, g, b; if (L.L.Get(x, y, z, r, g, b)) { uint8_t* o = &vox[(((size_t)(z + ZO) * rh + wy) * rw + wx) * 3]; o[0] = r; o[1] = g; o[2] = b; } }
						}
					}
					{   // Bauwerke der Stadt (Modelle, gedreht wie StampPiece) in den Ausschnitt setzen
						static std::map<int, Lab::Structure> cache;
						for (const Piece& q : p->pieces) {
							if (q.x + q.w <= cx + rx || q.x >= cx + rx + rw || q.y + q.d <= cy + ry || q.y >= cy + ry + rh) continue;
							auto it = cache.find(q.id); if (it == cache.end()) { Lab::Structure st; if (!StructureFor(q.id, st)) continue; it = cache.emplace(q.id, st).first; }
							const Lab::Structure& st = it->second;
							for (int z = 0; z < st.sz; z++) for (int my = 0; my < st.sy; my++) for (int mx = 0; mx < st.sx; mx++) {
								uint8_t r, g, b; if (!st.Get(mx, my, z, r, g, b)) continue;
								int wx, wy; Cw::Welt::ModellZuWelt(q.rot, st.sx, st.sy, mx, my, q.x, q.y, &wx, &wy);
								const int vx = wx - (cx + rx), vy = wy - (cy + ry), vz = z + q.zoff + 1 + ZO; if (vx < 0 || vy < 0 || vx >= rw || vy >= rh || vz < 0 || vz >= ZH) continue;
								uint8_t* o = &vox[(((size_t)vz * rh + vy) * rw + vx) * 3]; o[0] = r; o[1] = g; o[2] = b;
							}
						}
					}
					for (const GardenR& g : p->gardens) {                                      // Pflanzen der Hofgaerten (wie StampZone)
						if (p->gardenM.empty()) break;
						for (int wy = cy + g.y0 + 1; wy <= cy + g.y1 - 1; wy++) for (int wx = cx + g.x0 + 1; wx <= cx + g.x1 - 1; wx++) {
							const uint32_t h = Hash(wx, wy, 91, p->seed); const int lx = wx - (cx + g.x0), ly = wy - (cy + g.y0);
							if (!((lx % 4) == 2 && (ly % 4) == 2 && (g.style == 1 || (h & 1)))) continue;
							const Lab::Structure& m = p->gardenM[(h >> 4) % p->gardenM.size()].src;
							for (int z = 0; z < m.sz; z++) for (int y = 0; y < m.sy; y++) for (int x = 0; x < m.sx; x++) { uint8_t r, g2, b; if (!m.Get(x, y, z, r, g2, b)) continue; const int vx = wx - m.sx / 2 + x - (cx + rx), vy = wy - m.sy / 2 + y - (cy + ry), vz = z + 1 + ZO; if (vx < 0 || vy < 0 || vx >= rw || vy >= rh) continue; uint8_t* o = &vox[(((size_t)vz * rh + vy) * rw + vx) * 3]; o[0] = r; o[1] = g2; o[2] = b; }
						}
					}
					for (const Piece& q : p->pieces) if (q.id >= M_ZH0 + Zwergenhaeuser::BR0 && q.id < M_ZH0 + Zwergenhaeuser::BR0 + Zwergenhaeuser::BR_ANZ)
						for (const Zwergenhaeuser::Wasser& w : Zwergenhaeuser::BrunnenWasser(q.id - M_ZH0)) { const int vx = q.x + w.x - (cx + rx), vy = q.y + w.y - (cy + ry), vz = w.z + q.zoff + 1 + ZO; if (vx < 0 || vy < 0 || vx >= rw || vy >= rh || vz < 0 || vz >= ZH) continue; uint8_t* o = &vox[(((size_t)vz * rh + vy) * rw + vx) * 3]; if (!(o[0] || o[1] || o[2])) { o[0] = 70; o[1] = 120; o[2] = 190; } }
					for (int y = 0; y < rh; y++) for (int x = 0; x < rw; x++) {
						int best = 0; for (const Cw::Gewaesser::Lauf& l : p->brooks) best = std::max(best, (int)Cw::Gewaesser::KlasseAn(l, rx + x, ry + y));
						if (best != Cw::Gewaesser::WASSER) continue;
						auto Set = [&](int z, int r, int g, int b) { uint8_t* o = &vox[(((size_t)z * rh + y) * rw + x) * 3]; if (o[0] || o[1] || o[2]) return; o[0] = (uint8_t)r; o[1] = (uint8_t)g; o[2] = (uint8_t)b; };
						Set(1, 104, 100, 96); Set(2, 70, 120, 190); Set(3, 70, 120, 190);
					}
					FILE* f = fopen(fn, "wb"); int hd[3] = { rw, rh, ZH }; fwrite(hd, 4, 3, f); fwrite(vox.data(), 1, vox.size(), f); fclose(f);
				}
			}
			if (img) {                                                              // Stadtkarte: 1 Pixel je Block, Mitte = Bildmitte
				const int N = (int)(2 * (R + 20)); std::vector<uint8_t> im((size_t)N * N * 3, 20);
				const int x0 = cx - N / 2, y0 = cy - N / 2;
				for (int zy = FloorDiv256(y0); zy <= FloorDiv256(y0 + N); zy++) for (int zx = FloorDiv256(x0); zx <= FloorDiv256(x0 + N); zx++) {
					L.x0 = zx * 256; L.y0 = zy * 256; L.any = false; L.lanterns = 0; L.L.Create(256, 256, 40); L.up = nullptr;
					LayerDwarf(*p, L);
					for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) {
						int wx = L.x0 + x - x0, wy = L.y0 + y - y0; if (wx < 0 || wy < 0 || wx >= N || wy >= N) continue;
						uint8_t* o = &im[((size_t)wy * N + wx) * 3]; o[0] = 70; o[1] = 100; o[2] = 60;       // natuerlicher Boden
						for (int z = 0; z < 40; z++) { uint8_t r, g, b; if (L.L.Get(x, y, z, r, g, b)) { o[0] = r; o[1] = g; o[2] = b; } }
					}
				}
				for (const Piece& q : p->pieces) {                                    // Grundflaechen der Bauwerke (Farbe nach Art), Fluss blau
					const bool werk = q.id >= M_FORGE && q.id < M_ZB0, klein = q.id >= M_ZB0 && q.id < M_COUNT;
					const uint8_t cr = werk ? 150 : (klein ? 170 : 120), cg = werk ? 96 : (klein ? 110 : 98), cb = werk ? 70 : (klein ? 66 : 90);
					for (int y = q.y; y < q.y + q.d; y++) for (int x = q.x; x < q.x + q.w; x++) { const int ix = x - x0, iy = y - y0; if (ix < 0 || iy < 0 || ix >= N || iy >= N) continue; uint8_t* o = &im[((size_t)iy * N + ix) * 3]; o[0] = cr; o[1] = cg; o[2] = cb; }
				}
				for (const Cw::Gewaesser::Lauf& l : p->brooks) { int a, b, c, d; Cw::Gewaesser::Huelle(l, &a, &b, &c, &d);
					for (int y = b; y <= d; y++) for (int x = a; x <= c; x++) { const int ix = x + cx - x0, iy = y + cy - y0; if (ix < 0 || iy < 0 || ix >= N || iy >= N) continue; uint8_t* o = &im[((size_t)iy * N + ix) * 3];
						const auto k = Cw::Gewaesser::KlasseAn(l, x, y); if (k == Cw::Gewaesser::WASSER && o[0] == 70 && o[1] == 100) { o[0] = 60; o[1] = 120; o[2] = 200; } } }
				FILE* f = fopen(img, "wb"); fprintf(f, "P6\n%d %d\n255\n", N, N); fwrite(im.data(), 1, im.size(), f); fclose(f);
				FILE* g = fopen((std::string(img) + ".txt").c_str(), "w"); fprintf(g, "%d %d %d\n", x0, y0, N);
				for (const Piece& q : p->pieces) fprintf(g, "P %d %d %d %d %d %d\n", q.id, q.x - x0, q.y - y0, q.w, q.d, q.rot);
				for (const Cw::Gewaesser::Lauf& l : p->brooks) { int a, b, c, d; Cw::Gewaesser::Huelle(l, &a, &b, &c, &d); fprintf(g, "B %d %d %d %d\n", a + cx - x0, b + cy - y0, c + cx - x0, d + cy - y0);
					for (int y = b; y <= d; y++) for (int x = a; x <= c; x++) if (Cw::Gewaesser::KlasseAn(l, x, y) == Cw::Gewaesser::WASSER) fprintf(g, "W %d %d\n", x + cx - x0, y + cy - y0); }
				for (const ObjP& o : p->objs) if (o.type >= 0x47 && o.type <= 0x4D) fprintf(g, "S %d %d %d\n", o.type, (int)(o.x + cx - x0), (int)(o.y + cy - y0));
				fclose(g);
			}
		}
#endif
		return 0;
	}
}
int main(int argc, char** argv) { setvbuf(stdout, nullptr, _IONBF, 0); printf("start\n"); return City::Run(argc, argv); }
