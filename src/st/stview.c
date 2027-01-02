/* The boot menu itself, running on a PC or Mac for the preview: menu.c with the calls to the ST taken out - by TjLaZer 2026 */
#include <stdint.h>
#include <string.h>
#undef memcpy
#undef memset
#define STVIEW
#define C stv_C
#define main stv_main
#define joy stv_joy
#define mbut stv_mbut
#define mbtn stv_mbtn
#define mdx stv_mdx
#define mdy stv_mdy
#define bandp stv_bandp
#define bandbuf stv_bandbuf
#define split stv_split
#define mpal stv_mpal
#define spal stv_spal
#define bend stv_bend
#define basepage stv_basepage
#define superexec stv_superexec
#define pexec stv_pexec
#define joyvec stv_joyvec
#define mousev stv_mousev
#define linea stv_linea
#define hidem stv_hidem
#define showm stv_showm
#define bandson stv_bandson
#define bandsoff stv_bandsoff
#define hasaes stv_hasaes
#define gemdos_ stv_gemdos_
#define bios_ stv_bios_
#define xbios_ stv_xbios_
#define scrl stv_scrl
#define scrout stv_scrout
#include "menu.c"
#include "stfont.h"
#include "stview.h"
volatile u8 joy, mbut, mbtn; volatile s16 mdx, mdy; u16 *volatile bandp, bandbuf[160], split, mpal[16], spal[4][16]; u8 bend[STV_BLOB] __attribute__((aligned(8))), *basepage;
void superexec(void (*f)(void)) { } s32 pexec(const char *n) { return 0; } void joyvec(void) { } void mousev(void) { } u8 **linea(void) { return 0; } void hidem(void) { } void showm(void) { } void bandson(void) { } void bandsoff(void) { } int hasaes(void) { return 0; }
s32 gemdos_(const u16 *w, int n) { return 0; } s32 bios_(const u16 *w, int n) { return 0; } s32 xbios_(const u16 *w, int n) { return 0; }
void scrl(u16 *s, u32 *in, int rows, int n) { for (; rows--; s += 20, in++) { for (int i = 0; i < 20; i++) s[i] = s[i] << n | (i < 19 ? s[i + 1] : *in >> 16) >> (16 - n); *in <<= n; } }
void scrout(const u16 *s, u16 *d, int rows, int large) { for (; rows--; s += 20, d += large ? 160 : 80) for (int i = 0; i < 20; i++) for (int k = 1; k < 4; k++) { d[i * 4 + k] = s[i]; if (large) d[80 + i * 4 + k] = s[i]; } }
static u16 vscr[16000], vpic[16016]; static int vframe, vpick, vkeep; static u8 vscrk; static char vtext[TEXTN + 2];
void stv_reset(void) { vpick = vkeep = 0; }
void stv_begin(const void *cfg, const void *blob, uint32_t bn, const uint16_t *pic) {
    memcpy(&C, cfg, sizeof C); C.blob = blob && bn <= STV_BLOB; if (C.blob) memcpy(bend, blob, bn); for (int i = 0; i < 256; i++) { dbl[i] = 0; for (int b = 0; b < 8; b++) if (i >> b & 1) dbl[i] |= 3 << (b * 2); } fd[0] = F8; fd[1] = F16; fwid[0] = fwid[1] = 256;
    rez = mono = fal = ed = split = 0; hw = 1; bot = 200; rgb = 0; scr = (u8 *)vscr; memset(vscr, 0, sizeof vscr); back = 0; if (pic && C.pic) memcpy(vpic, pic, sizeof vpic), back = (u8 *)(vpic + 16), memcpy(vscr, back, 32000);
    if (c->tsize == 3 && c->tfont < 2) C.tfont = C.tsize = 0; if (c->isize == 3 && c->ifont < 2) C.ifont = C.isize = 0; pal(); if (c->tsize == 3 && !ST_) C.tfont = C.tsize = 0; if (c->isize == 3 && !SI_) C.ifont = C.isize = 0; bands = 0; bandset();
    if (!vkeep || vscrk != C.scr || memcmp(vtext, C.text, TEXTN + 1)) { memset(strip, 0, sizeof strip); memset(sg, 0, sizeof sg); sleft = spos = gap = 0; vframe = 0; vscrk = C.scr; memcpy(vtext, C.text, sizeof vtext); } cur = vpick < C.n ? vpick : 0; top = 0; { int s0 = st[0].v; for (int i = 0; i < NS; i++) st[i].on = 0; if (!vkeep || !s0) seed = 12345, stars(2); } vkeep = 1; screen(); if (bands && c->bg == 2) bandp = bandbuf + (vframe >> 2 & 31);
}
void stv_tick(int n) { while (n--) { vframe++; if (bands && c->bg == 2 && c->nband && !haspic() && !(vframe & 3)) bandp = bandbuf + (vframe >> 2 & 31); stars(1); scroller(); } }
void stv_rgb(uint32_t *o) { for (int y = 0; y < 200; y++) { const u16 *p = vscr + y * 80; u32 q[16]; for (int i = 0; i < 16; i++) { int v = i || !bands ? mpal[i] : bandp[y >> 3]; q[i] = (v >> 8 & 7) * 255 / 7 << 16 | (v >> 4 & 7) * 255 / 7 << 8 | (v & 7) * 255 / 7; } for (int x = 0; x < 320; x++) { int m = 0x8000 >> (x & 15); const u16 *w = p + (x >> 4) * 4; *o++ = q[!!(w[0] & m) | !!(w[1] & m) << 1 | !!(w[2] & m) << 2 | !!(w[3] & m) << 3]; } } }
int stv_item(int x, int y) { if (y < ly || y >= ly + lh || rh < 1) return -1; int k = (y - ly) / rh + (cols > 1 && x >= 160 ? rows : 0); return k < per && top + k < c->n ? top + k : -1; }
void stv_select(int i) { if (i >= 0 && i < c->n) move(i - cur), vpick = cur, more(); }
void stv_step(int d) { if (c->n) move(d), vpick = cur, more(); }
int stv_color(int x, int y) { int g = 0; for (int d = 0; d < 3 && g < 8; d++) for (int j = -d; j <= d && g < 8; j++) for (int i = -d; i <= d && g < 8; i++) { int q = pen(x + i, y + j); if (q >= 8) g = q; } if (g >= 8) return g - 6; if (haspic()) return -1; return (c->bg == 4 && pen(x, y) == 4) || ((c->bg == 1 || c->bg == 2) && y >= bot / 2); }
int stv_used(int k) { return used(k); }
int stv_fits(int i) { const char *s = c->it[i].label; return (SI_ ? swide(s) : wide(s, c->ifont, c->istyle, c->isize)) <= (cols > 1 ? 160 : 320) - 20 - (c->letters ? LW(c->isize) : 0); }
