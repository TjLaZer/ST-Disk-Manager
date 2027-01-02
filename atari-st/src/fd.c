/* The ST's own floppy drives - by TjLaZer 2026 */
#include "gem.h"
#include "disk.h"
#include "fd.h"
void (*fd_show)(int, int, int); char fd_rep[3000]; int fd_bad, fd_hard, fd_hd; static int rp; static u8 *B;
static void rep(const char *f, ...) { char b[120]; va_list a; va_start(a, f); int n = vsf(b, f, a); va_end(a); if (rp + n + 50 < (int)sizeof fd_rep) { strcpy(fd_rep + rp, b); rp += n; } else if (rp && fd_rep[rp - 1] != '.') rp += sf(fd_rep + rp, "...and more..."); }
static int nfl; static void gnf(void) { nfl = *(volatile u16 *)(0x4A6 + (volatile char *)0); } int fd_drives(void) { superexec(gnf); u32 v; fd_hd = cookie("_FDC", &v) ? (v >> 24) >= 1 : 0; return nfl; }
int fd_stop(void) { int r = 0; while (tos(13, "ww", 1, 2)) if ((tos(13, "ww", 2, 2) & 255) == 27) r = 1; return r; }
static int rd(int d, void *b, int sec, int t, int s, int n) { return tos(14, "wllwwwww", 8, b, 0, d, sec, t, s, n); } static int wr(int d, const void *b, int sec, int t, int s, int n) { return tos(14, "wllwwwww", 9, b, 0, d, sec, t, s, n); }
static int fmt(int d, int spt, int t, int s) { return tos(14, "wllwwwwwlw", 10, B, 0, d, spt, t, s, 1, 0x87654321, 0xE5E5); }
static const char *why(int e) { return e == -2 ? "the drive is not ready" : e == -4 ? "checksum error" : e == -6 ? "the track was not found" : e == -8 ? "sector not found" : e == -13 ? "the disk is write protected" : e == -14 ? "the disk was changed" : e == -16 ? "bad sectors when formatting" : "disk error"; }
static int getb(void) { if (!B) B = m_get(20000); return B ? 0 : fail("There is not enough memory."); } static void freeb(void) { m_free(B); B = 0; }
int fd_probe(int dev, int *t, int *s, int *spt) {
    if (getb()) return -1; int e = 0; for (int i = 0; i < 3; i++) if (!(e = rd(dev, B, 1, 0, 0, 1))) break; if (e) { freeb(); return fail(e == -2 ? "There is no disk in drive %c, or the drive is not ready." : "The disk in drive %c can not be read. It may not be formatted, or not be an ST or PC disk.", 'A' + dev); }
    int q = le16(B + 24), h = le16(B + 26), n = le16(B + 19), ok = le16(B + 11) == 512 && q >= 8 && q <= 21 && (h == 1 || h == 2) && n % (q * h) == 0 && n / (q * h) >= 35 && n / (q * h) <= 86;
    if (ok && !rd(dev, B, q, 0, 0, 1) && (h == 1 || !rd(dev, B, 1, 1, 1, 1))) { *spt = q; *s = h; *t = n / (q * h); } else { static const u8 S[] = { 18, 11, 10, 9, 8 }; *spt = 9; for (int i = 0; i < 5; i++) if (!rd(dev, B, S[i], 0, 0, 1) || !rd(dev, B, S[i], 1, 0, 1)) { *spt = S[i]; break; } *s = !rd(dev, B, 1, 0, 1, 1) || !rd(dev, B, 1, 1, 1, 1) ? 2 : 1; *t = 80; }
    if (*t >= 80) while (*t < 84 && !rd(dev, B, 1, *t, 0, 1)) ++*t; freeb(); return 0;
}
static int recal(int dev, int t, int try) { return rd(dev, B + 19000, 1, try & 1 ? (t > 40 ? 0 : 79) : t ? t - 1 : t + 1, 0, 1); }
/* one track; bad sectors stay zero. Returns the number of them */
static int track(int dev, int t, int s, int spt, int *hard) {
    int e = 0, bad = 0; *hard = 0; for (int i = 0; i < 2; i++) { if (!(e = rd(dev, B, 1, t, s, spt))) { *hard = i; return 0; } if (e == -2) break; } *hard = 1;
    for (int q = 1; q <= spt; q++) { u8 *b = B + (q - 1) * 512; int k; for (k = 0; k < 12; k++) { if (!(e = rd(dev, b, q, t, s, 1)) || e == -2) break; if (k % 4 == 3) recal(dev, t, k / 4); if (k == 3 && e == -8 && bad > 4) break; } if (e) { if (e != -4) memset(b, 0, 512); bad++; rep("Track %d side %d sector %d: %s%s.\r\n", t, s, q, why(e), e == -4 ? ", kept what was read" : ""); if (e == -2) return -2; } } return bad;
}
static void begin(const char *what, int dev, int t, int s, int spt) { rp = fd_bad = fd_hard = 0; rep("%s drive %c: %d tracks, %d side%s, %d sectors (%d KB).\r\n\r\n", what, 'A' + dev, t, s, s > 1 ? "s" : "", spt, t * s * spt / 2); }
static void end(const char *what) { if (!fd_bad) rep("All tracks %s.\r\n", what); if (fd_hard) rep("%d track(s) needed more than one try. Make a copy of this disk soon.\r\n", fd_hard); }
int fd_read(int dev, int T, int S, int spt) {
    if (getb()) return -1; if (d_new(T, S, spt)) { freeb(); return -1; } begin("Read from", dev, T, S, spt);
    for (int t = 0; t < T; t++) for (int s = 0; s < S; s++) { if (fd_stop()) { freeb(); d_close(); return fail("Stopped."); } if (fd_show) fd_show(t, s, F_BUSY); int h, r = track(dev, t, s, spt, &h); if (r == -2) { freeb(); d_close(); return fail("The disk was taken out, or the drive is not ready."); } if (r) fd_bad += r; else if (h) fd_hard++, rep("Track %d side %d: read after more tries.\r\n", t, s); if (d_swrite((u32)(t * S + s) * spt, spt, B)) { freeb(); d_close(); return -1; } if (fd_show) fd_show(t, s, r ? F_BAD : h ? F_HARD : F_GOOD); }
    freeb(); memset(D.tdirty, 0, sizeof D.tdirty); D.dirty = 0; if (fd_bad) rep("\r\n%d sector(s) could not be read correctly.\r\n", fd_bad); end("were read without errors"); return 0;
}
int fd_format(int dev, int T, int S, int spt) {
    if (getb()) return -1; begin("Format", dev, T, S, spt); for (int t = 0; t < T; t++) for (int s = 0; s < S; s++) { if (fd_stop()) { freeb(); return fail("Stopped. This floppy is only partly formatted."); } if (fd_show) fd_show(t, s, F_BUSY); int e = fmt(dev, spt, t, s); if (e) e = fmt(dev, spt, t, s); if (e == -2 || e == -13) { freeb(); return fail("Formatting stopped: %s.", why(e)); } if (e) fd_bad++, rep("Track %d side %d: %s.\r\n", t, s, why(e)); if (fd_show) fd_show(t, s, e ? F_BAD : F_GOOD); }
    memset(B, 0, spt * 512); for (int s = 0; s < S; s++) wr(dev, B, 1, 0, s, spt); freeb(); end("were formatted"); return 0;
}
int fd_write(int dev, int format, int changed) {
    if (getb()) return -1; int T = D.tracks, S = D.sides, spt = D.spt, n = 0, again = 0; u8 *C = m_get(spt * 512); if (!C) { freeb(); return fail("There is not enough memory."); } begin("Write to", dev, T, S, spt); int r = 0;
    if (changed) { int e = rd(dev, B, 1, 0, 0, 1); if (e) r = fail("The disk in drive %c can not be read: %s.", 'A' + dev, why(e)); else if (d_sread(0, 1, C) || (!D.tdirty[0] && memcmp(B, C, 512))) r = fail("This is not the floppy that was read. Nothing was written."); }
    for (int t = 0; t < T && !r; t++) for (int s = 0; s < S && !r; s++) {
        int k = t * S + s, e = 0, i; if (changed && !D.tdirty[k]) { if (fd_show) fd_show(t, s, F_SKIP); continue; } if (fd_stop()) { r = fail("Stopped. The floppy is only partly written."); break; } if (fd_show) fd_show(t, s, F_BUSY); if (d_sread((u32)k * spt, spt, C)) { r = -1; break; }
        for (i = 0; i < 4; i++) { if (format || (i > 1 && spt <= 10)) { e = fmt(dev, spt, t, s); if (e == -2 || e == -13) break; } e = wr(dev, C, 1, t, s, spt); if (e == -2 || e == -13) break; if (!e) { e = rd(dev, B, 1, t, s, spt); if (!e && memcmp(B, C, spt * 512)) e = -4; } if (!e) break; recal(dev, t, i); }
        if (e == -2 || e == -13) { r = fail("Writing stopped: %s.", why(e)); break; } n++; if (e) fd_bad++, rep("Track %d side %d: %s.\r\n", t, s, why(e)); else { D.tdirty[k] = 0; if (i) again++, rep("Track %d side %d: written after %d tries.\r\n", t, s, i + 1); } if (fd_show) fd_show(t, s, e ? F_BAD : i ? F_HARD : F_GOOD); }
    m_free(C); freeb(); mchdev = dev; superexec(forcemch); static u32 q[4]; tos(1, "wlw", 0x36, q, dev + 1); if (r) return r; if (fd_bad) rep("\r\n%d track(s) could not be written.\r\n", fd_bad); else rep("%d track(s) written and checked. %s\r\n", n, again ? "Some needed more tries: this disk may be getting old." : "No errors."); return 0;
}
