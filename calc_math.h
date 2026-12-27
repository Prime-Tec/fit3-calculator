/* SPDX-License-Identifier: Apache-2.0 */
/* calc_math.h: the arithmetic. A number is a pair of doubles (about 31 digits), so 0.1+0.2-0.3 is 0 and 1/3*3 is 1.
 * The plain double operations are the firmware's own copies of the libgcc routines; everything else is here. No globals, no recursion. */
#ifndef CALC_MATH_H
#define CALC_MATH_H
#define TRAMP(n, a) ".thumb_func\n" n ":\n ldr.w ip, =" a "\n bx ip\n .ltorg\n .balign 4\n"
__asm__(".section .text.fp,\"ax\",%progbits\n .syntax unified\n .thumb\n .balign 4\n"
    TRAMP("__aeabi_dsub", "0x2c2bc3b1") TRAMP("__aeabi_dadd", "0x2c2bc3b5") TRAMP("__aeabi_ui2d", "0x2c2bc62d") TRAMP("__aeabi_i2d", "0x2c2bc64d")
    TRAMP("__aeabi_dmul", "0x2c2bc721") TRAMP("__aeabi_ddiv", "0x2c2bc975") TRAMP("__aeabi_dcmpeq", "0x2c2bcbf1") TRAMP("__aeabi_dcmplt", "0x2c2bcc05")
    TRAMP("__aeabi_dcmple", "0x2c2bcc19") TRAMP("__aeabi_dcmpge", "0x2c2bcc2d") TRAMP("__aeabi_dcmpgt", "0x2c2bcc41") TRAMP("__aeabi_d2iz", "0x2c2bcc81") ".text\n");

typedef unsigned long long u64;
typedef struct { double h, l; } dd;
typedef union { double d; struct { u32 lo, hi; } w; } dbits;
enum { E_OK, E_SYNTAX, E_DIV0, E_BIG, E_UNDEF };
#define NOINL static __attribute__((noinline, unused))
#define BIG 1e300
#define TINY_REL 1e-27                                                    /* what is left of a subtraction below this part of the operands is a rounding error */

