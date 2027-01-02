/* Crunched files and archives - by TjLaZer 2026
   The Pack-Ice, Rob Northen and PowerPacker formats follow Teemu Suutari's ancient library (BSD licence). */
#include "pk.h"
#include "stub.h"
static const u8 *in, *ie, *ib; static u8 *out, *oe, *ob; static u32 bb; static int bn, bad;
static int dmg(void) { return fail("The crunched data is damaged."); }
/* ---- backwards formats: bytes are read from ie down to ib, written from oe down to ob */
static inline unsigned rb(void) { if (ie <= ib) { bad = 1; return 0; } return *--ie; }
static unsigned b8(int n) { unsigned v = 0; while (n--) { if (!bn) { bb = rb(); bn = 8; } v = v << 1 | (bb >> --bn & 1); } return v; }
static unsigned b32(int n) { unsigned v = 0; while (n--) { if (!bn) { bb = rb(); bb |= rb() << 8; bb |= rb() << 16; bb |= (u32)rb() << 24; bn = 32; } v = v << 1 | (bb >> --bn & 1); } return v; }
static unsigned (*B)(int);
static int casc(const u8 *t, int n) { unsigned o = 0; for (int i = 0; i < n; i++) { unsigned v = B(t[i]); if (i == n - 1 || v != (1u << t[i]) - 1) return o - i + v; o += 1u << t[i]; } return 0; }
static unsigned vlc(const u8 *t, int k) { unsigned o = 0; for (int i = 0; i < k; i++) o += 1u << t[i]; return o + B(t[k]); }
static void wrb(unsigned c) { if (oe <= ob) bad = 1; else *--oe = c; }
static u8 *oend; static void cpb(unsigned d, unsigned n) { if (d > (unsigned)(oend - oe) || n > (unsigned)(oe - ob) || !d) { bad = 1; return; } u8 *o = oe, *s = o + d; while (n--) *--o = *--s; oe = o; }
static int ice(const u8 *f, u32 n, int ver, u8 *o, u32 raw, int bytes) {
    static const u8 L[] = { 1, 2, 2, 3, 8, 15 }, L0[] = { 1, 2, 2, 3, 10 }, C1[] = { 1, 1, 1, 1 }, C2[] = { 0, 0, 1, 2, 10 }, D1[] = { 1, 1 }, D2[] = { 5, 8, 12 }; ib = f + (ver ? 12 : 0); ie = f + n - (ver ? 0 : 8); ob = o; oe = oend = o + raw; bad = 0; B = bytes ? b8 : b32;
    u32 v, t; int c = 0; if (bytes) v = (u32)rb() << 24; else { v = rb(); v |= rb() << 8; v |= rb() << 16; v |= (u32)rb() << 24; } for (t = v; t; t <<= 1) c++; if (c) c--; bb = c ? v >> (32 - c) : 0; bn = c;
    while (!bad) {
        if (B(1)) { int k = casc(ver ? L : L0, ver ? 6 : 5) + 1; while (k-- && !bad) wrb(rb()); } if (oe == ob) break;
        int cb = casc(C1, 4); unsigned cnt = vlc(C2, cb) + 2, d; if (cnt == 2) { d = B(1) ? B(9) + 64 : B(6); d += cnt - bytes; } else { int q = casc(D1, 2); if (q < 2) q ^= 1; d = vlc(D2, q); if (bytes) d = d ? d + cnt - 1 : 1; else d += cnt; } cpb(d, cnt);
    }
    if (bad) return -1;
    if (ver && (bn || ie > ib) && B(1)) { u32 ps = 32000; if (ver == 2 && bn + (ie - ib) * 8 >= 17 && B(1)) ps = B(16) * 8 + 8; if (raw < ps) return -1; for (u8 *p = o + raw - ps; p < o + raw; p += 8) { u16 w[4] = { 0, 0, 0, 0 }; for (int j = 0; j < 8; j += 2) { unsigned x = be16(p + 6 - j); for (int k = 0; k < 16; k++, x <<= 1) w[k & 3] = w[k & 3] << 1 | (x >> 15 & 1); } for (int j = 0; j < 4; j++) wbe16(p + j * 2, w[j]); } }
    return ie == ib ? 0 : -1;
}
static int rncold(const u8 *f, u32 ps, u8 *o, u32 raw, int two) {
    static const u8 L1[] = { 1, 1, 2, 2, 3, 10 }, L2[] = { 1, 1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 }; u8 LC[] = { 0, 0, 1, 2, 10 }, DC[] = { 5, 8, 12 }; ib = f + 12; ie = ib + ps; ob = o; oe = oend = o + raw; bad = bn = 0; B = b8;
    if (two) { unsigned t = rb() + 1; DC[2] = t & 15; LC[4] = (t >> 4) + 1; } unsigned hb = rb(); for (int i = 0; i < 7; i++) if (hb >> i & 1) { bb = hb >> (i + 1); bn = 7 - i; break; }
    while (!bad) { int k = two ? casc(L2, 18) : casc(L1, 6); while (k-- > 0 && !bad) wrb(rb()); if (oe == ob) break; int l = 0; while (l < 3 && B(1)) l++; if (l == 3) l += B(1); unsigned n = vlc(LC, l) + 2, d; if (n != 2) { int q = B(1) ? B(1) ? 2 : 0 : 1; d = vlc(DC, q); } else d = B(1) ? B(9) + 64 : B(6); cpb(d ? d + n - 1 : 1, n); } return bad ? -1 : 0;
}
static int ppk(const u8 *f, u32 n, u8 *o, u32 raw) {
    ib = f + 8; ie = f + n - 4; ob = o; oe = oend = o + raw; bad = bn = 0; const u8 *md = f + 4;
#define PB(c) ({ unsigned v_ = 0; int c_ = (c); while (c_--) { if (!bn) { bb = rb(); bb |= rb() << 8; bb |= rb() << 16; bb |= (u32)rb() << 24; bn = 32; } v_ = v_ << 1 | (bb & 1); bb >>= 1; bn--; } v_; })
    PB(f[n - 1]); while (!bad) { if (!PB(1)) { unsigned c = 1, t; do { t = PB(2); c += t; } while (t == 3 && !bad); while (c-- && !bad) wrb(PB(8)); } if (oe == ob) break; int m = PB(2); unsigned c, d, t; if (m == 3) { d = PB(1) ? PB(md[3]) : PB(7); d++; c = 5; do { t = PB(3); c += t; } while (t == 7 && !bad); } else { c = m + 2; d = PB(md[m]) + 1; } cpb(d, c); } return bad ? -1 : 0;
}
/* ---- forwards formats */
static inline unsigned gb(void) { if (in >= ie) { bad = 1; return 0; } return *in++; }
static void wf(unsigned c) { if (out >= oe) bad = 1; else *out++ = c; }
static void cpf(u32 d, u32 n) { if (d > (u32)(out - ob) || !d || n > (u32)(oe - out)) { bad = 1; return; } u8 *o = out; const u8 *s = o - d; while (n--) *o++ = *s++; out = o; }
typedef struct { u16 cnt[17], sym[512], fast[512]; } Huff;        /* canonical codes; fast: symbol << 4 | length for codes of up to 9 bits */
static int hmake(Huff *h, const u8 *len, int n, int rev) {
    u16 of[17]; int left = 1, code = 0; memset(h, 0, sizeof *h); for (int i = 0; i < n; i++) h->cnt[len[i]]++; h->cnt[0] = 0; for (int i = 1; i <= 16; i++) { left = left * 2 - h->cnt[i]; if (left < 0) return -1; } of[1] = 0; for (int i = 1; i < 16; i++) of[i + 1] = of[i] + h->cnt[i]; for (int i = 0; i < n; i++) if (len[i]) h->sym[of[len[i]]++] = i;
    for (int l = 1, k = 0; l <= 9; l++, code <<= 1) for (int i = 0; i < h->cnt[l]; i++, k++, code++) { int v = h->sym[k] << 4 | l; if (rev) { int c = 0; for (int b = 0; b < l; b++) c |= (code >> b & 1) << (l - 1 - b); for (; c < 512; c += 1 << l) h->fast[c] = v; } else for (int c = code << (9 - l), e = c + (1 << (9 - l)); c < e; c++) h->fast[c] = v; } return 0;
}
static u32 crct[256]; static void crcinit(void) { if (!crct[1]) for (int i = 0; i < 256; i++) { u32 c = i; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1; crct[i] = c; } }
static u32 crc32(const u8 *p, u32 n) { u32 c = ~0u; crcinit(); while (n--) c = c >> 8 ^ crct[(c ^ *p++) & 255]; return ~c; }
static u16 c16[256]; static unsigned crc16(const u8 *p, u32 n) { unsigned c = 0; if (!c16[1]) for (int i = 0; i < 256; i++) { unsigned v = i; for (int k = 0; k < 8; k++) v = v & 1 ? v >> 1 ^ 0xA001 : v >> 1; c16[i] = v; } while (n--) c = (c >> 8 ^ c16[(c ^ *p++) & 255]) & 0xFFFF; return c; }
/* least significant bit first */
static inline void lneed(int n) { while (bn < n) { bb |= (u32)(in < ie ? *in : 0) << bn; if (in++ > ie + 4) bad = 1; bn += 8; } } static unsigned lb(int n) { if (!n) return 0; lneed(n); unsigned v = bb & ((1u << n) - 1); bb >>= n; bn -= n; return v; }
static int lsym(const Huff *h) { lneed(16); int f = h->fast[bb & 511]; if (f) { bb >>= f & 15; bn -= f & 15; return f >> 4; } int code = 0, first = 0, ix = 0; for (int l = 1; l <= 15; l++) { code |= bb & 1; bb >>= 1; bn--; int c = h->cnt[l]; if (code - c < first) return h->sym[ix + code - first]; ix += c; first = (first + c) << 1; code <<= 1; } bad = 1; return 0; }
static Huff H1, H2;
static int inflate(void) {
    static const u16 lbs[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 }, dbs[] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 }; static const u8 lx[] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 }, ord[] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    u8 len[320]; int last; bb = bn = bad = 0;
    do {
        last = lb(1); int ty = lb(2); if (ty == 3) return -1;
        if (!ty) { lb(bn & 7); unsigned n = lb(16); lb(16); while (bn >= 8) { in--; bn -= 8; } bb = bn = 0; if (n > (u32)(ie - in) || n > (u32)(oe - out)) return -1; memcpy(out, in, n); out += n; in += n; continue; }
        if (ty == 1) { for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; hmake(&H1, len, 288, 1); memset(len, 5, 30); hmake(&H2, len, 30, 1); }
        else { int nl = lb(5) + 257, nd = lb(5) + 1, nc = lb(4) + 4, i = 0; memset(len, 0, 19); for (int k = 0; k < nc; k++) len[ord[k]] = lb(3); if (hmake(&H1, len, 19, 1)) return -1; while (i < nl + nd && !bad) { int s = lsym(&H1), r, v = 0; if (s < 16) { len[i++] = s; continue; } if (s == 16) { if (!i) return -1; v = len[i - 1]; r = 3 + lb(2); } else r = s == 17 ? 3 + lb(3) : 11 + lb(7); if (i + r > nl + nd) return -1; while (r--) len[i++] = v; } u8 dl[32]; memcpy(dl, len + nl, nd); if (bad || hmake(&H1, len, nl, 1) || hmake(&H2, dl, nd, 1)) return -1; }
        while (!bad) { int s = lsym(&H1); if (s < 256) { wf(s); continue; } if (s == 256) break; s -= 257; if (s > 28) return -1; int n = lbs[s] + lb(lx[s]), d = lsym(&H2); if (d > 29) return -1; cpf(dbs[d] + lb(d < 4 ? 0 : d / 2 - 1), n); }
    } while (!last && !bad); return bad || out != oe ? -1 : 0;
}
static u32 rnb; static int rnn;     /* words of 16 bits, low bit first; literal bytes come between them */
static unsigned rw(int n) { unsigned v = 0; for (int i = 0; i < n; i++) { if (!rnn) { rnb = gb(); rnb |= gb() << 8; rnn = 16; } v |= (rnb & 1) << i; rnb >>= 1; rnn--; } return v; }
static int rsym(const Huff *h) { int code = 0, first = 0, ix = 0; for (int l = 1; l <= 15; l++) { code |= rw(1); int c = h->cnt[l]; if (code - c < first) { int s = h->sym[ix + code - first]; return s >= 2 ? (1 << (s - 1)) | rw(s - 1) : s; } ix += c; first = (first + c) << 1; code <<= 1; } bad = 1; return 0; }
static int rnc1(const u8 *f, u32 ps, u8 *o, u32 raw) {
    static Huff H3; Huff *T[3] = { &H1, &H2, &H3 }; in = f + 18; ie = in + ps + 1; out = ob = o; oe = o + raw; bad = rnn = 0; rw(2);
    while (out < oe && !bad) { for (int k = 0; k < 3; k++) { u8 l[32]; int n = rw(5); for (int i = 0; i < n; i++) l[i] = rw(4); hmake(T[k], l, n, 0); } int c = rw(16); for (int i = 1; i <= c && !bad; i++) { int n = rsym(&H1); while (n-- && !bad) wf(gb()); if (i == c) break; int d = rsym(&H2) + 1; cpf(d, rsym(&H3) + 2); } } return bad ? -1 : 0;
}
static unsigned fb(int n) { unsigned v = 0; while (n--) { if (!bn) { bb = gb(); bn = 8; } v = v << 1 | (bb >> --bn & 1); } return v; }
static int r2mult(void) {       /* the distance's high part */
    if (!fb(1)) return 0; int a = fb(2); if (a == 2) return 1; if (a == 0) return 2 + fb(1);
    int c = fb(1), k = (a == 3) << 1 | c; if (fb(1)) return 4 + k; return 8 + k * 2 + fb(1);
}
static int rnc2(const u8 *f, u32 ps, u8 *o, u32 raw) {
    in = f + 18; ie = in + ps; out = ob = o; oe = o + raw; bad = bn = 0; fb(2); int ch = f[17], got = 0, done = 0;
    while (!done && got < ch && !bad) {
        if (!fb(1)) { wf(gb()); continue; }
        if (!fb(1)) { int a = fb(2), n; if (a == 0) n = 4; else if (a == 2) n = 5; else if (a == 1) n = 6 + fb(1); else n = 8 + fb(1); if (n != 9) { u32 d = r2mult() << 8; d |= gb(); cpf(d + 1, n); } else { n = (fb(4) + 3) * 4; while (n-- && !bad) wf(gb()); } continue; }
        if (!fb(1)) { cpf(gb() + 1, 2); continue; } if (!fb(1)) { u32 d = r2mult() << 8; d |= gb(); cpf(d + 1, 3); continue; }
        int n = gb(); if (n) { u32 d = r2mult() << 8; d |= gb(); cpf(d + 1, n + 8); } else { got++; done = !fb(1); }
    } return bad || out != oe ? -1 : 0;
}
/* ---- UPX programs: NRV2B, 2D and 2E with byte-wise bits, and LZMA. The original header is stored behind the program */
static int upsum(const u8 *p) { unsigned c = 0; for (int i = 4; i < 31; i++) c += p[i]; return c % 251 == p[31]; }
static u32 uplay(const u8 *f, u32 n) { u32 e = 28 + be32(f + 2) + be32(f + 6); if (e > n) return 0; n -= e; return !be16(f + 26) && n >= 4 ? n - 4 : n; }       /* bytes behind the program */
static int step(const u8 *o) { if (progress && progress("Unpacking", o - ob, oe - ob)) return fail("Stopped."); return 0; }
#define UB() (((bb = bb & 127 ? bb << 1 : in < ie ? (*in++ << 1) | 1 : (bad = 1, 1)) >> 8) & 1)
static int nrv(int ty) {
    unsigned bb = 0; u32 last = 1; u8 *o = ob, *nx = ob;
    for (;;) {
        while (UB()) { if (in >= ie || o >= oe) return -1; *o++ = *in++; } if (bad) return -1; if (o >= nx) { if (step(o)) return -1; nx = o + 8192; }
        u32 m = 1, l; if (ty == 0) do { m = m << 1 | UB(); if (bad || m > 0x1000002) return -1; } while (!UB()); else for (;;) { m = m << 1 | UB(); if (bad || m > 0x1000002) return -1; if (UB()) break; m = (m - 1) << 1 | UB(); }
        if (m == 2) { m = last; l = UB(); } else { if (in >= ie) return -1; m = (m - 3) << 8 | *in++; if (m == ~0u) break; if (ty) { l = ~m & 1; m >>= 1; } else l = 2; last = ++m; if (!ty) l = UB(); }
        if (ty == 2) { if (l) l = 1 + UB(); else if (UB()) l = 3 + UB(); else { l = 1; do { l = l << 1 | UB(); if (bad || l > 0xFFFFFF) return -1; } while (!UB()); l += 3; } }
        else { l = l << 1 | UB(); if (!l) { l = 1; do { l = l << 1 | UB(); if (bad || l > 0xFFFFFF) return -1; } while (!UB()); l += 2; } }
        l += (m > (ty ? 0x500u : 0xD00u)) + 1; if (bad || l > (u32)(oe - o) || m > (u32)(o - ob)) return -1; const u8 *s = o - m; while (l--) *o++ = *s++;
    } return o == oe ? 0 : -1;
}
static u32 rg, cd; static inline int rcb(u16 *p) { u32 b = (rg >> 11) * *p; int r; if (cd < b) { rg = b; *p += (2048 - *p) >> 5; r = 0; } else { rg -= b; cd -= b; *p -= *p >> 5; r = 1; } if (rg < 1u << 24) { rg <<= 8; if (in < ie) cd = cd << 8 | *in++; else cd <<= 8, bad++; } return r; }
static unsigned rct(u16 *p, int n) { unsigned m = 1; for (int i = 0; i < n; i++) m = m << 1 | rcb(p + m); return m - (1u << n); } static unsigned rcr(u16 *p, int n) { unsigned m = 1, v = 0; for (int i = 0; i < n; i++) { int b = rcb(p + m); m = m << 1 | b; v |= b << i; } return v; }
static unsigned rlen(u16 *p, int ps) { return !rcb(p) ? rct(p + 2 + ps * 8, 3) : !rcb(p + 1) ? 8 + rct(p + 130 + ps * 8, 3) : 16 + rct(p + 258, 8); }
static int lzma(void) {
    if (ie - in < 8) return -1; int pb = in[0] & 7, lp = in[1] >> 4, lc = in[1] & 15; if (pb > 4 || lp > 4 || lc > 8 || in[0] >> 3 != lc + lp) return -1; in += 2; u32 np = 1846 + (768u << (lc + lp)); u16 *P = m_get(np * 2); if (!P) return fail("There is not enough memory to unpack this program.");
    for (u32 i = 0; i < np; i++) P[i] = 1024; u16 *mat = P, *rep = P + 192, *rg0 = P + 204, *rg1 = P + 216, *rg2 = P + 228, *r0l = P + 240, *slot = P + 432, *spec = P + 687, *ali = P + 802, *len = P + 818, *rl = P + 1332, *lit = P + 1846; rg = ~0u; cd = 0; in++; for (int i = 0; i < 4; i++) cd = cd << 8 | *in++;
    u8 *o = ob, *nx = ob; u32 r0 = 1, r1 = 1, r2 = 1, r3 = 1, pos = 0; int st = 0, r = -1;
    while (o < oe) {
        if (bad > 8) goto out; if (o >= nx) { if (step(o)) goto out; nx = o + 2048; } int ps = pos & ((1 << pb) - 1);
        if (!rcb(mat + st * 16 + ps)) { u16 *q = lit + 768 * (((pos & ((1 << lp) - 1)) << lc) + ((pos ? o[-1] : 0) >> (8 - lc))); unsigned m = 1; if (st >= 7) { if (r0 > pos) goto out; unsigned mb = o[-(s32)r0]; do { unsigned b = mb >> 7 & 1, c; mb <<= 1; c = rcb(q + ((1 + b) << 8) + m); m = m << 1 | c; if (b != c) break; } while (m < 256); } while (m < 256) m = m << 1 | rcb(q + m); *o++ = m; pos++; st = st < 4 ? 0 : st < 10 ? st - 3 : st - 6; continue; }
        u32 l; if (rcb(rep + st)) { if (!pos) goto out; if (!rcb(rg0 + st)) { if (!rcb(r0l + st * 16 + ps)) { if (r0 > pos) goto out; *o = o[-(s32)r0]; o++; pos++; st = st < 7 ? 9 : 11; continue; } } else { u32 d; if (!rcb(rg1 + st)) d = r1; else { if (!rcb(rg2 + st)) d = r2; else d = r3, r3 = r2; r2 = r1; } r1 = r0; r0 = d; } l = rlen(rl, ps); st = st < 7 ? 8 : 11; }
        else { r3 = r2; r2 = r1; r1 = r0; l = rlen(len, ps); st = st < 7 ? 7 : 10; u32 d = rct(slot + MIN(l, 3u) * 64, 6); if (d >= 4) { int n = (d >> 1) - 1; u32 s = d; d = (2 | (d & 1)) << n; if (s < 14) d += rcr(spec + d - s, n); else { u32 v = 0; for (int i = n - 4; i; i--) { rg >>= 1; int b = cd >= rg; if (b) cd -= rg; v = v << 1 | b; if (rg < 1u << 24) { rg <<= 8; if (in < ie) cd = cd << 8 | *in++; else cd <<= 8, bad++; } } d += (v << 4) + rcr(ali, 4); } } if (d == ~0u) goto out; r0 = d + 1; }
        l += 2; if (r0 > pos || l > (u32)(oe - o)) goto out; pos += l; const u8 *s = o - r0; while (l--) *o++ = *s++;
    } r = 0;
out: m_free(P); return r;
}
static int upx(const u8 *f, const u8 *p, u32 n, u8 *o, u32 raw) { /* f: the file, p: the UPX header */
    u32 u = be32(p + 8), c = be32(p + 12), v = uplay(f, n); u8 h[28]; if (u + v != raw || u < 28 || c > n - (p - f) - 32 || v > n) return -1; in = p + 32; ie = in + c; ob = o; oe = o + u; bad = 0; errmsg[0] = 0; int r = p[6] == 14 ? lzma() : nrv(p[6] == 3 ? 0 : p[6] == 6 ? 1 : 2); if (r) return r;
    u32 a = 1, b = 0; for (const u8 *q = o; q < oe;) { int k = MIN(5552, oe - q); while (k--) a += *q++, b += a; a %= 65521; b %= 65521; } if ((b << 16 | a) != be32(p + 16)) return -1;
    memcpy(h, oe - 28, 28); memmove(o + 28, o, u - 28); memcpy(o, h, 28); memcpy(o + u, f + n - v, v); return 0;
}
static const char *magic(const u8 *p, u32 n, u32 *raw) {
    if (n < 20) return 0; u32 m = be32(p); *raw = be32(p + 8);
    if (m == 0x49434521) return be32(p + 4) <= n ? "Pack-Ice 2.3 or newer" : 0; if (m == 0x49636521 || m == 0x544D4D21 || m == 0x54534D21 || m == 0x53484521) return be32(p + 4) <= n ? "Pack-Ice 2.0" : 0;
    if (m == 0x524E4301 || m == 0x524E4302) { *raw = be32(p + 4); return be32(p + 8) + 12 <= n ? m & 1 ? "Rob Northen 1" : "Rob Northen 2" : 0; } return 0;
}
const char *pk_find(const u8 *f, u32 n, u32 *at, u32 *raw) {
    const char *k; *at = 0; if (n < 20) return 0; if (be16(f) != 0x601A) {
        if ((k = magic(f, n, raw)) && *raw && *raw < 8000000) return k; if (be32(f + n - 4) == 0x49636521) { *raw = be32(f + n - 8); return *raw < 8000000 ? "Pack-Ice 1.1" : 0; } if (be32(f) == 0x50503230) { *raw = be32(f + n - 4) >> 8; return *raw && f[n - 1] < 32 && f[4] == 9 ? "PowerPacker" : 0; } return 0; }
    for (u32 o = 28; o + 32 < n && o < 8192; o += 2) { if (f[o] == 'U' && be32(f + o) == 0x55505821 && o < 1000 && f[o + 4] >= 10 && f[o + 5] == 129 && upsum(f + o)) { int m = f[o + 6]; *raw = be32(f + o + 8) + uplay(f, n); *at = o; return (m == 3 || m == 6 || m == 9 || m == 14) && !f[o + 28] && *raw < 8000000 ? "UPX" : 0; } if ((k = magic(f + o, n - o, raw)) && *raw && *raw < 8000000) { *at = o; return k; } } return 0;
}
int pk_unpack(const u8 *f, u32 n, u32 at, u8 *o, u32 raw) {
    const u8 *p = f + at; u32 m = be32(p); int r = -1; if (m == 0x55505821) { r = upx(f, p, n, o, raw); return r && !errmsg[0] ? dmg() : r; } n -= at;
    if (m == 0x49434521) r = ice(p, be32(p + 4), 2, o, raw, 1); else if (m == 0x524E4301 || m == 0x524E4302) { u32 ps = be32(p + 8); int two = m & 2, nw = ps + 18 <= n && crc16(p + 18, ps) == be16(p + 14); r = !nw ? rncold(p, ps, o, raw, two) : two ? rnc2(p, ps, o, raw) : rnc1(p, ps, o, raw); if (!r && nw && crc16(o, raw) != be16(p + 12)) r = -1; }
    else if (m == 0x50503230) r = ppk(p, n, o, raw); else if (magic(p, n, &m)) { r = ice(p, be32(p + 4), 1, o, raw, 0); if (r) r = ice(p, be32(p + 4), 1, o, raw, 1); } else r = ice(p, n, 0, o, raw, 0); return r ? dmg() : 0;
}
static int has(const u8 *f, u32 n, const char *m, u32 r) { int l = strlen(m); r = MIN(r, n); for (u32 i = 0; i + l <= r; i += 2) if (f[i] == (u8)*m && !memcmp(f + i, m, l)) return 1; return 0; }
const char *pk_hint(const u8 *f, u32 n) { if (n < 32) return 0; if (has(f, n, "UPX!", 4096)) return "UPX"; if (has(f, n, "ATM5", 2048) || has(f, n, "ATOM", 4)) return "Atomik"; if (has(f, n, "AU5!", 2048)) return "Automation 5"; if (has(f, n, "SP20", 4) || has(f, n, "SPv3", 4)) return "Speedpacker"; if (has(f, n, "FIRE", 4)) return "Firepack"; return 0; }

