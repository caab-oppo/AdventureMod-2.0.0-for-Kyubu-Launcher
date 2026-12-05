#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Stadtnetz.cpp -- siehe Stadtnetz.h (reine Rechnung, Linux-tauglich)
#include "Stadtnetz.h"
#include "Cw/Bauteile.h"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <queue>

namespace Stadtnetz {
	static const float kPi = 3.14159265358979f;
	uint32_t H(int x, int y, int z, uint32_t salz) { return Cw::Bauteile::Hash(x, y, z, salz); }

	// ---- Raster und Abfragen -------------------------------------------------------------------------------------------
	void Netz::Indiziere(float R) {
		const float m = R + 128.0f;
		gx0 = -m; gy0 = -m; gw = (int)std::ceil(2.0f * m / kZelle) + 1; gh = gw;
		raster.assign((size_t)gw * gh, std::vector<int>());
		for (size_t i = 0; i < segs.size(); i++) {
			const Seg& s = segs[i]; const float e = s.hw + 10.0f;
			const int ax = std::max(0, (int)std::floor((std::min(s.x0, s.x1) - e - gx0) / kZelle)), bx = std::min(gw - 1, (int)std::floor((std::max(s.x0, s.x1) + e - gx0) / kZelle));
			const int ay = std::max(0, (int)std::floor((std::min(s.y0, s.y1) - e - gy0) / kZelle)), by = std::min(gh - 1, (int)std::floor((std::max(s.y0, s.y1) + e - gy0) / kZelle));
			for (int y = ay; y <= by; y++) for (int x = ax; x <= bx; x++) raster[(size_t)y * gw + x].push_back((int)i);
		}
	}
	float Netz::Spalt(float px, float py, uint8_t* klasse) const {
		const int cx = (int)std::floor((px - gx0) / kZelle), cy = (int)std::floor((py - gy0) / kZelle);
		float best = 1e9f, bestMain = 1e9f; uint8_t kl = GASSE, klMain = GASSE;
		if (cx >= 0 && cy >= 0 && cx < gw && cy < gh) {
			for (int i : raster[(size_t)cy * gw + cx]) {
				const Seg& s = segs[(size_t)i];
				const float d = AbstandStrecke(px, py, s.x0, s.y0, s.x1, s.y1) - s.hw;
				if (d < best) { best = d; kl = s.klasse; }
				if (s.klasse != GASSE && d < bestMain) { bestMain = d; klMain = s.klasse; }
			}
		}
		if (klasse) *klasse = bestMain < 0.0f ? klMain : kl;                              // ein Hauptweg gewinnt, wo er die Gasse ueberdeckt
		return best;
	}
	float Netz::PlatzSpalt(float px, float py, int* index) const {
		float best = 1e9f; int bi = -1;
		for (size_t i = 0; i < plaetze.size(); i++) {
			const Platz& p = plaetze[i];
			const float dx = px - p.x, dy = py - p.y; const float mr = p.MaxRadius() + 2.0f;
			if (dx * dx + dy * dy > (mr + 60.0f) * (mr + 60.0f) && best < 60.0f) continue;
			const float d = p.Spalt(px, py);
			if (d < best) { best = d; bi = (int)i; }
		}
		if (index) *index = bi;
		return best;
	}
	int Netz::PlatzAn(float px, float py, float rand) const {
		int bi = -1; const float d = PlatzSpalt(px, py, &bi);
		return d <= rand ? bi : -1;
	}
	int Netz::BrueckeAn(float px, float py, float rand) const {
		for (size_t i = 0; i < bruecken.size(); i++) if (bruecken[i].Innen(px, py, rand)) return (int)i;
		return -1;
	}

	bool Schnitt(float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy, float* ta, float* tb) {
		const float rx = bx - ax, ry = by - ay, sx = dx - cx, sy = dy - cy, den = rx * sy - ry * sx;
		if (std::fabs(den) < 1e-6f) return false;
		const float t = ((cx - ax) * sy - (cy - ay) * sx) / den, u = ((cx - ax) * ry - (cy - ay) * rx) / den;
		if (t < 0.0f || t > 1.0f || u < 0.0f || u > 1.0f) return false;
		if (ta) *ta = t;
		if (tb) *tb = u;
		return true;
	}