NOINL double dabs(double a) { dbits b; b.d = a; b.w.hi &= 0x7fffffffu; return b.d; }
NOINL dd quick(double a, double b) { dd r; r.h = a + b; r.l = b - (r.h - a); return r; }
NOINL dd two(double a, double b) { dd r; double t; r.h = a + b; t = r.h - a; r.l = (a - (r.h - t)) + (b - t); return r; }
H dd mk(double h) { dd r; r.h = h; r.l = 0; return r; }
H dd mk2(double h, double l) { dd r; r.h = h; r.l = l; return r; }
H dd neg(dd a) { a.h = -a.h; a.l = -a.l; return a; }
NOINL dd add(dd a, dd b) { dd s = two(a.h, b.h), t = two(a.l, b.l); s.l += t.h; s = quick(s.h, s.l); s.l += t.l; return quick(s.h, s.l); }
NOINL dd mul(dd a, dd b) {
    double p = a.h * b.h; if (!(dabs(p) < BIG)) return mk(p);
    double t = 134217729.0 * a.h, ah = t - (t - a.h), al = a.h - ah; t = 134217729.0 * b.h; double bh = t - (t - b.h), bl = b.h - bh;
    double e = ((ah * bh - p) + ah * bl + al * bh) + al * bl;
    return quick(p, e + (a.h * b.l + a.l * b.h));
}
NOINL dd muld(dd a, double b) { return mul(a, mk(b)); }
NOINL dd div(dd a, dd b) {
    double q1 = a.h / b.h; if (!(dabs(q1) < BIG)) return mk(q1);
    dd r = add(a, neg(muld(b, q1))); double q2 = r.h / b.h; r = add(r, neg(muld(b, q2))); double q3 = r.h / b.h;
    dd q = quick(q1, q2); return add(q, mk(q3));
}
NOINL dd half(dd a) { a.h *= 0.5; a.l *= 0.5; return a; }
NOINL double rint_d(double a) {                                           /* nearest whole number, for |a| < 2^51 */
    double m = 6755399441055744.0; return a + m - m;
}
NOINL dd rint_dd(dd a) {
    if (dabs(a.h) >= 2251799813685248.0) { a.l = rint_d(a.l); return quick(a.h, a.l); }
    double n = rint_d(a.h); dd f = add(a, mk(-n)); return add(mk(n), mk(rint_d(f.h)));       /* 2.5 with a tail: the tail decides */
}
NOINL int is_int(dd a) { dd n = rint_dd(a), f = add(a, neg(n)); return dabs(a.h) < 1e30 && dabs(f.h) <= dabs(a.h) * TINY_REL; }
NOINL dd tidy(dd a) { return is_int(a) ? rint_dd(a) : a; }
NOINL dd ldexp_dd(dd a, int k) {                                          /* a * 2^k in steps that stay inside the range */
    while (k) { int s = k > 900 ? 900 : k < -900 ? -900 : k; dbits b; b.w.lo = 0; b.w.hi = (u32)(1023 + s) << 20; a.h *= b.d; a.l *= b.d; k -= s; if (!(dabs(a.h) < BIG)) break; }
    return a;
}
NOINL dd powi(dd a, int n) {
    int m = n < 0 ? -n : n; dd r = mk(1.0);
    while (m) { if (m & 1) r = mul(r, a); m >>= 1; if (m) a = mul(a, a); if (!(dabs(r.h) < BIG) || !(dabs(a.h) < BIG)) { r = mk(1e301); break; } }
    return n < 0 ? (r.h == 0 ? mk(1e301) : div(mk(1.0), r)) : r;
}
H dd c_pi(void) { return mk2(3.141592653589793, 1.2246467991473532e-16); }
H dd c_ln2(void) { return mk2(0.6931471805599453, 2.3190468138462996e-17); }
H dd c_ln10(void) { return mk2(2.302585092994046, -2.1707562233822494e-16); }
NOINL dd sqrt_dd(dd a) {
    if (a.h <= 0) return mk(0);
    dbits b; b.d = a.h; b.w.hi = (b.w.hi >> 1) + 0x1ff80000u; b.w.lo = 0; double y = b.d;
    for (int i = 0; i < 4; i++) y = 0.5 * (y + a.h / y);
    dd r = mk(y); for (int i = 0; i < 2; i++) r = half(add(r, div(a, r)));
    return tidy(r);
}
NOINL dd exp_dd(dd x) {
    if (x.h > 690.0) return mk(1e301);
    if (x.h < -690.0) return mk(0);
    int k = (int)rint_d(x.h * 1.4426950408889634); dd r = ldexp_dd(add(x, neg(muld(c_ln2(), k))), -6), t = mk(1.0), s = t;
    for (int i = 1; i <= 12; i++) { t = div(mul(t, r), mk(i)); s = add(s, t); }
    for (int i = 0; i < 6; i++) s = mul(s, s);
    return ldexp_dd(s, k);
}
NOINL dd log_dd(dd x) {                                                   /* x > 0; Halley's steps on exp */
    dbits b; b.d = x.h; int k = (int)(b.w.hi >> 20) - 1023; double m = (double)(int)(b.w.hi & 0xfffffu) * (1.0 / 1048576.0);
    dd y = mk((k + m) * 0.6931471805599453), z = ldexp_dd(x, -k);         /* the mantissa apart, so exp never overflows */
    y = mk(m * 0.6931471805599453);
    for (int i = 0; i < 3; i++) { dd e = exp_dd(y); y = add(y, muld(div(add(z, neg(e)), add(z, e)), 2.0)); }
    return add(y, muld(c_ln2(), k));
}
/* sin (which = 0) or cos (1) of x in radians or degrees */
NOINL dd sincos_dd(dd x, int which, int deg, int *err) {
    double n; dd r; if (dabs(x.h) > 1e9) { *err = E_UNDEF; return x; }
    if (deg) { n = rint_d(x.h / 90.0); r = add(x, mk(-90.0 * n)); } else { n = rint_d(x.h * 0.6366197723675814); r = add(x, neg(muld(half(c_pi()), n))); }
    if (dabs(r.h) <= dabs(x.h) * TINY_REL) r = mk(0);
    if (deg) r = div(mul(r, c_pi()), mk(180.0));
    int q = ((int)n + which) & 3, odd = !(q & 1); dd t = odd ? r : mk(1.0), s = t, r2 = neg(mul(r, r));
    for (int i = odd ? 1 : 0; i < 34 && dabs(t.h) > 1e-34; i += 2) { t = div(mul(t, r2), mk((double)((i + 1) * (i + 2)))); s = add(s, t); }
    dd two_s = muld(s, 2.0); if (is_int(two_s)) s = half(rint_dd(two_s));  /* sin 30 is one half and nothing else */
    return q & 2 ? neg(s) : s;
}
NOINL dd atan_dd(dd x) {
    int minus = x.h < 0, inv = 0; if (minus) x = neg(x);
    if (x.h > 1.0) { inv = 1; x = div(mk(1.0), x); }
    for (int i = 0; i < 3; i++) x = div(x, add(mk(1.0), sqrt_dd(add(mk(1.0), mul(x, x)))));
    dd t = x, s = x, x2 = neg(mul(x, x));
    for (int i = 3; i < 40 && dabs(t.h) > 1e-34; i += 2) { t = mul(t, x2); s = add(s, div(t, mk(i))); }
    s = muld(s, 8.0); if (inv) s = add(half(c_pi()), neg(s));
    return minus ? neg(s) : s;
}
NOINL dd pow_dd(dd a, dd b, int *err) {
    if (is_int(b) && dabs(b.h) <= 1024.0) { if (a.h == 0 && b.h < 0) { *err = E_DIV0; return a; } return powi(a, (int)rint_dd(b).h); }
    if (a.h == 0) { if (b.h < 0) *err = E_DIV0; return a; }
    if (a.h < 0) {
        if (!is_int(b)) { *err = E_UNDEF; return a; }
        dd r = exp_dd(mul(b, log_dd(neg(a)))), h2 = half(b); return is_int(h2) ? r : neg(r);
    }
    return tidy(exp_dd(mul(b, log_dd(a))));
}

