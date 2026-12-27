/* SPDX-License-Identifier: Apache-2.0 */
/* Calculator for the Galaxy Fit3: the whole expression in one line, signs anywhere, a live answer, a second page with functions, history.
 * The arithmetic: calc_math.h. Here: the keys, the rules of typing, the line that shrinks and then scrolls. No vibration.
 * One slow timer keeps the screen on while the calculator is open; ten minutes without a touch and the watch's own rule is back. */
#include "ui.h"
#include "calc_font.h"
#include "calc_math.h"

#define lv_obj_set_scroll_dir(o, d)  F(0x2c27b610, void, (lv_obj_t *, u32))(o, d)
#define lv_obj_get_scroll_x(o)       F(0x2c27b6a6, i32, (lv_obj_t *))(o)
#define lv_obj_scroll_to_x(o, x, a)  F(0x2c27be34, void, (lv_obj_t *, i32, u32))(o, x, a)
#define screen_keep_on()             F(0x2c224f2c, void, (void))()      /* restarts the countdown to the dark screen, like a touch does */
#define lv_indev_get_point(i, p)     F(0x2c279310, void, (lv_indev_t *, Point *))(i, p)
#define style_bg_color(o, c, sel)    F(0x2c27d53c, void, (lv_obj_t *, u16, u32))(o, c, sel)
#define EV_PRESSING 2
#define EV_PRESS_LOST 3
#define EV_RELEASED 8
#define TXT_LEFT 1
#define TXT_RIGHT 3
#define RGB(r, g, b)  ((u16)((((r) & 0xf8u) << 8) | (((g) & 0xfcu) << 3) | ((b) >> 3)))
#define C_INK    RGB(232, 230, 236)
#define C_DIM    RGB(160, 164, 180)
#define C_FAINT  RGB(92, 96, 110)
#define C_PINK   RGB(224, 184, 220)
#define C_CARET  RGB(168, 199, 250)
#define C_ERR    RGB(255, 150, 136)
typedef struct { i32 x, y; } Point;

/* ---- geometry: the pills fill the screen, the touch cells have no gaps ---- */
#define DISP_H 104
#define PILL_X 2
#define PILL_Y 106
#define PILL_W 60
#define PILL_H 56
#define STEP_X 64
#define STEP_Y 59
#define LINE_Y 5                          /* the row of the expression, 47 high; the row of the answer starts at 56 */
#define LOW_Y 56
#define ROW 47
#define EDGE 244                          /* the right end of the text */
#define TXT_W 232
#define DARK_AFTER 600000u                /* ms without a touch */

#define MAXX 100                          /* keys in one expression */
#define MAXG 512                          /* signs on the display */
#define HPOOL 320
#define HROWS 12
#define SAVE_PATH "/user/calc.sav"
#define SAVE_MAGIC 0x31434c43u
enum { M_EDIT, M_DONE, M_ERR };
typedef struct { u32 magic; u8 deg, n, cur, mode; dd ans, last; u8 x[MAXX]; u16 hn, pad; u8 h[HPOOL]; } Save;      /* what outlives the app */
struct State;
typedef struct { struct State *s; u8 *entry; } HRow;
typedef struct State {
    Save v; u32 crc;
    lv_obj_t *root, *disp, *low, *ex, *res, *caret, *tag, *grip, *pad, *pill[20], *leg[20], *hist;
    u8 page, inv, held, long_done, drag, hist_on, err, comma, ru;
    Point down; lv_timer_t *timer; u32 touched;
    u8 font; i32 x0; u16 ng, g[MAXG]; u8 gt[MAXG];                        /* the line as it is laid out: signs and the key each belongs to; x0 = where it starts */
    char txt[MAXG * 3 + 4];
    HRow hr[HROWS]; Fonts *fonts;
    Eval ev;
} State;

static i32 adv(int f, u32 cp) {                                          /* the width of a sign in font f */
    int k = 0, i = 0; while (i < f) k += F_N[i++];
    for (i = 0; i < F_N[f]; i++) if (F_CP[k + i] == cp) return F_ADV[k + i];
    return 0;
}
static void show(lv_obj_t *o, int on) { if (on) lv_obj_clear_flag(o, FL_HIDDEN); else lv_obj_add_flag(o, FL_HIDDEN); }