	// ---- Voronoi-Gassen ------------------------------------------------------------------------------------------------
	namespace {
		struct V { float x, y; int lab; };
		const int kOff = 256;
		int Id(int i, int j) { return (i + kOff) * 1024 + (j + kOff); }
		Pt Saat(int i, int j, float S, uint32_t seed) {
			const float jit = 0.36f;
			return { ((float)i + 0.5f + (U(H(i, j, 11, seed)) * 2.0f - 1.0f) * jit) * S, ((float)j + 0.5f + (U(H(i, j, 12, seed)) * 2.0f - 1.0f) * jit) * S };
		}
		// behaelt die Punkte mit p . n - d0 <= 0; neue Kante bekommt die Marke lab
		void Clip(std::vector<V>& poly, float nx, float ny, float d0, int lab) {
			std::vector<V> out; const size_t n = poly.size();
			for (size_t k = 0; k < n; k++) {
				const V& A = poly[k]; const V& B = poly[(k + 1) % n];
				const float da = A.x * nx + A.y * ny - d0, db = B.x * nx + B.y * ny - d0;
				if (da <= 0.0f) {
					out.push_back(A);
					if (db > 0.0f) { const float t = da / (da - db); out.push_back({ A.x + (B.x - A.x) * t, A.y + (B.y - A.y) * t, lab }); }
				} else if (db <= 0.0f) {
					const float t = da / (da - db); out.push_back({ A.x + (B.x - A.x) * t, A.y + (B.y - A.y) * t, A.lab });
				}
			}
			poly.swap(out);
		}
	}
	void ErzeugeGassen(Netz& n, float R, uint32_t seed, float S, const std::function<float(float, float)>& zu, const std::function<bool(float, float)>& erlaubt) {
		const int N = (int)std::ceil(R / S) + 2;
		for (int j = -N; j <= N; j++) for (int i = -N; i <= N; i++) {
			const Pt s = Saat(i, j, S, seed);
			if (s.x * s.x + s.y * s.y > (R + S) * (R + S)) continue;
			std::vector<V> poly = { { s.x - 2.4f * S, s.y - 2.4f * S, -1 }, { s.x + 2.4f * S, s.y - 2.4f * S, -1 }, { s.x + 2.4f * S, s.y + 2.4f * S, -1 }, { s.x - 2.4f * S, s.y + 2.4f * S, -1 } };
			for (int dj = -2; dj <= 2; dj++) for (int di = -2; di <= 2; di++) {
				if (!di && !dj) continue;
				const Pt q = Saat(i + di, j + dj, S, seed);
				const float nx = q.x - s.x, ny = q.y - s.y, d0 = ((q.x + s.x) * nx + (q.y + s.y) * ny) * 0.5f;
				Clip(poly, nx, ny, d0, Id(i + di, j + dj));
			}
			const int me = Id(i, j);
			if (erlaubt(s.x, s.y)) n.kerne.push_back(s);
			for (size_t k = 0; k < poly.size(); k++) {
				const V& A = poly[k]; const V& B = poly[(k + 1) % poly.size()];
				if (A.lab < 0 || A.lab < me) continue;                                          // jede Kante einmal: beim Nachbarn mit der groesseren Nummer
				const float ex = B.x - A.x, ey = B.y - A.y, len = std::sqrt(ex * ex + ey * ey);
				if (len < 3.0f) continue;
				const float mx = (A.x + B.x) * 0.5f, my = (A.y + B.y) * 0.5f;
				if (!erlaubt(mx, my)) continue;
				const uint32_t h = H(std::min(me, A.lab), std::max(me, A.lab), 21, seed);
				if (U(h) < zu(mx, my)) continue;                                                  // geschlossen: die beiden Bloecke bilden einen Hof
				const float hw = 1.5f + 1.0f * U(h >> 5 ^ 0x5bd1e995u);                           // 3 bis 5 Bloecke breit
				const uint32_t h2 = H(me, A.lab, 22, seed);
				if (len > 14.0f) {                                                               // Knick
					const float amp = std::min(2.6f, len * 0.1f) * (U(h2) * 2.0f - 1.0f), nx = -ey / len, ny = ex / len;
					const float f = 0.4f + 0.2f * U(h2 >> 7), kx = A.x + ex * f + nx * amp, ky = A.y + ey * f + ny * amp;
					n.segs.push_back({ A.x, A.y, kx, ky, hw, GASSE }); n.segs.push_back({ kx, ky, B.x, B.y, hw, GASSE });
				} else n.segs.push_back({ A.x, A.y, B.x, B.y, hw, GASSE });
			}
		}
	}

