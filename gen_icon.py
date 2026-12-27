# -*- coding: utf-8 -*-
"""gen_icon.py -> calc_icon.png: four keys in the colours of the app (64 x 64, at most 15 colours)"""
from PIL import Image, ImageDraw
K = 8; im = Image.new("RGB", (64 * K, 64 * K), (38, 42, 56)); d = ImageDraw.Draw(im); R = lambda b, r, c: d.rounded_rectangle([v * K for v in b], r * K, fill=c)
W, D, E = (232, 236, 255), (84, 92, 122), (224, 184, 220)
for i, (x, y) in enumerate(((13.5, 13.5), (33, 13.5), (13.5, 33), (33, 33))):
    R((x, y, x + 17.5, y + 17.5), 7, E if i == 3 else D); cx, cy = x + 8.75, y + 8.75; c = (74, 42, 72) if i == 3 else W; a, t = 4.6, 1.15
    if i == 0: R((cx - a, cy - t, cx + a, cy + t), 1, c); R((cx - t, cy - a, cx + t, cy + a), 1, c)
    if i == 1: R((cx - a, cy - t, cx + a, cy + t), 1, c)
    if i == 2:
        for s in (1, -1): d.line([((cx - 3.5) * K, (cy - 3.5 * s) * K), ((cx + 3.5) * K, (cy + 3.5 * s) * K)], fill=c, width=int(2 * t * K))
    if i == 3: R((cx - a, cy - 3.2, cx + a, cy - 3.2 + 2 * t), 1, c); R((cx - a, cy + 1, cx + a, cy + 1 + 2 * t), 1, c)
m = Image.new("L", im.size, 0); ImageDraw.Draw(m).rounded_rectangle([v * K for v in (1, 1, 63, 63)], 31 * K, fill=255)
im = im.resize((64, 64), Image.LANCZOS).quantize(11).convert("RGB"); im.putalpha(m.resize((64, 64), Image.BOX).point(lambda v: round(v / 64) * 64 if v < 224 else 255)); im.save("calc_icon.png")