/* ---- keys -> signs ---- */
#define MINUS 0x2212
#define TIMES 0xd7
#define DIVIDE 0xf7
#define THIN 0x2009
#define INVERSE 0xe000
#define DOTS 0x2026
typedef struct { u16 *g; u8 *t; int n; } Out;
static void sign(Out *o, u32 cp, int tok) { if (o->n < MAXG) { o->g[o->n] = (u16)cp; if (o->t) o->t[o->n] = (u8)tok; o->n++; } }
static void word(Out *o, const char *w, int tok) { while (*w) sign(o, (u8)*w++, tok); }
/* `one` >= 0: every sign belongs to that key (an answer shown inside the line) */
static void spell(State *s, Out *o, const u8 *x, int n, int one) {
    int left = 0;                                                         /* digits still to come before the point: for the gaps between the thousands */
    for (int i = 0; i < n; i++) {
        u8 c = x[i]; int tok = one >= 0 ? one : i;
        if (is_digit(c)) {
            int starts = i == 0 || !is_num(x[i - 1]);
            if (starts) { int k = i; while (k < n && is_digit(x[k])) k++; left = k - i; if (left < 5) left = 0; else left += 1000; }
            if (left > 1000 && !starts && (left - 1000) % 3 == 0) sign(o, THIN, tok);
            if (left > 1000) left--;
            sign(o, c, tok); continue;
        }
        left = 0;
        switch (c) {
            case '.': sign(o, s->comma ? ',' : '.', tok); break;
            case '-': sign(o, MINUS, tok); break;
            case '*': sign(o, TIMES, tok); break;
            case '/': sign(o, DIVIDE, tok); break;
            case 'q': sign(o, 0xb2, tok); break;
            case 'i': sign(o, INVERSE, tok); break;
            case 'p': sign(o, 0x3c0, tok); break;
            case 'r': sign(o, 0x221a, tok); break;
            case 'A': word(o, "Ans", tok); break;
            case 'a': { u8 k[24]; int ex, m = num_keys(s->v.ans, 8, k, &ex); int e = m; for (int j = 0; j < m; j++) if (k[j] == 'E') e = j; spell(s, o, k, e, tok); if (!ex) sign(o, DOTS, tok); spell(s, o, k + e, m - e, tok); break; }
            case 's': case 'S': word(o, "sin", tok); goto fn;
            case 'c': case 'C': word(o, "cos", tok); goto fn;
            case 't': case 'T': word(o, "tan", tok); goto fn;
            case 'n': word(o, "ln", tok); goto fn;
            case 'l': word(o, "lg", tok);
            fn: if (c == 'S' || c == 'C' || c == 'T') sign(o, INVERSE, tok);
                sign(o, '(', tok); break;
            default: sign(o, c, tok);
        }
    }
}
static i32 width(int f, const u16 *g, int n) { i32 w = 0; while (n--) w += adv(f, *g++); return w; }
static char *utf8(char *b, u32 c) {
    if (c < 0x80) *b++ = (char)c;
    else if (c < 0x800) { *b++ = (char)(0xc0 | c >> 6); *b++ = (char)(0x80 | (c & 63)); }
    else { *b++ = (char)(0xe0 | c >> 12); *b++ = (char)(0x80 | (c >> 6 & 63)); *b++ = (char)(0x80 | (c & 63)); }
    return b;
}
/* ---- what the display shows ---- */
static void put_res(State *s, const u16 *g, int n, int f, u16 color) {
    char b[160], *p = b; for (int i = 0; i < n && p < b + 150; i++) p = utf8(p, g[i]);
    *p = 0; lv_label_set_text(s->res, b); set_text_font(s->res, &s->fonts->f[f]); set_text_color(s->res, color); lv_obj_set_pos(s->res, 0, (ROW - LINE_H[f]) / 2); show(s->res, 1);
}
static int ascii(u16 *g, const char *t) {                                 /* UTF-8 -> signs */
    int n = 0; const u8 *p = (const u8 *)t;
    while (*p) { u32 c = *p++; if (c >= 0xc0) c = (c & 31) << 6 | (*p++ & 63u); g[n++] = (u16)c; }
    return n;
}
static int has_trig(const u8 *x, int n) { for (int i = 0; i < n; i++) if (is_func(x[i]) && x[i] != 'n' && x[i] != 'l') return 1; return 0; }
static int has_work(const u8 *x, int n) {                                 /* more than a single number */
    for (int i = 0; i < n; i++) if (!is_num(x[i]) && !(x[i] == '-' && (i == 0 || x[i - 1] == 'E')) && x[i] != 'a') return 1;
    return 0;
}
static int calc(State *s, dd *out) { return evaluate(&s->ev, s->v.x, trim(s->v.x, s->v.n), s->v.ans, s->v.deg, out); }
static const char *err_text(State *s) {
    static const char *const T[8] = { "Syntax error", "Can't divide by 0", "Too big", "Undefined", "Ошибка в примере", "Делить на 0 нельзя", "Слишком большое", "Не определено" };
    return T[(s->err ? s->err - 1 : 0) + (s->ru ? 4 : 0)];
}
/* the cursor, and the part of the line where it stands */
static void place_caret(State *s) {
    int k = 0; while (k < s->ng && s->gt[k] < s->v.cur) k++;
    i32 h = LINE_H[s->font], x = s->x0 + width(s->font, s->g, k), end = s->x0 + width(s->font, s->g, s->ng) + (SCREEN_W - EDGE) - SCREEN_W, at = lv_obj_get_scroll_x(s->disp);
    lv_obj_set_size(s->caret, 2, h * 3 / 4); lv_obj_set_pos(s->caret, x, LINE_Y + (ROW - h) / 2 + h / 8);
    if (end <= 0) at = 0; else if (k >= s->ng) at = end; else if (x < at + 30 || x > at + SCREEN_W - 30) at = x - SCREEN_W / 2;
    lv_obj_update_layout(s->disp); lv_obj_scroll_to_x(s->disp, at < 0 ? 0 : at > end && end > 0 ? end : at, 0);
}
static void render(State *s) {
    Save *v = &s->v; Out o = { s->g, s->gt, 0 }; int f, ex, bad, done = v->mode == M_DONE; u16 r[90]; u8 k[24]; dd val = v->last; i32 w; char *p = s->txt;
    if (done) for (int sig = 12; sig > 8; sig--) {                        /* after "=" the answer stands in the line, ready for the next sign */
        o.n = 0; spell(s, &o, k, num_keys(v->last, sig, k, &ex), 0); if (width(1, s->g, o.n) <= TXT_W) break;
    } else if (v->n) spell(s, &o, v->x, v->n, -1); else sign(&o, '0', 0);
    s->ng = (u16)o.n;
    f = width(0, s->g, s->ng) > TXT_W;                                    /* large, then medium, then it scrolls */
    s->font = (u8)f; w = width(f, s->g, s->ng); s->x0 = w > TXT_W ? SCREEN_W - EDGE : EDGE - w;
    for (int i = 0; i < s->ng; i++) p = utf8(p, s->g[i]);
    *p = 0; lv_label_set_text(s->ex, s->txt); set_text_font(s->ex, &s->fonts->f[f]); set_text_color(s->ex, done ? C_PINK : v->n ? C_INK : C_FAINT);
    lv_obj_set_width(s->ex, w + SCREEN_W - EDGE); lv_obj_set_pos(s->ex, s->x0, LINE_Y + (ROW - LINE_H[f]) / 2);
    if (w > TXT_W) lv_obj_add_flag(s->disp, FL_SCROLLABLE); else lv_obj_clear_flag(s->disp, FL_SCROLLABLE);
    show(s->caret, v->n && !done); place_caret(s);

    show(s->res, 0); show(s->tag, 0); show(s->grip, v->hn);
    if (v->mode == M_ERR) { put_res(s, r, ascii(r, err_text(s)), 2, C_ERR); return; }
    bad = done || !has_work(v->x, trim(v->x, v->n)) || calc(s, &val);     /* the lower row always has "=", and the answer as soon as there is something to count */
    for (int sig = 12; ; sig--) {                                         /* the medium letters and up to 9 digits; only what cannot be cut goes small */
        Out q = { r, 0, 0 }; sign(&q, '=', 0); if (!bad) { sign(&q, THIN, 0); sign(&q, THIN, 0); spell(s, &q, k, num_keys(val, sig, k, &ex), 0); }
        w = width(1, r, q.n); f = 1 + (w > TXT_W); if (f == 2) { if (sig > 9) continue; w = width(2, r, q.n); }
        put_res(s, r, q.n, f, bad ? C_FAINT : C_PINK); break;
    }
    if (!done && !v->deg && has_trig(v->x, v->n) && w < 170) show(s->tag, 1);
}

