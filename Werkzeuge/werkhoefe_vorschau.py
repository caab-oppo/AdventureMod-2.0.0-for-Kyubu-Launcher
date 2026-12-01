#!/usr/bin/env python3
# Rendert .cub-Dateien (int32 sx,sy,sz + rgb) als Draufsicht, Vorderansicht (von -y), Seitenansicht (von -x) und Isometrie.
import sys, struct, numpy as np
from PIL import Image
def lade(p):
    b = open(p, 'rb').read(); sx, sy, sz = struct.unpack('<3i', b[:12])
    a = np.frombuffer(b[12:12 + sx*sy*sz*3], dtype=np.uint8).reshape(sz, sy, sx, 3); return a
def draufsicht(a, k):
    sz, sy, sx, _ = a.shape; solid = a.any(axis=3); img = np.full((sy, sx, 3), (70, 96, 60), np.uint8)
    for y in range(sy):
        for x in range(sx):
            zs = np.nonzero(solid[:, y, x])[0]
            if len(zs): z = zs[-1]; c = a[z, y, x].astype(float) * (0.65 + 0.35 * z / max(sz-1, 1)); img[y, x] = np.clip(c, 0, 255)
    img = img[::-1]; return Image.fromarray(img).resize((sx*k, sy*k), Image.NEAREST)
def ansicht(a, k, achse):
    sz, sy, sx, _ = a.shape; solid = a.any(axis=3)
    if achse == 'y': n, tief = sx, sy
    else: n, tief = sy, sx
    img = np.full((sz, n, 3), (150, 190, 225), np.uint8)
    for z in range(sz):
        for u in range(n):
            line = solid[z, :, u] if achse == 'y' else solid[z, u, :]
            ds = np.nonzero(line)[0]
            if len(ds):
                d = ds[0]; c = (a[z, d, u] if achse == 'y' else a[z, u, d]).astype(float) * (1.0 - 0.3 * d / tief); img[z, u] = np.clip(c, 0, 255)
    img = img[::-1]; return Image.fromarray(img).resize((n*k, sz*k), Image.NEAREST)
def iso(a, k):
    sz, sy, sx, _ = a.shape; Wd = (sx + sy) * 2 + 8; Hd = sz * 2 + (sx + sy) + 8
    img = np.full((Hd*k//k, Wd, 3), (150, 190, 225), np.uint8); zb = np.full((Hd, Wd), -1e9)
    pts = np.argwhere(a.any(axis=3))
    for z, y, x in pts:
        sxp = (x - y + sy) * 2 + 2; syp = Hd - 4 - (z * 2 + (x + y)); d = x + y
        for dx in range(3):
            for dy in range(3):
                px, py = sxp + dx, syp - dy
                if 0 <= px < Wd and 0 <= py < Hd and (z * 2 - d * 0.5 + 0) >= zb[py, px] - 1e-6 or zb[py, px] < -1e8:
                    zb[py, px] = z * 2 - d * 0.5; shade = 0.6 + 0.4 * (z / max(sz-1, 1)) + (0.1 if dy == 2 else 0)
                    img[py, px] = np.clip(a[z, y, x].astype(float) * shade, 0, 255)
    return Image.fromarray(img).resize((Wd*k//2, Hd*k//2), Image.NEAREST)
if __name__ == '__main__':
    for p in sys.argv[1:]:
        a = lade(p); base = p[:-4]; k = 8 if a.shape[2] < 40 else 6
        schnitt = {'Schmiede': 13, 'Saegewerk': 15, 'Saegewerk_Wasser': 15, 'Weberei': 8}.get(base.split('/')[-1])
        if schnitt: b = a.copy(); b[schnitt+1:] = 0; draufsicht(b, k).save(base + '_grundriss.png')
        draufsicht(a, k).save(base + '_oben.png'); ansicht(a, k, 'y').save(base + '_vorne.png'); ansicht(a, k, 'x').save(base + '_seite.png'); iso(a, 4).save(base + '_iso.png')
        print(base)