/* ------------------------------------------------ the built-in program packer */
typedef struct { u32 t, d, s, flags, rel, ra, re; } Prg;
static int prg(const u8 *f, u32 n, Prg *p) {
    if (n < 32 || be16(f) != 0x601A) return fail("This is not a program."); p->t = be32(f + 2); p->d = be32(f + 6); p->s = be32(f + 10); p->flags = be32(f + 22); u32 y = be32(f + 14), q = 28 + p->t + p->d + y; p->rel = 0; if (p->t > n || p->d > n || y > n || q > n || !p->t || p->s > 14u << 20) return fail("This program's header is damaged."); if ((p->t | p->d) & 1) return fail("This program has odd-sized sections and cannot be crunched."); p->ra = p->re = q;
    if (!be16(f + 26)) { if (q + 4 > n) return fail("This program's relocation table is damaged."); p->rel = be32(f + q); q += 4; p->ra = q; if (p->rel) { u32 a = p->rel; for (;;) { if ((a & 1) || a + 4 > p->t + p->d || q >= n) return fail("This program's relocation table is damaged."); int b; while (q < n && (b = f[q]) == 1) a += 254, q++; if (q >= n) return fail("This program's relocation table is damaged."); b = f[q++]; if (!b) break; a += b; } } p->re = q; }
    for (; q < n; q++) if (f[q]) return fail("This program has extra data after it, which crunching would lose."); return 0;
}
int pk_mine(const u8 *f, u32 n, u32 *size) { if (n < 28 + sizeof STUB || be16(f) != 0x601A || memcmp(f + 32, "TJP1", 4) || memcmp(f + 64, STUB + 36, sizeof STUB - 36)) return 0; *size = 28 + be32(f + 48) + be32(f + 52) + 4; return 1; }
/* src holds the unpacked program when checking, and is filled when not */
static u32 mgam(void) { u32 v = 1; while (!fb(1)) { v = v << 1 | fb(1); if (v > 1 << 24 || bad) { bad = 1; return 1; } } return v; }
static int lz(const u8 *z, u32 zn, u8 *o, u32 lim, int chk, u32 *len) {
    in = z; ie = z + zn; u32 p = 0, off = 0; bad = bn = 0;
#define ROOM(l) if (bad || p + (l) > lim) return -1
    for (;;) { u32 l = mgam(); ROOM(l); if (l > (u32)(ie - in)) return -1; if (chk) { if (memcmp(o + p, in, l)) return -1; } else memcpy(o + p, in, l); in += l; p += l; int nw = fb(1);
        for (;;) { if (!nw) l = mgam(); else { u32 h = mgam() - 1; if (h == 256) { *len = p; return 0; } off = (h << 8 | gb()) + 1; l = mgam() + 1; } ROOM(l); if (!off || off > p) return -1; if (chk) { for (; l; l--, p++) if (o[p] != o[p - off]) return -1; } else for (; l; l--, p++) o[p] = o[p - off]; if (!fb(1)) break; nw = 1; } }
}
int pk_restore(const u8 *f, u32 n, u8 *o) {       /* returns the size; the relocations come out behind the program, so allow for as many bytes again */
    u32 z = be32(f + 40), t = be32(f + 48), d = be32(f + 52), l; if (z > n - 28 - sizeof STUB) return dmg(); memset(o, 0, 28); wbe16(o, 0x601A); wbe32(o + 2, t); wbe32(o + 6, d); wbe32(o + 10, be32(f + 56)); memcpy(o + 22, f + 22, 4);
    if (lz(f + 28 + sizeof STUB, z, o + 28, t + d + 60000, 0, &l) || l < t + d) return dmg(); memmove(o + 28 + t + d + 4, o + 28 + t + d, l - t - d); wbe32(o + 28 + t + d, be32(f + 60)); return 28 + l + 4;
}
static u8 *zo; static u32 zn, zmax, zat; static int zleft;
static void zb(int b) { if (!zleft) { zat = zn; if (zn < zmax) zo[zn] = 0; zn++; zleft = 8; } zleft--; if (b && zat < zmax) zo[zat] |= 1 << zleft; } static void zc(u8 c) { if (zn < zmax) zo[zn] = c; zn++; }
static void zg(u32 v) { int n = 0; while (v >> (n + 1)) n++; while (n--) { zb(0); zb(v >> n & 1); } zb(1); }
static int gl(u32 v) { int n = 1; while (v >>= 1) n += 2; return n; }
#define HS 4096
#define HASH(p) (((p)[0] << 4 ^ (p)[1] << 2 ^ (p)[2]) & (HS - 1))
static u32 *hhd; static u16 *hpv; static u32 win; static const u8 *S; static u32 SN;
static int mlen(const u8 *a, const u8 *b, u32 m) { const u8 *s = b, *e = b + m; while (b < e && *a == *b) a++, b++; return b - s; }
static void hins(u32 i) { if (i + 2 < SN) { int h = HASH(S + i); u32 d = hhd[h] ? i + 1 - hhd[h] : 0; hpv[i & (win - 1)] = d < win ? d : 0; hhd[h] = i + 1; } }
static int best(u32 i, u32 *off) {      /* the saving in bits */
    u32 m = MIN(SN - i, 60000u), bl = 1; int bs = 0, tries = 40; if (i + 2 >= SN) return 0; u32 c = hhd[HASH(S + i)]; if (!c) return 0; c--;
    while (tries-- && i - c < win) { if (S[c + bl] == S[i + bl]) { u32 l = mlen(S + c, S + i, m); if (l > bl) { u32 o = i - c; int sv = (int)MIN(l, 4000u) * 8 - 9 - gl(((o - 1) >> 8) + 1) - gl(l - 1); if (sv > bs) bs = sv, *off = o; bl = l; if (l >= 250 || l == m) break; } } u32 d = hpv[c & (win - 1)]; if (!d || d > c) break; c -= d; } return bs;
}
u8 *pk_crunch(const u8 *f, u32 n, u32 *size) {
    Prg p = { 0 }; u32 at, raw; if (prg(f, n, &p)) return 0; if (pk_mine(f, n, &at) || pk_hint(f, n) || pk_find(f, n, &at, &raw)) { fail("This program is already crunched."); return 0; }
    u32 un = p.t + p.d + (p.rel ? p.re - p.ra : 0); u8 *u = m_get(un + 4); if (!u) { fail("There is not enough memory to crunch this program."); return 0; } memcpy(u, f + 28, p.t + p.d); if (p.rel) memcpy(u + p.t + p.d, f + p.ra, p.re - p.ra);
    zmax = n; u8 *o = m_get(n + 32); hhd = m_get(HS * 4); for (win = 65536; win > 2048 && win / 2 >= un; win /= 2) ; while (win > 2048 && !(hpv = m_get(win * 2))) win /= 2; if (win <= 2048) hpv = m_get(win * 2);
    if (!o || !hhd || !hpv) { if (hpv) m_free(hpv); if (hhd) m_free(hhd); if (o) m_free(o); m_free(u); fail("There is not enough memory to crunch this program."); return 0; } memset(hhd, 0, HS * 4); S = u; SN = un; zn = 28 + sizeof STUB; zleft = 0; zo = o;
    u32 base = zn, i = 1, ls = 0, last = 0, gap = 0; int after = 0, first = 1, stop = 0; hins(0);        /* ls: where the waiting literals start */
#define LITS() do { if (!first) zb(0); zg(i - ls); while (ls < i) zc(u[ls++]); first = 0; after = 1; if (i > zn - base && i - (zn - base) > gap) gap = i - (zn - base); } while (0)
    while (i < un) {
        if (progress && !(i & 255) && progress("Crunching", i, un)) { stop = 1; break; } u32 of = 0, rl = 0, of2 = 0; int sv = best(i, &of), rs = 0; if (last && ls < i) { rl = mlen(u + i - last, u + i, MIN(un - i, 60000u)); if (rl) rs = (int)MIN(rl, 4000u) * 8 - 1 - gl(rl); } else if (last && !after) rl = 0;
        if (rs > 0 && rs >= sv) { LITS(); zb(0); zg(rl); after = 0; while (rl--) hins(i++); ls = i; }
        else if (sv > 4) { hins(i); if (i + 1 < un && sv < 800 && best(i + 1, &of2) > sv + (ls < i ? 0 : 8)) { i++; continue; } if (ls < i) LITS(); u32 l = mlen(u + i - of, u + i, MIN(un - i, 60000u)); zb(1); zg(((of - 1) >> 8) + 1); zc(of - 1); zg(l - 1); last = of; after = 0; first = 0; i++; l--; while (l--) hins(i++); ls = i; }
        else { hins(i); i++; continue; } if (i > zn - base && i - (zn - base) > gap) gap = i - (zn - base);
    }
    if (ls < un) LITS(); zb(1); zg(257); if ((zn - base) & 1) zc(0); m_free(hhd); m_free(hpv); u32 zl = zn - base, l; (void)after;
    if (stop) fail("Stopped."); else if (zn + 4 >= n) { fail("This program does not get any smaller."); stop = 1; } else if (lz(o + base, zl, u, un, 1, &l) || l != un) { fail("The packer failed its own check on this file."); stop = 1; } m_free(u); if (stop) { m_free(o); return 0; }
    u32 H = (MAX(sizeof STUB, gap + 4) + 1) & ~1u, tail = (MAX(H + zl, p.t + p.d + p.s) + 1) & ~1u, tx = sizeof STUB + zl, top = tail + TAIL_BYTES + 512, v[7] = { H, zl, tail, p.t, p.d, p.s, p.rel }; memset(o, 0, 28); wbe16(o, 0x601A); wbe32(o + 2, tx); wbe32(o + 10, top > tx ? top - tx : 0); wbe32(o + 22, p.flags); memcpy(o + 28, STUB, sizeof STUB); for (int k = 0; k < 7; k++) wbe32(o + 36 + k * 4, v[k]); memset(o + zn, 0, 4); *size = zn + 4; return o;
}

