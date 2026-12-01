#!/usr/bin/env python3
# Stadtkarte aus stadttest (PPM + Liste) als PNG: Bauwerke als Rahmen, Muehlbach blau, Stationen als Punkte. Aufruf: stadtkarte.py <ppm> <png> [maxbreite]
import sys
from PIL import Image, ImageDraw
ppm, out = sys.argv[1], sys.argv[2]; mx = int(sys.argv[3]) if len(sys.argv) > 3 else 1600
im = Image.open(ppm).convert('RGB'); d = ImageDraw.Draw(im)
farbe = {9: (255, 220, 80), 10: (255,120,255), 38: (255, 70, 40), 39: (60, 200, 255), 40: (255, 120, 220), 11: (255, 70, 40), 12: (80, 160, 255)}
for z in open(ppm + '.txt').read().split('\n')[1:]:
    t = z.split()
    if not t: continue
    if t[0] == 'P':
        i, x, y, w, h = map(int, t[1:6]); c = farbe.get(i, (230, 40, 40) if 5 <= i <= 8 else (255, 255, 255))
        if i in (38, 39, 40) or i in (9, 10, 12, 24, 22, 21, 23) or 17 <= i <= 20 or 41 <= i <= 46: d.rectangle([x, y, x + w - 1, y + h - 1], outline=c)
    elif t[0] == 'W': im.putpixel((int(t[1]), int(t[2])), (40, 120, 255))
    elif t[0] == 'S': x, y = int(t[2]), int(t[3]); d.ellipse([x - 2, y - 2, x + 2, y + 2], fill=(255, 0, 0))
s = min(1.0, mx / im.width); im = im.resize((int(im.width * s), int(im.height * s)), Image.LANCZOS if s < 1 else Image.NEAREST); im.save(out)
