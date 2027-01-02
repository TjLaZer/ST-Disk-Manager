/* Smooth letters for the boot menu: the same code as in the version for the ST itself - by TjLaZer 2026 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int32_t s32;
#include "cfg.h"
#include "sfont.h"
#include "menuprg.h"
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define m_get(n) malloc(n)
#define m_free(p) free(p)
static const MCfg *mg;
enum { F16, F32, F12, F12B }; /* the sizes; F12B has no shades */
typedef struct { u8 *p; u32 n; u8 key[100]; } Part; static Part PT, PI_, PS; static const char *snote;
static void unlz4(const u8 *s, u32 n, u8 *d) { const u8 *e = s + n; for (;;) { unsigned t = *s++, l = t >> 4, x; if (l == 15) do l += x = *s++; while (x == 255); memcpy(d, s, l); d += l; s += l; if (s >= e) return; x = s[0] | s[1] << 8; s += 2; const u8 *q = d - x; l = (t & 15) + 4; if (l == 19) do l += x = *s++; while (x == 255); while (l--) *d++ = *q++; } }
static void swap(u8 *p, u32 n) { for (u32 i = 0; i + 1 < n; i += 2) { u16 v = p[i] << 8 | p[i + 1]; memcpy(p + i, &v, 2); } }
static u8 *sfload(int f, int k) { static const struct { const u8 *p; u32 n, raw; } Q[] = {
#define Q1(x) { x##16PK, sizeof x##16PK, x##16RAW }, { x##32PK, sizeof x##32PK, x##32RAW }, { x##12PK, sizeof x##12PK, x##12RAW }, { x##12BPK, sizeof x##12BPK, x##12BRAW }
    Q1(SE), Q1(CO), Q1(RO) }; int i = (f - 2) * 4 + k; u8 *b = m_get(Q[i].raw + 16); if (b) { unlz4(Q[i].p, Q[i].n, b); swap(b, 190); swap(b + 286, Q[i].raw - 286); } return b; }
#define GW 48
#define GH(k) ((k) == F32 ? 32 : (k) == F16 ? 16 : 12)
#define GU(k) ((k) == F32 ? 2 : 1)
static const u16 *grows(const u8 *d, int ch, int *w) { *w = d[190 + ch - 32]; return (const u16 *)(d + 286 + ((const u16 *)d)[ch - 32]); }
/* one letter with its style: a byte each, 0 to 3. Returns the width */
static int sglyph(const u8 *d, int kd, int ch, int st, u8 (*g)[GW]) {
    int h = GH(kd), k = GU(kd), w; const u16 *p = grows(d, ch, &w); int nw = (w + 15) >> 4; memset(g, 0, h * GW); for (int r = 0; r < h; r++, p += nw) { u8 *o = g[r]; for (int i = 0; i < nw; i++, p++) { u16 a = p[0], b = p[nw]; if (!(a | b)) { o += 16; continue; } for (int x = 0; x < 16; x++, a <<= 1, b <<= 1) *o++ = (a >> 15) | (b >> 15) << 1; } }
    if (st == 1 || st == 3) for (int r = st == 1 ? 0 : h / 2; r < h; r++) for (int x = MIN(w + k, GW) - 1; x >= k; x--) if (g[r][x - k] > g[r][x]) g[r][x] = g[r][x - k]; if (st == 1) w += k; else if (st == 2) { for (int r = 0; r < h; r++) { int q = (h - 1 - r) * (k == 2 ? 6 : 3) / h; if (q) { memmove(g[r] + q, g[r], GW - q); memset(g[r], 0, q); } } w += k; }
    else if (st == 4) { static u8 o[32][GW]; memcpy(o, g, h * GW); int e = MIN(w, GW - k); for (int r = k; r < h - k; r++) for (int x = k; x < e; x++) if (o[r][x] == 3 && o[r - k][x] == 3 && o[r + k][x] == 3 && o[r][x - k] == 3 && o[r][x + k] == 3) g[r][x] = 0; } else if (st == 5) for (int r = 0; r < h; r++) if (r / k & 1) memset(g[r], 0, GW); return MIN(w, GW); }
