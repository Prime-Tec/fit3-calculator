/* SPDX-License-Identifier: Apache-2.0 */
/* calc_font.h: unpacks the glyphs of calc_fonts.h into one block of memory and builds three LVGL fonts there (the layouts of the firmware's LVGL 8.3) */
#ifndef CALC_FONT_H
#define CALC_FONT_H
#include "calc_fonts.h"
typedef struct { u32 bitmap_index, adv_w; u16 box_w, box_h; short ofs_x, ofs_y; } GlyphDsc;
typedef struct { u32 range_start; u16 range_length, glyph_id_start; const u16 *unicode_list; const void *ofs_list; u16 list_length; u8 type, pad; } Cmap;
typedef struct { const u8 *bitmap; const GlyphDsc *glyphs; const Cmap *cmaps; const void *kern; u16 kern_scale, flags; void *cache; } FontDsc;
typedef struct { u32 get_glyph_dsc, get_glyph_bitmap; i32 line_height, base_line; u8 subpx; signed char ul_pos; u8 ul_thick, pad; const void *dsc, *fallback, *user_data; } Font;
_Static_assert(sizeof(GlyphDsc) == 16 && sizeof(Cmap) == 20 && sizeof(FontDsc) == 24 && sizeof(Font) == 32, "firmware LVGL layout");
typedef struct { Font f[3]; FontDsc d[3]; Cmap m[3]; GlyphDsc g[F_ALL + 3]; u8 bits[F_RAW]; } Fonts;

typedef struct { const u8 *in; u32 range, code; u16 p[516]; } Rc;
static int rc_bit(Rc *r, u32 i) {
    u32 p = r->p[i], bound = (r->range >> 11) * p; int b;
    if (r->code < bound) { r->range = bound; r->p[i] = (u16)(p + ((2048u - p) >> 4)); b = 0; }
    else { r->range -= bound; r->code -= bound; r->p[i] = (u16)(p - (p >> 4)); b = 1; }
    while (r->range < 1u << 24) { r->range <<= 8; r->code = r->code << 8 | *r->in++; }
    return b;
}
static Fonts *fonts_load(void) {
    Fonts *t = (Fonts *)app_malloc(sizeof(Fonts)); Rc *r = (Rc *)app_malloc(sizeof(Rc)); u8 *px = (u8 *)app_malloc(64 * 64);
    if (t && r && px) {
        fill8(t, 0, sizeof(Fonts)); r->in = F_BITS + 1; r->range = 0xffffffffu; r->code = 0; for (int i = 0; i < 4; i++) r->code = r->code << 8 | *r->in++;
        for (int i = 0; i < 516; i++) r->p[i] = 1024;
        u8 *out = t->bits; int k = 0;
        for (int f = 0; f < 3; f++) {
            GlyphDsc *g = t->g + k + f; const u8 *start = out;            /* glyph 0 of every font is empty */
            t->m[f] = (Cmap){ 0, 0xffff, 1, F_CP + k, 0, F_N[f], 3, 0 };
            t->d[f] = (FontDsc){ start, g, &t->m[f], 0, 0, 1 | 2 << 9, 0 };
            t->f[f] = (Font){ 0x2c288d71u, 0x2c288b9du, LINE_H[f], F_BASE[f], 0, -2, 1, 0, &t->d[f], 0, 0 };
            for (int j = 0; j < F_N[f]; j++, k++) {
                int w = F_W[k], h = F_H[k], n = 0; *++g = (GlyphDsc){ (u32)(out - start), (u32)F_ADV[k] << 4, (u16)w, (u16)h, F_X[k], F_Y[k] };
                for (int y = 0; y < h; y++) for (int x = 0; x < w; x++, n++) {
                    u32 up = y ? px[n - w] : 0, left = x ? px[n - 1] : 0, ul = x && y ? px[n - w - 1] : 0, ur = y && x + 1 < w ? px[n - w + 1] : 0, l2 = x > 1 ? px[n - 2] : 0;
                    u32 c = (up << 6 | left << 4 | (ul >> 1) << 3 | (ur >> 1) << 2 | (l2 & 2)) << 1, v = (u32)rc_bit(r, c); v = v << 1 | (u32)rc_bit(r, c + 1 + v);
                    px[n] = (u8)v; out[n >> 2] |= (u8)(v << (6 - 2 * (n & 3)));
                }
                out += (n + 3) >> 2;
            }
        }
    } else if (t) { app_free(t); t = 0; }
    if (r) app_free(r);
    if (px) app_free(px);
    return t;
}
#endif
