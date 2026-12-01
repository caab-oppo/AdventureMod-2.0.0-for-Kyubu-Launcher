#!/usr/bin/env python3
# iso.py -- isometrische Ansicht eines Voxelausschnitts (Datei aus stadttest DUMP). Aufruf: iso.py <roh> <png> [skala] [zmax]
import sys, struct, numpy as np
from PIL import Image, ImageDraw
def lade(fn):
    d = open(fn, 'rb').read(); w, h, zh = struct.unpack('<3i', d[:12])
    return np.frombuffer(d[12:], np.uint8).reshape(zh, h, w, 3), w, h, zh
def iso(v, w, h, zh, sk=4, zmax=None, drehung=0):
    if drehung: v = np.rot90(v, drehung, axes=(1, 2)); h, w = v.shape[1], v.shape[2]
    solid = v.any(axis=3)
    if zmax: solid[zmax:] = False
    W = int((w + h) * sk) + 8; H = int((w + h) * sk * 0.5 + zh * sk * 0.9) + 8
    im = Image.new('RGB', (W, H), (34, 36, 42)); dr = ImageDraw.Draw(im)
    zs = np.argwhere(solid)                    # (z, y, x)
    order = np.lexsort((zs[:, 0], -(zs[:, 1] + zs[:, 2])))  # hinten (grosses x+y... Blickrichtung) nach vorn
    # Blick von (+x,+y) nach (-x,-y): spaeter gezeichnet = naeher = kleineres x+y? hier: Punkt (x,y) -> sx=(x-y)*sk, sy=(x+y)*sk/2
    order = np.lexsort((zs[:, 0], -(zs[:, 1] * 0 + zs[:, 2] * 0) , zs[:, 1] + zs[:, 2]))
    ox = h * sk + 4; oy = zh * sk * 0.9 + 4
    zdim, ydim, xdim = solid.shape
    def frei(z, y, x): return not (0 <= z < zdim and 0 <= y < ydim and 0 <= x < xdim and solid[z, y, x])
    for z, y, x in zs[order]:
        c = tuple(int(t) for t in v[z, y, x])
        sx = ox + (x - y) * sk; sy = oy + (x + y) * sk * 0.5 - z * sk * 0.9 + 0
        top = frei(z + 1, y, x); l = frei(z, y + 1, x); r = frei(z, y, x + 1)
        if not (top or l or r): continue
        a = sk
        if top: dr.polygon([(sx, sy - a * 0.5 - a * 0.9 + a * 0.9), (sx + a, sy + a * 0.0 - a * 0.5 + a * 0.5 - a * 0.0), (sx, sy + a * 0.5), (sx - a, sy)], fill=tuple(min(255, int(t * 1.08)) for t in c))
        if l: dr.polygon([(sx - a, sy), (sx, sy + a * 0.5), (sx, sy + a * 0.5 + a * 0.9), (sx - a, sy + a * 0.9)], fill=tuple(int(t * 0.72) for t in c))
        if r: dr.polygon([(sx, sy + a * 0.5), (sx + a, sy), (sx + a, sy + a * 0.9), (sx, sy + a * 0.5 + a * 0.9)], fill=tuple(int(t * 0.55) for t in c))
    return im
if __name__ == '__main__':
    v, w, h, zh = lade(sys.argv[1]); sk = int(sys.argv[3]) if len(sys.argv) > 3 else 4; zm = int(sys.argv[4]) if len(sys.argv) > 4 else None; dr = int(sys.argv[5]) if len(sys.argv) > 5 else 0
    iso(v, w, h, zh, sk, zm, dr).save(sys.argv[2])