static void half(u8 *a, int w, int n) { for (int r = 0; r < 16; r++) { u8 *o = a + r * n, *p = o + r * n, *q = p + n; for (int x = w; x; x--) *o++ = (*p++ + *q++ + 1) >> 1; } }
static void toplanes(const u8 *a, int w, u16 *o, int nw) { for (int i = 0; i < nw; i++, w -= 16) { unsigned x = 0, y = 0; int n = MIN(w, 16); for (int k = 0; k < 16; k++) { x <<= 1; y <<= 1; if (k < n) { int v = *a++; x |= v & 1; y |= v >> 1; } } o[i] = x; o[nw + i] = y; } }
static int swd(const u8 *d, int kd, const char *s, int n, int st) { int w = 0, k = GU(kd); for (int i = 0; i < n; i++) if (s[i] > 31 && s[i] < 127) w += MIN(d[190 + s[i] - 32] + (st == 1 || st == 2 ? k : 0), GW); return w - k; }
typedef struct { u16 lines, th, tw[2]; } THead;
static void mktitle(void) { /* THead and the rows */
    int z = mg->tsize, sm = mg->tsmooth && !mg->pic, k = z == 3 ? sm ? F12 : F12B : z ? F32 : F16, cut[3] = { 0, strlen(mg->title), 0 }, n = 1, st = mg->tstyle; const char *s = mg->title; u8 *d = sfload(mg->tfont, k), *l = 0; static u8 g[32][GW];
    if (d && k == F32 && swd(d, k, s, cut[1], st) > 316) { int e = cut[1], m = -1; for (int i = 1; i < e - 1; i++) if (s[i] == ' ' && (m < 0 || ABS(i - e / 2) < ABS(m - e / 2))) m = i; if (m > 0 && swd(d, k, s, m, st) <= 316 && swd(d, k, s + m + 1, e - m - 1, st) <= 316) n = 2, cut[1] = m, cut[2] = e; else { m_free(d); d = sfload(mg->tfont, k = F16); } }
    if (!d) { snote = "There is not enough memory for the letters of the title."; return; } if (swd(d, k, s, cut[1], st) > 318) { m_free(d); snote = "The title is too wide for these letters. Make it shorter, or choose a smaller size."; PT.p = m_get(4); return; }
    int h = GH(k), th = k == F32 && z != 2 ? 16 : h, fast = !st && th == h; u32 sz = sizeof(THead) + n * th * 80; THead *t = m_get(sz); if (t && !fast) l = m_get(32 * 384); if (!t || (!fast && !l)) { m_free(t); m_free(d); snote = "There is not enough memory for the letters of the title."; return; } memset(t, 0, sz); t->lines = n; t->th = th; u16 *o = (u16 *)(t + 1);
    for (int i = 0; i < n; i++, o += th * 40) { int x = 0; if (!fast) memset(l, 0, 32 * 384); for (int q = i ? cut[1] + 1 : 0; q < cut[i + 1]; q++) { if (s[q] < 32 || s[q] > 126) continue; int w; if (fast) { const u16 *p = grows(d, s[q], &w); int nw = (w + 15) >> 4, sh = x & 15; u16 *e = o + (x >> 4); for (int r = 0; r < h; r++, e += 40) for (int c = 0; c < 2; c++, p += nw) { u16 *v = e + c * 20; for (int j = 0; j < nw; j++) { u32 a = (u32)p[j] << 16 >> sh; v[j] |= a >> 16; if ((u16)a) v[j + 1] |= a; } } } else { w = sglyph(d, k, s[q], st, g); int m = MIN(MIN(w + 6, GW), 384 - x); for (int r = 0; r < h; r++) { u8 *v = l + r * 384 + x, *e = g[r]; for (int y = m; y > 0; y--, v++, e++) if (*e > *v) *v = *e; } } x += w; }
        t->tw[i] = MIN(x - GU(k), 320); if (!fast) { if (th != h) half(l, 320, 384); for (int r = 0; r < th; r++) toplanes(l + r * 384, 320, o + r * 40, 20); } } m_free(l); m_free(d); PT.p = (u8 *)t; PT.n = sz; }
/* a font with only the letters that are used: u16 rows first, then the table */
static void mkfont(Part *P, int f, int k, int st, int th, const u8 *use) {
    static u8 g[32][GW]; u8 *d = sfload(f, k); int h = GH(k), fast = !st && th == h; u32 mx = 286; if (d) for (int i = 1; i < 95; i++) if (use[i]) mx += th * ((MIN(d[190 + i] + 2, GW) + 15) >> 4) * 4; u8 *e = d ? m_get(mx) : 0; if (!e) { m_free(d); snote = "There is not enough memory for these letters."; return; }
    u16 *o = (u16 *)e; u8 *wd = e + 190, *v = e + 286, *v0 = v; wd[95] = 0; for (int i = 0; i < 95; i++) { o[i] = 0xFFFF; if (!use[i]) { wd[i] = 5; continue; } int w; if (!i) { wd[0] = d[190] >> (th != h && 0); continue; } if (fast) { const u16 *p = grows(d, i + 32, &w); int nb = h * ((w + 15) >> 4) * 4; wd[i] = w; o[i] = v - v0; memcpy(v, p, nb); v += nb; continue; } w = sglyph(d, k, i + 32, st, g); if (th != h) half(g[0], GW, GW); wd[i] = w; int nw = (w + 15) >> 4; o[i] = v - v0; for (int r = 0; r < th; r++, v += nw * 4) toplanes(g[r], MIN(nw * 16, GW), (u16 *)v, nw); } m_free(d); P->p = e; P->n = v - e; }
