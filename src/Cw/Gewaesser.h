#pragma once
// ============================================================================
// Cw/Gewaesser.h -- kuenstliche Wasserlaeufe (Muehlbach, Teich) als reine Geometrie, ohne Spielzugriff.
//
// Ein Lauf ist eine Mittellinie (Polylinie) mit Halbbreite, dazu runde Becken an den Enden. Jede Zelle (x, y) hat eine
// Klasse: KEIN, UFER (Steinkante, 1 bis 2 Bloecke breit) oder WASSER. Wie daraus Wasserbloecke entstehen, steht in
// Cw::Welt::WasserSaeulen (Spiel) bzw. in Werkzeuge/werkhoefe_vorschau.cpp (Vorschau):
//   Bett  Hoehe Boden - 3      Typ 3 (Fels), wie das Flussbett des Spiels
//   Wasser Boden - 2 und - 1   Typ 2, Farbe kWasser; Spiegel liegt damit 1 Block unter der Uferkante (wie bei nativen Fluessen)
//   Ufer  Boden (oberster Block) als Stein; darueber nichts
// Wasser fliesst im Spiel nicht (statische Bloecke); der Lauf sieht deshalb aus wie ein Kanal zwischen zwei Teichen.
// Alles ist deterministisch aus den Eingaben (keine Zufallsquelle). Die Datei laesst sich unter Linux uebersetzen.
// ============================================================================
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace Cw {
namespace Gewaesser {
	enum Klasse : uint8_t { KEIN = 0, UFER = 1, WASSER = 2 };
	const int kBett = 3;                  // Bett liegt so viele Bloecke unter dem Boden
	struct Punkt { float x, y; };
	struct Becken { float x, y, r; };
	struct Lauf {
		std::vector<Punkt> pts;           // Mittellinie
		std::vector<Becken> becken;
		float halbbreite = 4.0f;          // Wasser bis zu diesem Abstand von der Mittellinie
		float ufer = 1.8f;                // Ufer dahinter
		bool Leer() const { return pts.size() < 2 && becken.empty(); }
	};

	inline float AbstandStrecke(float px, float py, float ax, float ay, float bx, float by) {
		const float vx = bx - ax, vy = by - ay, l2 = vx * vx + vy * vy;
		float t = l2 > 0.0f ? ((px - ax) * vx + (py - ay) * vy) / l2 : 0.0f;
		t = std::max(0.0f, std::min(1.0f, t));
		const float ex = ax + vx * t - px, ey = ay + vy * t - py;
		return std::sqrt(ex * ex + ey * ey);
	}
	// Klasse der Zelle (Mitte x + 0.5, y + 0.5)
	inline Klasse KlasseAn(const Lauf& l, int x, int y) {
		const float px = x + 0.5f, py = y + 0.5f;
		float best = 1e9f, bestB = 1e9f;
		for (size_t i = 0; i + 1 < l.pts.size(); i++) best = std::min(best, AbstandStrecke(px, py, l.pts[i].x, l.pts[i].y, l.pts[i + 1].x, l.pts[i + 1].y));
		for (const Becken& b : l.becken) bestB = std::min(bestB, std::sqrt((px - b.x) * (px - b.x) + (py - b.y) * (py - b.y)) - b.r + l.halbbreite);
		const float d = std::min(best, bestB);
		return d <= l.halbbreite ? WASSER : (d <= l.halbbreite + l.ufer ? UFER : KEIN);
	}
	// Fenster [ox, ox + w) x [oy, oy + h) fuellen: out[(y - oy) * w + (x - ox)] = hoechste Klasse (nur Zellen, die der Lauf beruehrt, werden angefasst)
	inline void Rastern(const Lauf& l, int ox, int oy, int w, int h, uint8_t* out) {
		const float m = l.halbbreite + l.ufer + 1.0f;
		auto Box = [&](float x0, float y0, float x1, float y1) {
			const int ax = std::max(ox, (int)std::floor(x0 - m)), ay = std::max(oy, (int)std::floor(y0 - m));
			const int bx = std::min(ox + w - 1, (int)std::ceil(x1 + m)), by = std::min(oy + h - 1, (int)std::ceil(y1 + m));
			for (int y = ay; y <= by; y++) for (int x = ax; x <= bx; x++) {
				const Klasse k = KlasseAn(l, x, y);
				uint8_t& o = out[(size_t)(y - oy) * w + (x - ox)];
				if (k > o) o = k;
			}
		};
		for (size_t i = 0; i + 1 < l.pts.size(); i++)
			Box(std::min(l.pts[i].x, l.pts[i + 1].x), std::min(l.pts[i].y, l.pts[i + 1].y), std::max(l.pts[i].x, l.pts[i + 1].x), std::max(l.pts[i].y, l.pts[i + 1].y));
		for (const Becken& b : l.becken) Box(b.x - b.r, b.y - b.r, b.x + b.r, b.y + b.r);
	}
	// Umschliessendes Rechteck (inklusive Ufer), Zellen
	inline void Huelle(const Lauf& l, int* x0, int* y0, int* x1, int* y1) {
		float ax = 1e9f, ay = 1e9f, bx = -1e9f, by = -1e9f;
		for (const Punkt& p : l.pts) { ax = std::min(ax, p.x); ay = std::min(ay, p.y); bx = std::max(bx, p.x); by = std::max(by, p.y); }
		for (const Becken& b : l.becken) { ax = std::min(ax, b.x - b.r); ay = std::min(ay, b.y - b.r); bx = std::max(bx, b.x + b.r); by = std::max(by, b.y + b.r); }
		const float m = l.halbbreite + l.ufer + 2.0f;
		*x0 = (int)std::floor(ax - m); *y0 = (int)std::floor(ay - m); *x1 = (int)std::ceil(bx + m); *y1 = (int)std::ceil(by + m);
	}
	// Mittellinie von (ax, ay) nach (bx, by) mit sanften Windungen: seitlicher Versatz = amplitude * sin(pi * wellen * t + phase) * sin(pi * t)
	// (an beiden Enden null, damit der Lauf dort gerade ankommt). n Teilstrecken.
	inline void Windung(std::vector<Punkt>& out, float ax, float ay, float bx, float by, float amplitude, float wellen, float phase, int n) {
		const float dx = bx - ax, dy = by - ay, L = std::sqrt(dx * dx + dy * dy);
		if (L < 1e-3f) return;
		const float nx = -dy / L, ny = dx / L, pi = 3.14159265358979f;
		for (int i = 0; i <= n; i++) {
			const float t = (float)i / (float)n, o = amplitude * std::sin(pi * wellen * t + phase) * std::sin(pi * t);
			out.push_back({ ax + dx * t + nx * o, ay + dy * t + ny * o });
		}
	}
}
}
