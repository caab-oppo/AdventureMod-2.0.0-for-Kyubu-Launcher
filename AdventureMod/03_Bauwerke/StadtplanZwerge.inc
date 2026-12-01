// StadtplanZwerge.inc: Planung der verwinkelten Zwergenstadt (ab Radius 900). Wird von City.cpp im Namensraum City eingebunden.
// Reihenfolge: Festung, Brunnen, Landeplatz, Werkhoefe, Tempel, Alchemie, Fluss (schon geplant) -> Plaetze -> Knoten -> Hauptwege
// (mit Bogenbruecken) -> Marktstaende -> Gassen -> Haeuser -> Hofgaerten -> Baeume -> Requisiten.
// Alles rechnet nur aus Stadtmitte, Radius und Samen: Client und Server erhalten denselben Plan.
namespace SN = Stadtnetz;

static float NetRiverGap(const Plan& p, float x, float y) {                   // < 0: im Flussbett samt Ufer (relativ zur Mitte)
	float best = 1e9f;
	for (const Cw::Gewaesser::Lauf& l : p.brooks) {
		const float w = l.halbbreite + l.ufer + 1.0f;
		for (size_t i = 0; i + 1 < l.pts.size(); i++) {
			const float ax = l.pts[i].x, ay = l.pts[i].y, bx = l.pts[i + 1].x, by = l.pts[i + 1].y;
			if (x < std::min(ax, bx) - w - best || x > std::max(ax, bx) + w + best || y < std::min(ay, by) - w - best || y > std::max(ay, by) + w + best) continue;
			best = std::min(best, SN::AbstandStrecke(x, y, ax, ay, bx, by) - w);
		}
	}
	return best;
}

struct NetGrid {                                                                 // Raster der Bauwerke (Welt) fuer Ueberlappungspruefungen
	std::vector<std::vector<int>> cell; std::vector<Piece> ps; int gx0 = 0, gy0 = 0, gw = 0;
	void Init(int cx, int cy, float R) { gx0 = cx - (int)R - 128; gy0 = cy - (int)R - 128; gw = ((int)(2 * R) + 256) / 32 + 2; cell.assign((size_t)gw * gw, {}); ps.clear(); }
	void Add(const Piece& q) {
		const int i = (int)ps.size(); ps.push_back(q);
		for (int gy = std::max(0, (q.y - gy0) / 32); gy <= std::min(gw - 1, (q.y + q.d - gy0) / 32); gy++) for (int gx = std::max(0, (q.x - gx0) / 32); gx <= std::min(gw - 1, (q.x + q.w - gx0) / 32); gx++) cell[(size_t)gy * gw + gx].push_back(i);
	}
	bool Hit(const Piece& a, int m) const {
		for (int gy = std::max(0, (a.y - m - gy0) / 32); gy <= std::min(gw - 1, (a.y + a.d + m - gy0) / 32); gy++)
			for (int gx = std::max(0, (a.x - m - gx0) / 32); gx <= std::min(gw - 1, (a.x + a.w + m - gx0) / 32); gx++)
				for (int i : cell[(size_t)gy * gw + gx]) if (Overlap(a, ps[(size_t)i], m)) return true;
		return false;
	}
	// kleinster Abstand (Bloecke) eines Punktes (Welt) zu einem Bauwerk, hoechstens maxd
	float Dist(float x, float y, float maxd) const {
		float best = maxd;
		for (int gy = std::max(0, (int)(y - maxd - gy0) / 32); gy <= std::min(gw - 1, (int)(y + maxd - gy0) / 32); gy++)
			for (int gx = std::max(0, (int)(x - maxd - gx0) / 32); gx <= std::min(gw - 1, (int)(x + maxd - gx0) / 32); gx++)
				for (int i : cell[(size_t)gy * gw + gx]) { const Piece& q = ps[(size_t)i]; best = std::min(best, RectGap((float)q.x, (float)q.y, (float)(q.x + q.w), (float)(q.y + q.d), x, y)); }
		return best;
	}
};

