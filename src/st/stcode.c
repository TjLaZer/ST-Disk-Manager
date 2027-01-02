/* Parts of the version for the ST itself, used here unchanged: packing data as Pack-Ice, unpacking UPX programs and the virus check - by TjLaZer 2026 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "stcode.h"
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int32_t s32; typedef int16_t s16;
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define be16(p) ((unsigned)((p)[0] << 8 | (p)[1]))
static inline u32 be32(const u8 *p) { return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static inline void wbe32(u8 *p, u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
#define sf sprintf
static char errmsg[200]; static int (*const progress)(const char *, u32, u32) = 0;
static int fail(const char *s) { strcpy(errmsg, s); return -1; }
const char *st_error(void) { return errmsg; }
#define m_get(n) malloc(n)
#define m_free(p) free(p)
static int mem(void) { return fail("There is not enough memory."); }
/* ------------------------------------------------ Pack-Ice 2.4: read from the end backwards, so pack the file reversed */
static u8 *R, *O; static u32 on, om, oat; static int ol;
static void ib(unsigned v, int n) { while (n--) { if (!ol) { oat = on; if (on < om) O[on] = 0; on++; ol = 8; } ol--; if (v >> n & 1 && oat < om) O[oat] |= 1 << ol; } }
static void ic(u8 c) { if (on < om) O[on] = c; on++; }
static void irun(u32 k) { k--; if (k < 1) ib(0, 1); else if (k < 4) ib(1, 1), ib(k - 1, 2); else if (k < 7) ib(7, 3), ib(k - 4, 2); else if (k < 14) ib(31, 5), ib(k - 7, 3); else if (k < 269) ib(255, 8), ib(k - 14, 8); else ib(0xFFFF, 16), ib(k - 269, 15); }
static int ilen(u32 l) { return l == 2 ? 1 : l == 3 ? 2 : l < 6 ? 4 : l < 10 ? 6 : 14; }
static int icost(u32 l, u32 d) { if (l == 2) return 1 + 1 + (d <= 64 ? 7 : 10); u32 q = d == 1 ? 0 : d - l + 1; return 1 + ilen(l) + (q < 32 ? 7 : q < 288 ? 9 : 14); }
static void imatch(u32 l, u32 d) {
    if (l == 2) ib(0, 1); else if (l == 3) ib(2, 2); else if (l < 6) ib(6, 3), ib(l - 4, 1); else if (l < 10) ib(14, 4), ib(l - 6, 2); else ib(15, 4), ib(l - 10, 10);
    if (l == 2) { d--; if (d < 64) ib(0, 1), ib(d, 6); else ib(1, 1), ib(d - 64, 9); return; } u32 q = d == 1 ? 0 : d - l + 1; if (q < 32) ib(2, 2), ib(q, 5); else if (q < 288) ib(0, 1), ib(q - 32, 8); else ib(3, 2), ib(q - 288, 12);
}
#define IW 8192
static u32 *ih; static u16 *ip; static u32 rn;
#define IH(p) (((p)[0] << 4 ^ (p)[1]) & 4095)
static void iins(u32 i) { if (i + 1 < rn) { int h = IH(R + i); u32 d = ih[h] ? i + 1 - ih[h] : 0; ip[i & (IW - 1)] = d < IW ? d : 0; ih[h] = i + 1; } }
static int ibest(u32 i, u32 *bl, u32 *bd) {
    int bs = 0, tr = 48; if (i + 1 >= rn) return 0; u32 c = ih[IH(R + i)], m = MIN(rn - i, 1033u); if (!c) return 0; c--; const u8 *b = R + i; u32 top = 1;
    while (tr-- && i - c < 5416) { u32 d = i - c; const u8 *a = R + c; if (a[0] == b[0] && a[1] == b[1] && (top < 2 || a[top] == b[top] || d == 1)) { u32 l = 2; while (l < m && a[l] == b[l]) l++; if (d > 1 && l > d) l = d; if (l > 2 && d != 1 && d - l + 1 > 4383) l = 0; if (l == 2 && d > 576) l = 0; if (l >= 2) { int s = (int)l * 8 - icost(l, d); if (s > bs) bs = s, *bl = l, *bd = d; if (l > top && l < m) top = l; if (l >= 300) break; } } u32 k = ip[c & (IW - 1)]; if (!k || k > c) break; c -= k; } return bs;
}
u8 *ice_pack(const u8 *f, u32 n, u32 *size) {
    if (n < 64) { fail("This file is too small to pack."); return 0; } R = m_get(n + 2); ih = m_get(4096 * 4); ip = m_get(IW * 2); O = m_get(n + 16); int r = 0; if (!R || !ih || !ip || !O) { mem(); r = -1; goto out; } rn = n; for (u32 i = 0; i < n; i++) R[i] = f[n - 1 - i]; memset(ih, 0, 4096 * 4); on = ol = 0; om = n; ic(0x80); u32 i = 1, ls = 0; iins(0);
#define LIT() do { u32 k_ = i - ls; if (k_) { if (k_ > 33000) { r = fail("This file does not get any smaller."); goto out; } ib(1, 1); irun(k_); while (ls < i) ic(R[ls++]); } else ib(0, 1); } while (0)
    while (i < n) { if (progress && !(i & 255) && progress("Packing", i, n)) { r = fail("Stopped."); goto out; } if (on >= om) break; u32 l = 0, d = 0, l2, d2; int s = ibest(i, &l, &d); if (s > 0 && i - ls == 0) s += 0; if (s < (i == ls ? 1 : 2)) { iins(i); i++; continue; } iins(i); if (i + 1 < n && s < 200 && ibest(i + 1, &l2, &d2) > s + 1) { i++; continue; } LIT(); imatch(l, d); i++; l--; while (l--) iins(i++); ls = i; }
    LIT(); ib(0, 1); if (on + 12 >= n) { r = fail("This file does not get any smaller."); goto out; } wbe32(R, 0x49434521); wbe32(R + 4, on + 12); wbe32(R + 8, n); for (u32 k = 0; k < on; k++) R[12 + k] = O[on - 1 - k]; *size = on + 12;
out: m_free(ip); m_free(ih); m_free(O); if (r) { m_free(R); return 0; } return R;
}
static const u8 *in, *ie; static u8 *ob, *oe; static int bad;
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
int st_upxfind(const u8 *f, u32 n, u32 *raw) { if (n < 64 || be16(f) != 0x601A || 28ull + be32(f + 2) + be32(f + 6) > n) return 0; for (u32 o = 28; o + 32 < n && o < 1000; o += 2) if (f[o] == 'U' && be32(f + o) == 0x55505821 && f[o + 4] >= 10 && f[o + 5] == 129 && upsum(f + o)) { int m = f[o + 6]; if ((m != 3 && m != 6 && m != 9 && m != 14) || f[o + 28]) return 0; *raw = be32(f + o + 8) + uplay(f, n); return *raw < 8000000 ? (int)o : 0; } return 0; }
int st_upx(const u8 *f, u32 n, int at, u8 *out, u32 raw) { return upx(f, f + at, n, out, raw); }
/* ------------------------------------------------ boot sector viruses, by what they say and what they do. Names and texts are from the virus list in the Ultimate Virus Killer book by Richard Karsmakers */
static const struct { const char *t, *n; } KN[] = { { "VIRUS HAT WIEDER ZUGESCHLAGEN", "C'T Virus" }, { "MAULWURF", "Maulwurf Virus" }, { "OLI-VIRUS", "OLI Virus" }, { "KOBOLD#2", "Kobold #2 Virus" }, { "I LOVE JADRANKA", "Kobold #2 Virus B" }, { "GREEN GOBLINS STRIKE", "Goblin Virus" }, { "AIDS?", "Gauweiler Virus" }, { "GIFT FROM OLD NICK", "Evil Virus" }, { "THE PIRATE TRAP", "P.M.S. Virus" }, { "GREETINGS TO ACA", "Anti-ACA Virus" }, { "YOU'VE GOT A VIRUS", "Chopin Virus" }, { "I WANT A COOKIE", "Cookie Monster Virus" }, { "JUMPER STRIKES AGAIN", "Grim Reaper Virus" }, { "DJA VIRUSET", "DJA Virus" }, { "FLYING CHIMP", "Flying Chimp Virus" }, { "RECHNER HAT AIDS", "Reset Virus" }, { "MEGAGURU", "Megaguru Virus" }, { "VIRUS BREAKER BY ZOCH", "Zoch Virus" }, { "APOKALYPSE", "Beilstein Virus" }, { "NIGHTMARE OF BROOKLYN", "Darkness Virus" }, { "LUCKY LADY", "Lucky Lady Virus" }, { "VIENS DE VOUS NIQUER", "Anaconda Virus" }, { "AKO-PADS", "Anaconda Virus B" }, { "KILLED BY S.C.PASHLEY", "Pashley Virus" }, { "VACCIN-GILLUS", "Vaccin-Gillus Virus" }, { "KEIN VIRUS IM BOOTSECTOR", "G-DATA or Wolf anti-virus, which copies itself" } };
static int find(const u8 *b, const char *t) { int n = strlen(t); for (int i = 0; i + n <= 512; i++) { int k = 0; while (k < n) { int c = b[i + k]; if (c >= 'a' && c <= 'z') c -= 32; if (c != t[k]) break; k++; } if (k == n) return 1; } return 0; }
static int longat(const u8 *b, u32 v) { for (int i = 0; i < 510; i += 2) if (be32(b + i) == v) return 1; return 0; }
/* does the code store something at a low system address? Looks for MOVE to an absolute address, and LEA followed by a store */
static int stores(const u8 *b, u32 a) {
    for (int i = 0; i < 508; i += 2) { unsigned op = be16(b + i), m = op >> 3 & 7, r = op & 7; int sz = op >> 12, x;
        if (sz == 1 || sz == 2 || sz == 3) { int d = op >> 6 & 0x3F; if (d != 7 && d != 15) continue; x = m < 5 ? 0 : m == 5 || m == 6 ? 2 : r == 0 || r == 2 || r == 3 ? 2 : r == 1 ? 4 : r == 4 ? sz == 2 ? 4 : 2 : -1; if (x < 0 || i + 2 + x + 4 > 512) continue; const u8 *q = b + i + 2 + x; if (d == 7 ? be16(q) == a : be32(q) == a) return 1; }
        else if ((op & 0xF1FF) == 0x41F8 || (op & 0xF1FF) == 0x41F9) { if ((op & 1 ? be32(b + i + 2) : be16(b + i + 2)) != a) continue; int an = op >> 9 & 7; for (int k = i + 4; k < i + 44 && k < 510; k += 2) { unsigned o = be16(b + k); if (o >> 12 == 2 && (o >> 9 & 7) == (unsigned)an && ((o >> 6 & 7) == 2 || (o >> 6 & 7) == 3)) return 1; } } } return 0;
}
static int trapw(const u8 *b, int fn, int trap) { /* move.w #fn,-(sp) with the trap soon after */ for (int i = 0; i < 508; i += 2) if (be16(b + i) == 0x3F3C && be16(b + i + 2) == (unsigned)fn) for (int k = i + 4; k < i + 14 && k < 512; k += 2) if (be16(b + k) == (unsigned)(0x4E40 | trap)) return 1; return 0; }
int vir_scan(const u8 *b, const char **name, char *why) {
    unsigned s = 0; for (int i = 0; i < 512; i += 2) s += be16(b + i); int ex = (s & 0xFFFF) == 0x1234, pts = 0, n = 0; *name = 0; why[0] = 0;
#define HIT(p, t) do { pts += p; n += sf(why + n, "- %s\n", t); } while (0)
    for (unsigned i = 0; i < sizeof KN / sizeof *KN; i++) if (find(b, KN[i].t)) { *name = KN[i].n; break; }
    int pi = longat(b, 0x31415926), rv = stores(b, 0x426) || stores(b, 0x42A), ur = longat(b, 0x12123456), bp = stores(b, 0x472), rw = stores(b, 0x476), mc = stores(b, 0x47E), wr = trapw(b, 9, 14), rb = 0, tr = stores(b, 0x84) || stores(b, 0xB4) || stores(b, 0xB8), ck = 0;
    for (int i = 0; i < 510; i += 2) { if (be16(b + i) == 0x1234 && i > 2) ck = 1; if (i < 500 && be16(b + i) == 0x3F3C && (be16(b + i + 2) == 1 || be16(b + i + 2) == 3) && trapw(b, 4, 13)) rb = 1; }
    if (bp || rw || mc) HIT(3, "It hooks into disk access."); if (wr || rb) HIT(4, "It can write to disks."); if (pi || rv) HIT(3, "It survives a reset."); if (ur) HIT(3, "It hides from a reset in memory."); if (tr) HIT(2, "It hooks into the system calls."); if (ck) HIT(2, "It can make boot sectors start.");
    if (*name) return VR_KNOWN; if (pts >= 7) { if (pi && bp) *name = "Ghost Virus, or one made from it"; else if (ur && !pi) *name = 0; return VR_LIKE; } if (pts >= 4) return VR_ODD; return ex ? VR_BOOT : VR_NONE;
}