static int part(Part *P, const u8 *key, int on) { if (!on) { m_free(P->p); P->p = 0; P->n = 0; return 0; } if (P->p && !memcmp(P->key, key, sizeof P->key)) return 0; m_free(P->p); P->p = 0; P->n = 0; memcpy(P->key, key, sizeof P->key); return 1; }
static void usedin(u8 *use, const char *s) { for (; *s; s++) if (*s > 31 && *s < 127) use[*s - 32] = 1; }
static u32 parts(void) { /* makes what is missing; the size of all */
    u8 k[100]; int pic = mg->pic != 0; snote = 0; memset(k, 0, sizeof k); strcpy((char *)k, mg->title); k[90] = mg->tfont; k[91] = mg->tstyle; k[92] = mg->tsize; k[93] = mg->tsmooth && !pic; if (part(&PT, k, mg->tfont > 1 && mg->title[0] && (k[93] || mg->tsize == 3))) mktitle();
    memset(k, 0, sizeof k); k[0] = 1; for (int i = 0; i < 26; i++) k[i + 33] = 1; for (int i = 0; i < 10; i++) k[i + 16] = 1; if (mg->all) memset(k, 1, 64); for (int i = 0; i < mg->n; i++) usedin(k, mg->it[i].label); k[95] = mg->ifont; k[96] = mg->istyle; k[97] = mg->isize; k[98] = mg->ismooth && !pic; if (part(&PI_, k, mg->ifont > 1 && (k[98] || mg->isize == 3))) { int z = mg->isize; mkfont(&PI_, mg->ifont, z == 3 ? k[98] ? F12 : F12B : z ? F32 : F16, mg->istyle, z == 3 ? 12 : z == 2 ? 32 : 16, k); }
    memset(k, 0, sizeof k); k['?' - 32] = 1; usedin(k, mg->text); k[0] = 1; k[95] = mg->scr; if (part(&PS, k, mg->text[0] && (mg->scr & 15) == 1 && mg->scr > 15)) { mkfont(&PS, (mg->scr >> 4) + 1, F12B, 0, 12, k); } 
    u32 n = (PT.n > 4 ? PT.n - sizeof(THead) : 0) + PI_.n + PS.n; return n ? (sizeof(Blob) + n + 3) & ~3 : 0; }
static void blobput(u8 *out) { Blob *q = (Blob *)out; u8 *e = out + sizeof *q; memset(q, 0, sizeof *q); q->id = 0x5346; if (PT.n > 4) { THead *t = (THead *)PT.p; q->lines = t->lines; q->th = t->th; q->tw[0] = t->tw[0]; q->tw[1] = t->tw[1]; memcpy(e, t + 1, PT.n - sizeof *t); e += PT.n - sizeof *t; } if (PI_.n) { q->fh = mg->isize == 3 ? 12 : mg->isize == 2 ? 32 : 16; q->foff = e - out; memcpy(e, PI_.p, PI_.n); e += PI_.n; } if (PS.n) { q->sh = 12; q->soff = e - out; memcpy(e, PS.p, PS.n); } }
/* what goes behind the program, in this computer's byte order; free() it. 0: nothing is needed */
u8 *stmake_blob(const MCfg *c, u32 *size, const char **note) { mg = c; u32 n = parts(); *size = n; *note = snote; if (!n) return 0; u8 *o = calloc(1, n + 16); if (o) blobput(o); return o; }
/* and in the ST's */
void stmake_swap(u8 *b, u32 n) { const Blob q = *(const Blob *)b; u32 a = q.foff ? q.foff : q.soff ? q.soff : n, e = q.soff ? q.soff : n; swap(b, a); if (q.foff) swap(b + q.foff, 190), swap(b + q.foff + 286, e - q.foff - 286); if (q.soff) swap(b + q.soff, 190), swap(b + q.soff + 286, n - q.soff - 286); }
const u8 *stmake_menu(u32 *size, u32 *at) { static u8 *b; if (!b && (b = malloc(MENURAW + 16))) unlz4(MENUPK, sizeof MENUPK, b); *size = MENURAW; *at = MENUCFG; return b; }