/* ---- history: [bytes][deg][keys][answer's keys] keys.. answer.. [ans, if the line uses it], the newest last ---- */
static int uses_ans(const u8 *x, int n) { for (int i = 0; i < n; i++) if (x[i] == 'A' || x[i] == 'a') return 1; return 0; }
static void hist_add(Save *v) {
    u8 k[24]; int ex, nr = num_keys(v->last, 12, k, &ex), ua = uses_ans(v->x, v->n), len = 4 + v->n + nr + (ua ? 16 : 0);
    while (v->hn && v->hn + len > HPOOL) { u32 d = v->h[0]; for (u32 i = d; i < v->hn; i++) v->h[i - d] = v->h[i]; v->hn = (u16)(v->hn - d); }
    u8 *p = v->h + v->hn; *p++ = (u8)len; *p++ = v->deg; *p++ = v->n; *p++ = (u8)nr; mcopy(p, v->x, v->n); p += v->n; mcopy(p, k, (u32)nr); p += nr;
    if (ua) mcopy(p, &v->ans, 16);
    v->hn = (u16)(v->hn + len);
}

/* ---- typing ---- */
static void del(Save *v, int at) { if (at < 0 || at >= v->n) return; for (int i = at; i + 1 < v->n; i++) v->x[i] = v->x[i + 1]; v->n--; if (v->cur > at) v->cur--; }
static int ins(Save *v, u8 c) {
    if (v->n >= MAXX) return 0;
    if ((c == 'A' || c == 'a') && !uses_ans(v->x, v->n)) v->ans = v->last;
    for (int i = v->n; i > v->cur; i--) v->x[i] = v->x[i - 1];
    v->x[v->cur++] = c; v->n++; return 1;
}
static void fresh(Save *v) { v->n = v->cur = 0; v->mode = M_EDIT; }
static void go_on(Save *v, int tight) {                                   /* after "=": the answer becomes the start of the next line */
    u8 k[24]; int ex, m = num_keys(v->last, 12, k, &ex), wrapit = tight && v->last.h < 0;
    fresh(v); if (wrapit) ins(v, '(');
    if (ex) for (int i = 0; i < m; i++) ins(v, k[i]); else ins(v, 'a');
    if (wrapit) ins(v, ')');
}
static int open_count(const Save *v, int upto) { int d = 0; for (int i = 0; i < upto; i++) { u8 c = v->x[i]; if (c == '(' || is_func(c)) d++; else if (c == ')') d--; } return d; }
static void type_op(Save *v, u8 c) {
    u8 p = v->cur ? v->x[v->cur - 1] : 0, pp = v->cur > 1 ? v->x[v->cur - 2] : 0, nx = v->cur < v->n ? v->x[v->cur] : 0;
    if (p == 'E') { if (c == '-') { ins(v, c); return; } if (c == '+') return; del(v, v->cur - 1); type_op(v, c); return; }
    if (p == '-' && pp == 'E') { if (c == '+') del(v, v->cur - 1); return; }
    if (!p || p == '(' || is_func(p)) { if (c == '-' && nx != '-') ins(v, c); return; }
    if (p == 'r') return;
    if (is_bin(p)) {
        int sign_here = p == '-' && (!pp || pp == '(' || is_func(pp) || is_bin(pp));
        if (sign_here && !is_bin(pp)) { if (c == '+') del(v, v->cur - 1); return; }       /* "-" at the start: "+" takes it away */
        if (sign_here) { if (c == '-') return; del(v, v->cur - 1); v->x[v->cur - 1] = c; return; }
        if (c == '-' && (p == '*' || p == '/' || p == '^')) { ins(v, c); return; }
        v->x[v->cur - 1] = c; return;
    }
    if (is_bin(nx) && nx != '-') { v->x[v->cur++] = c; return; }
    ins(v, c);
}
static void press(State *s, u8 c) {
    Save *v = &s->v; int op = is_bin(c), post = is_post(c);
    if (c == 'X') { fresh(v); return; }
    if (c == '<') { if (v->mode == M_DONE) { v->mode = M_EDIT; v->cur = v->n; } else { v->mode = M_EDIT; del(v, v->cur - 1); } return; }
    if (c == '=') {
        if (v->mode == M_DONE || !v->n) return;
        int n = trim(v->x, v->n); if (!n || !has_work(v->x, n)) return;
        dd r; s->err = (u8)calc(s, &r); if (s->err) { v->mode = M_ERR; return; }
        v->n = (u8)n; v->cur = v->n; for (int d = open_count(v, v->n); d > 0; d--) ins(v, ')');
        v->last = r; v->mode = M_DONE; hist_add(v); return;
    }
    if (v->mode == M_DONE) { if (op || post) go_on(v, c != '+' && c != '-' && c != '*' && c != '/'); else fresh(v); }
    v->mode = M_EDIT;
    u8 p = v->cur ? v->x[v->cur - 1] : 0;
    if (op) { type_op(v, c); return; }
    if (post) { if (is_end(p)) ins(v, c); else if (c == 'i') { ins(v, '1'); ins(v, '/'); } return; }
    if (c == 'B') c = is_end(p) && open_count(v, v->cur) > 0 ? ')' : '(';
    if (c == ')') { if (is_end(p) && open_count(v, v->cur) > 0) ins(v, c); return; }
    if (is_num(c)) {
        int a = v->cur, dig = 0, pt = 0, ex = 0; while (a > 0 && (is_num(v->x[a - 1]) || (v->x[a - 1] == '-' && a > 1 && v->x[a - 2] == 'E'))) a--;
        int b = v->cur; while (b < v->n && (is_num(v->x[b]) || (v->x[b] == '-' && v->x[b - 1] == 'E' && b > a))) b++;
        for (int i = a; i < b; i++) { u8 z = v->x[i]; if (z == '.') pt = 1; else if (z == 'E') ex = 1; if (i < v->cur && is_digit(z)) dig++; }
        if (c == '.') { if (pt || ex) return; if (!dig) ins(v, '0'); ins(v, c); return; }
        if (c == 'E') { if (ex) return; if (!dig) ins(v, '1'); ins(v, c); return; }
        if (!ex && v->cur == a + 1 && v->x[a] == '0' && !pt) { v->x[a] = c; return; }                 /* 0 then 5 is 5 */
        ins(v, c); return;
    }
    if (c == 'x') { ins(v, 'e'); ins(v, '^'); return; }                   /* e to the power */
    if (c == 'y') { if (is_num(p)) ins(v, '*'); ins(v, '1'); ins(v, '0'); ins(v, '^'); return; }
    ins(v, c);
}

