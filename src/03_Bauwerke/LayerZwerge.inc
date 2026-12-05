// LayerZwerge.inc: Bodenschicht der verwinkelten Zwergenstadt (Plan.dwNet): Mauer mit Strebepfeilern und Gittertoren, Strassen, Plaetze,
// Bogenbruecken, Gruenflaechen, Requisiten. Eingebunden von City.cpp im Namensraum City (vor LayerDwarf). Reine Funktion des Plans.
static C3 MatC(const Cw::Material::Farbe& f) { return Safe(C3{ f.r, f.g, f.b }); }

static void LayerDwarfNet(const Plan& p, Layer& L) {
	namespace M = Cw::Material;
	const C3 curb{ 92, 88, 86 }, walk{ 164, 158, 148 }, quoin{ 158, 152, 142 }, iron{ 66, 64, 70 }, dark{ 84, 80, 80 }, cob1{ 132, 126, 118 }, cob2{ 118, 112, 106 };
	const float Rw = p.Rw; const int wallH = 26;
	struct Tw { float x, y, r; int h; };
	std::vector<Tw> tw;
	for (float a : p.towerA) tw.push_back({ p.cx + std::cos(a) * Rw, p.cy + std::sin(a) * Rw, 9.5f, 36 });
	for (int g = 0; g < 4; g++) for (int sgn = -1; sgn <= 1; sgn += 2) { const float a = g * kTau / 4.0f + sgn * 13.0f / Rw; tw.push_back({ p.cx + std::cos(a) * Rw, p.cy + std::sin(a) * Rw, 7.5f, 34 }); }
	static thread_local std::vector<uint8_t> riv; riv.assign(258 * 258, 0);
	bool hasRiv = false;
	for (const Cw::Gewaesser::Lauf& l : p.brooks) {
		int hx0, hy0, hx1, hy1; Cw::Gewaesser::Huelle(l, &hx0, &hy0, &hx1, &hy1);
		if (hx1 + p.cx < L.x0 - 2 || hx0 + p.cx > L.x0 + 257 || hy1 + p.cy < L.y0 - 2 || hy0 + p.cy > L.y0 + 257) continue;
		Cw::Gewaesser::Rastern(l, L.x0 - 1 - p.cx, L.y0 - 1 - p.cy, 258, 258, riv.data()); hasRiv = true;
	}
	auto Riv = [&](int lx, int ly) -> int { return (lx < -1 || ly < -1 || lx > 256 || ly > 256) ? 0 : riv[(size_t)(ly + 1) * 258 + (lx + 1)]; };
	static thread_local std::vector<uint8_t> occ, under;
	occ.assign(256 * 256, 0); under.assign(256 * 256, 0);
	for (const Piece& pc : p.pieces) {
		if (pc.id >= kTreeIdBase) continue;                                  // Baeume: darunter bleibt der gepflasterte Boden
		if (pc.x + pc.w <= L.x0 || pc.x >= L.x0 + 256 || pc.y + pc.d <= L.y0 || pc.y >= L.y0 + 256) continue;
		for (int y = std::max(pc.y, L.y0); y < std::min(pc.y + pc.d, L.y0 + 256); y++) for (int x = std::max(pc.x, L.x0); x < std::min(pc.x + pc.w, L.x0 + 256); x++) under[(size_t)(y - L.y0) * 256 + (x - L.x0)] = 1;
	}
	EMask DM; BuildDistrictMask(p, L.x0, L.y0, DM);
	auto h2 = [&](int x, int y) { return Hash(x, y, 91, p.seed); };
	const uint32_t S0 = p.seed ^ 0x2D57u;
	for (int ly = 0; ly < 256; ly++) for (int lx = 0; lx < 256; lx++) {
		const int wx = L.x0 + lx, wy = L.y0 + ly;
		const float dx = (float)(wx - p.cx), dy = (float)(wy - p.cy), r = std::sqrt(dx * dx + dy * dy);
		if (r > Rw + 12.0f) continue;
		uint8_t& oc = occ[(size_t)ly * 256 + lx];
		const float th = Wrap(std::atan2(dy, dx)), s = th * Rw; const uint32_t h = Hash(wx, wy, 0, p.seed);
		// Tuerme
		bool tower = false;
		for (const Tw& t : tw) {
			const float d = std::sqrt((wx - t.x) * (wx - t.x) + (wy - t.y) * (wy - t.y)); if (d > t.r) continue;
			tower = true;
			const int ua = (int)std::floor(Wrap(std::atan2(wy - t.y, wx - t.x)) * t.r * 1.3f);
			for (int z = 0; z <= t.h; z++) L.Set(wx, wy, z, z == t.h ? Vary(walk, h, 3) : MatC(M::Mauer(ua, z, d > t.r - 1.5f ? 0 : 2, S0 + 1u, M::kGranit, 3)));
			if (d >= t.r - 1.2f && ((int)(Wrap(std::atan2(wy - t.y, wx - t.x)) * t.r)) % 2 == 0) { L.Set(wx, wy, t.h + 1, quoin); L.Set(wx, wy, t.h + 2, quoin); }
			break;
		}
		if (tower) { oc = 1; continue; }
		float gds = 1e9f; int gIdx = -1;
		for (int g = 0; g < 4; g++) { const float d = AngDiff(th, g * kTau / 4.0f) * Rw; if (d < gds) { gds = d; gIdx = g; } }
		// Mauer: unregelmaessige Schichten (Material::Mauer) ohne senkrechte Streifen, Tore als Bogen mit Fallgitter, Kanal mit Gitter, Strebepfeiler innen
		if (std::fabs(r - Rw) <= 3.5f) {
			const int cut = gds <= 5.5f ? (int)(13.0f + 3.0f * std::sqrt(std::max(0.0f, 1.0f - (gds / 5.5f) * (gds / 5.5f)))) : -1;
			const bool rWat = hasRiv && Riv(lx, ly) == Cw::Gewaesser::WASSER;
			int arch = 0;
			if (rWat) { int nw = 0; for (int oy = -1; oy <= 1; oy++) for (int ox = -1; ox <= 1; ox++) if (Riv(lx + ox, ly + oy) == Cw::Gewaesser::WASSER) nw++; arch = nw == 9 ? 9 : 6; }
			const int u = (int)std::floor(s * 1.0f); const int tief = r > Rw + 1.5f ? 0 : (r < Rw - 1.5f ? 1 : 2);
			for (int z = 0; z <= wallH; z++) {
				if (cut >= 0 && z >= 1 && z <= cut) {
					const bool gitter = std::fabs(r - Rw) <= 1.2f && z >= cut - 5 && z <= cut;          // Fallgitter hoch im Torbogen: Stangen und Querstangen dicht
					if (gitter && (((int)std::floor(s)) % 2 == 0 || z % 3 == 0)) L.Set(wx, wy, z, Vary(iron, h >> 2, 3));
					continue;
				}
				if (rWat && z < arch) {
					if (z == 0 && std::fabs(r - Rw) > 1.2f) continue;
					if (std::fabs(r - Rw) <= 1.2f && (((int)std::floor(s)) % 2 == 0 || z % 3 == 0)) L.Set(wx, wy, z, Vary(iron, h >> 2, 3));   // Stangen und Querstangen, dazwischen Luecken fuer das Wasser
					continue;
				}
				C3 c;
				if (z == wallH) c = Vary(walk, h, 3);
				else if (cut >= 0 && z == cut + 1) c = MatC(M::Mauer(u, z, tief, S0 + 5u, M::kSandstein, 1));               // Bogenring
				else if (cut < 0 && gds < 7.2f && gds > 5.5f && z <= cut + 6 + 14) c = MatC(M::Mauer(u / 2, z, tief, S0 + 6u, M::kSandstein, 2));   // Gewaende heller
				else c = MatC(M::Mauer(u, z, tief, S0 + 2u, M::kGranit, 3 + (int)((u / 40 + z / 11) & 1)));
				if (z == 0 && cut >= 0) c = Vary((h & 1) ? cob1 : cob2, h >> 3, 4);
				L.Set(wx, wy, z, c);
			}
			if (r >= Rw + 2.5f && ((int)(s / 2.0f)) % 2 == 0) { L.Set(wx, wy, wallH + 1, quoin); L.Set(wx, wy, wallH + 2, quoin); }
			if (r <= Rw - 2.5f && ((int)(s / 3.0f)) % 3 == 0) L.Set(wx, wy, wallH + 1, MatC(M::Mauer(u, wallH + 1, 0, S0 + 7u, M::kGranit, 2)));
			oc = 1; continue;
		}
		// Strebepfeiler an der Innenseite der Mauer: 3 breit, alle 22 Bloecke, nach oben gestuft (3, 2, 1 Bloecke tief)
		if (r >= Rw - 6.5f && r < Rw - 3.5f && gds > 52.0f && !(hasRiv && Riv(lx, ly) != 0)) {
			const float sc = std::fmod(s, 22.0f) - 11.0f; const int d = (int)std::floor(Rw - 3.5f - r);
			bool nearTw = false; for (const Tw& t : tw) if (std::hypot(wx - t.x, wy - t.y) < t.r + 4.0f) nearTw = true;
			bool nearRiv = false; if (hasRiv) for (int oy = -4; oy <= 4 && !nearRiv; oy += 2) for (int ox = -4; ox <= 4; ox += 2) if (Riv(lx + ox, ly + oy) != 0) { nearRiv = true; break; }
			if (std::fabs(sc) <= 1.5f && !nearTw && !nearRiv) {
				const int top = wallH - 4 - 6 * d;
				for (int z = 0; z <= top; z++) L.Set(wx, wy, z, z == top ? Vary(walk, h, 3) : MatC(M::Mauer((int)std::floor(s), z, 1 + d, S0 + 3u, M::kGranit, 3)));
				oc = 1; continue;
			}
		}
		// Rampen innen neben jedem Tor
		if (r >= Rw - 8.0f && r < Rw - 3.5f && gIdx >= 0) {
			const float srel = SignedAng(th, gIdx * kTau / 4.0f) * Rw;
			if (srel >= 22.0f && srel <= 48.0f) {
				const int top = std::min(wallH, (int)(srel - 22.0f) + 1);
				for (int z = 0; z <= top; z++) L.Set(wx, wy, z, z == top ? Vary(walk, h, 3) : MatC(M::Mauer((int)std::floor(s), z, 2, S0 + 2u, M::kGranit, 3)));
				oc = 1; continue;
			}
		}
		const float rx = dx + 0.5f, ry = dy + 0.5f;
		// Bogenbruecke
		const int bi = p.net.BrueckeAn(rx, ry, 0.5f);
		if (bi >= 0) {
			const Stadtnetz::Bruecke& b = p.net.bruecken[(size_t)bi]; const Plan::NetBridge& nb = p.nbridges[(size_t)bi];
			float t, u; b.Lokal(rx, ry, &t, &u);
			const int i = (int)std::floor(t + b.laenge * 0.5f), j = (int)std::floor(u + nb.r.sy * 0.5f);
			if (i >= 0 && i < nb.r.sx && j >= 0 && j < nb.r.sy) {
				bool any = false;
				for (int z = 0; z < nb.r.sz; z++) { uint8_t cr, cg, cb; if (nb.r.Get(i, j, z, cr, cg, cb)) { L.Set(wx, wy, z, Safe(C3{ cr, cg, cb })); any = true; } }
				if (any) { oc = 3; continue; }
				if (hasRiv && Riv(lx, ly) == Cw::Gewaesser::WASSER) { oc = 3; continue; }
			}
		}
		// Plaetze und Strassen
		uint8_t kl = 0; const float sp = p.net.Spalt(rx, ry, &kl); int pi = -1; const float ps = p.net.PlatzSpalt(rx, ry, &pi);
		const bool wasser = hasRiv && Riv(lx, ly) == Cw::Gewaesser::WASSER;
		if (ps < 0.0f && pi >= 0 && !wasser) {
			const int art = p.net.plaetze[(size_t)pi].art;
			const M::Pflasterart& pa = art == 0 ? M::kPflasterSand : (art == 1 ? M::kPflasterGrau : M::kPflasterHell);
			C3 c = ps > -1.3f ? Vary(curb, h >> 4, 5) : PF(wx, wy, p.seed + 41u + (uint32_t)art, pa, 0.25f, 0.0f);
			L.Set(wx, wy, 0, Vary(c, h >> 6, 3)); oc = 2; continue;
		}
		if (sp < 0.0f && !wasser) {
			C3 c;
			if (sp > -0.9f) c = Vary(curb, h >> 4, 6);
			else if (kl == Stadtnetz::HAENDLERWEG) c = PF(wx, wy, p.seed + 42u, M::kPflasterSand, 0.3f, 0.0f);
			else if (kl == Stadtnetz::HAUPTWEG) c = PF(wx, wy, p.seed + 43u, M::kPflasterGrau, 0.3f, 0.05f);
			else c = PF(wx, wy, p.seed + 44u, M::kPflasterBraun, 0.55f, sp > -1.6f ? 0.35f : 0.1f);
			L.Set(wx, wy, 0, Vary(c, h >> 6, 3)); oc = 2; continue;
		}
		if (wasser) continue;
		if (under[(size_t)ly * 256 + lx]) continue;
		const uint8_t m = DM.At(wx, wy);
		if (m == 75) {                                                     // Fussweg ueber den Fluss: Holzbruecke
			const auto hf = M::Holz(wx, wy, 0, p.seed + 31u, M::kEiche, (DM.At(wx + 1, wy) == 75 || DM.At(wx - 1, wy) == 75) ? 0 : 1);
			L.Set(wx, wy, 0, Safe(C3{ hf.r, hf.g, hf.b }));
			if (DM.At(wx + 1, wy) == 71 || DM.At(wx - 1, wy) == 71 || DM.At(wx, wy + 1) == 71 || DM.At(wx, wy - 1) == 71) L.Set(wx, wy, 1, Vary(C3{ 96, 70, 46 }, h2(wx, wy), 4));
			continue;
		}
		if (m == 70 && hasRiv) {                                           // Uferbruestung (nicht an Bruecken)
			bool w = false, br = false;
			for (int k = 0; k < 4; k++) { const int ox = k == 0 ? 1 : (k == 1 ? -1 : 0), oy = k == 2 ? 1 : (k == 3 ? -1 : 0); const uint8_t q = DM.At(wx + ox, wy + oy); if (q == 71) w = true; if (q == 75) br = true; }
			bool nearBr = p.net.BrueckeAn(rx, ry, 4.0f) >= 0;
			if (w && !br && !nearBr) L.Set(wx, wy, 1, MatC(M::Mauer(wx + wy, 1, 0, S0 + 9u, M::kGranit, 2)));
		}
		C3 col;
		if (m >= 20 && DistrictColor(p, m, wx, wy, true, &col)) { L.Set(wx, wy, 0, Vary(col, Hash(wx, wy, 5, p.seed), 4)); continue; }
		if (m == 0) {
			if (r > Rw - 4.0f) continue;
			const int kind = DwKindAt(p, r, std::atan2(dy, dx));
			if (kind == DW_FELD || kind == DW_FEST) { if (kind == DW_FEST) L.Set(wx, wy, 0, Vary(PF(wx, wy, p.seed + 73u, M::kPflasterGrau, 0.0f, 0.0f), h >> 5, 3)); continue; }
			// Gruen: Streifen an Hauptwegen, Hofwiesen, Moosflecken (weiches Rauschen), sonst Kies
			const float nz = M::Fraktal((float)wx * 0.045f, (float)wy * 0.045f, 3.0f, p.seed + 5u, 3);
			const bool strip = kl != Stadtnetz::GASSE && sp < 7.0f;
			C3 g2;
			if (strip || nz > 0.56f) g2 = Mischton(wx, wy, p.seed + 51u, M::kGras, 0.16f);
			else if (nz > 0.47f) g2 = Mischton(wx, wy, p.seed + 52u, M::kMoos, 0.2f);
			else g2 = DwFloor(kind, wx, wy, p.seed);
			L.Set(wx, wy, 0, Vary(g2, Hash(wx, wy, 6, p.seed), 3));
		}
	}
	// Requisiten: Baenke, Faesser, Kisten, Pilzbeete, Laternen
	static thread_local std::vector<uint8_t> used; used.assign(256 * 256, 0);
	const C3 holz{ 112, 78, 48 }, holz2{ 88, 62, 40 }, band{ 70, 68, 74 }, kiste{ 150, 112, 70 }, stein{ 124, 118, 110 }, stein2{ 104, 100, 96 };
	auto S = [&](int x, int y, int z, C3 c, int a) { L.Set(x, y, z, Vary(c, Hash(x, y, z, p.seed + 55), a)); };
	auto Frei = [&](int wx, int wy) { const int lx = wx - L.x0, ly = wy - L.y0; return lx >= 0 && ly >= 0 && lx < 256 && ly < 256 && occ[(size_t)ly * 256 + lx] != 1 && occ[(size_t)ly * 256 + lx] != 3 && !under[(size_t)ly * 256 + lx] && !used[(size_t)ly * 256 + lx] && !(hasRiv && Riv(lx, ly) != 0); };
	for (const auto& dd : p.doors) for (int oy = -2; oy <= 2; oy++) for (int ox = -3; ox <= 3; ox++) { const int ux = p.cx + (int)std::floor(dd.first) + ox - L.x0, uy = p.cy + (int)std::floor(dd.second) + oy - L.y0; if (ux >= 0 && uy >= 0 && ux < 256 && uy < 256) used[(size_t)uy * 256 + ux] = 1; }
	for (const Plan::NetProp& q : p.nprops) {
		const int x = p.cx + Rnd(q.x), y = p.cy + Rnd(q.y);
		if (x < L.x0 - 4 || x >= L.x0 + 260 || y < L.y0 - 4 || y >= L.y0 + 260) continue;
		const uint32_t g = Hash(x, y, 77, p.seed);
		switch (q.typ) {
			case 0: {                                                          // Steinbank 3 x 1
				const int w = q.rot ? 1 : 3, d = q.rot ? 3 : 1; bool ok = true;
				for (int j = 0; j < d; j++) for (int i = 0; i < w; i++) if (!Frei(x + i, y + j)) ok = false;
				if (!ok) break;
				for (int j = 0; j < d; j++) for (int i = 0; i < w; i++) { const bool end = q.rot ? (j == 0 || j == 2) : (i == 0 || i == 2); S(x + i, y + j, 1, stein, 5); if (end) S(x + i, y + j, 2, stein2, 4); used[(size_t)(y + j - L.y0) * 256 + (x + i - L.x0)] = 1; }
				break; }
			case 1: {                                                          // Fass (zwei Lagen, Eisenband)
				bool ok = true; for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) if (!Frei(x + i, y + j)) ok = false;
				if (!ok) break;
				for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) { S(x + i, y + j, 1, holz, 5); S(x + i, y + j, 2, (i + j) == 1 && (g & 1) ? band : holz2, 4); used[(size_t)(y + j - L.y0) * 256 + (x + i - L.x0)] = 1; }
				break; }
			case 2: {                                                          // Kisten
				bool ok = true; for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) if (!Frei(x + i, y + j)) ok = false;
				if (!ok) break;
				for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) { S(x + i, y + j, 1, kiste, 6); if ((g >> (i + 2 * j)) & 1) S(x + i, y + j, 2, kiste, 6); used[(size_t)(y + j - L.y0) * 256 + (x + i - L.x0)] = 1; }
				break; }
			case 3:                                                            // Laterne am Platzrand
				if (Frei(x, y) && L.In(x, y)) { Post(L, (float)x, (float)y, q.rot ? 1.0f : 0.0f, q.rot ? 0.0f : 1.0f, 5, quoin, iron, dark); used[(size_t)(y - L.y0) * 256 + (x - L.x0)] = 1; }
				break;
			default: {                                                         // Pilzbeet 3 x 3
				bool ok = true; for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) if (!Frei(x - 1 + i, y - 1 + j)) ok = false;
				if (!ok) break;
				for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) { L.Set(x - 1 + i, y - 1 + j, 0, Vary(C3{ 70, 56, 46 }, Hash(x + i, y + j, 3, p.seed), 6)); used[(size_t)(y - 1 + j - L.y0) * 256 + (x - 1 + i - L.x0)] = 1; }
				S(x, y, 1, C3{ 214, 206, 186 }, 4); S(x, y, 2, C3{ 176, 58, 52 }, 6); S(x - 1, y + 1, 1, C3{ 170, 138, 90 }, 6); S(x + 1, y - 1, 1, C3{ 160, 70, 60 }, 6);
				break; }
		}
	}
	// Strassenlaternen: Hauptwege dichter, Gassen vereinzelt (Pfosten am Rand, Laterne zur Fahrbahn)
	for (size_t i = 0; i < p.net.segs.size(); i++) {
		const Stadtnetz::Seg& sg = p.net.segs[i];
		const float mx = p.cx + (sg.x0 + sg.x1) * 0.5f, my = p.cy + (sg.y0 + sg.y1) * 0.5f;
		if (mx < L.x0 - 30 || mx > L.x0 + 286 || my < L.y0 - 30 || my > L.y0 + 286) continue;
		const uint32_t g = Hash((int)i, 1, 0x1A2, p.seed); const bool main = sg.klasse != Stadtnetz::GASSE;
		if (g % 100u >= (main ? 34u : 7u)) continue;
		const float len = std::hypot(sg.x1 - sg.x0, sg.y1 - sg.y0); if (len < 3.0f) continue;
		const float tx = (sg.x1 - sg.x0) / len, ty = (sg.y1 - sg.y0) / len, side = (g >> 8) & 1 ? 1.0f : -1.0f;
		const float lx = (sg.x0 + sg.x1) * 0.5f - ty * side * (sg.hw + 1.4f), ly = (sg.y0 + sg.y1) * 0.5f + tx * side * (sg.hw + 1.4f);
		if (p.net.BrueckeAn(lx, ly, 6.0f) >= 0 || p.net.PlatzSpalt(lx, ly) < 1.0f) continue;
		const int wx = p.cx + Rnd(lx), wy = p.cy + Rnd(ly);
		if (!L.In(wx, wy) || !Frei(wx, wy) || p.net.Spalt(lx, ly) < 0.2f) continue;
		Post(L, p.cx + lx, p.cy + ly, ty * side, -tx * side, 5, quoin, iron, dark); used[(size_t)(wy - L.y0) * 256 + (wx - L.x0)] = 1;
	}
	// Laternen: Mauer innen, Tuerme
	const auto Near = [&](float x, float y) { return x >= L.x0 - 3 && x < L.x0 + 259 && y >= L.y0 - 3 && y < L.y0 + 259; };
	for (const auto& lp : p.lampPosts) { const float x = p.cx + lp[0], y = p.cy + lp[1]; if (Near(x, y)) Post(L, x, y, lp[2], lp[3], 5, quoin, iron, dark); }
	{
		const int nl = (int)(kTau * Rw / 20.0f);
		for (int j = 0; j < nl; j++) {
			const float a = (j + 0.5f) * kTau / nl; bool skip = false;
			for (int g = 0; g < 4; g++) if (AngDiff(a, g * kTau / 4.0f) * Rw < 45.0f) skip = true;
			for (float ta : p.towerA) if (AngDiff(a, ta) * Rw < 12.0f) skip = true;
			if (skip) continue;
			const int x = Rnd(p.cx + std::cos(a) * (Rw - 4.2f)), y = Rnd(p.cy + std::sin(a) * (Rw - 4.2f));
			if (L.In(x, y)) { L.Set(x, y, 23, iron); L.Set(x, y, 22, CityModels::kLantern); L.lanterns++; }
		}
	}
	for (const Tw& t : tw) for (int k = 0; k < 4; k++) {
		const float a = std::atan2(t.y - p.cy, t.x - p.cx) + k * kPi / 2.0f;
		const int x = Rnd(t.x + std::cos(a) * (t.r + 0.8f)), y = Rnd(t.y + std::sin(a) * (t.r + 0.8f));
		if (L.In(x, y)) { L.Set(x, y, t.h - 7, iron); L.Set(x, y, t.h - 8, CityModels::kLantern); L.lanterns++; }
	}
}
