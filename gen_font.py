# -*- coding: utf-8 -*-
"""gen_font.py GoogleSans.ttf LinLibertine_RI.ttf: draws and packs the fonts of the calculator -> calc_fonts.h   (needs Pillow and fontTools; FIT3_TOOLKIT = a copy of yksen/fit3-toolkit)

Both fonts are under the SIL Open Font License: Google Sans (variable) from github.com/google/fonts, Linux Libertine from libertine-fonts.org (only the "fx").
Three sizes: A large (keys, the line), B medium (a long line, the answer), C small (captions, messages, history). The glyphs are packed with an adaptive binary coder
(as in LZMA, the neighbouring pixels predict the next one) and unpacked at the start by calc_font.h.
Own signs: E000 "to the minus one", E001 erase, E002 fx, E003 a raised x, E004 "x10^x", E010..E014 larger signs for the keys, 2009 a narrow space."""
import os, sys
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(os.environ.get("FIT3_TOOLKIT", os.path.join(HERE, "..", "fit3-toolkit")), "src", "assets"))
import mkfont
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer
SIZE, LINE, WGHT = (42, 33, 25), (47, 41, 31), 560
TTF = os.path.join(HERE, "google-sans-medium.ttf"); SER = sys.argv[2]
if not os.path.exists(TTF): f = TTFont(sys.argv[1]); instancer.instantiateVariableFont(f, dict(wght=WGHT, GRAD=0, opsz=18), inplace=True); f.save(TTF)
EXPR = "0123456789.,+−×÷=^!()√πe²…E" + "sincotalgnA" + "\u2009\ue000"      # everything a line or an answer may contain
MSG = "Делить на 0 нельзяОшибка в примереСлишком большоеНе определеноИсторияОчиститьCan't divide by 0Syntax errorToo bigUndefinedHistoryClear"
SETS = (EXPR + "\ue001\ue002\ue010\ue011\ue012\ue013\ue014", EXPR + "Cx\ue003", EXPR + "INVDEGRA123x/\ue003\ue004" + MSG)
def own(cp, size, k=4):
    """own signs are drawn four times larger and reduced; returns (picture, x, bottom above the base line, advance)"""
    f = lambda s, p=TTF: ImageFont.truetype(p, int(round(s * k))); W = size * 4 * k; im = Image.new("L", (W, W), 0); d = ImageDraw.Draw(im); X, Y = size * k // 2, size * 2 * k; cap = -ImageFont.truetype(TTF, size * 10).getbbox("8", anchor="ls")[1] / 10
    up = lambda t, s, x=0, h=.42: (d.text((X + x * k, Y - cap * h * k), t, font=f(size * s), fill=255, anchor="ls"), f(size * s).getlength(t) / k + 1)[1]
    def mid(t, g, bold=0):                                              # the middle of the ink on the middle of the digits
        m = Image.new("L", (W, W), 0); ImageDraw.Draw(m).text((W // 4, W // 2), t, font=g, fill=255, anchor="ls", stroke_width=bold); b = m.getbbox(); m = m.crop(b); im.paste(m, (X, round(Y - cap * k / 2 - m.height / 2))); return m.width / k
    if cp == 0xe000: adv = up("−1", .52)
    elif cp == 0xe003: adv = up("x", .66)
    elif cp == 0xb2: adv = up("2", .60)
    elif cp == 0xe004: d.text((X, Y), "×10", font=f(size * .92), fill=255, anchor="ls"); a = f(size * .92).getlength("×10") / k - .5; adv = a + up("x", .60, a)
    elif cp == 0xe002: adv = mid("fx", f(size * .94, SER), int(.45 * k))
    elif cp >= 0xe010:                                                  # a sign on a key
        adv = mid("÷×−+="[cp - 0xe010], f(size * 1.2))
    elif cp == 0xe001:
        w, h = size * .40, size * .275; cy = Y - cap * k / 2; cx = X + w * k; q = [(cx - w * k, cy), (cx - w * .42 * k, cy - h * k), (cx + w * k, cy - h * k), (cx + w * k, cy + h * k), (cx - w * .42 * k, cy + h * k)]; c = cx + w * .26 * k; r = size * .115 * k; lw = int(size * .075 * k)
        d.line(q + q[:2], fill=255, width=lw, joint="curve")
        for s in (1, -1): d.line([(c - r, cy - r * s), (c + r, cy + r * s)], fill=255, width=lw)
        adv = 2 * w
    im = im.resize((W // k, W // k), Image.LANCZOS); bb = im.point(lambda v: 255 if v > 20 else 0).getbbox(); return im.crop(bb), bb[0] - X // k, Y // k - bb[3], adv
def font(size, line, chars, name):
    cps = sorted({ord(c) for c in chars} - {32} | ({32} if " " in chars else set())); have = mkfont.ttf_codepoints(TTF); mine = [c for c in cps if c >= 0xe000 or c == 0xb2]; plain = [c for c in cps if c not in mine and c != 0x2009]
    miss = [chr(c) for c in plain if c not in have]; assert not miss, miss
    _, _, gl = mkfont.render(TTF, size, plain, 2); by = {g["cp"]: g for g in gl[1:]}
    by[0x2009] = dict(cp=0x2009, adv=int(size * .17 * 16), w=0, h=0, x=0, y=0, px=[])
    for c in mine: im, x, y, adv = own(c, size); by[c] = dict(cp=c, adv=int(round(adv * 16)), w=im.width, h=im.height, x=x, y=y, px=[(v * 3 + 127) // 255 for v in im.tobytes()])
    for g in by.values(): g["adv"] = (g["adv"] + 8) // 16               # whole pixels, as calc.c adds them up
    cap = by[ord("8")]["h"]; base = (line - cap) // 2; g = [by[c] for c in cps]          # the digits stand in the middle of the line
    print(name, size, "px:", len(g), "glyphs, digits", cap, "high")
    return dict(line=line, base=base, g=g)
class Enc:
    """the range coder of LZMA; the context: up, left, up left, up right, two to the left"""
    def __init__(s): s.low, s.rng, s.cache, s.cs, s.out, s.p = 0, 0xffffffff, 0, 1, bytearray(), {}
    def shift(s):
        if s.low < 0xff000000 or s.low > 0xffffffff:
            c = s.cache
            for _ in range(s.cs): s.out.append((c + (s.low >> 32)) & 255); c = 255
            s.cs = 0; s.cache = (s.low >> 24) & 255
        s.cs += 1; s.low = (s.low << 8) & 0xffffffff
    def bit(s, i, b):
        p = s.p.get(i, 1024); bound = (s.rng >> 11) * p
        if b: s.low += bound; s.rng -= bound; s.p[i] = p - (p >> 4)
        else: s.rng = bound; s.p[i] = p + ((2048 - p) >> 4)
        while s.rng < 1 << 24: s.rng = (s.rng << 8) & 0xffffffff; s.shift()
fonts = [font(s, l, c, n) for s, l, c, n in zip(SIZE, LINE, SETS, "ABC")]; e = Enc(); raw = 0
for f in fonts:
    for g in f["g"]:
        w, h, px = g["w"], g["h"], g["px"]; at = lambda x, y: px[y * w + x] if 0 <= x < w and y >= 0 else 0; raw += (w * h * 2 + 7) // 8
        for y in range(h):
            for x in range(w):
                c = (at(x, y - 1) << 6 | at(x - 1, y) << 4 | (at(x - 1, y - 1) >> 1) << 3 | (at(x + 1, y - 1) >> 1) << 2 | at(x - 2, y) & 2) << 1; v = px[y * w + x]; e.bit(c, v >> 1); e.bit(c + 1 + (v >> 1), v & 1)
for _ in range(5): e.shift()
G = [g for f in fonts for g in f["g"]]; arr = lambda t, n, v: "static const %s %s[] = { %s };\n" % (t, n, ", ".join(str(x) for x in v))
out = "/* gen_font.py: Google Sans (SIL Open Font License 1.1), wght %d, %s px, 2 bpp, packed; unpacked by calc_font.h */\n" % (WGHT, "/".join(map(str, SIZE)))
out += "#define F_RAW %du\n#define F_ALL %du\n" % (raw, len(G)) + arr("u8", "F_N", [len(f["g"]) for f in fonts]) + arr("u8", "LINE_H", LINE) + arr("u8", "F_BASE", [f["base"] for f in fonts])
out += arr("u16", "F_CP", [hex(g["cp"]) for g in G]) + "".join(arr(t, "F_" + n.upper(), [g[n] for g in G]) for t, n in (("u8", "adv"), ("u8", "w"), ("u8", "h"), ("signed char", "x"), ("signed char", "y"))) + arr("u8", "F_BITS", e.out)
open(os.path.join(HERE, "calc_fonts.h"), "w", encoding="utf-8").write(out); print("glyphs %d -> %d bytes, tables %d" % (raw, len(e.out), len(G) * 7))
