/* 68000 disassembler with Atari ST names - by TjLaZer 2026 */
#include "dis.h"
typedef struct { int n; const char *s; } Nm;
static const Nm GEMDOS[] = { { 0, "Pterm0" }, { 1, "Cconin" }, { 2, "Cconout" }, { 3, "Cauxin" }, { 4, "Cauxout" }, { 5, "Cprnout" }, { 6, "Crawio" }, { 7, "Crawcin" }, { 8, "Cnecin" }, { 9, "Cconws" }, { 10, "Cconrs" }, { 11, "Cconis" }, { 14, "Dsetdrv" }, { 16, "Cconos" }, { 17, "Cprnos" }, { 18, "Cauxis" }, { 19, "Cauxos" }, { 25, "Dgetdrv" }, { 26, "Fsetdta" }, { 32, "Super" }, { 42, "Tgetdate" }, { 43, "Tsetdate" }, { 44, "Tgettime" }, { 45, "Tsettime" }, { 47, "Fgetdta" }, { 48, "Sversion" }, { 49, "Ptermres" }, { 54, "Dfree" }, { 57, "Dcreate" }, { 58, "Ddelete" }, { 59, "Dsetpath" }, { 60, "Fcreate" }, { 61, "Fopen" }, { 62, "Fclose" }, { 63, "Fread" }, { 64, "Fwrite" }, { 65, "Fdelete" }, { 66, "Fseek" }, { 67, "Fattrib" }, { 68, "Mxalloc" }, { 69, "Fdup" }, { 70, "Fforce" }, { 71, "Dgetpath" }, { 72, "Malloc" }, { 73, "Mfree" }, { 74, "Mshrink" }, { 75, "Pexec" }, { 76, "Pterm" }, { 78, "Fsfirst" }, { 79, "Fsnext" }, { 86, "Frename" }, { 87, "Fdatime" }, { -1, 0 } };
static const Nm BIOS[] = { { 0, "Getmpb" }, { 1, "Bconstat" }, { 2, "Bconin" }, { 3, "Bconout" }, { 4, "Rwabs" }, { 5, "Setexc" }, { 6, "Tickcal" }, { 7, "Getbpb" }, { 8, "Bcostat" }, { 9, "Mediach" }, { 10, "Drvmap" }, { 11, "Kbshift" }, { -1, 0 } };
static const Nm XBIOS[] = { { 0, "Initmous" }, { 1, "Ssbrk" }, { 2, "Physbase" }, { 3, "Logbase" }, { 4, "Getrez" }, { 5, "Setscreen" }, { 6, "Setpalette" }, { 7, "Setcolor" }, { 8, "Floprd" }, { 9, "Flopwr" }, { 10, "Flopfmt" }, { 12, "Midiws" }, { 13, "Mfpint" }, { 14, "Iorec" }, { 15, "Rsconf" }, { 16, "Keytbl" }, { 17, "Random" }, { 18, "Protobt" }, { 19, "Flopver" }, { 20, "Scrdmp" }, { 21, "Cursconf" }, { 22, "Settime" }, { 23, "Gettime" }, { 24, "Bioskeys" }, { 25, "Ikbdws" }, { 26, "Jdisint" }, { 27, "Jenabint" }, { 28, "Giaccess" }, { 29, "Offgibit" }, { 30, "Ongibit" }, { 31, "Xbtimer" }, { 32, "Dosound" }, { 33, "Setprt" }, { 34, "Kbdvbase" }, { 35, "Kbrate" }, { 36, "Prtblk" }, { 37, "Vsync" }, { 38, "Supexec" }, { 39, "Puntaes" }, { 64, "Blitmode" }, { -1, 0 } };
static const char *nm(const Nm *t, int n) { for (; t->s; t++) if (t->n == n) return t->s; return 0; }
static const char * hwName(u32 a) {
    a &= 0xFFFFFF;
    if (a >= 0xFF8240 && a < 0xFF8260) return "palette";
    if (a >= 0xFF8800 && a < 0xFF8804) return "YM2149 sound chip";
    if (a >= 0xFF8900 && a < 0xFF8926) return "STE DMA sound";
    if (a >= 0xFF8A00 && a < 0xFF8A3E) return "blitter";
    if (a >= 0xFFFA00 && a < 0xFFFA40) return "MFP 68901";
    switch (a) {
    case 0xFF8001: return "memory config"; case 0xFF8201: case 0xFF8203: case 0xFF820D: return "screen address";
    case 0xFF8205: case 0xFF8207: case 0xFF8209: return "video counter"; case 0xFF820A: return "50/60Hz sync"; case 0xFF820F: return "STE line width"; case 0xFF8260: return "screen resolution"; case 0xFF8265: case 0xFF8264: return "STE fine scroll";
    case 0xFF8604: return "floppy controller data"; case 0xFF8606: return "DMA mode/status"; case 0xFF8609: case 0xFF860B: case 0xFF860D: return "DMA address"; case 0xFFFC00: case 0xFFFC02: return "keyboard ACIA";
    case 0x420: return "memvalid"; case 0x426: return "resvalid"; case 0x42A: return "resvector"; case 0x432: return "membot"; case 0x436: return "memtop"; case 0x440: return "seekrate"; case 0x444: return "fverify"; case 0x446: return "bootdev"; case 0x44E: return "screen pointer"; case 0x452: return "vblsem"; case 0x456: return "vblqueue"; case 0x462: return "vblank counter"; case 0x472: return "hdv_bpb"; case 0x476: return "hdv_rw"; case 0x47A: return "hdv_boot"; case 0x47E: return "hdv_mediach"; case 0x482: return "cmdload"; case 0x484: return "conterm"; case 0x4A2: return "savptr"; case 0x4BA: return "200Hz counter"; case 0x4C2: return "drive bits"; case 0x4C6: return "disk buffer pointer"; case 0x4F2: return "TOS start (sysbase)";
    case 0x68: return "HBL vector"; case 0x70: return "VBL vector"; case 0x80: return "trap #0 vector"; case 0x84: return "GEMDOS vector"; case 0xB4: return "BIOS vector"; case 0xB8: return "XBIOS vector"; case 0x118: return "keyboard vector"; case 0x120: return "Timer B vector"; case 0x134: return "Timer A vector";
    }
    return 0;
}
static const u8 *P; static u32 N, PC, at; static int bad, tgt, pcr; static u32 T; static char *O;
static unsigned W(void) { if (at + 2 > N) { bad = 1; return 0; } unsigned v = be16(P + at); at += 2; return v; } static u32 L(void) { u32 h = W(); return h << 16 | W(); }
static void S(const char *s) { while (*s) *O++ = *s++; *O = 0; } static void H(s32 v) { if (v < 0) *O++ = '-', v = -v; O += sf(O, "$%x", v); } static void HU(u32 v) { O += sf(O, "$%x", v); } static void HW(u32 v) { HU(v); }
static void An(int r) { if (r == 7) S("sp"); else *O++ = 'a', *O++ = '0' + r, *O = 0; } static void Dn(int r) { *O++ = 'd'; *O++ = '0' + r; *O = 0; } static void C(char c) { *O++ = c; *O = 0; }
static const char *const SZ[] = { ".b ", ".w ", ".l ", " " }; static const char *const CC[] = { "t", "f", "hi", "ls", "cc", "cs", "ne", "eq", "vc", "vs", "pl", "mi", "ge", "lt", "gt", "le" };
enum { DN = 1, AN = 2, IND = 4, INC = 8, DEC = 16, D16 = 32, IDX = 64, ABW = 128, ABL = 256, PC16 = 512, PCX = 1024, IMM = 2048, ALL = 4095, DATA = ALL & ~AN, ALT = 511, DALT = ALT & ~AN, MALT = DALT & ~DN, CTRL = IND | D16 | IDX | ABW | ABL | PC16 | PCX, CALT = CTRL & ~(PC16 | PCX) };
static void tg(u32 a) { T = a; tgt = 1; }
static void idx(int r, u32 b) { unsigned x = W(); if (x & 0x700) bad = 1; int o = (s8)x; if (r < 0) HU(b + o); else H(o); C('('); if (r < 0) S("pc"); else An(r); C(','); if (x & 0x8000) An(x >> 12 & 7); else Dn(x >> 12 & 7); S(x & 0x800 ? ".l)" : ".w)"); }
static void ea(int m, int r, int z, int al) {
    int k = m < 7 ? m : 7 + r; if (k > 11 || !(al >> k & 1)) { bad = 1; return; } u32 h = PC + at, a;
    switch (k) { case 0: Dn(r); return; case 1: if (!z) bad = 1; An(r); return; case 2: C('('); An(r); C(')'); return; case 3: C('('); An(r); S(")+"); return; case 4: S("-("); An(r); C(')'); return; case 5: H((s16)W()); C('('); An(r); C(')'); return; case 6: idx(r, 0); return;
    case 7: a = (s16)W(); tg(a); HW(a); S(".w"); return; case 8: a = L(); tg(a); HU(a); return; case 9: a = h + (s16)W(); tg(a); HU(a); S("(pc)"); pcr = 1; return; case 10: idx(-1, h); pcr = 1; return; default: C('#'); if (z == 2) HU(L()); else { a = W(); HU(z ? a : a & 255); } }
}
static void regs(unsigned m, int rev) { if (rev) { unsigned r = 0; for (int i = 0; i < 16; i++) if (m >> i & 1) r |= 0x8000 >> i; m = r; } int any = 0; for (int g = 0; g < 2; g++) for (int i = 0; i < 8;) { if (!(m >> (g * 8 + i) & 1)) { i++; continue; } int j = i; while (j < 7 && (m >> (g * 8 + j + 1) & 1)) j++; if (any) C('/'); any = 1; C(g ? 'a' : 'd'); C('0' + i); if (j > i) C('-'), C(g ? 'a' : 'd'), C('0' + j); i = j + 1; } if (!any) S("#0"); }
static void num(int v) { O += sf(O, "#%d", v); }
static void op2(const char *n, int z) { S(n); S(SZ[z]); }
static void decode(unsigned op) {
    int hi = op >> 12, r9 = op >> 9 & 7, m = op >> 3 & 7, r = op & 7, s = op >> 6 & 3, om = op >> 6 & 7; static const char *const BT[] = { "btst", "bchg", "bclr", "bset" };
#define BAD do { bad = 1; return; } while (0)
    switch (hi) {
    case 0: if (op & 0x100) { if (m == 1) { int o = (s16)W(); op2("movep", om & 1 ? 2 : 1); if (om & 2) Dn(r9), C(','); H(o); C('('); An(r); C(')'); if (!(om & 2)) C(','), Dn(r9); return; } S(BT[s]); C(' '); Dn(r9); C(','); ea(m, r, 0, s ? DALT : DATA); return; }
        if (r9 == 4) { unsigned v = W(); if (v & 0xFF00) bad = 1; S(BT[s]); C(' '); num(v & (m ? 7 : 31)); C(','); ea(m, r, 0, s ? DALT : DATA & ~IMM); return; }
        { static const char *const b[] = { "ori", "andi", "subi", "addi", "", "eori", "cmpi" }; if (r9 == 7 || s == 3) BAD; if (m == 7 && r == 4) { if ((r9 != 0 && r9 != 1 && r9 != 5) || s == 2) BAD; unsigned v = W(); op2(b[r9], s); C('#'); HU(s ? v : v & 255); S(s ? ",sr" : ",ccr"); return; } op2(b[r9], s); C('#'); HU(s == 2 ? L() : s ? W() : W() & 255); C(','); ea(m, r, s, DALT); return; }
    case 1: case 2: case 3: { int z = hi == 1 ? 0 : hi == 3 ? 1 : 2; S("move"); if (om == 1) { if (!z) BAD; C('a'); } S(SZ[z]); ea(m, r, z, ALL); C(','); if (om == 1) { An(r9); return; } int t = tgt; u32 v = T; tgt = 0; ea(om, r9, z, DALT); if (!tgt) tgt = t, T = v; return; }
    case 4:
        switch (op) { case 0x4AFC: S("illegal"); return; case 0x4E70: S("reset"); return; case 0x4E71: S("nop"); return; case 0x4E72: S("stop #"); HU(W()); return; case 0x4E73: S("rte"); return; case 0x4E75: S("rts"); return; case 0x4E76: S("trapv"); return; case 0x4E77: S("rtr"); return; }
        if ((op & 0xFFF0) == 0x4E40) { S("trap "); num(op & 15); return; } if ((op & 0xFFF8) == 0x4E50) { S("link "); An(r); S(",#"); H((s16)W()); return; } if ((op & 0xFFF8) == 0x4E58) { S("unlk "); An(r); return; } if ((op & 0xFFF8) == 0x4E60) { S("move.l "); An(r); S(",usp"); return; } if ((op & 0xFFF8) == 0x4E68) { S("move.l usp,"); An(r); return; }
        if ((op & 0xFF80) == 0x4E80) { S(op & 0x40 ? "jmp " : "jsr "); ea(m, r, 3, CTRL); return; } if ((op & 0x1C0) == 0x1C0) { S("lea "); ea(m, r, 3, CTRL); C(','); An(r9); return; } if ((op & 0x1C0) == 0x180) { S("chk.w "); ea(m, r, 1, DATA); C(','); Dn(r9); return; } if (op & 0x100) BAD;
        switch (r9) { case 0: if (s == 3) S("move.w sr,"), ea(m, r, 1, DALT); else op2("negx", s), ea(m, r, s, DALT); return; case 1: if (s == 3) BAD; op2("clr", s); ea(m, r, s, DALT); return; case 2: case 3: if (s == 3) { S("move.w "); ea(m, r, 1, DATA); S(r9 == 2 ? ",ccr" : ",sr"); } else op2(r9 == 2 ? "neg" : "not", s), ea(m, r, s, DALT); return;
        case 4: if (!s) { S("nbcd "); ea(m, r, 0, DALT); return; } if (s == 1) { if (!m) S("swap "), Dn(r); else S("pea "), ea(m, r, 3, CTRL); return; } if (!m) { S(s == 2 ? "ext.w " : "ext.l "); Dn(r); return; } { unsigned l = W(); op2("movem", s - 1); regs(l, m == 4); C(','); ea(m, r, 3, CALT | DEC); return; }
        case 5: if (s == 3) S("tas "), ea(m, r, 0, DALT); else op2("tst", s), ea(m, r, s, DALT); return; case 6: if (s < 2) BAD; { unsigned l = W(); op2("movem", s - 1); ea(m, r, 3, CTRL | INC); C(','); regs(l, 0); return; } } BAD;
    case 5: { int c = op >> 8 & 15; if (s == 3) { if (m == 1) { u32 h = PC + at; h += (s16)W(); tg(h); S("db"); S(c == 1 ? "ra" : CC[c]); C(' '); Dn(r); C(','); HU(h); return; } C('s'); S(CC[c]); C(' '); ea(m, r, 0, DALT); return; } op2(op & 0x100 ? "subq" : "addq", s); num(r9 ? r9 : 8); C(','); ea(m, r, s, ALT); return; }
    case 6: { int c = op >> 8 & 15, o = (s8)op; u32 t; if (o == -1) BAD; t = PC + 2 + (o ? o : (s16)W()); if (t & 1) BAD; tg(t); C('b'); S(c == 0 ? "ra" : c == 1 ? "sr" : CC[c]); S(o ? ".s " : ".w "); HU(t); return; }
    case 7: if (op & 0x100) BAD; S("moveq #"); H((s8)op); C(','); Dn(r9); return;
    case 8: case 12:
        if (s == 3) { S(hi == 8 ? "div" : "mul"); S(op & 0x100 ? "s.w " : "u.w "); ea(m, r, 1, DATA); C(','); Dn(r9); return; } if ((op & 0x1F0) == 0x100) { S(hi == 8 ? "sbcd " : "abcd "); if (m) S("-("), An(r), S("),-("), An(r9), C(')'); else Dn(r), C(','), Dn(r9); return; }
        if (hi == 12 && (op & 0x130) == 0x100) { int o = op >> 3 & 31; if (o != 8 && o != 9 && o != 17) BAD; S("exg "); if (o == 9) An(r9); else Dn(r9); C(','); if (o == 8) Dn(r); else An(r); return; } op2(hi == 8 ? "or" : "and", s); if (op & 0x100) Dn(r9), C(','), ea(m, r, s, MALT); else ea(m, r, s, DATA), C(','), Dn(r9); return;
    case 9: case 13: { const char *n = hi == 9 ? "sub" : "add"; if (s == 3) { int z = op & 0x100 ? 2 : 1; S(n); C('a'); S(SZ[z]); ea(m, r, z, ALL); C(','); An(r9); return; } if ((op & 0x130) == 0x100) { S(n); C('x'); S(SZ[s]); if (m) S("-("), An(r), S("),-("), An(r9), C(')'); else Dn(r), C(','), Dn(r9); return; } op2(n, s); if (op & 0x100) Dn(r9), C(','), ea(m, r, s, MALT); else ea(m, r, s, ALL), C(','), Dn(r9); return; }
    case 11: if (s == 3) { int z = op & 0x100 ? 2 : 1; op2("cmpa", z); ea(m, r, z, ALL); C(','); An(r9); return; } if (!(op & 0x100)) { op2("cmp", s); ea(m, r, s, ALL); C(','); Dn(r9); return; } if (m == 1) { op2("cmpm", s); C('('); An(r); S(")+,("); An(r9); S(")+"); return; } op2("eor", s); Dn(r9); C(','); ea(m, r, s, DALT); return;
    case 14: { static const char *const b[] = { "as", "ls", "rox", "ro" }; if (s == 3) { if (op & 0x800) BAD; S(b[r9 & 3]); C(op & 0x100 ? 'l' : 'r'); S(".w "); ea(m, r, 1, MALT); return; } S(b[m & 3]); C(op & 0x100 ? 'l' : 'r'); S(SZ[s]); if (op & 0x20) Dn(r9); else num(r9 ? r9 : 8); C(','); Dn(r); return; }
    case 10: O += sf(O, "dc.w $%04x", op); return; } BAD;
}
static int hi_a(unsigned op) { return op >> 12 == 10; }
u32 dis_line(const u8 *p, u32 n, u32 a, char *out, DisState *st, int hex) {
    char t[100], *o = out; o += sf(o, "%06X  ", a); u32 e = a, lt = 0, lim = MIN(n, a + 200); while (e < lim && ((p[e] >= 32 && p[e] < 127) || p[e] == 13 || p[e] == 10 || p[e] == 27)) { u8 c = p[e] | 32; lt += (c >= 'a' && c <= 'z') || p[e] == ' '; e++; }
#define PAD() if (hex) o += sf(o, "%22s", "")
    if (e - a >= (st->flow ? 40u : 10u) && !(a + 2 <= n && be16(p + a) == 0x4E75) && lt * 10 >= (e - a) * 7) {
        u32 stop = MIN(e, a + 48); int q = 0, any = 0; PAD(); o += sf(o, "dc.b "); for (u32 k = a; k < stop; k++) { if (p[k] >= 32 && p[k] != '\'') { if (!q) { if (any) *o++ = ','; *o++ = '\''; q = 1; } *o++ = p[k]; } else { if (q) *o++ = '\'', q = 0; if (any) *o++ = ','; o += sf(o, "%d", p[k]); } any = 1; } if (q) *o++ = '\''; *o = 0; st->pushed = -1; st->flow = 0; return stop; }
    if (a & 1) { if (hex) o += sf(o, "%02X%20s", p[a], ""); sf(o, "dc.b $%02x", p[a]); st->flow = 0; return a + 1; }
    u32 z = a; while (z < n && !p[z]) z++; if (z - a >= 16) { if (z != n) z &= ~1u; if (hex) o += sf(o, "%-22s", "00 ..."); sf(o, "ds.b %u", z - a); st->pushed = -1; st->flow = 0; return z; }
    P = p + a; N = n - a; PC = a; at = 2; bad = tgt = pcr = 0; O = t; unsigned op; if (N < 2) { if (hex) o += sf(o, "%22s", ""); sf(o, "dc.b $%02x", p[a]); return n; } op = be16(P); decode(op); if (bad) { at = 2; sf(t, "dc.w $%04x", op); tgt = 0; }
    if (hex) { char h[30], *q = h; for (u32 k = 0; k + 1 < at; k += 2) q += sf(q, "%04X ", be16(P + k)); *q = 0; o += sf(o, "%-22s", h); } if (op == 0x3F3C && N >= 4) st->pushed = be16(P + 2); else if (op == 0x4267) st->pushed = 0;
    const char *n1 = 0, *n2 = 0; if ((op & 0xFFF0) == 0x4E40) { int k = op & 15; const Nm *m = k == 1 ? GEMDOS : k == 13 ? BIOS : k == 14 ? XBIOS : 0; n1 = k == 1 ? "GEMDOS" : k == 13 ? "BIOS" : k == 14 ? "XBIOS" : k == 2 ? "GEM (AES/VDI)" : 0; if (m && st->pushed >= 0) n2 = nm(m, st->pushed); st->pushed = -1; } else if (tgt && !pcr && op >> 12 != 6 && (op & 0xF0F8) != 0x50C8) n1 = hwName(T);
    char *sp = strchr(t, ' '); if (sp) *sp = 0; o += sf(o, "%-8s%s", t, sp ? sp + 1 : ""); while (o[-1] == ' ') *--o = 0; if (n1) { int w = o - out, c = hex ? 62 : 38; while (w++ < c) *o++ = ' '; sf(o, " ; %s%s%s", n1, n2 ? " " : "", n2 ? n2 : ""); }
    st->flow = !(op == 0x4E75 || op == 0x4E73 || op == 0x4E77 || op >> 8 == 0x60 || (op & 0xFFC0) == 0x4EC0 || (op & 0xFFF0) == 0x4E40 || bad || hi_a(op)); return a + at;
}