/* ---- the keys: B = the bracket that is needed, F = the other page, V = INV, D = degrees or radians, X = clear, < = erase ---- */
static const u8 KEYS[2][21] = { "XBF/789*456-123+0.<=", "VDF^sctrnlE!peAi()<=" };
static u8 key_at(State *s, int i) {
    u8 c = KEYS[s->page][i]; if (!s->page || !s->inv) return c;
    switch (c) { case 's': return 'S'; case 'c': return 'C'; case 't': return 'T'; case 'r': return 'q'; case 'n': return 'x'; case 'l': return 'y'; default: return c; }
}
static const char *legend(State *s, u8 c, char *b, int *f) {
    *f = 2;
    switch (c) {
        case 'V': return "INV";
        case 'D': return s->v.deg ? "DEG" : "RAD";
        case 'A': return "Ans";
        case 'E': return "\xee\x80\x84";
        case 'i': return "1/x";
        case 'S': return "sin\xee\x80\x80";
        case 'C': return "cos\xee\x80\x80";
        case 'T': return "tan\xee\x80\x80";
        case 'F': if (s->page) return "123"; *f = 0; return "\xee\x80\x82";
        default: break;
    }
    *f = 1;
    switch (c) {
        case 'X': return "AC";
        case 's': return "sin";
        case 'c': return "cos";
        case 't': return "tan";
        case 'n': return "ln";
        case 'l': return "lg";
        case 'x': return "e\xee\x80\x83";
        case 'y': return "10\xee\x80\x83";
        case 'q': return "x²";
        default: break;
    }
    *f = 0;
    switch (c) {
        case 'B': return "(\xe2\x80\x89)";
        case '/': return "\xee\x80\x90";
        case '*': return "\xee\x80\x91";
        case '-': return "\xee\x80\x92";
        case '+': return "\xee\x80\x93";
        case '=': return "\xee\x80\x94";
        case '<': return "\xee\x80\x81";
        case 'r': return "√";
        case 'p': return "π";
        case '.': return s->comma ? "," : ".";
        default: b[0] = (char)c; b[1] = 0; return b;
    }
}
static void paint_key(State *s, int i, int down) {
    u8 c = key_at(s, i); u16 bg, fg;
    if (c == '=') { bg = down ? RGB(246, 216, 242) : C_PINK; fg = RGB(74, 42, 72); }
    else if ((c == 'F' && s->page) || (c == 'V' && s->inv)) { bg = RGB(193, 200, 222); fg = RGB(30, 36, 52); }
    else if (c == 'X' || c == 'V') { bg = down ? RGB(84, 112, 180) : RGB(47, 69, 120); fg = RGB(217, 226, 255); }
    else if (i < 4 || (i & 3) == 3) { bg = down ? RGB(110, 120, 150) : RGB(64, 70, 90); fg = RGB(218, 226, 255); }
    else { bg = down ? RGB(98, 100, 108) : RGB(51, 52, 56); fg = C_INK; }
    set_bg_color(s->pill[i], bg); set_text_color(s->leg[i], fg);
}
static void paint_legends(State *s) {
    for (int i = 0; i < 20; i++) {
        char b[4]; int f; const char *t = legend(s, key_at(s, i), b, &f);
        lv_label_set_text(s->leg[i], t); set_text_font(s->leg[i], &s->fonts->f[f]); lv_obj_set_pos(s->leg[i], 0, (PILL_H - LINE_H[f]) / 2 + (*t == '^' ? 7 : *t == '(' || *t == ')' ? -2 : 0)); paint_key(s, i, 0);
    }
}
static void let_go(State *s) { if (s->held) { paint_key(s, s->held - 1, 0); s->held = 0; } }
static void on_pad(lv_event_t *e) {
    State *s = (State *)lv_event_get_user_data(e); u32 code = lv_event_get_code(e);
    s->touched = lv_tick_get();
    if (code == EV_PRESSED) {
        Point p; let_go(s); lv_indev_get_point(lv_indev_get_act(), &p); s->down = p;
        i32 c = p.x / STEP_X, r = (p.y - (PILL_Y - 2)) / STEP_Y; c = c < 0 ? 0 : c > 3 ? 3 : c; r = r < 0 ? 0 : r > 4 ? 4 : r;
        s->held = (u8)(r * 4 + c + 1); s->long_done = 0; paint_key(s, s->held - 1, 1); return;
    }
    if (code == EV_LONG_PRESSED) { if (s->held && key_at(s, s->held - 1) == '<') { s->long_done = 1; press(s, 'X'); render(s); } return; }
    if (code == EV_RELEASED || code == EV_PRESS_LOST) { let_go(s); return; }
    if (!s->held || s->long_done) return;                                 /* EV_CLICKED: it comes before EV_RELEASED */
    Point q; lv_indev_get_point(lv_indev_get_act(), &q); q.x -= s->down.x; q.y -= s->down.y;
    if (q.x > 45 || q.x < -45 || q.y > 45 || q.y < -45) return;           /* the finger slid away: not a press */
    u8 c = key_at(s, s->held - 1);
    if (c == 'F') { s->page ^= 1; s->inv = 0; paint_legends(s); return; }
    if (c == 'V') { s->inv ^= 1; paint_legends(s); return; }
    if (c == 'D') {
        s->v.deg ^= 1; paint_legends(s); render(s); return;
    }
    press(s, c); render(s);
}

