/* The preview pane: text, hex, 68000 code, pictures and sounds - by TjLaZer 2026 */
#include "gem.h"
#include "view.h"
#include "pk.h"
#include "dis.h"
#include "icons.h"
#include "psg.h"
#include "near.h"
View V; static char *info; static int infon, infomax; static u32 scn = ~0u; static u8 sc[512]; static int scd; static int vx, vy, vw, vh;
static u8 *pm; static int pmw, pmh, pmb, pmp; /* the picture, scaled and dithered, as pen numbers in bit planes */
static void freepm(void) { m_free(pm); pm = 0; }
void v_clear(void) { v_flush(); freepm(); if (V.kind == V_PIC) m_free(V.pic.d); m_free(V.buf); int t = V.tab, a = V.rows, b = V.cols, c = V.per; memset(&V, 0, sizeof V); V.tab = t; V.rows = a; V.cols = b; V.per = c; scn = ~0u; infon = 0; if (info) info[0] = 0; }
void v_add(const char *f, ...) { char b[200]; va_list a; if (!info) { info = m_get(infomax = 12000); if (!info) return; infon = 0; } va_start(a, f); int n = vsf(b, f, a); va_end(a); if (infon + n + 3 > infomax) return; memcpy(info + infon, b, n); infon += n; info[infon++] = 13; info[infon++] = 10; info[infon] = 0; }
int filetype(const char *nm, const u8 *f, u32 n) {
    const char *x = extof(nm); static const struct { char x[4]; u8 t; } E[] = { {"PRG",1},{"TOS",1},{"TTP",1},{"APP",1},{"ACC",1},{"GTP",1},{"PRX",1},{"ACX",1},{"PI1",2},{"PI2",2},{"PI3",2},{"PC1",2},{"PC2",2},{"PC3",2},{"NEO",2},{"SPU",2},{"SPC",2},{"IMG",2},{"IFF",2},{"LBM",2},{"TNY",2},{"TN1",2},{"TN2",2},{"TN3",2},{"CA1",2},{"CA2",2},{"CA3",2},{"DOO",2},{"ART",2},{"PIC",2},{"SCR",2},{"SPL",3},{"SAM",3},{"AVR",3},{"WAV",3},{"SND",3},{"SMP",3},{"TXT",4},{"DOC",4},{"ASC",4},{"ME",4},{"INF",4},{"C",4},{"H",4},{"S",4},{"BAS",4},{"LST",4},{"ZIP",5},{"LZH",5},{"LHA",5},{"ARC",5},{"ST",7},{"MSA",7},{"DIM",7},{"STX",7} };
    if (f && n > 28 && be16(f) == 0x601A) return S_PRG; for (unsigned i = 0; i < sizeof E / sizeof *E; i++) if (!strcmp(x, E[i].x)) return E[i].t; if (f) { if (arc_is(f, n)) return S_ARC; u32 k = MIN(n, 600u), g = 0; for (u32 i = 0; i < k; i++) { if (!f[i]) return S_BIN; if (f[i] >= 32 || f[i] == 13 || f[i] == 10 || f[i] == 9) g++; } if (k && g * 20 >= k * 19) return S_TXT; } return S_BIN;
}
static void setup(void) {
    const u8 *f = V.buf; u32 n = V.n, at, raw; V.type = filetype(V.name, f, n); const char *x = extof(V.name), *pk = pk_find(f, n, &at, &raw); V.code = 0; if (V.type == S_PRG && n > 28 && be16(f) == 0x601A) V.code = 28; u32 sz; int mine = pk_mine(f, n, &sz); errmsg[0] = 0;
    if (!pk && V.type != S_PRG) { int r = pic_load(f, n, x, &V.pic); if (r > 0) { V.kind = V_PIC; strcpy(V.head, V.pic.info); return; } if (snd_load(f, n, x, &V.snd)) { V.kind = V_SND; strcpy(V.head, V.snd.info); return; } if (r < 0) { V.kind = V_INFO; v_add("%s", errmsg); return; } }
    if (V.type == S_TXT && !pk) { V.kind = V_TEXT; sf(V.head, "Text, %u bytes", n); return; }
    V.kind = V_INFO; v_add("%s, %u bytes", V.name, n); v_add(""); if (!n) { v_add("This file is empty."); return; }
    if (V.code) { v_add("Atari program"); v_add("  code    %8u", be32(f + 2)); v_add("  data    %8u", be32(f + 6)); v_add("  bss     %8u", be32(f + 10)); v_add("  symbols %8u", be32(f + 14)); u32 fl = be32(f + 18); if (fl & 7) v_add("  flags: %s%s%s", fl & 1 ? "fastload " : "", fl & 2 ? "TT-RAM load " : "", fl & 4 ? "TT-RAM malloc" : ""); v_add(""); }
    if (mine) v_add("Crunched by ST Disk Manager, %u bytes before. Unpack makes it normal again.", sz); else if (pk) v_add("Packed with %s, %u bytes before. Use Unpack.", pk, raw); else { const char *h = pk_hint(f, n); if (h) v_add("Packed with %s. This one can not be unpacked here.", h); }
    if (arc_is(f, n)) { Arc a; u32 p = 0, k = 0, t = 0; int r; v_add("Archive:"); while ((r = arc_next(f, n, &p, &a)) > 0 && k < 200) { if (!a.dir) v_add("%8u  %s", a.size, a.name), k++, t += a.size; } v_add(""); v_add("%u files, %u bytes. Use Unpack.%s", k, t, r < 0 ? " The archive is damaged." : ""); }
    if (V.type == S_DSK) v_add("A disk image. Extract it to open it.");
}
int v_load(const Ent *e) {
    v_clear(); V.e = *e; V.has = 1; strcpy(V.name, e->name); V.kind = V_INFO; if (!e->size) { v_add("This file is empty."); return 0; } u32 a = m_avail(); if (e->size + 20000 > a || !(V.buf = m_get(e->size))) { v_add("There is not enough memory to show this file (%u KB needed, %u KB free).", e->size / 1024, a / 1024); return -1; }
    s32 r = d_read(e, 0, V.buf, e->size); if (r < 0) { m_free(V.buf); V.buf = 0; v_add("This file can not be read. Run Check on this disk."); return -1; } V.n = r; setup(); return 0;
}
int v_mem(u8 *b, u32 n, const char *nm) { v_clear(); V.buf = b; V.n = n; strcpy(V.name, nm); setup(); return 0; } void v_info(const char *nm) { v_clear(); V.kind = V_INFO; strcpy(V.name, nm); V.tab = 0; }
void v_disk(void) { v_clear(); V.disk = 1; V.kind = V_BIN; V.n = D.nsec * 512; strcpy(V.name, "Sectors"); V.tab = 1; }
int v_ok(int t) { return t == 0 ? V.kind != V_NONE && V.kind != V_BIN : t == 1 ? V.disk || V.buf != 0 : V.buf != 0 && !V.edit; }
static int tab(void) { return v_ok(V.tab) ? V.tab : V.disk ? 1 : 0; }
int v_flush(void) { int r = 0; if (V.disk && scd && scn != ~0u) { r = d_swrite(scn, 1, sc); D.dirty = 1; } scd = 0; return r; }
static int gb(u32 o) { if (!V.disk) return V.buf[o]; if (o >> 9 != scn) { v_flush(); scn = o >> 9; if (d_sread(scn, 1, sc)) memset(sc, 0, 512); } return sc[o & 511]; }
static void pb(u32 o, int v) { gb(o); if (V.disk) sc[o & 511] = v, scd = 1; else V.buf[o] = v; V.changed = 1; }
/* lines: each starts at an offset */
static const u8 *tbuf(u32 *n) { if (V.kind == V_TEXT) { *n = V.n; return V.buf; } *n = infon; return (u8 *)info; }
static const u8 *cbuf(u32 *n) { u32 l = V.n - V.code; if (V.code) { u32 t = be32(V.buf + 2) + be32(V.buf + 6); if (t && t < l) l = t; } *n = l; return V.buf + V.code; }
u32 v_len(void) { u32 n; switch (tab()) { case 0: if (V.kind != V_TEXT && V.kind != V_INFO) return 0; tbuf(&n); return n; case 1: return V.n; default: cbuf(&n); return n; } }
static u32 next(u32 o, char *b) {
    u32 n; int c = V.cols; if (tab() == 2) { const u8 *p = cbuf(&n); DisState s = { -1, 1 }; if (o >= 4 && be16(p + o - 4) == 0x3F3C) s.pushed = be16(p + o - 2); static char l[260]; u32 r = dis_line(p, n, o, l, &s, c >= 74); l[MIN(c, 130)] = 0; if (b) strcpy(b, l); return r; }
    if (tab() == 1) { n = V.n; if (b) { int k = sf(b, "%05x ", o); for (int i = 0; i < V.per; i++) k += o + i < n ? sf(b + k, "%02x ", gb(o + i)) : sf(b + k, "   "); for (int i = 0; i < V.per && o + i < n; i++) { int q = gb(o + i); b[k++] = q < 32 || q == 127 ? '.' : q; } b[k] = 0; } return o + V.per; }
    const u8 *p = tbuf(&n); int k = 0; u32 sp = 0; int sk = 0; while (o < n) { int q = p[o]; if (q == 10) { o++; break; } if (q == 13) { o++; if (o < n && p[o] == 10) o++; break; } if (k >= c) { if (p[o] == ' ') { o++; if (o < n && p[o] == 13) o++; if (o < n && p[o] == 10) o++; } else if (sp) o = sp, k = sk; break; } if (q == 9) { int t = MIN((k | 7) + 1, c); while (k < t) { if (b) b[k] = ' '; k++; } o++; continue; } if (b) b[k] = q < 32 ? '.' : q; k++; o++; if (q == ' ') sp = o, sk = k; } if (b) b[k] = 0; return o;
}
static u32 prev(u32 o) { if (!o) return 0; if (tab() == 1) return o > (u32)V.per ? o - V.per : 0; u32 n, s; if (tab() == 2) { s = o > 40 ? (o - 40) & ~1u : 0; } else { const u8 *p = tbuf(&n); s = o - 1; if (p[s] == 10 && s && p[s - 1] == 13) s--; u32 lim = o > 1500 ? o - 1500 : 0; while (s > lim && p[s - 1] != 10 && p[s - 1] != 13) s--; } for (;;) { u32 q = next(s, 0); if (q >= o || q <= s) return s; s = q; } }
u32 v_page(void) { if (tab() == 1) return V.rows * V.per; u32 a = V.top[tab()], o = a, n = v_len(); for (int i = 0; i < V.rows && o < n; i++) o = next(o, 0); return MAX(o - a, 1u); }
int v_scroll(int l) { u32 *t = &V.top[tab()], o = *t, n = v_len(); if (!n) return 0; if (l > 0) { u32 pg = v_page(); while (l-- && *t + pg < n) { u32 q = next(*t, 0); if (q >= n) break; *t = q; if (tab()) continue; pg = v_page(); } } else while (l++ && *t) *t = prev(*t); return o != *t; }
int v_to(u32 o) { u32 *t = &V.top[tab()], a = *t, n = v_len(); if (!n) return 0; if (o >= n) o = n - 1; if (tab() == 1) o -= o % V.per; else if (o) { if (tab() == 2) o &= ~1u; else { u32 q = prev(o), r = next(q, 0); o = r <= o ? r : q; } } *t = o; return a != o; }
static void dims(int w, int h) { V.cols = MIN((w - 4) / fw, 130); V.rows = MAX((h - 2) / (fh + 1), 1); V.per = V.cols >= 72 ? 16 : V.cols >= 38 ? 8 : 4; }
/* pictures */
static int cn, amp, exact; static const u32 SP[16] = { 0, 1, 0x100, 0x101, 0x10000, 0x10001, 0x10100, 0x10101, 0x1000000, 0x1000001, 0x1000100, 0x1000101, 0x1010000, 0x1010001, 0x1010100, 0x1010101 };
static void pens_(const Pic *p, int ex) { exact = ex; cn = mono ? 2 : pens < 16 ? 4 : 16; amp = mono ? 120 : cn == 4 ? 64 : 26; if (ex) cn = 1 << p->planes, amp = 0; pmp = cn == 2 ? 1 : cn == 4 ? 2 : 4; }
static inline int nearest(unsigned q) { if (cn == 16) { int v = NEAR16[q >> 1]; return q & 1 ? v & 15 : v >> 4; } if (cn == 4) return NEAR4[q >> 2] >> (6 - (q & 3) * 2) & 3; return (q >> 8) * 3 + (q >> 4 & 15) * 6 + (q & 15) < 75; }
static const u8 BY[4][4] = { {0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5} }; static u32 (*lut)[256], *nt; static u8 (*cgb)[256]; static u16 (*chi)[16]; static int dev; static const u8 HW16[16] = { 0, 15, 1, 2, 4, 6, 3, 5, 7, 8, 9, 10, 12, 14, 11, 13 }, HW4[4] = { 0, 3, 1, 2 };
static int cla(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static u32 pv(int pen_) { return SP[!dev ? pen_ : pmp == 4 ? HW16[pen_] : pmp == 2 ? HW4[pen_] : pen_]; }
static void tables(const Pic *p) {
    u32 q_[16]; for (int i = 0; i < 1 << pmp; i++) q_[i] = pv(i);
    if (p->kind) { for (int q = 0; q < 4096; q++) nt[q] = q_[nearest(q)]; for (int d = 0; d < 16; d++) { int a = (d * 2 - 15) * amp / 16; u8 c[16]; for (int i = 0; i < 16; i++) c[i] = cla(i * 17 + a) >> 4, chi[d][i] = c[i] << 8; for (int i = 0; i < 256; i++) cgb[d][i] = c[i >> 4] << 4 | c[i & 15]; } return; }
    for (int d = 0; d < 16; d++) { int a = (d * 2 - 15) * amp / 16; for (int i = 0; i < 1 << p->planes; i++) { const u8 *c = p->pal[i]; lut[d][i] = q_[exact ? i : nearest((cla(c[0] + a) & 0xF0) << 4 | (cla(c[1] + a) & 0xF0) | cla(c[2] + a) >> 4)]; } } }
void px0(const u8 *, const u32 **, u32, u32, int, u32 *), px1(const u16 *, const u8 **, const u16 **, const u32 *, u32, u32, int, u32 *);
static int ly; static void row(const Pic *p, int y, u32 x, int step, int w, int dy, u8 *o, int wb) {
    static u8 l[2064]; static u16 c[2064]; const u8 *D_ = BY[dy & 3]; int sk = dev ? 2 : wb, np = pmp; const u32 *t[4]; const u8 *g[4]; const u16 *h[4]; for (int i = 0; i < 4; i++) t[i] = lut[D_[i]], g[i] = cgb[D_[i]], h[i] = chi[D_[i]]; if (y != ly) { if (p->kind) pic_444(p, y, c); else pic_idx(p, y, l); ly = y; }
    static u32 out[260]; int n = (w + 7) >> 3; u32 stp = (u32)step << 8; x <<= 8; if (p->kind) px1(c, g, h, nt, x, stp, n, out); else px0(l, t, x, stp, n, out); out[n] = 0; if (w & 7) out[n - 1] &= SP[15] * (0xFF & ~(0xFF >> (w & 7)));
    for (int b = 0; b < wb; b++) { u32 v = out[b]; u8 *q = o + (dev ? (b & ~1) * np + (b & 1) : b); q[0] = v; if (np > 1) { q[sk] = v >> 8; if (np > 2) q[sk * 2] = v >> 16, q[sk * 3] = v >> 24; } } }
static void fit(const Pic *p, int w, int h, int up, int *ow, int *oh) { int pw = p->w, ph = p->h * (p->tall ? 2 : 1), a = sx == 2 && sy == 1 ? 2 : 1, mw = MIN(w, pw * up); int x = mw, y = ph * x / pw / a; if (y > h) y = h, x = MIN(mw, pw * y * a / ph); *ow = MAX(x, 8); *oh = MAX(y, 4); }
static int render(const Pic *p, int w, int h, int up) { freepm(); fit(p, w, h, up, &pmw, &pmh); pmb = (pmw + 15) / 16 * 2; if (!(lut = m_get(16384 + 4096 + 512))) return -1; nt = (u32 *)lut; cgb = (u8 (*)[256])(nt + 4096); chi = (u16 (*)[16])((u8 *)cgb + 4096); dev = planes == pmp; ly = -1; if (!(pm = m_get((u32)pmb * pmp * pmh))) { m_free(lut); return -1; } tables(p); int st = (p->w << 8) / pmw; for (int y = 0; y < pmh; y++) row(p, y * p->h / pmh, st / 2, st, pmw, y, pm + (u32)y * pmb * pmp, pmb); m_free(lut); return 0; }
static void show(int x, int y) { /* in the screen's own format, or one mask for each pen, in strips */
    if (dev) { blit(pm, pmb * 8, pmw, pmh, pmp, x, y); return; }
    enum { MB = 6000 }; static u16 mk[MB / 2]; int st = MIN(MB / pmb, pmh); fill(x, y, pmw, pmh, WHITE); for (int y0 = 0; y0 < pmh; y0 += st) { int n = MIN(st, pmh - y0); for (int c = 1; c < cn; c++) { u16 any = 0, *o = mk; int ww = pmb / 2; for (int j = 0; j < n; j++) { const u16 *s = (u16 *)(pm + (u32)(y0 + j) * pmb * pmp); for (int i = 0; i < ww; i++, s++) { u16 v = c & 1 ? *s : ~*s; if (pmp > 1) { v &= c & 2 ? s[ww] : ~s[ww]; if (pmp > 2) { v &= c & 4 ? s[ww * 2] : ~s[ww * 2]; v &= c & 8 ? s[ww * 3] : ~s[ww * 3]; } } *o++ = v; any |= v; } } if (any) mask(mk, pmb, 1, 1, pmw, n, x, y + y0, c); } } }
static void wave(int x, int y, int w, int h) { u32 n = snd_len(&V.snd), st = n / w; fill(x, y, w, h, WHITE); frame(x, y, w, h, MID); int m = y + h / 2, a = h / 2 - 2; line(x + 1, m, x + w - 2, m, MID); for (int i = 1; i < w - 1; i++) { int lo = 127, hi = -128; u32 p = n < 65536 ? n * i / w : st * i, q = MAX(st / 12, 1u); for (int k = 0; k < 12 && p < n; k++, p += q) { int v = snd_at(&V.snd, p); if (v < lo) lo = v; if (v > hi) hi = v; } if (lo > hi) lo = hi = 0; int t = m - hi * a / 128, b = m - lo * a / 128; fill(x + i, t, 1, b - t + 1, BLUE); } }
void v_line(int i) { /* draws line i of the text */
    char b[140]; u32 o = V.top[tab()], n = v_len(); for (int k = 0; k < i && o < n; k++) o = next(o, 0); fill(vx, vy + 1 + i * (fh + 1), vw, fh + 1, WHITE); if (o < n) { next(o, b); txt(vx + 2, vy + 1 + i * (fh + 1), b, BLACK, scrw < 600); } }
static void cursor(void) { u32 t = V.top[1]; if (!V.edit || V.cur < t || V.cur >= t + V.rows * V.per) return; int r = (V.cur - t) / V.per, c = (V.cur - t) % V.per, y = vy + 1 + r * (fh + 1); char b[3]; int q = gb(V.cur); int x1 = vx + 2 + (6 + c * 3) * fw, x2 = vx + 2 + (6 + V.per * 3 + c) * fw, t_ = scrw < 600; sf(b, "%02x", q); fill(x1, y, fw * 2, fh + 1, V.asc ? MID : BLUE); txt(x1, y, b, WHITE, t_); b[0] = q < 32 || q == 127 ? '.' : q; b[1] = 0; fill(x2, y, fw, fh + 1, V.asc ? BLUE : MID); txt(x2, y, b, WHITE, t_); }
void v_draw(int x, int y, int w, int h) {
    vx = x; vy = y; vw = w; vh = h; dims(w, h); if (!v_ok(tab())) { fill(x, y, w, h, WHITE); return; } int t = scrw < 600;
    if (tab() == 0 && V.kind == V_PIC) { int ah = h - fh - 6; pens_(&V.pic, 0); int ow, oh; fit(&V.pic, w - 8, ah - 4, sx, &ow, &oh); if (!pm || pmw != ow || pmh != oh) { busy(1); render(&V.pic, w - 8, ah - 4, sx); busy(0); } fill(x, y, w, h, LIGHT); if (pm) { int px = x + (w - pmw) / 2, py = y + (ah - pmh) / 2; frame(px - 1, py - 1, pmw + 2, pmh + 2, BLACK); show(px, py); } txt(x + 3, y + ah + 3, V.head, BLACK, t); return; }
    if (tab() == 0 && V.kind == V_SND) { fill(x, y, w, h, LIGHT); int wh = MIN(h / 2, 120); wave(x + 6, y + 8, w - 12, wh); txt(x + 6, y + wh + 14, V.head, BLACK, t); txt(x + 6, y + wh + 14 + fh * 2, "Press View to hear it.", BLACK, t); return; }
    fill(x, y, w, h, WHITE); char b[140]; u32 o = V.top[tab()], n = v_len(); for (int i = 0; i < V.rows && o < n; i++) { o = next(o, b); txt(x + 2, y + 1 + i * (fh + 1), b, BLACK, t); } cursor();
}
/* hex editing */
static void tosee(void) { u32 *t = &V.top[1]; if (V.cur < *t) *t = V.cur - V.cur % V.per; while (V.cur >= *t + V.rows * V.per) *t += V.per; }
int v_key(int k) { int c = k & 255, s = k >> 8; u32 o = V.cur; if (s == 0x4B) { if (o) V.cur--; } else if (s == 0x4D) V.cur++; else if (s == 0x48) { if (o >= (u32)V.per) V.cur -= V.per; } else if (s == 0x50) V.cur += V.per; else if (c == 9) { V.asc ^= 1; V.nib = 0; return 1; } else if (V.asc ? c >= 32 : (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'f')) { if (V.asc) pb(o, c), V.cur++; else { int v = c <= '9' ? c - '0' : (c | 32) - 'a' + 10, q = gb(o); if (!V.nib) { pb(o, (q & 15) | v << 4); V.nib = 1; return 1; } pb(o, (q & 0xF0) | v); V.cur++; } } else return 0; V.nib = 0; if (V.cur >= V.n) V.cur = k >> 8 == 0x50 ? o : V.n - 1; tosee(); return 1; }
void v_click(int mx, int my, int x, int y) { int r = (my - y - 1) / (fh + 1), c = (mx - x - 2) / fw - 6; u32 o; if (r < 0 || c < 0) return; if (c < V.per * 3) c /= 3, V.asc = 0; else if ((c -= V.per * 3) < V.per) V.asc = 1; else return; o = V.top[1] + r * V.per + c; if (o < V.n) V.cur = o, V.nib = 0; }
/* the whole screen */
static void waitkey(void) { int b; waitup(); while (tos(13, "ww", 1, 2)) tos(13, "ww", 2, 2); for (;;) { if (tos(13, "ww", 1, 2)) { tos(13, "ww", 2, 2); break; } Ev e; event(&e, 20, 0); if (e.what & (E_KEY | E_BUT)) break; mstate(0, 0, &b, 0); if (b) break; } waitup(); }
void v_full(void) {
    if (V.kind != V_PIC) return; u32 vdo = 0; cookie("_VDO", &vdo); int hw = (vdo >> 16) <= 1, rez = tos(14, "w", 4); Pic *p = &V.pic; upd(1); upd(3); mouse(0); clip(0);
    if (hw && rez <= 1 && (p->res == 0 || p->res == 1)) { u16 old[16]; for (int i = 0; i < 16; i++) old[i] = tos(14, "www", 7, i, -1); u8 *s = (u8 *)tos(14, "w", 2); tos(14, "w", 37); if (rez != p->res) tos(14, "wllw", 5, -1, -1, p->res); tos(14, "wl", 6, p->st); tos(14, "w", 37); memcpy(s, p->d, 32000); waitkey(); memset(s, 0, 32000); if (rez != p->res) tos(14, "wllw", 5, -1, -1, rez); tos(14, "wl", 6, old); tos(14, "w", 37); }
    else { int exact = pens >= 16 && p->planes <= 4 && !p->kind; fill(0, 0, scrw, scrh, BLACK); busy(1); pens_(p, exact); int keepw = pmw; (void)keepw; if (!render(p, scrw, scrh, 8)) { busy(0); if (exact) for (int i = 0; i < 1 << p->planes; i++) { vin[0] = i; for (int k = 0; k < 3; k++) vin[1 + k] = p->pal[i][k] * 1000 / 255; vdi(14, 0, 0, 4); } if (exact) { int d = 0, m = 999; for (int i = 0; i < 1 << p->planes; i++) { int t = p->pal[i][0] + p->pal[i][1] + p->pal[i][2]; if (t < m) m = t, d = i; } vin[0] = d; vdi(25, 0, 0, 1); int x = (scrw - pmw) / 2, y = (scrh - pmh) / 2; s16 q[4][4] = { { 0, 0, scrw - 1, y - 1 }, { 0, y + pmh, scrw - 1, scrh - 1 }, { 0, 0, x - 1, scrh - 1 }, { x + pmw, 0, scrw - 1, scrh - 1 } }; for (int i = 0; i < 4; i++) if (q[i][2] > q[i][0] && q[i][3] > q[i][1]) { memcpy(vpt, q[i], 8); vdi(114, 0, 2, 0); } } show((scrw - pmw) / 2, (scrh - pmh) / 2); waitkey(); setpens(); } else { busy(0); } freepm(); }
    mouse(1); upd(2); upd(0);
}
/* samples: STE DMA sound, or the sound chip with timer A */
extern u8 *volatile psgpos, *volatile psgend; extern u8 psgtab[1024]; void psgint(void); static u32 dma0, dma1; static int dmar;
#define HW8(a) (*(volatile u8 *)(0xFFFF0000u + (a)))
static void dmastart(void) { HW8(0x8901) = 0; HW8(0x8921) = 0x80 | dmar; HW8(0x8903) = dma0 >> 16; HW8(0x8905) = dma0 >> 8; HW8(0x8907) = dma0; HW8(0x890F) = dma1 >> 16; HW8(0x8911) = dma1 >> 8; HW8(0x8913) = dma1; HW8(0x8901) = 1; } static int dmaon; static void dmastat(void) { dmaon = HW8(0x8901) & 1; } static void dmastop(void) { HW8(0x8901) = 0; }
void v_play(void) {
    if (V.kind != V_SND) return; Snd *s = &V.snd; u32 snd = 0, vdo = 0; cookie("_SND", &snd); cookie("_VDO", &vdo); int dma = (snd & 2) && vdo >> 16 != 3; int rate = 9600; if (dma) { dmar = s->rate > 18000 ? 2 : s->rate > 9000 ? 1 : 0; rate = 6258 << dmar; } u32 n = snd_len(s), out = n / s->rate * rate + n % s->rate * rate / s->rate, a = m_avail(); if (out + 20000 > a) out = a > 40000 ? a - 20000 : 0; out &= ~1u; u8 *b = out ? m_get(out + 2) : 0; if (!b) { say("There is not enough memory to play this sample."); return; }
    busy(1); u32 st = ((u32)s->rate << 12) / rate, f = 0, i = 0; for (u32 k = 0; k < out; k++) { int v = i < n ? snd_at(s, i) : 0; b[k] = dma ? v : v + 128; f += st; i += f >> 12; f &= 4095; } busy(0); int reg7 = 0;
    if (dma) { dma0 = (u32)b; dma1 = dma0 + out; superexec(dmastart); } else { for (int k = 0; k < 256; k++) { psgtab[k * 4] = PSG[k] >> 8; psgtab[k * 4 + 1] = PSG[k] >> 4 & 15; psgtab[k * 4 + 2] = PSG[k] & 15; } reg7 = tos(14, "www", 28, 0, 7); tos(14, "www", 28, reg7 | 0x3F, 7 | 128); psgpos = b; psgend = b + out; tos(14, "wwwwl", 31, 0, 1, 64, psgint); }
    waitup(); for (;;) { Ev e; event(&e, 50, 0); if (e.what & (E_KEY | E_BUT)) break; if (dma) { superexec(dmastat); if (!dmaon) break; } else if (psgpos >= psgend) break; } if (dma) superexec(dmastop); else { tos(14, "ww", 26, 13); for (int k = 8; k < 11; k++) tos(14, "www", 28, 0, k | 128); tos(14, "www", 28, reg7, 7 | 128); } waitup(); m_free(b);
}