/* ---- the expression: one byte per key. Digits . E(xponent), + - * / ^ ( ) !, q = squared, i = to the minus one, p = pi, e, A = the last answer (a = the same, shown as a number),
 * r = root; with an opening bracket of their own: s c t = sin cos tan, S C T = their inverses, n = ln, l = lg ---- */
H int is_digit(u8 c) { return c >= '0' && c <= '9'; }
H int is_num(u8 c) { return is_digit(c) || c == '.' || c == 'E'; }
H int is_func(u8 c) { return c == 's' || c == 'c' || c == 't' || c == 'S' || c == 'C' || c == 'T' || c == 'n' || c == 'l'; }
H int is_bin(u8 c) { return c == '+' || c == '-' || c == '*' || c == '/' || c == '^'; }
H int is_post(u8 c) { return c == '!' || c == 'q' || c == 'i'; }
H int is_end(u8 c) { return is_digit(c) || c == '.' || c == ')' || c == 'p' || c == 'e' || c == 'A' || c == 'a' || is_post(c); }      /* a value may end with it */

#define EV_V 40
#define EV_O 100
typedef struct { dd v[EV_V]; u8 op[EV_O]; int nv, no, err, deg; } Eval;
H int prec(u8 c) { return c == '+' || c == '-' ? 1 : c == '*' || c == '/' ? 2 : c == 'm' ? 3 : c == '^' ? 4 : c == 'r' ? 5 : 0; }
NOINL void ev_push(Eval *e, dd v) { if (e->nv >= EV_V) e->err = E_SYNTAX; else e->v[e->nv++] = v; }
NOINL void ev_op(Eval *e, u8 c) { if (e->no >= EV_O) e->err = E_SYNTAX; else e->op[e->no++] = c; }
NOINL void ev_apply(Eval *e, u8 c) {
    if (e->nv < 1) { e->err = E_SYNTAX; return; }
    dd *t = &e->v[e->nv - 1], a = *t, r = a; double big;
    if (c == '+' || c == '-' || c == '*' || c == '/' || c == '^') {
        if (e->nv < 2) { e->err = E_SYNTAX; return; }
        dd b = a; t--; a = *t; e->nv--;
        if (c == '+' || c == '-') { r = add(a, c == '-' ? neg(b) : b); big = dabs(a.h) > dabs(b.h) ? dabs(a.h) : dabs(b.h); if (dabs(r.h) <= big * TINY_REL) r = mk(0); }
        else if (c == '*') r = mul(a, b);
        else if (c == '/') { if (b.h == 0) e->err = E_DIV0; else r = div(a, b); }
        else r = pow_dd(a, b, &e->err);
    } else switch (c) {
        case 'm': r = neg(a); break;
        case 'q': r = mul(a, a); break;
        case 'i': if (a.h == 0) e->err = E_DIV0; else r = div(mk(1.0), a); break;
        case 'r': if (a.h < 0) e->err = E_UNDEF; else r = sqrt_dd(a); break;
        case 'n': case 'l': if (a.h <= 0) e->err = E_UNDEF; else { r = log_dd(a); if (c == 'l') r = div(r, c_ln10()); r = tidy(r); } break;
        case 's': case 'c': r = sincos_dd(a, c == 'c', e->deg, &e->err); break;
        case 't': { dd q = sincos_dd(a, 1, e->deg, &e->err); if (q.h == 0) e->err = E_UNDEF; else r = tidy(div(sincos_dd(a, 0, e->deg, &e->err), q)); break; }
        case 'S': case 'C': case 'T':
            if (c == 'T') r = atan_dd(a);
            else {
                dd q = add(mk(1.0), neg(mul(a, a))); if (q.h < 0 && dabs(q.h) > TINY_REL) { e->err = E_UNDEF; break; }
                r = q.h <= 0 ? half(a.h < 0 ? neg(c_pi()) : c_pi()) : atan_dd(div(a, sqrt_dd(q)));
                if (c == 'C') { r = add(half(c_pi()), neg(r)); if (dabs(r.h) < TINY_REL) r = mk(0); }
            }
            if (e->deg) r = tidy(div(muld(r, 180.0), c_pi()));
            break;
        case '!':
            if (a.h < 0 || !is_int(a)) { e->err = E_UNDEF; break; }
            if (a.h > 166.0) { e->err = E_BIG; break; }
            { int n = (int)rint_dd(a).h; r = mk(1.0); for (int i = 2; i <= n; i++) r = muld(r, i); } break;
        default: break;                                                   /* a plain bracket */
    }
    if (!e->err && !(dabs(r.h) < BIG)) e->err = E_BIG;
    *t = r;
}
NOINL void ev_reduce(Eval *e, int p) { while (!e->err && e->no && prec(e->op[e->no - 1]) >= p) ev_apply(e, e->op[--e->no]); }
NOINL dd pow10_dd(int k) { return powi(mk(10.0), k); }
/* a run of digits with a point and an exponent; returns its length */
NOINL int read_num(const u8 *t, int n, dd *out, int *err) {
    dd v = mk(0); int i = 0, dig = 0, frac = 0, pt = 0, ex = 0;
    for (; i < n && (is_digit(t[i]) || t[i] == '.'); i++) {
        if (t[i] == '.') { if (pt) *err = E_SYNTAX; pt = 1; continue; }
        v = add(muld(v, 10.0), mk(t[i] - '0')); dig++; frac += pt;
    }
    if (!dig) *err = E_SYNTAX;
    if (i < n && t[i] == 'E') {
        int m = 0, k = 0; i++; if (i < n && t[i] == '-') { m = 1; i++; }
        for (; i < n && is_digit(t[i]); i++) { k++; if (ex < 9999) ex = ex * 10 + t[i] - '0'; }
        if (!k) *err = E_SYNTAX;
        if (m) ex = -ex;
    }
    ex -= frac;
    if (ex > 0 && v.h != 0) { if (ex > 300) *err = E_BIG; else v = mul(v, pow10_dd(ex)); }
    if (ex < 0) { if (ex < -290) v = mk(0); else v = div(v, pow10_dd(-ex)); }
    if (!*err && !(dabs(v.h) < BIG)) *err = E_BIG;
    *out = v; return i;
}
/* keys that cannot end an expression: "5+" counts as "5" */
NOINL int trim(const u8 *t, int n) { while (n && (is_bin(t[n - 1]) || t[n - 1] == '(' || t[n - 1] == 'r' || is_func(t[n - 1]))) n--; if (n && t[n - 1] == 'E') n--; return n; }
NOINL int evaluate(Eval *e, const u8 *t, int n, dd ans, int deg, dd *out) {
    int want = 1; e->nv = e->no = e->err = 0; e->deg = deg;
    for (int i = 0; i < n && !e->err;) {
        u8 c = t[i];
        int opens = c == '(' || is_func(c) || c == 'r', value = is_digit(c) || c == '.' || c == 'p' || c == 'e' || c == 'A' || c == 'a';
        if ((opens || value) && !want) { ev_reduce(e, 2); ev_op(e, '*'); want = 1; }                                         /* 2pi, 3(4+1) */
        if (value) {
            dd v; if (c == 'p') { v = c_pi(); i++; } else if (c == 'e') { v = mk2(2.718281828459045, 1.4456468917292502e-16); i++; } else if (c == 'A' || c == 'a') { v = ans; i++; }
            else i += read_num(t + i, n - i, &v, &e->err);
            ev_push(e, v); want = 0; continue;
        }
        i++;
        if (opens) { ev_op(e, c); continue; }
        if (want) { if (c == '-') ev_op(e, 'm'); else e->err = E_SYNTAX; continue; }
        if (is_post(c)) { ev_reduce(e, 5); if (!e->err) ev_apply(e, c); continue; }
        if (c == ')') {
            ev_reduce(e, 1); if (e->err) break;
            if (!e->no) { e->err = E_SYNTAX; break; }
            ev_apply(e, e->op[--e->no]); continue;
        }
        if (!is_bin(c)) { e->err = E_SYNTAX; break; }
        ev_reduce(e, c == '^' ? 5 : prec(c)); ev_op(e, c); want = 1;
    }
    if (!e->err && want) e->err = E_SYNTAX;
    while (!e->err && e->no) ev_apply(e, e->op[--e->no]);                 /* the closing brackets at the very end may be left out */
    if (!e->err && e->nv != 1) e->err = E_SYNTAX;
    if (!e->err) *out = e->v[0];
    return e->err;
}