/* ---- the display: a tap puts the cursor, a held finger drags it, a pull down opens the history (from the answer: a pull from the very top is the watch's own panel) ---- */
static void caret_to(State *s, i32 px) {
    i32 x = s->x0 - lv_obj_get_scroll_x(s->disp); int at = 0;
    for (int i = 0; i < s->ng;) { int j = i; i32 w = 0; while (j < s->ng && s->gt[j] == s->gt[i]) w += adv(s->font, s->g[j++]); if (px > x + w / 2) at = s->gt[i] + 1; x += w; i = j; }
    s->v.cur = (u8)(at > s->v.n ? s->v.n : at);
}
/* the finger is on the line: an answer becomes a number that can be edited */
static void edit(State *s) { if (s->v.mode == M_DONE) go_on(&s->v, 0); s->v.mode = M_EDIT; render(s); }
static void open_hist(State *s);
static void on_disp(lv_event_t *e) {
    State *s = (State *)lv_event_get_user_data(e); u32 code = lv_event_get_code(e); Point p; lv_indev_get_point(lv_indev_get_act(), &p); int line = lv_event_get_target(e) == s->disp;
    s->touched = lv_tick_get();
    if (code == EV_PRESSED) { s->down = p; s->drag = 0; return; }
    i32 dx = p.x - s->down.x, dy = p.y - s->down.y; if (dx < 0) dx = -dx;
    if (code == EV_LONG_PRESSED && line && s->v.n && dx < 12 && dy < 12 && dy > -12) s->drag = 1;
    if (code == EV_LONG_PRESSED || code == EV_PRESSING) {
        if (!s->drag) return;
        if (s->v.mode != M_EDIT) edit(s);
        int was = s->v.cur; caret_to(s, p.x); if (s->v.cur != was) place_caret(s);
        return;
    }
    if (code == EV_RELEASED) { if (!s->drag && dy > 36 && dy > dx && s->v.hn) open_hist(s); return; }
    if (!line || s->drag || dx > 14 || dy > 14 || dy < -14 || !s->v.n) return;                         /* EV_CLICKED */
    if (s->v.mode != M_EDIT) edit(s);
    caret_to(s, p.x); render(s);
}
/* "=" may be pressed and the watch put on the desk: the screen stays on while the calculator is open */
static void on_timer(lv_timer_t *t) { State *s = (State *)timer_user_data(t); if (lv_tick_get() - s->touched < DARK_AFTER) screen_keep_on(); }
static void close_hist(State *s) { s->hist_on = 0; show(s->hist, 0); }
static void on_row(lv_event_t *e) {
    HRow *h = (HRow *)lv_event_get_user_data(e); State *s = h->s; Save *v = &s->v; u8 *p = h->entry; if (!s->hist_on) return;
    if (p) {
        fresh(v); mcopy(v->x, p + 4, p[2]); v->n = v->cur = p[2]; if (has_trig(v->x, v->n)) v->deg = p[1];
        if (uses_ans(v->x, v->n)) mcopy(&v->ans, p + 4 + p[2] + p[3], 16);
    } else v->hn = 0;                                                     /* "Clear" */
    close_hist(s); if (s->page) paint_legends(s);
    render(s);
}
static lv_obj_t *label(State *s, lv_obj_t *p, i32 x, i32 y, i32 w, int f, u16 c, u32 al, const char *t) {
    lv_obj_t *l = lv_label_create(p); lv_obj_set_pos(l, x, y); lv_obj_set_width(l, w); set_text_color(l, c); set_text_align(l, al); lv_label_set_text(l, t); set_text_font(l, &s->fonts->f[f]); return l;
}
static void line_of(State *s, const u8 *x, int n, int f, char *b) {       /* one line, cut with dots; borrows the layout's buffer, render() follows */
    Out o = { s->g, 0, 0 }; spell(s, &o, x, n, 0); int k = o.n; i32 w = width(f, s->g, k);
    if (w > TXT_W) { i32 d = adv(f, DOTS); while (k && w + d > TXT_W) w -= adv(f, s->g[--k]); s->g[k++] = DOTS; }
    for (int i = 0; i < k; i++) b = utf8(b, s->g[i]);
    *b = 0;
}
static void open_hist(State *s) {
    Save *v = &s->v; u8 *at[HPOOL / 6]; int n = 0; i32 y = 38; dd keep = v->ans;
    if (s->hist) lv_obj_clean(s->hist);
    else { s->hist = mk_box(s->root, 0, 0, SCREEN_W, SCREEN_H, 0, C_BLACK); lv_obj_add_flag(s->hist, FL_SCROLLABLE); lv_obj_set_scroll_dir(s->hist, 0xc); lv_obj_set_scrollbar_mode(s->hist, 0); }
    label(s, s->hist, 0, 5, SCREEN_W, 2, C_DIM, ALIGN_CENTER, s->ru ? "История" : "History");
    for (u32 i = 0; i < v->hn && n < (int)(sizeof at / sizeof *at); i += v->h[i]) at[n++] = v->h + i;
    for (int r = 0; r < HROWS - 1 && n; r++) {
        u8 *p = at[--n]; HRow *h = &s->hr[r]; h->s = s; h->entry = p;
        lv_obj_t *b = mk_box(s->hist, 0, y, SCREEN_W, 70, 0, C_BLACK); style_bg_color(b, RGB(40, 41, 45), 0x20); lv_obj_add_event_cb(b, on_row, EV_CLICKED, h);
        if (uses_ans(p + 4, p[2])) mcopy(&v->ans, p + 4 + p[2] + p[3], 16);
        line_of(s, p + 4, p[2], 2, s->txt); label(s, b, 0, 1, EDGE, 2, C_DIM, TXT_RIGHT, s->txt);
        line_of(s, p + 4 + p[2], p[3], 1, s->txt); label(s, b, 0, 28, EDGE, 1, C_INK, TXT_RIGHT, s->txt); v->ans = keep;
        if (n && r < HROWS - 2) mk_box(s->hist, 16, y + 71, SCREEN_W - 32, 1, 0, RGB(44, 45, 50));
        y += 73;
    }
    HRow *c = &s->hr[HROWS - 1]; c->s = s; c->entry = 0;
    lv_obj_t *b = mk_box(s->hist, 48, y + 10, 160, 50, 25, RGB(64, 70, 90)); lv_obj_add_event_cb(b, on_row, EV_CLICKED, c);
    label(s, b, 0, 9, 160, 2, RGB(218, 226, 255), ALIGN_CENTER, s->ru ? "Очистить" : "Clear");
    mk_box(s->hist, 0, y + 60, 8, 34, 0, C_BLACK);                        /* room under the last button */
    s->hist_on = 1; show(s->hist, 1); lv_obj_update_layout(s->hist); lv_obj_scroll_to_y(s->hist, 0, 0); render(s);
}

