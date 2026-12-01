#!/usr/bin/env python3
# vorschau2.py -- zu jedem .cub (Ausgabe von werkhoefe_vorschau) eine Isoansicht (Vorderseite sichtbar) und einen Grundriss. Aufruf: vorschau2.py <ordner>
import sys, os, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import iso as I
import werkhoefe_vorschau as V
d = sys.argv[1]
for f in sorted(glob.glob(d + '/*.cub')):
    n = os.path.splitext(os.path.basename(f))[0]
    a, w, h, zh = I.lade(f)
    sk = max(3, min(7, 900 // (w + h)))
    I.iso(a, w, h, zh, sk, None, 2).save(f'{d}/{n}_iso.png')
    V.draufsicht(a, 8).save(f'{d}/{n}_plan.png')
    print(n, a.shape)