/* ------------------------------------------------ ZIP and LZH */
int arc_is(const u8 *f, u32 n) { if (n < 24) return 0; if (be32(f) == 0x504B0304) return 1; return f[2] == '-' && f[3] == 'l' && (f[4] == 'h' || f[4] == 'z') && f[6] == '-' ? 2 : 0; }
static void path(char *o, const u8 *p, int n) { int k = 0, st = 1; char part[40]; int m = 0; for (int i = 0; i <= n; i++) { int c = i < n ? p[i] : '/'; if (c == '/' || c == '\\' || c == 255) { part[m] = 0; if (m && strcmp(part, ".") && strcmp(part, "..") && k + m + 2 < 80) { if (!st) o[k++] = '\\'; strcpy(o + k, part); k += m; st = 0; } m = 0; } else if (c && m < 39) part[m++] = c; } o[k] = 0; }
static u32 zcd; static int zcnt;
int arc_next(const u8 *f, u32 n, u32 *pos, Arc *a) {
    memset(a, 0, sizeof *a); int kind = arc_is(f, n);
    if (kind == 1) {
        if (!*pos) { u32 i; if (n < 22) return -1; for (i = n - 22; be32(f + i) != 0x504B0506; i--) if (!i || n - i > 66000) return fail("The ZIP file is damaged: its list of files is missing."); zcnt = le16(f + i + 10); *pos = zcd = le32(f + i + 16); } if (!zcnt) return 0; const u8 *h = f + *pos; if (*pos > n - 46 || be32(h) != 0x504B0102) return fail("The ZIP file is damaged."); zcnt--;
        int nl = le16(h + 28); u32 lo = le32(h + 42); a->method = le16(h + 10); a->time = le16(h + 12); a->date = le16(h + 14); a->crc = le32(h + 16); a->packed = le32(h + 20); a->size = le32(h + 24); if (*pos + 46 + nl > n || lo > n - 30) return fail("The ZIP file is damaged."); path(a->name, h + 46, nl); a->dir = nl && h[46 + nl - 1] == '/'; a->at = lo + 30 + le16(f + lo + 26) + le16(f + lo + 28);
        *pos += 46 + nl + le16(h + 30) + le16(h + 32); if (le16(h + 8) & 1) a->method = 99; if (a->at > n || a->packed > n - a->at) return fail("The ZIP file is damaged."); return 1;
    }
    const u8 *h = f + *pos; if (*pos >= n || !h[0] || n - *pos < 24) return 0; if (h[2] != '-' || h[6] != '-') return fail("The LZH file is damaged."); int lv = h[20]; u8 nm[260]; int nn = 0, dn = 0; static u8 dirn[160]; a->method = h[5] >= '0' && h[5] <= '9' ? h[5] - '0' : h[5]; if (h[3] == 'l' && h[4] == 'z') a->method += 100; a->packed = le32(h + 7); a->size = le32(h + 11); a->time = le16(h + 15); a->date = le16(h + 17); u32 q, hs;
    if (lv < 2) { hs = h[0] + 2; if (*pos + hs > n) return fail("The LZH file is damaged."); nn = h[21]; memcpy(nm, h + 22, nn); a->crc = le16(h + 22 + nn); q = *pos + hs; } else { hs = le16(h); if (*pos + hs > n) return fail("The LZH file is damaged."); a->crc = le16(h + 21); q = *pos + 24; a->time = a->date = 0; }
    if (lv) { u32 x = lv == 2 ? 24 : hs - 2; for (;;) { if (*pos + x + 2 > n) return fail("The LZH file is damaged."); int l = le16(h + x); x += 2; if (!l) break; const u8 *e = h + x; if (l < 3 || *pos + x + l > n) return fail("The LZH file is damaged."); if (e[0] == 1) { nn = MIN(l - 3, 255); memcpy(nm, e + 1, nn); } if (e[0] == 2) { dn = MIN(l - 3, 158); memcpy(dirn, e + 1, dn); } x += l - 2; if (lv == 1) a->packed -= l; } q = lv == 2 ? *pos + hs : *pos + x; }
    u8 full[420]; memcpy(full, dirn, dn); if (dn) full[dn++] = '/'; memcpy(full + dn, nm, nn); path(a->name, full, dn + nn); a->dir = h[5] == 'd'; a->at = q; if (q > n || a->packed > n - q) return fail("The LZH file is cut short."); *pos = q + a->packed; return 1;
}
/* most significant bit first, for LZH */
static inline void mneed(int n) { while (bn < n) { bb |= (u32)(in < ie ? *in : 0) << (24 - bn); if (in++ > ie + 4) bad = 1; bn += 8; } } static unsigned mb(int n) { if (!n) return 0; mneed(n); unsigned v = bb >> (32 - n); bb <<= n; bn -= n; return v; }
static int hone[2];     /* a table with a single symbol has no codes at all */
static int msym(const Huff *h, int w) { if (hone[w] >= 0) return hone[w]; mneed(16); int f = h->fast[bb >> 23]; if (f) { bb <<= f & 15; bn -= f & 15; return f >> 4; } int code = 0, first = 0, ix = 0; for (int l = 1; l <= 16; l++) { code |= bb >> 31; bb <<= 1; bn--; int c = h->cnt[l]; if (code - c < first) return h->sym[ix + code - first]; ix += c; first = (first + c) << 1; code <<= 1; } bad = 1; return 0; }
static void cpw(u32 d, u32 n) { while (n-- && !bad) { u32 k = out - ob; wf(d <= k ? out[-(s32)d] : ' '); } }
static void ptlen(Huff *h, int w, int nb, int sp, int max) { int n = mb(nb); u8 l[32]; memset(l, 0, 32); hone[w] = -1; if (!n) { hone[w] = mb(nb); return; } for (int i = 0; i < n && i < max;) { int c = mb(3); if (c == 7) while (mb(1) && !bad) c++; l[i++] = c; if (i == sp) for (int k = mb(2); k--;) l[i++] = 0; } if (hmake(h, l, max, 0)) bad = 1; }
static int lh5(int np, int pb) {
    bb = bn = bad = 0; while (out < oe && !bad) { int blk = mb(16); if (!blk) blk = 65536; static u8 l[512]; ptlen(&H2, 1, 5, 3, 19); int n = mb(9), i = 0; memset(l, 0, 512); hone[0] = -1; if (!n) hone[0] = mb(9); else { while (i < n && i < 510 && !bad) { int c = msym(&H2, 1); if (c > 2) l[i++] = c - 2; else { int k = c == 0 ? 1 : c == 1 ? mb(4) + 3 : mb(9) + 20; i += k; } } if (hmake(&H1, l, 510, 0)) bad = 1; } ptlen(&H2, 1, pb, -1, np);
        while (blk-- && out < oe && !bad) { int c = msym(&H1, 0); if (c < 256) { *out++ = c; continue; } u32 p = msym(&H2, 1); if (p > 1) p = (1u << (p - 1)) + mb(p - 1); cpw(p + 1, MIN((u32)(c - 253), (u32)(oe - out))); } } return bad ? -1 : 0;
}
#define T1 627
static int lh1(void) {          /* LHarc's adaptive codes */
    static u16 fr[T1 + 1], pa[T1 + 314], so[T1]; static u8 dc[256], dl[256]; int i, j, k; { static const u8 cn[] = { 1, 3, 8, 12, 24, 16 }; int q = 0, v = 0; for (int l = 0; l < 6; l++) for (int c = 0; c < cn[l]; c++, v++) for (int z = 0; z < 32 >> l; z++) dc[q] = v, dl[q++] = l + 3; }
    for (i = 0; i < 314; i++) fr[i] = 1, so[i] = i + T1, pa[i + T1] = i; for (i = 0, j = 314; j < T1; i += 2, j++) fr[j] = fr[i] + fr[i + 1], so[j] = i, pa[i] = pa[i + 1] = j; fr[T1] = 0xFFFF; pa[T1 - 1] = 0; bb = bn = bad = 0;
    while (out < oe && !bad) { int c = so[T1 - 1]; while (c < T1 && !bad) c = so[c + mb(1)]; c -= T1;
        if (fr[T1 - 1] == 0x8000) { for (i = j = 0; i < T1; i++) if (so[i] >= T1) fr[j] = (fr[i] + 1) / 2, so[j++] = so[i]; for (i = 0, j = 314; j < T1; i += 2, j++) { int f = fr[i] + fr[i + 1]; for (k = j - 1; f < fr[k]; k--) ; k++; memmove(fr + k + 1, fr + k, (j - k) * 2); fr[k] = f; memmove(so + k + 1, so + k, (j - k) * 2); so[k] = i; } for (i = 0; i < T1; i++) { k = so[i]; pa[k] = i; if (k < T1) pa[k + 1] = i; } }
        int q = pa[c + T1]; do { int f = ++fr[q], l = q + 1; if (f > fr[l]) { while (f > fr[++l]) ; l--; fr[q] = fr[l]; fr[l] = f; i = so[q]; pa[i] = l; if (i < T1) pa[i + 1] = l; j = so[l]; so[l] = i; pa[j] = q; if (j < T1) pa[j + 1] = q; so[q] = j; q = l; } } while ((q = pa[q]));
        if (c < 256) *out++ = c; else { unsigned x = mb(8), h = dc[x] << 6; int l = dl[x] - 2; while (l--) x = x << 1 | mb(1); cpw((h | (x & 63)) + 1, MIN((u32)(c - 253), (u32)(oe - out))); } } return bad ? -1 : 0;
}
static int lz5(void) {         /* LArc: a 4K window that starts with set contents */
    static u8 w[4096]; int p = 0, i, j; bad = 0; for (i = 0; i < 256; i++) for (j = 0; j < 13; j++) w[p++] = i; for (i = 0; i < 256; i++) w[p++] = i; for (i = 255; i >= 0; i--) w[p++] = i; memset(w + p, 0, 128); p += 128; memset(w + p, ' ', 110); p += 110; memset(w + p, 0, 18);
    while (out < oe && !bad) { int fl = gb(); for (i = 0; i < 8 && out < oe && !bad; i++, fl >>= 1) if (fl & 1) { w[p] = *out++ = gb(); p = (p + 1) & 4095; } else { int a = gb(), b = gb(); a |= (b & 0xF0) << 4; for (j = (b & 15) + 3; j-- && out < oe; a = (a + 1) & 4095) { w[p] = *out++ = w[a]; p = (p + 1) & 4095; } } } return bad ? -1 : 0;
}
int arc_get(const u8 *f, const Arc *a, u8 *o) {
    int z = be32(f) == 0x504B0304, r = -1; in = f + a->at; ie = in + a->packed; ob = out = o; oe = o + a->size; if (!a->size) return 0; if (z && a->method == 99) return fail("%s is password protected.", a->name);
    if (a->method == 0 || a->method == 104) { if (a->packed < a->size) return dmg(); memcpy(o, in, a->size); r = 0; } else if (z) { if (a->method != 8) return fail("%s uses an old ZIP method (shrink, reduce or implode). Use STZip for it.", a->name); r = inflate(); }
    else if (a->method == 1) r = lh1(); else if (a->method == 105) r = lz5(); else if (a->method >= 4 && a->method <= 7) r = lh5(a->method == 6 ? 16 : a->method == 7 ? 17 : 14, a->method >= 6 ? 5 : 4); else return fail("%s uses a packing method that is not supported.", a->name);
    if (!r && (z ? crc32(o, a->size) : crc16(o, a->size)) != a->crc) r = -1; return r ? fail("%s is damaged in the archive.", a->name) : 0;
}