/* ---- the page ---- */
static void *calc_create(lv_obj_t *root) {
    static const u8 PAD_EV[] = { EV_PRESSED, EV_LONG_PRESSED, EV_CLICKED, EV_RELEASED, EV_PRESS_LOST }, DISP_EV[] = { EV_PRESSED, EV_PRESSING, EV_LONG_PRESSED, EV_CLICKED, EV_RELEASED };
    State *s = (State *)app_malloc(sizeof(State)); if (!s) return 0;
    fill8(s, 0, sizeof(State)); s->fonts = fonts_load(); if (!s->fonts) { app_free(s); return 0; }
    Save *v = &s->v; s->root = root;
    if (!blob_load(SAVE_PATH, v, sizeof(Save)) || v->magic != SAVE_MAGIC || v->n > MAXX || v->cur > v->n || v->hn > HPOOL || v->mode > M_DONE) { fill8(v, 0, sizeof(Save)); v->magic = SAVE_MAGIC; v->deg = 1; }
    for (u32 i = 0; i < v->hn; i += v->h[i]) if (v->h[i] < 5 || i + v->h[i] > v->hn) { v->hn = 0; break; }
    s->crc = crc32_update(0, (const u8 *)v, sizeof(Save));
    u32 lang = *(const u8 *)0x200fafe0; s->ru = lang == 21;               /* the watch's list of languages: which write 2,5 */
    s->comma = lang < 69 && ((const u32[3]){ 0xeefbfa10u, 0xd6df713fu, 0x1bu }[lang >> 5] >> (lang & 31) & 1);

    lv_obj_t *d = s->disp = mk_box(root, 0, 0, SCREEN_W, LOW_Y, 0, C_BLACK), *l = s->low = mk_box(root, 0, LOW_Y, SCREEN_W, DISP_H - LOW_Y, 0, C_BLACK);
    lv_obj_set_scroll_dir(d, 3); lv_obj_set_scrollbar_mode(d, 0);
    s->ex = label(s, d, 0, LINE_Y, EDGE, 0, C_INK, TXT_LEFT, ""); s->caret = mk_box(d, EDGE, 10, 2, 30, 1, C_CARET); lv_obj_clear_flag(s->caret, FL_CLICKABLE);
    s->res = label(s, l, 0, 0, EDGE, 1, C_DIM, TXT_RIGHT, ""); s->tag = label(s, l, 14, 8, 60, 2, C_FAINT, TXT_LEFT, "RAD");
    s->grip = mk_box(root, 114, 100, 28, 3, 1, RGB(70, 72, 82)); lv_obj_clear_flag(s->grip, FL_CLICKABLE);
    for (u32 i = 0; i < sizeof DISP_EV; i++) { lv_obj_add_event_cb(d, on_disp, DISP_EV[i], s); lv_obj_add_event_cb(l, on_disp, DISP_EV[i], s); }

    s->pad = mk_box(root, 0, DISP_H, SCREEN_W, SCREEN_H - DISP_H, 0, C_BLACK);
    for (int i = 0; i < 20; i++) {
        s->pill[i] = mk_box(s->pad, PILL_X + (i & 3) * STEP_X, PILL_Y - DISP_H + (i >> 2) * STEP_Y, PILL_W, PILL_H, PILL_H / 2, C_BLACK); lv_obj_clear_flag(s->pill[i], FL_CLICKABLE);
        s->leg[i] = label(s, s->pill[i], 0, 0, PILL_W, 1, C_INK, ALIGN_CENTER, "");
    }
    for (u32 i = 0; i < sizeof PAD_EV; i++) lv_obj_add_event_cb(s->pad, on_pad, PAD_EV[i], s);
    paint_legends(s); render(s); s->touched = lv_tick_get(); s->timer = lv_timer_create(on_timer, 2000, s); return s;
}
static int calc_back(void *st) { State *s = (State *)st; if (!s || !s->hist_on) return 0; close_hist(s); return 1; }
static void calc_destroy(void *st) {
    State *s = (State *)st; if (!s) return;
    lv_timer_del(s->timer); if (s->v.mode == M_ERR) s->v.mode = M_EDIT;
    if (crc32_update(0, (const u8 *)&s->v, sizeof(Save)) != s->crc) blob_save(SAVE_PATH, &s->v, sizeof(Save));            /* one short write, and only if something changed */
    app_free(s->fonts); app_free(s);
}
APP_EXPORT(calc, "Advanced Calculator", 0, calc_create, calc_back, calc_destroy)