/* a number as keys: "-1.25E-7". `sig` digits at most, whole numbers up to 15. Returns the length; *exact: read back, the keys give the same number */
NOINL int num_keys(dd v, int sig, u8 *out, int *exact) {
    u8 *p = out, d[16]; int e10, n; *exact = 1;
    if (v.h == 0) { *p = '0'; return 1; }
    dd a = v; if (v.h < 0) { *p++ = '-'; a = neg(v); }
    int whole = a.h < 999999999999999.5 && is_int(a); if (whole) { sig = 15; a = rint_dd(a); }
    dbits b; b.d = a.h; e10 = (int)rint_d(((int)(b.w.hi >> 20) - 1023) * 0.30102999566398120 - 0.5);                          /* at most one too small */
    dd m; { dd lim = pow10_dd(e10 + 1 > 0 ? e10 + 1 : 0); if (e10 + 1 > 0 && a.h >= lim.h) e10++; }
    if (e10 >= sig && e10 < 15) sig = e10 + 1;                            /* never a made-up zero before the point */
    for (;;) {                                                            /* sig digits as a whole number */
        int s = sig - 1 - e10; m = s >= 0 ? mul(a, s > 290 ? mul(pow10_dd(290), pow10_dd(s - 290)) : pow10_dd(s)) : div(a, pow10_dd(-s)); m = rint_dd(m);
        dd lim = pow10_dd(sig); if (m.h >= lim.h) { e10++; continue; } break;
    }
    double top = rint_d(m.h / 1e8 - 0.5); dd low = add(m, mk(-top * 1e8)); if (low.h < 0) { top -= 1.0; low = add(low, mk(1e8)); } if (low.h >= 1e8) { top += 1.0; low = add(low, mk(-1e8)); }
    u32 hi = (u32)(int)top, lo = (u32)(int)low.h; for (int i = sig - 1; i >= 0; i--) { u32 *x = sig - 1 - i < 8 ? &lo : &hi; d[i] = (u8)('0' + *x % 10u); *x /= 10u; }
    for (n = sig; n > 1 && d[n - 1] == '0'; n--) { }
    if (e10 >= 15 || e10 < -6) {                                          /* 1.5E20 */
        *p++ = d[0]; if (n > 1) { *p++ = '.'; for (int i = 1; i < n; i++) *p++ = d[i]; }
        *p++ = 'E'; int x = e10; if (x < 0) { *p++ = '-'; x = -x; }
        if (x >= 100) *p++ = (u8)('0' + x / 100);
        if (x >= 10) *p++ = (u8)('0' + x / 10 % 10);
        *p++ = (u8)('0' + x % 10);
    } else if (e10 < 0) { *p++ = '0'; *p++ = '.'; for (int i = -1; i > e10; i--) *p++ = '0'; for (int i = 0; i < n; i++) *p++ = d[i]; }
    else for (int i = 0; i < n || i <= e10; i++) { if (i == e10 + 1) *p++ = '.'; *p++ = i < n ? d[i] : '0'; }
    int len = (int)(p - out), er = 0, neg1 = out[0] == '-'; dd w; read_num(out + neg1, len - neg1, &w, &er); w = add(w, neg(v.h < 0 ? neg(v) : v));
    *exact = !er && dabs(w.h) <= dabs(v.h) * 1e-26; return len;
}
#endif