	// ---- Wegegraph -----------------------------------------------------------------------------------------------------
	namespace {
		bool InRect(const Hindernis& h, float x, float y, float m) { return x > h.x0 - m && x < h.x1 + m && y > h.y0 - m && y < h.y1 + m; }
		std::vector<Pt> Windung(const Knoten& a, const Knoten& b, int variante, uint32_t seed, int ia, int ib) {
			const float dx = b.x - a.x, dy = b.y - a.y, L = std::sqrt(dx * dx + dy * dy);
			const uint32_t h = H(std::min(ia, ib), std::max(ia, ib), 31, seed);
			const int n = std::max(2, (int)std::ceil(L / 11.0f));
			const float nx = -dy / L, ny = dx / L;
			float amp = std::min(16.0f, 0.075f * L) * (0.45f + 0.55f * U(h));
			if (variante & 1) amp = -amp;
			if (variante >= 4) amp = 0.0f; else if (variante >= 2) amp *= 0.5f;
			const float waves = 1.0f + 1.4f * U(h >> 6), ph = U(h >> 11) * 2.0f * kPi;
			std::vector<Pt> p;
			for (int i = 0; i <= n; i++) {
				const float t = (float)i / (float)n, o = amp * std::sin(kPi * waves * t + ph) * std::sin(kPi * t);
				p.push_back({ a.x + dx * t + nx * o, a.y + dy * t + ny * o });
			}
			return p;
		}
	}
	void Wegegraph(const std::vector<Knoten>& kn, const std::vector<Hindernis>& hind, const std::vector<Platz>& plaetze, uint32_t seed, float maxLaenge,
	               const std::function<float(float, float)>& flussAbstand, std::vector<Kante>& out) {
		const int N = (int)kn.size();
		struct Cand { int a, b; float d; };
		std::vector<Cand> cands;
		for (int a = 0; a < N; a++) for (int b = a + 1; b < N; b++) {
			const float d = std::hypot(kn[(size_t)b].x - kn[(size_t)a].x, kn[(size_t)b].y - kn[(size_t)a].y);
			if (d <= maxLaenge) cands.push_back({ a, b, d });
		}
		std::sort(cands.begin(), cands.end(), [](const Cand& x, const Cand& y) { return x.d != y.d ? x.d < y.d : (x.a != y.a ? x.a < y.a : x.b < y.b); });
		std::vector<std::vector<std::pair<int, float>>> adj((size_t)N);
		auto Weg = [&](int a, int b) {                                                     // kuerzester Weg im bisherigen Graph
			std::vector<float> dist((size_t)N, 1e18f); dist[(size_t)a] = 0.0f;
			std::priority_queue<std::pair<float, int>, std::vector<std::pair<float, int>>, std::greater<std::pair<float, int>>> q; q.push({ 0.0f, a });
			while (!q.empty()) {
				const auto t = q.top(); q.pop(); if (t.first > dist[(size_t)t.second]) continue; if (t.second == b) break;
				for (const auto& e : adj[(size_t)t.second]) if (t.first + e.second < dist[(size_t)e.first]) { dist[(size_t)e.first] = t.first + e.second; q.push({ dist[(size_t)e.first], e.first }); }
			}
			return dist[(size_t)b];
		};
		for (const Cand& c : cands) {
			const Knoten& A = kn[(size_t)c.a]; const Knoten& B = kn[(size_t)c.b];
			if (Weg(c.a, c.b) <= 1.55f * c.d) continue;                                     // Umweg ueber andere Kanten kurz genug: keine Kante
			const float hw = 0.5f * std::max(A.breite, B.breite);
			bool ok = true;
			for (int k = 0; k < N && ok; k++) if (k != c.a && k != c.b && AbstandStrecke(kn[(size_t)k].x, kn[(size_t)k].y, A.x, A.y, B.x, B.y) < 34.0f) ok = false;   // laeuft an einem anderen Knoten vorbei
			if (!ok) continue;
			for (const Kante& e : out) {                                                    // gerade Verbindung kreuzt keine bestehende Kante (grob)
				if (e.a == c.a || e.a == c.b || e.b == c.a || e.b == c.b) {
					const int sh = (e.a == c.a || e.b == c.a) ? c.a : c.b;                  // gemeinsamer Knoten: Winkel mindestens 26 Grad
					const int o1 = sh == c.a ? c.b : c.a, o2 = (e.a == sh) ? e.b : e.a;
					const float ux = kn[(size_t)o1].x - kn[(size_t)sh].x, uy = kn[(size_t)o1].y - kn[(size_t)sh].y, vx = kn[(size_t)o2].x - kn[(size_t)sh].x, vy = kn[(size_t)o2].y - kn[(size_t)sh].y;
					const float cs = (ux * vx + uy * vy) / (std::hypot(ux, uy) * std::hypot(vx, vy) + 1e-6f);
					if (cs > 0.9f) { ok = false; break; }
					continue;
				}
				float ta, tb; if (Schnitt(A.x, A.y, B.x, B.y, kn[(size_t)e.a].x, kn[(size_t)e.a].y, kn[(size_t)e.b].x, kn[(size_t)e.b].y, &ta, &tb)) { ok = false; break; }
			}
			if (!ok) continue;
			for (int v = 0; v < 6; v++) {
				std::vector<Pt> pts = Windung(A, B, v, seed, c.a, c.b);
				bool gut = true; int imFluss = 0;
				for (size_t i = 0; i + 1 < pts.size() && gut; i++) {
					const float sx = pts[i + 1].x - pts[i].x, sy = pts[i + 1].y - pts[i].y, sl = std::hypot(sx, sy);
					const int m = std::max(1, (int)(sl / 3.0f));
					for (int s = 0; s <= m && gut; s++) {
						const float px = pts[i].x + sx * s / m, py = pts[i].y + sy * s / m;
						for (const Hindernis& h : hind) if (InRect(h, px, py, hw + 2.0f)) { gut = false; break; }
						if (!gut) break;
						for (size_t pl = 0; pl < plaetze.size(); pl++) {
							if ((int)pl == A.platz || (int)pl == B.platz) continue;
							if (plaetze[pl].Spalt(px, py) < hw + 3.0f) { gut = false; break; }
						}
						if (gut && flussAbstand && flussAbstand(px, py) < 2.0f) imFluss++;
					}
				}
				if (gut && imFluss > 12) gut = false;
				if (gut && flussAbstand && (flussAbstand(A.x, A.y) < 6.0f || flussAbstand(B.x, B.y) < 6.0f)) gut = false;
				if (gut) {
					for (const Kante& e : out) {                                             // Kreuzungen und Parallelfuehrung mit bestehenden Polylinien
						const bool gem = e.a == c.a || e.a == c.b || e.b == c.a || e.b == c.b;
						const Knoten* sh = nullptr; if (gem) sh = &kn[(size_t)((e.a == c.a || e.b == c.a) ? c.a : c.b)];
						for (size_t i = 0; i + 1 < pts.size() && gut; i++) for (size_t k = 0; k + 1 < e.pts.size() && gut; k++) {
							float ta, tb;
							if (Schnitt(pts[i].x, pts[i].y, pts[i + 1].x, pts[i + 1].y, e.pts[k].x, e.pts[k].y, e.pts[k + 1].x, e.pts[k + 1].y, &ta, &tb)) {
								const float qx = pts[i].x + (pts[i + 1].x - pts[i].x) * ta, qy = pts[i].y + (pts[i + 1].y - pts[i].y) * ta;
								if (!sh || std::hypot(qx - sh->x, qy - sh->y) > 30.0f) gut = false;
							}
						}
						if (!gut) break;
						for (size_t i = 0; i < pts.size() && gut; i++) {
							if (sh && std::hypot(pts[i].x - sh->x, pts[i].y - sh->y) < 40.0f) continue;
							for (size_t k = 0; k + 1 < e.pts.size(); k++)
								if (AbstandStrecke(pts[i].x, pts[i].y, e.pts[k].x, e.pts[k].y, e.pts[k + 1].x, e.pts[k + 1].y) < hw + e.hw + 3.0f) { gut = false; break; }
						}
					}
				}
				if (!gut) continue;
				Kante e; e.a = c.a; e.b = c.b; e.hw = hw; e.pts = pts;
				e.klasse = (A.typ == 2 || B.typ == 2 || A.typ == 3 || B.typ == 3) ? HAENDLERWEG : HAUPTWEG;
				out.push_back(e);
				adj[(size_t)c.a].push_back({ c.b, c.d }); adj[(size_t)c.b].push_back({ c.a, c.d });
				break;
			}
		}
	}
}