static void BuildDwNet(Plan& p, std::vector<Piece>& reserved) {
	using SN::Pt; using SN::Seg; using SN::Platz; using SN::Knoten; using SN::Hindernis; using SN::Kante;
	const int cx = p.cx, cy = p.cy; const float Rw = p.Rw; const uint32_t sd = p.seed ^ 0x57ADu;
	SN::Netz& n = p.net; n = SN::Netz();
	const float rIn = 114.0f;                                                    // innerhalb: Platz der Festung
	auto Gap = [&](float x, float y) { return NetRiverGap(p, x, y); };
	auto Rel = [&](const Piece& q, float m) { return Hindernis{ (float)(q.x - cx) - m, (float)(q.y - cy) - m, (float)(q.x - cx + q.w) + m, (float)(q.y - cy + q.d) + m }; };
	std::vector<Hindernis> obst;
	for (const Piece& q : p.pieces) if (q.id < kTreeIdBase) obst.push_back(Rel(q, 0.0f));
	for (const PenR& g : p.pens) obst.push_back({ (float)g.x0, (float)g.y0, g.x1 + 1.0f, g.y1 + 1.0f });
	for (const FieldR& f : p.fields) obst.push_back({ (float)f.x0, (float)f.y0, f.x1 + 1.0f, f.y1 + 1.0f });
	for (const GardenR& g : p.gardens) obst.push_back({ (float)g.x0, (float)g.y0, g.x1 + 1.0f, g.y1 + 1.0f });
	for (const Plan::DwYard& y : p.yards) {                                      // Grundstueck, vorn 28 Bloecke frei fuer die Zufahrt
		Hindernis h{ (float)y.lx0, (float)y.ly0, y.lx1 + 1.0f, y.ly1 + 1.0f };
		switch (y.rot & 3) { case 0: h.y0 += 28; break; case 2: h.y1 -= 28; break; case 3: h.x1 -= 28; break; default: h.x0 += 28; break; }
		obst.push_back(h);
	}
	auto InObst = [&](float x, float y, float m) { for (const Hindernis& h : obst) if (x > h.x0 - m && x < h.x1 + m && y > h.y0 - m && y < h.y1 + m) return true; return false; };

	// ---- 1. Plaetze ----
	auto PlazaOk = [&](const Platz& pl, float margin) {
		const float mr = pl.MaxRadius(), r = std::hypot(pl.x, pl.y);
		if (r - mr < rIn + 4.0f || r + mr > Rw - 26.0f) return false;
		if (Gap(pl.x, pl.y) < mr + 4.0f) return false;
		if (InObst(pl.x, pl.y, mr + margin)) return false;
		for (const Platz& o : n.plaetze) if (std::hypot(o.x - pl.x, o.y - pl.y) < mr + o.MaxRadius() + 26.0f) return false;
		return true;
	};
	auto Place = [&](int art, float ra, float rb, float ang, float rad, int salt) -> int {
		for (int t = 0; t < 40; t++) {
			const uint32_t h = SN::H(salt, t, 501, sd);
			const float f = (float)t / 40.0f;
			const float a = ang + (SN::U(h) - 0.5f) * (0.15f + 0.9f * f), rr = rad + (SN::U(h >> 8) - 0.5f) * (30.0f + 160.0f * f);
			Platz pl; pl.x = std::cos(a) * rr; pl.y = std::sin(a) * rr; pl.art = art;
			pl.ra = ra * (0.9f + 0.2f * SN::U(h >> 12)); pl.rb = rb * (0.9f + 0.2f * SN::U(h >> 16)); pl.psi = SN::U(h >> 4) * kPi;
			for (int k = 0; k < 3; k++) pl.p[k] = SN::U(SN::H(salt, t, 510 + k, sd)) * kTau;
			if (!PlazaOk(pl, 6.0f)) continue;
			n.plaetze.push_back(pl); return (int)n.plaetze.size() - 1;
		}
		return -1;
	};
	const float rMid0 = (rIn + p.dwG[0]) * 0.5f + 6.0f, rMid1 = (p.dwG[0] + p.dwG[1]) * 0.5f, rMid2 = (p.dwG[1] + p.dwG[2]) * 0.5f;
	struct PlSpec { int art; float ra, rb, ang, rad; };
	const PlSpec specs[] = { { 0, 38, 30, -0.3927f, rMid0 }, { 0, 38, 30, 0.3927f, rMid0 }, { 0, 38, 30, 1.1781f, rMid0 }, { 0, 36, 28, 3.534f, rMid0 }, { 0, 36, 28, 5.105f, rMid0 },
	                         { 0, 35, 28, 2.75f, rMid2 }, { 0, 35, 28, 0.4f, rMid2 }, { 0, 34, 27, 3.9f, rMid1 } };
	int salt = 0;
	for (const PlSpec& sp : specs) Place(sp.art, sp.ra, sp.rb, sp.ang, sp.rad, salt++);
	for (int g = 0; g < 4; g++) Place(1, 23, 20, g * kPi / 2.0f, Rw - 52.0f, 100 + g);
	for (int k = 0; k < 4; k++) Place(2, 19, 17, kPi * 0.25f + k * kPi / 2.0f + 0.3f, rMid2 + 40.0f * (k & 1), 200 + k);
	// Brunnen in jedem Platz
	std::vector<int> fountainOf(n.plaetze.size(), -1);
	for (size_t i = 0; i < n.plaetze.size(); i++) {
		const Platz& pl = n.plaetze[i];
		const int a = Zwergenhaeuser::BR0 + (pl.rb >= 19.0f ? 0 : (pl.rb >= 14.5f ? 1 : 2));
		Piece f = MakePiece(M_ZH0 + a, cx + Rnd(pl.x), cy + Rnd(pl.y), 0, 0, -1 - g_zh[a].fz);
		p.pieces.push_back(f); reserved.push_back(f); fountainOf[i] = (int)p.pieces.size() - 1;
	}

	// ---- 2. Knoten und Hauptwege ----
	std::vector<Knoten> kn;
	for (int g = 0; g < 4; g++) kn.push_back({ std::cos(g * kPi / 2.0f) * 128.0f, std::sin(g * kPi / 2.0f) * 128.0f, 0, 12.0f });          // Festungsplatz
	for (size_t i = 0; i < n.plaetze.size(); i++) { const Platz& pl = n.plaetze[i]; Knoten k{ pl.x, pl.y, pl.art == 0 ? 2 : (pl.art == 1 ? 1 : 4), pl.art == 0 ? 11.0f : 10.0f }; k.platz = (int)i; kn.push_back(k); }
	if (p.landing >= 0) {
		const Piece& l = p.pieces[p.landing]; const float lx = l.x + l.w * 0.5f - cx, ly = l.y + l.d * 0.5f - cy, ll = std::hypot(lx, ly);
		for (float d : { 26.0f, 32.0f, 40.0f }) { const float x = lx - lx / ll * d, y = ly - ly / ll * d; if (!InObst(x, y, 10.0f) && Gap(x, y) > 10.0f) { kn.push_back({ x, y, 6, 10.0f }); break; } }
	}
	std::vector<Seg> conn;                                                       // feste Anschlussstuecke
	for (const Plan::DwYard& y : p.yards) {
		const YardMeta& ym = g_yard[y.art]; const Piece& pc = p.pieces[y.piece];
		float nx, ny, gx, gy; ModelToWorldF(pc, ym.w, ym.d, ym.tuerX + 0.5f, -(float)kYardFront[y.art], &nx, &ny); ModelToWorldF(pc, ym.w, ym.d, ym.tuerX + 0.5f, -3.0f, &gx, &gy);
		nx -= cx; ny -= cy; gx -= cx; gy -= cy;
		kn.push_back({ nx, ny, 3, 11.0f }); conn.push_back({ nx, ny, gx, gy, 4.0f, SN::HAENDLERWEG });
	}
	for (const EDist& d : p.dists) {
		const float dl = std::hypot(d.x, d.y), ux = -d.x / dl, uy = -d.y / dl, m = std::max(d.ra, d.rb);
		for (float f : { 0.7f, 1.0f, 1.3f }) { const float x = d.x + ux * (m * f + 10.0f), y = d.y + uy * (m * f + 10.0f); if (!InObst(x, y, 10.0f) && Gap(x, y) > 12.0f && std::hypot(x, y) > rIn + 20.0f) { kn.push_back({ x, y, 5, 9.0f }); break; } }
	}
	for (int g = 0; g < 4; g++) {                                                // Tore: Strasse von der Mauer zum Torplatz
		const float c = std::cos(g * kPi / 2.0f), s = std::sin(g * kPi / 2.0f);
		conn.push_back({ c * (Rw + 3.0f), s * (Rw + 3.0f), c * (Rw - 52.0f), s * (Rw - 52.0f), 6.0f, SN::HAUPTWEG });
	}
	// weitere Kreuzungen: gestreute Knoten (Dart-Throwing, Abstand 185)
	for (int i = 0; i < 6000; i++) {
		const float x = (SN::U(SN::H(i, 1, 502, sd)) * 2.0f - 1.0f) * Rw, y = (SN::U(SN::H(i, 3, 503, sd)) * 2.0f - 1.0f) * Rw, r = std::hypot(x, y);
		if (r < rIn + 40.0f || r > Rw - 64.0f || Gap(x, y) < 18.0f || InObst(x, y, 16.0f)) continue;
		const int kd = DwKindAt(p, r, std::atan2(y, x)); if (kd == DW_FELD) continue;
		bool ok = true; for (const Knoten& k : kn) if (std::hypot(k.x - x, k.y - y) < 185.0f) { ok = false; break; }
		for (const Platz& pl : n.plaetze) if (ok && pl.Spalt(x, y) < 26.0f) ok = false;
		if (ok) kn.push_back({ x, y, 4, 10.0f });
	}
	std::vector<Kante> kanten;
	SN::Wegegraph(kn, obst, n.plaetze, sd, 440.0f, Gap, kanten);
	// Zusammenhang: getrennte Teile durch gerade Kanten verbinden (Notbehelf)
	{
		std::vector<int> par(kn.size()); for (size_t i = 0; i < par.size(); i++) par[i] = (int)i;
		std::function<int(int)> Fd = [&](int a) { return par[(size_t)a] == a ? a : par[(size_t)a] = Fd(par[(size_t)a]); };
		for (const Kante& e : kanten) par[(size_t)Fd(e.a)] = Fd(e.b);
		int fix = 0;
		for (int pass = 0; pass < 40; pass++) {
			float best = 1e9f; int ba = -1, bb = -1;
			for (size_t a = 0; a < kn.size(); a++) for (size_t b = a + 1; b < kn.size(); b++) if (Fd((int)a) != Fd((int)b)) { const float d = std::hypot(kn[a].x - kn[b].x, kn[a].y - kn[b].y); if (d < best) { best = d; ba = (int)a; bb = (int)b; } }
			if (ba < 0) break;
			Kante e; e.a = ba; e.b = bb; e.hw = 0.5f * std::max(kn[(size_t)ba].breite, kn[(size_t)bb].breite); e.klasse = SN::HAUPTWEG;
			const int m = std::max(2, (int)std::ceil(best / 12.0f)); for (int k = 0; k <= m; k++) e.pts.push_back({ kn[(size_t)ba].x + (kn[(size_t)bb].x - kn[(size_t)ba].x) * k / m, kn[(size_t)ba].y + (kn[(size_t)bb].y - kn[(size_t)ba].y) * k / m });
			kanten.push_back(e); par[(size_t)Fd(ba)] = Fd(bb); fix++;
		}
		if (fix) std::cout << "[Stadt] Wegenetz: " << fix << " Notverbindungen" << std::endl;
	}
	// Bogenbruecken an den Kreuzungen mit dem Fluss
	for (Kante& e : kanten) {
		std::vector<Pt> dn; std::vector<float> ds;
		float acc = 0.0f;
		for (size_t i = 0; i + 1 < e.pts.size(); i++) {
			const float L = std::hypot(e.pts[i + 1].x - e.pts[i].x, e.pts[i + 1].y - e.pts[i].y); const int m = std::max(1, (int)std::ceil(L));
			for (int k = 0; k < m; k++) { dn.push_back({ e.pts[i].x + (e.pts[i + 1].x - e.pts[i].x) * k / m, e.pts[i].y + (e.pts[i + 1].y - e.pts[i].y) * k / m }); ds.push_back(acc + L * k / m); }
			acc += L;
		}
		dn.push_back(e.pts.back()); ds.push_back(acc);
		std::vector<std::pair<int, int>> iv;
		for (size_t i = 0; i < dn.size(); i++) if (Gap(dn[i].x, dn[i].y) <= 0.5f) { if (!iv.empty() && (int)i - iv.back().second < 16) iv.back().second = (int)i; else iv.push_back({ (int)i, (int)i }); }
		if (iv.empty()) continue;
		struct Cut { float s0, s1; Pt a, b; };
		std::vector<Cut> cuts; bool drop = false;
		for (const auto& v : iv) {
			const float len = ds[(size_t)v.second] - ds[(size_t)v.first];
			if (len > 44.0f) { drop = true; break; }
			int L = (int)std::ceil(len + 14.0f); if (L % 2 == 0) L++; L = std::max(29, std::min(59, L));
			const int im = (v.first + v.second) / 2, i0 = std::max(0, im - 8), i1 = std::min((int)dn.size() - 1, im + 8);
			float ax = dn[(size_t)i1].x - dn[(size_t)i0].x, ay = dn[(size_t)i1].y - dn[(size_t)i0].y; const float al = std::hypot(ax, ay); ax /= al; ay /= al;
			SN::Bruecke b; b.x = dn[(size_t)im].x; b.y = dn[(size_t)im].y; b.dx = ax; b.dy = ay; b.laenge = L; b.breite = std::max(8, Rnd(2.0f * e.hw)); b.klasse = e.klasse;
			b.stich = std::min(5, Cw::Bauteile::BrueckeStichMax(L));
			if (b.stich < 2) { drop = true; break; }
			bool dup = false; for (const SN::Bruecke& o : n.bruecken) if (std::hypot(o.x - b.x, o.y - b.y) < (o.laenge + L) * 0.5f + 6.0f) dup = true;
			if (dup) { drop = true; break; }
			cuts.push_back({ ds[(size_t)im] - L * 0.5f, ds[(size_t)im] + L * 0.5f, { b.x - ax * L * 0.5f, b.y - ay * L * 0.5f }, { b.x + ax * L * 0.5f, b.y + ay * L * 0.5f } });
			n.bruecken.push_back(b);
		}
		if (drop) { e.pts.clear(); continue; }
		std::vector<Pt> np; float s = 0.0f; size_t ci = 0;
		for (size_t i = 0; i < e.pts.size(); i++) {
			if (i > 0) s += std::hypot(e.pts[i].x - e.pts[i - 1].x, e.pts[i].y - e.pts[i - 1].y);
			while (ci < cuts.size() && s > cuts[ci].s1) { ci++; }
			bool inside = false; for (const Cut& c : cuts) if (s >= c.s0 - 3.0f && s <= c.s1 + 3.0f) inside = true;
			if (!inside) np.push_back(e.pts[i]);
			for (const Cut& c : cuts) if (i + 1 < e.pts.size()) { const float sn = s + std::hypot(e.pts[i + 1].x - e.pts[i].x, e.pts[i + 1].y - e.pts[i].y); if (s < c.s0 - 3.0f && sn >= c.s0 - 3.0f) { np.push_back(c.a); np.push_back(c.b); } }
		}
		e.pts = np;
	}
	for (const Kante& e : kanten) for (size_t i = 0; i + 1 < e.pts.size(); i++) n.segs.push_back({ e.pts[i].x, e.pts[i].y, e.pts[i + 1].x, e.pts[i + 1].y, e.hw, e.klasse });
	for (const Seg& s : conn) n.segs.push_back(s);
	n.Indiziere(Rw);
	// Bruecken-Rasters
	for (const SN::Bruecke& b : n.bruecken) {
		Plan::NetBridge nb; nb.info = {};
		const bool sand = SN::H((int)b.x, (int)b.y, 530, sd) & 1;
		Cw::Bauteile::Bogenbruecke(nb.r, b.laenge, b.breite, b.stich, sand ? Cw::Bauteile::kBrueckeSandstein : Cw::Bauteile::kBrueckeGranit, true, sd + (uint32_t)b.laenge, &nb.info);
		p.nbridges.push_back(std::move(nb));
	}

	// ---- 3. Marktstaende, Haendler und Requisiten an den Plaetzen ----
	NetGrid grid; grid.Init(cx, cy, Rw);
	for (const Piece& q : p.pieces) if (q.id < kTreeIdBase) grid.Add(q);
	for (const Piece& q : reserved) if (q.id == 0) grid.Add(q);
	static const int cls[5] = { 0x80, 0x81, 0x82, 0x83, 0x84 };
	for (size_t i = 0; i < n.plaetze.size(); i++) {
		const Platz& pl = n.plaetze[i]; if (pl.art == 3) continue;
		const int stalls = pl.art == 0 ? 99 : (pl.art == 1 ? 3 : 2);
		int placed = 0, vend = 0; const float a0 = SN::U(SN::H((int)i, 1, 520, sd)) * kTau;
		const int steps = (int)(kTau * pl.MaxRadius() / 13.0f);
		for (int k = 0; k < steps && placed < stalls; k++) {
			const float th = a0 + k * kTau / steps, rr = pl.Radius(th) - 5.5f;
			const float sx = pl.x + std::cos(th) * rr, sy = pl.y + std::sin(th) * rr;
			const int art = Zwergenhaeuser::MS0 + (int)(SN::H((int)i, k, 521, sd) % 3u);
			const int rot = RotFacing(-std::cos(th), -std::sin(th));
			Piece q = MakePiece(M_ZH0 + art, cx + Rnd(sx), cy + Rnd(sy), rot, 1, -1 - g_zh[art - 0].fz);
			bool bad = false;
			for (const Seg& s : n.segs) { if (std::hypot((s.x0 + s.x1) * 0.5f - sx, (s.y0 + s.y1) * 0.5f - sy) > 60.0f) continue; for (int yy = q.y; yy <= q.y + q.d && !bad; yy += 2) for (int xx = q.x; xx <= q.x + q.w && !bad; xx += 2) if (SN::AbstandStrecke((float)(xx - cx), (float)(yy - cy), s.x0, s.y0, s.x1, s.y1) < s.hw + 1.0f) bad = true; if (bad) break; }
			if (bad || grid.Hit(q, 1)) continue;
			p.pieces.push_back(q); grid.Add(q); placed++;
			if (pl.art == 0 && vend < 3) {                                       // Haendler hinter der Theke
				int vx, vy; ModelToWorld(q, g_zh[art].w, g_zh[art].d, g_zh[art].w / 2, 3, &vx, &vy);
				if (vend == 0) p.npcs.push_back({ NP_MERCHANT, vx - cx, vy - cy, 1, 0, 1 });
				else p.npcs.push_back({ NP_VENDOR, vx - cx, vy - cy, 1, cls[(vend + (int)i) % 5], 1 });
				vend++;
			}
		}
		// Baenke, Faesser, Kisten und Laternen am Rand zwischen den Staenden
		for (int k = 0; k < steps; k++) {
			const float th = a0 + (k + 0.5f) * kTau / steps, rr = pl.Radius(th) - 2.2f; const uint32_t h = SN::H((int)i, k, 522, sd);
			const float x = pl.x + std::cos(th) * rr, y = pl.y + std::sin(th) * rr;
			Piece t{ 0, cx + Rnd(x) - 2, cy + Rnd(y) - 2, 0, 0, 0, 5, 5 };
			if (grid.Hit(t, 1)) continue;
			bool onRoad = false; uint8_t kl; if (n.Spalt(x, y, &kl) < 1.5f && kl != SN::GASSE) onRoad = true; if (onRoad) continue;
			const int typ = (h >> 3) % 6 < 3 ? 0 : ((h >> 3) % 6 == 3 ? 1 : ((h >> 3) % 6 == 4 ? 2 : 3));
			p.nprops.push_back({ typ, x, y, (std::fabs(std::cos(th)) > std::fabs(std::sin(th))) ? 1 : 0 });
		}
	}

	// ---- 4. Gassen (gestoertes Voronoi-Muster), danach Zusammenhang und Hindernisse pruefen ----
	{
		const size_t nMain = n.segs.size();
		auto Erlaubt = [&](float x, float y) {
			const float r = std::hypot(x, y); if (r < rIn + 8.0f || r > Rw - 16.0f) return false;
			const int kd = DwKindAt(p, r, std::atan2(y, x)); if (kd == DW_FELD || kd == DW_FEST) return false;
			return true;
		};
		SN::ErzeugeGassen(n, Rw, sd, 46.0f, [&](float x, float y) { return 0.2f; }, Erlaubt);
		std::vector<Seg> gassen(n.segs.begin() + (long)nMain, n.segs.end()); n.segs.resize(nMain);
		std::vector<SN::Pt> kerne2; for (const SN::Pt& k : n.kerne) if (Erlaubt(k.x, k.y)) kerne2.push_back(k); n.kerne = kerne2;
		std::vector<Seg> ok;
		for (const Seg& g : gassen) {
			const float L = std::hypot(g.x1 - g.x0, g.y1 - g.y0); const int m = std::max(2, (int)(L / 2.0f)); bool bad = false;
			for (int k = 0; k <= m && !bad; k++) {
				const float x = g.x0 + (g.x1 - g.x0) * k / m, y = g.y0 + (g.y1 - g.y0) * k / m;
				if (!Erlaubt(x, y) || Gap(x, y) < g.hw + 2.0f || n.PlatzSpalt(x, y) < g.hw + 1.0f || n.BrueckeAn(x, y, g.hw + 3.0f) >= 0) bad = true;
				else if (grid.Dist((float)cx + x, (float)cy + y, g.hw + 1.5f) < g.hw + 1.0f) bad = true;
			}
			for (const Piece& q : reserved) if (!bad && q.id == 0 && q.w > 0) { const float x0 = (float)(q.x - cx), y0 = (float)(q.y - cy); if (std::max(g.x0, g.x1) > x0 && std::min(g.x0, g.x1) < x0 + q.w && std::max(g.y0, g.y1) > y0 && std::min(g.y0, g.y1) < y0 + q.d) bad = true; }
			if (!bad) ok.push_back(g);
		}
		// Zusammenhang mit dem Hauptnetz: Endpunkte (auf 0,5 gerundet) in Komponenten, die einen Hauptweg oder Platz beruehren, bleiben
		std::map<std::pair<int, int>, int> id; std::vector<int> par;
		auto Id = [&](float x, float y) { const std::pair<int, int> k{ Rnd(x * 2.0f), Rnd(y * 2.0f) }; auto it = id.find(k); if (it != id.end()) return it->second; par.push_back((int)par.size()); return id[k] = (int)par.size() - 1; };
		std::function<int(int)> Fd = [&](int a) { return par[(size_t)a] == a ? a : par[(size_t)a] = Fd(par[(size_t)a]); };
		std::vector<std::pair<int, int>> ends;
		for (const Seg& g : ok) { const int a = Id(g.x0, g.y0), b = Id(g.x1, g.y1); ends.push_back({ a, b }); par[(size_t)Fd(a)] = Fd(b); }
		std::vector<char> anchored(par.size(), 0);
		for (size_t i = 0; i < ok.size(); i++) for (int e = 0; e < 2; e++) {
			const float x = e ? ok[i].x1 : ok[i].x0, y = e ? ok[i].y1 : ok[i].y0; uint8_t kl;
			if ((n.Spalt(x, y, &kl) < ok[i].hw + 1.5f && kl != SN::GASSE) || n.PlatzSpalt(x, y) < 2.0f) anchored[(size_t)Fd(e ? ends[i].second : ends[i].first)] = 1;
		}
		int kept = 0;
		for (size_t i = 0; i < ok.size(); i++) if (anchored[(size_t)Fd(ends[i].first)]) { n.segs.push_back(ok[i]); kept++; }
		n.Indiziere(Rw);
		std::cout << "[Stadt] Gassen: " << kept << " von " << gassen.size() << " Stuecken, " << n.kerne.size() << " Hofkerne." << std::endl;
	}

	// ---- 5. Haeuser entlang aller Strassen und Gassen ----
	std::vector<Piece> houses;
	{
		auto RectOk = [&](const Piece& q, float clear, bool strictRoad) {
			const float x0 = (float)(q.x - cx), y0 = (float)(q.y - cy), x1 = x0 + q.w, y1 = y0 + q.d;
			const float fx = std::max(std::fabs(x0), std::fabs(x1)), fy = std::max(std::fabs(y0), std::fabs(y1));
			if (std::hypot(fx, fy) > Rw - 12.0f) return false;
			const float nx = std::max(x0, std::min(0.0f, x1)), ny = std::max(y0, std::min(0.0f, y1)); if (std::hypot(nx, ny) < rIn + 2.0f) return false;
			const float mx = (x0 + x1) * 0.5f, my = (y0 + y1) * 0.5f; const int kd = DwKindAt(p, std::hypot(mx, my), std::atan2(my, mx));
			if (kd == DW_FELD || kd == DW_FEST) return false;
			const int nxs = std::max(2, (q.w + 2) / 3), nys = std::max(2, (q.d + 2) / 3);
			for (int j = 0; j <= nys; j++) for (int i = 0; i <= nxs; i++) {
				const float x = x0 + (x1 - x0) * i / (float)nxs, y = y0 + (y1 - y0) * j / (float)nys;
				if (n.Spalt(x, y) < clear || n.PlatzSpalt(x, y) < 2.5f || n.BrueckeAn(x, y, 3.0f) >= 0 || Gap(x, y) < 3.0f) return false;
			}
			(void)strictRoad;
			return !grid.Hit(q, 1) && !InObst(mx, my, 0.0f) ? true : false;
		};
		std::vector<Seg> fs = n.segs; std::vector<SN::Pt> rimC(fs.size(), SN::Pt{ 0.0f, 0.0f }); std::vector<char> isRim(fs.size(), 0);
		std::vector<size_t> order;
		for (size_t i = 0; i < n.plaetze.size(); i++) {                         // Platzrand: Laeden und Haeuser schauen auf den Platz
			const Platz& pl = n.plaetze[i]; if (pl.art == 2) continue; const int m = (int)(kTau * pl.MaxRadius() / 9.0f);
			for (int k = 0; k < m; k++) {
				const float a0 = k * kTau / m, a1 = (k + 1) * kTau / m, r0 = pl.Radius(a0) + 7.5f, r1 = pl.Radius(a1) + 7.5f;
				fs.push_back({ pl.x + std::cos(a0) * r0, pl.y + std::sin(a0) * r0, pl.x + std::cos(a1) * r1, pl.y + std::sin(a1) * r1, -5.0f, SN::GASSE }); rimC.push_back({ pl.x, pl.y }); isRim.push_back(1);
				order.push_back(fs.size() - 1);
			}
		}
		for (size_t i = 0; i < n.segs.size(); i++) if (n.segs[i].klasse != SN::GASSE) order.push_back(i);
		for (size_t i = 0; i < n.segs.size(); i++) if (n.segs[i].klasse == SN::GASSE) order.push_back(i);
		for (size_t oi : order) {
			const Seg& s = fs[oi]; const float L = std::hypot(s.x1 - s.x0, s.y1 - s.y0); if (L < 4.0f) continue;
			const float tx = (s.x1 - s.x0) / L, ty = (s.y1 - s.y0) / L; const bool mainRoad = s.klasse != SN::GASSE;
			const float setback = mainRoad ? 4.0f : 1.0f;
			for (int side = -1; side <= 1; side += 2) {
				if (isRim[oi]) { const float mx2 = (s.x0 + s.x1) * 0.5f - rimC[oi].x, my2 = (s.y0 + s.y1) * 0.5f - rimC[oi].y; if (-ty * side * mx2 + tx * side * my2 < 0.0f) continue; }
				const float nx = -ty * side, ny = tx * side;                      // Normale zur Hausseite; Vorderseite zeigt zur Strasse (-n)
				float t = 1.0f + 3.0f * SN::U(SN::H((int)oi, side, 540, sd));
				for (int guard = 0; guard < 40 && t < L - 2.0f; guard++) {
					const uint32_t h = SN::H((int)oi * 2 + (side > 0), guard, 541, sd);
					const float px = s.x0 + tx * t, py = s.y0 + ty * t;
					const int kd = DwKindAt(p, std::hypot(px, py), std::atan2(py, px));
					int art;
					const uint32_t w = (h >> 4) % 100u;
					if (kd == DW_WERK && w < 70) { static const int kPick[10] = { 0, 0, 0, 2, 2, 2, 1, 3, 3, 0 }; art = -1 - kPick[(h >> 12) % 10]; }
					else if (w < 30) art = Zwergenhaeuser::TH0 + (int)((h >> 12) % 4u); else art = Zwergenhaeuser::WH0 + (int)((h >> 12) % 10u);
					const int id = art < 0 ? M_ZB0 + (-1 - art) : M_ZH0 + art; const MInfo& m = g_m[id];
					const int rot = RotFacing(-nx, -ny); const int rw = (rot & 1) ? m.sy : m.sx, rd = (rot & 1) ? m.sx : m.sy;
					const float along = std::fabs(tx) * rw + std::fabs(ty) * rd, ext = std::fabs(nx) * rw * 0.5f + std::fabs(ny) * rd * 0.5f;
					bool done = false;
					for (int extra = 0; extra < 5 && !done; extra++) {
						const float dd = s.hw + setback + ext + (float)extra;
						const float mx = px + tx * along * 0.5f + nx * dd, my = py + ty * along * 0.5f + ny * dd;
						Piece q = MakePiece(id, cx + Rnd(mx), cy + Rnd(my), rot, 1, art < 0 ? -1 : -1 - g_zh[art].fz);
						if (!RectOk(q, 0.8f, false)) continue;
						{ int dxw, dyw; ModelToWorld(q, m.sx, m.sy, art < 0 ? m.sx / 2 : g_zh[art].tuerX, -2, &dxw, &dyw); const float ddx = (float)(dxw - cx) + 0.5f, ddy = (float)(dyw - cy) + 0.5f;
						  if (n.Spalt(ddx, ddy) > 5.5f && n.PlatzSpalt(ddx, ddy) > 5.5f) continue; }
						houses.push_back(q); grid.Add(q); done = true;
						{ int dxw, dyw; ModelToWorld(q, m.sx, m.sy, art < 0 ? m.sx / 2 : g_zh[art].tuerX, -2, &dxw, &dyw); p.doors.push_back({ (float)(dxw - cx) + 0.5f, (float)(dyw - cy) + 0.5f }); }
					}
					t += done ? along + 1.0f + (float)(h % 3u) : 4.0f;
				}
			}
		}
		std::cout << "[Stadt] Haeuser: " << houses.size() << std::endl;
		p.pieces.insert(p.pieces.end(), houses.begin(), houses.end());
	}

	// ---- 6. Hofgaerten in den Kernen der Blocks ----
	{
		static const int kSz[3][2] = { { 12, 9 }, { 9, 7 }, { 7, 6 } };
		for (size_t i = 0; i < n.kerne.size(); i++) {
			const uint32_t h = SN::H((int)i, 3, 550, sd); if (h % 100u >= 55u) continue;
			for (int v = 0; v < 3; v++) {
				const int w = kSz[v][0], d = kSz[v][1]; const int x0 = Rnd(n.kerne[i].x) - w / 2, y0 = Rnd(n.kerne[i].y) - d / 2;
				Piece q{ 0, cx + x0 - 1, cy + y0 - 1, 0, 0, 0, w + 2, d + 2 };
				if (grid.Hit(q, 1)) continue;
				bool bad = false;
				for (int j = 0; j <= 4 && !bad; j++) for (int k = 0; k <= 4; k++) { const float x = x0 + w * k / 4.0f, y = y0 + d * j / 4.0f; if (n.Spalt(x, y) < 1.5f || n.PlatzSpalt(x, y) < 2.0f || Gap(x, y) < 3.0f || n.BrueckeAn(x, y, 3.0f) >= 0) { bad = true; break; } }
				if (bad) continue;
				if (!ElemFree(p, (float)x0, (float)y0, x0 + w + 0.0f, y0 + d + 0.0f, 1.0f)) continue;
				{ bool nd = false; for (const auto& dd : p.doors) if (dd.first > x0 - 3 && dd.first < x0 + w + 3 && dd.second > y0 - 3 && dd.second < y0 + d + 3) { nd = true; break; } if (nd) continue; }
				p.gardens.push_back({ x0, y0, x0 + w - 1, y0 + d - 1, (int)(h >> 8) % 3 }); grid.Add(q);
				break;
			}
		}
	}
	// ---- 7. Baeume: Platzraender, Gruenstreifen an den Hauptwegen, Hoefe ----
	BuildTreeSet(p, 34, 14, 36);
	{
		int placed = 0;
		for (int gy = -(int)Rw / 9; gy <= (int)Rw / 9; gy++) for (int gx = -(int)Rw / 9; gx <= (int)Rw / 9; gx++) {
			if (p.treeGroups.empty()) break;
			const uint32_t h = SN::H(gx, gy, 560, sd);
			const float x = gx * 9.0f + 1.0f + (float)(h % 7u), y = gy * 9.0f + 1.0f + (float)((h >> 4) % 7u), r = std::hypot(x, y);
			if (r < rIn + 6.0f || r > Rw - 14.0f) continue;
			uint8_t kl; const float sp = n.Spalt(x, y, &kl); int pi = -1; const float ps = n.PlatzSpalt(x, y, &pi);
			if (sp < 2.5f || ps < 1.0f || Gap(x, y) < 6.0f || n.BrueckeAn(x, y, 6.0f) >= 0) continue;
			const bool strip = kl != SN::GASSE && sp < 7.0f, plazaRim = ps < 10.0f && pi >= 0;
			const uint32_t pr = (h >> 10) % 100u;
			if (!(plazaRim ? pr < 45u : (strip ? pr < 22u : pr < 6u))) continue;
			{ bool nearDoor = false; for (const auto& dd : p.doors) if (std::fabs(dd.first - x) < 6.0f && std::fabs(dd.second - y) < 6.0f) { nearDoor = true; break; } if (nearDoor) continue; }
			const float fr = std::min(grid.Dist((float)cx + x, (float)cy + y, 30.0f), sp < 30.0f ? sp + 4.0f : 30.0f);
			const int ng = (int)p.treeGroups.size(), g0 = (int)((h >> 14) % (uint32_t)ng); bool done = false;
			for (int k = 0; k < ng && !done; k++) for (int id : p.treeGroups[(size_t)(g0 + k) % (size_t)ng]) {
				const MInfo& m = p.treeM[(size_t)id]; const float half = std::max(m.sx, m.sy) * 0.5f;
				if (half * 0.7f + 2.0f > fr) continue;
				const int rot = (int)((h >> 8) & 3), w2 = (rot & 1) ? m.sy : m.sx, d2 = (rot & 1) ? m.sx : m.sy;
				Piece q{ kTreeIdBase + id, cx + Rnd(x) - w2 / 2, cy + Rnd(y) - d2 / 2, 0, rot, 0, w2, d2 };
				if (grid.Hit(q, 0)) continue;                                   // Krone nie in einem Bauwerk (Kronen ueberlagerten sonst Daecher)
				// Stamm (Mitte) nicht in einem Weg: Spalt an der Mitte schon geprueft
				p.pieces.push_back(q); grid.Add(Piece{ 0, q.x + w2 / 2 - 2, q.y + d2 / 2 - 2, 0, 0, 0, 5, 5 }); placed++; done = true; break;
			}
		}
		std::cout << "[Stadt] Stadtbaeume: " << placed << " aus " << p.treeGroups.size() << " Arten." << std::endl;
	}
	// ---- 8. Pilzbeete in Hoefen ----
	for (size_t i = 0; i < n.kerne.size(); i++) {
		const uint32_t h = SN::H((int)i, 4, 570, sd); if (h % 100u >= 10u) continue;
		const float x = n.kerne[i].x, y = n.kerne[i].y; Piece q{ 0, cx + Rnd(x) - 3, cy + Rnd(y) - 3, 0, 0, 0, 6, 6 };
		if (n.Spalt(x, y) < 4.0f || grid.Hit(q, 1) || !ElemFree(p, x - 3, y - 3, x + 3, y + 3, 1.0f)) continue;
		p.nprops.push_back({ 4, x, y, 0 }); grid.Add(q);
	}
	std::cout << "[Stadt] Wegenetz: " << n.plaetze.size() << " Plaetze, " << kn.size() << " Knoten, " << kanten.size() << " Hauptwege, " << n.bruecken.size() << " Bogenbruecken, " << p.pieces.size() << " Bauwerke." << std::endl;
}
