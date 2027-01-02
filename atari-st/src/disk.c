/* Disk images and the GEMDOS file system on them - by TjLaZer 2026 */
#include "disk.h"
Disk D; char workfile[130]; static u16 fat[4100]; static int fatdirty; static u8 sb[512], cb[8192];
#define C_SLOTS 24
static u8 cbuf[C_SLOTS][512]; static u32 csec[C_SLOTS]; static u16 cage[C_SLOTS], ctick; static u8 cdirty[C_SLOTS];       /* small cache for the work file */

int d_alt; static char *wname(int a) { static char b[130]; strcpy(b, workfile); if (a) b[strlen(b) - 1] = '2'; return b; }       /* the second disk has its own work file */
/* ------------------------------------------------ names */
void upcase(char *s) { for (; *s; s++) if (*s >= 'a' && *s <= 'z') *s -= 32; }
const char *extof(const char *n) { const char *p = strrchr(n, '.'), *q = strrchr(n, '\\'); return p && p > q ? p + 1 : ""; }
static int badch(u8 c) { return c <= 32 || c == 127 || strchr("\"*+,/:;<=>?[\\]|.", c) != 0; }
int nameok(const char *n) {
    int a = 0, b = -1; for (; *n; n++) { if (*n == '.') { if (b >= 0) return 0; b = 0; continue; } if (badch(*n) || (*n >= 'a' && *n <= 'z')) return 0; if (b >= 0) b++; else a++; }
    return a > 0 && a <= 8 && b <= 3;
}
void cleanname(const char *in, char *o) {
    const char *d = strrchr(in, '.'); int k = 0, a; if (d == in) d = 0; a = d ? d - in : (int)strlen(in);
    for (int i = 0; i < a && k < 8; i++) { u8 c = in[i]; if (c >= 'a' && c <= 'z') c -= 32; if (!badch(c)) o[k++] = c; else if ((c != ' ' && c != '.') || a <= 8) o[k++] = '_'; }
    if (!k) strcpy(o, "FILE"), k = 4;
    if (d && d[1]) { int j = 0; o[k++] = '.'; for (d++; *d && j < 3; d++) { u8 c = *d; if (c >= 'a' && c <= 'z') c -= 32; if (!badch(c)) o[k++] = c, j++; else if (c != ' ') o[k++] = '_', j++; } if (!j) k--; } o[k] = 0;
}
int uniquename(int dir, char *n) {
    Ent e; char a[14], x[6]; if (!d_find(dir, n, &e)) return 0; char *p = strchr(n, '.'); strcpy(x, p ? p : ""); if (p) *p = 0; strcpy(a, n);
    for (int i = 1; i < 1000; i++) { char t[6]; sf(t, "_%d", i); int k = MIN((int)strlen(a), 8 - (int)strlen(t)); sf(n, "%.*s%s%s", k, a, t, x); if (!d_find(dir, n, &e)) return 0; } return fail("No free name was found for %s.", a);
}
static void packname(const char *n, u8 *p) { int i = 0; memset(p, ' ', 11); if (*n == '.') { while (*n) *p++ = *n++; return; } for (; *n && *n != '.'; n++) if (i < 8) p[i++] = *n; if (*n) for (n++, i = 8; *n && i < 11;) p[i++] = *n++; if (p[0] == 0xE5) p[0] = 5; }
static void parse(const u8 *p, u32 pos, Ent *e) {
    int i, k = 0; e->pos = pos; e->attr = p[11]; for (i = 0; i < 8 && p[i]; i++) e->name[k++] = p[i]; if (k && (u8)e->name[0] == 5) e->name[0] = (char)0xE5; if (!(e->attr & 8)) while (k && e->name[k - 1] == ' ') k--;
    if (p[8] && p[8] != ' ') { if (!(e->attr & 8)) e->name[k++] = '.'; for (i = 8; i < 11 && p[i]; i++) e->name[k++] = p[i]; } while (k && e->name[k - 1] == ' ') k--; e->name[k] = 0;
    e->time = le16(p + 22); e->date = le16(p + 24); e->clus = le16(p + 26); e->size = le32(p + 28);
}

/* ------------------------------------------------ sectors */
static int cflush(void) { for (int i = 0; i < C_SLOTS; i++) if (cdirty[i]) { if (f_seek(D.tmp, csec[i] * 512, 0) < 0 || f_write(D.tmp, cbuf[i], 512) != 512) return fail("The work file could not be written. Is the drive full?"); cdirty[i] = 0; } return 0; }
static int cfind(u32 s) { for (int i = 0; i < C_SLOTS; i++) if (csec[i] == s) return i; return -1; }
int d_sread(u32 s, int n, void *v) {
    u8 *b = v; if (s + n > D.nsec) return fail("That sector is outside the disk."); if (D.ram) { memcpy(b, D.ram + s * 512, n * 512); return 0; }
    if (n > 1) { if (cflush()) return -1; if (f_seek(D.tmp, s * 512, 0) < 0 || f_read(D.tmp, b, n * 512) != n * 512) return fail("The work file could not be read."); return 0; }
    int i = cfind(s); if (i < 0) { int o = 0; for (i = 1; i < C_SLOTS; i++) if ((u16)(ctick - cage[i]) > (u16)(ctick - cage[o])) o = i; i = o; if (cdirty[i] && cflush()) return -1; csec[i] = ~0u; if (f_seek(D.tmp, s * 512, 0) < 0 || f_read(D.tmp, cbuf[i], 512) != 512) return fail("The work file could not be read."); csec[i] = s; }
    cage[i] = ++ctick; memcpy(b, cbuf[i], 512); return 0;
}
int d_swrite(u32 s, int n, const void *v) {
    const u8 *b = v; if (s + n > D.nsec) return fail("That sector is outside the disk."); D.dirty = 1; for (u32 t = s / D.spt; t <= (s + n - 1) / D.spt && t < MAXTRK; t++) D.tdirty[t] = 1;
    if (D.ram) { memcpy(D.ram + s * 512, b, n * 512); return 0; }
    if (n > 1) { for (int i = 0; i < C_SLOTS; i++) if (csec[i] >= s && csec[i] < s + n) csec[i] = ~0u, cdirty[i] = 0; if (f_seek(D.tmp, s * 512, 0) < 0 || f_write(D.tmp, b, n * 512) != n * 512) return fail("The work file could not be written. Is the drive full?"); return 0; }
    int i = cfind(s); if (i < 0) { int o = 0; for (i = 1; i < C_SLOTS; i++) if ((u16)(ctick - cage[i]) > (u16)(ctick - cage[o])) o = i; i = o; if (cdirty[i] && cflush()) return -1; csec[i] = s; }
    cage[i] = ++ctick; cdirty[i] = 1; memcpy(cbuf[i], b, 512); return 0;
}
void d_close(void) { if (!D.open) return; if (D.ram) m_free(D.ram); else { f_close(D.tmp); f_delete(wname(D.alt)); } memset(&D, 0, sizeof D); }
#define KEEPFREE 130000u
int d_new(int tracks, int sides, int spt) {             /* an empty disk, all zeros */
    d_close(); u32 n = (u32)tracks * sides * spt; if (!n || n > 8192 || tracks * sides > MAXTRK || spt > 63) return fail("This is not a floppy disk size."); memset(&D, 0, sizeof D); D.tracks = tracks; D.sides = sides; D.spt = spt; D.nsec = n; D.alt = d_alt; for (int i = 0; i < C_SLOTS; i++) csec[i] = ~0u, cdirty[i] = 0;
    if (m_avail() > n * 512 + KEEPFREE && (D.ram = m_get(n * 512))) { memset(D.ram, 0, n * 512); D.open = 1; return 0; }
    if ((D.tmp = f_create(wname(d_alt))) < 0) return fail("There is not enough memory for this disk, and no work file could be made at %s.", workfile);
    memset(cb, 0, sizeof cb); for (u32 k = 0; k < n; k += 16) { int c = MIN(16, n - k) * 512; if (progress) progress("Making room", k, n); if (f_write(D.tmp, cb, c) != c) { f_close(D.tmp); f_delete(wname(d_alt)); return fail("There is not enough memory for this disk, and no room for a work file at %s (%u KB needed).", workfile, (n + 1) / 2); } } D.open = 1; return 0;
}

/* put the open disk aside and take another one; of holds its FAT */
int d_swap(Disk *o, u16 *of) { if (D.open && !D.ram && cflush()) return -1; Disk t = D; D = *o; *o = t; for (int i = 0; i < 4100; i++) { u16 x = fat[i]; fat[i] = of[i]; of[i] = x; } for (int i = 0; i < C_SLOTS; i++) csec[i] = ~0u, cdirty[i] = 0; return 0; }

/* ------------------------------------------------ containers */
static int bufh; static u8 *bufp, bufd[4096]; static int bufn;
static int gb(void) { if (!bufn) { bufn = f_read(bufh, bufd, sizeof bufd); bufp = bufd; if (bufn <= 0) { bufn = 0; return -1; } } bufn--; return *bufp++; }
static int gblock(u8 *o, int n) { while (n) { if (!bufn) { int c = gb(); if (c < 0) return -1; *o++ = c; n--; continue; } int k = MIN(n, bufn); memcpy(o, bufp, k); o += k; bufp += k; bufn -= k; n -= k; } return 0; }
static void guess(u32 bytes, int *t, int *sd, int *sp) {
    static const u8 spts[] = { 9, 10, 11, 18, 12, 20, 21, 8, 36, 13 }; u32 s = bytes / 512;
    for (int pass = 0; pass < 2; pass++) for (int sides = 2; sides; sides--) for (int i = 0; i < 10; i++) { int q = spts[i] * sides; if (s % q || (sides == 1 && spts[i] > 13)) continue; int k = s / q; if (pass ? (k >= 78 && k <= 86) || (k >= 39 && k <= 42) : k >= 80 && k <= 82) { *t = k; *sd = sides; *sp = spts[i]; return; } }
    *sp = 9; *sd = s > 900 ? 2 : 1; *t = (s + 9 * *sd - 1) / (9 * *sd);
}
static int stopped(void) { d_close(); return fail("Stopped."); }
static int load_raw(int h, u32 size, u32 off) {
    int t, sd, sp; u32 n = size - off; if (n < 4096) return fail("This file is too small to be a disk image."); if (n > 4194304) return fail("This file is too big to be a floppy disk image.");
    f_seek(h, off, 0); if (f_read(h, sb, 512) != 512) return fail("The file could not be read."); guess((n + 511) & ~511u, &t, &sd, &sp); { u32 s = (n + 511) / 512; int p = le16(sb + 24), q = le16(sb + 26); if (p >= 8 && p <= 40 && (q == 1 || q == 2) && s % (p * q) == 0 && s / (p * q) >= 35 && s / (p * q) <= 90) { sp = p; sd = q; t = s / (p * q); } }
    if (d_new(t, sd, sp)) return -1; f_seek(h, off, 0);
    for (u32 s = 0; s < D.nsec && s * 512 < n; s += 16) { int k = MIN(16, D.nsec - s); if (progress && progress("Reading", s, D.nsec)) return stopped(); memset(cb, 0, sizeof cb); s32 r = f_read(h, cb, k * 512); if (r < 0) { d_close(); return fail("The file could not be read."); } if (d_swrite(s, k, cb)) { d_close(); return -1; } }
    if (n & 511) strcpy(D.note, "The image did not end on a whole sector and was padded."); return 0;
}
static u8 *trkbuf(u32 n) { u8 *p = m_get(n); if (!p) fail("There is not enough memory."); return p; }
static int load_msa(int h) {
    u8 hd[10]; f_seek(h, 0, 0); bufh = h; bufn = 0; if (gblock(hd, 10)) return fail("The MSA header is damaged."); int spt = be16(hd + 2), sides = be16(hd + 4) + 1, t0 = be16(hd + 6), t1 = be16(hd + 8);
    if (spt < 1 || spt > 60 || sides > 2 || t1 > 85 || t0 > t1) return fail("The MSA header is damaged."); if (d_new(t1 + 1, sides, spt)) return -1; int tl = spt * 512; u8 *o = trkbuf(tl); if (!o) { d_close(); return -1; }
    for (int t = t0; t <= t1; t++) for (int s = 0; s < sides; s++) {
        if (progress && progress("Unpacking", t, t1 + 1)) { m_free(o); return stopped(); } u8 l[2]; if (gblock(l, 2)) goto bad; int n = be16(l), w = 0; if (n == tl) { if (gblock(o, tl)) goto bad; }
        else { while (n > 0 && w < tl) { int c = gb(); n--; if (c < 0) goto bad; if (c != 0xE5) { o[w++] = c; continue; } u8 x[3]; if (n < 3 || gblock(x, 3)) goto bad; n -= 3; int r = be16(x + 1); if (w + r > tl) goto bad; memset(o + w, x[0], r); w += r; } if (w != tl) goto bad; while (n-- > 0) gb(); }
        if (d_swrite((u32)(t * sides + s) * spt, spt, o)) { m_free(o); d_close(); return -1; } continue;
bad:    m_free(o); d_close(); return fail("The MSA file is damaged at track %d, side %d.", t, s);
    }
    m_free(o); if (t0) sf(D.note, "This MSA only holds tracks %d-%d. The missing tracks are blank.", t0, t1); return 0;
}
static int load_stx(int h, u32 size) {          /* Pasti: two passes, first the layout, then the sectors */
    u8 hd[16], d[16]; int cnt, mt = 0, ms = 0, mn = 0, bpb = 0, odd = 0, bad = 0, fuzzy = 0, got = 0; static u8 have[1100]; f_seek(h, 0, 0); if (f_read(h, hd, 16) != 16) return fail("The STX file is damaged."); cnt = hd[10];
    for (int pass = 0; pass < 2; pass++) {
        u32 p = 16; if (pass) { if (!got) return fail("No standard sectors were found in this STX image."); if (bpb) mn = bpb; if (!mn) mn = 9; if (d_new(mt + 1, ms + 1, mn)) return -1; memset(have, 0, sizeof have); odd = bad = fuzzy = got = 0; }
        for (int k = 0; k < cnt && p + 16 <= size; k++) {
            if (progress && progress(pass ? "Reading" : "Looking", k, cnt)) return stopped(); f_seek(h, p, 0); if (f_read(h, hd, 16) != 16) break; u32 rec = le32(hd), fz = le32(hd + 4); int n = le16(hd + 8), fl = le16(hd + 10), t = hd[14] & 127, sd = hd[14] >> 7; if (rec < 16 || rec > size - p) { d_close(); return fail("The STX file is damaged at track %d, side %d.", t, sd); } if (fz) fuzzy++;
            for (int i = 0; i < n; i++) {
                int num = i + 1; u32 at = p + 16 + i * 512u; if (fl & 1) { f_seek(h, p + 16 + i * 16, 0); if (f_read(h, d, 16) != 16) break; num = d[10]; if (d[14] & 0x10) { bad++; continue; } if ((d[11] & 3) != 2 || num < 1 || num > 40 || d[8] != t) { odd++; continue; } if (d[14] & 8) bad++; at = p + 16 + n * 16u + fz + le32(d); }
                if (at + 512 > p + rec) { bad++; continue; } got++;
                if (!pass) { mt = MAX(mt, t); ms = MAX(ms, sd); if (num <= 21 && num > mn) mn = num; if (!t && !sd && num == 1) { f_seek(h, at, 0); f_read(h, sb, 512); int v = le16(sb + 24); if (v >= 8 && v <= 21) bpb = v; } continue; }
                if (num > mn) { odd++; continue; } u32 s = (u32)(t * D.sides + sd) * mn + num - 1; if (s >= D.nsec || have[s >> 3] >> (s & 7) & 1) continue; f_seek(h, at, 0); if (f_read(h, sb, 512) == 512) { if (d_swrite(s, 1, sb)) { d_close(); return -1; } have[s >> 3] |= 1 << (s & 7); }
            }
            p += rec;
        }
    }
    int miss = 0; for (u32 s = 0; s < D.nsec; s++) miss += !(have[s >> 3] >> (s & 7) & 1); strcpy(D.note, "Read from a Pasti STX. Save it as ST or MSA."); if (odd || bad || fuzzy || miss) sf(D.note, "Read from a Pasti STX with copy protection (%d unusual, %d bad, %d missing sectors), so a plain copy will probably not run.", odd, bad, miss); return 0;
}
int d_load(const char *name) {
    int h = f_open(name, 0), r; if (h < 0) return fail("The file could not be opened."); s32 size = f_seek(h, 0, 2); f_seek(h, 0, 0); u8 b[34]; memset(b, 0, 34); f_read(h, b, 34);
    if (b[0] == 0x0E && b[1] == 0x0F) r = load_msa(h); else if (!memcmp(b, "RSY", 4)) r = load_stx(h, size);
    else if (b[0] == 0x42 && b[1] == 0x42 && ((size - 32) & 511) == 0) r = b[3] ? fail("This DIM image only holds the used sectors of the disk, which is not supported.") : load_raw(h, size, 32); else r = load_raw(h, size, 0);
    f_close(h); if (!r) { D.dirty = 0; memset(D.tdirty, 0, MAXTRK); d_mount(); } return r;
}
static u8 *outp; static int outn, outh; static int pb(u8 c) { outp[outn++] = c; if (outn == 8192) { outn = 0; if (f_write(outh, outp, 8192) != 8192) return -1; } return 0; }
int d_save(const char *name, int msa) {
    char t[140]; strcpy(t, name); char *q = strrchr(t, '\\'); strcpy(q ? q + 1 : t, "STDM$$$.TMP"); if (!D.ram && cflush()) return -1; int h = f_create(t), r = 0, tl = D.spt * 512, tot = D.tracks * D.sides; if (h < 0) return fail("The file could not be made. Is the disk full or write protected?"); u8 *b = trkbuf(tl); if (!b) { f_close(h); f_delete(t); return -1; }
    outp = cb; outn = 0; outh = h; if (msa) { u8 hd[10]; wbe16(hd, 0x0E0F); wbe16(hd + 2, D.spt); wbe16(hd + 4, D.sides - 1); wbe16(hd + 6, 0); wbe16(hd + 8, D.tracks - 1); for (int i = 0; i < 10; i++) pb(hd[i]); }
    for (int k = 0; k < tot && !r; k++) {
        if (progress && progress("Saving", k, tot)) { r = fail("Stopped. Nothing was saved."); break; } if (d_sread((u32)k * D.spt, D.spt, b)) { r = -1; break; }
        if (!msa) { if (f_write(h, b, tl) != tl) r = -2; continue; }
        int n = 0; for (int i = 0; i < tl;) { int j = i + 1; while (j < tl && b[j] == b[i]) j++; n += j - i > 4 || b[i] == 0xE5 ? 4 : j - i; i = j; }
        int raw = n >= tl; if (raw) n = tl; r = pb(n >> 8) | pb(n); if (raw) { for (int i = 0; i < tl && !r; i++) r = pb(b[i]); } else for (int i = 0; i < tl && !r;) { int j = i + 1; while (j < tl && b[j] == b[i]) j++; int l = j - i; if (l > 4 || b[i] == 0xE5) r = pb(0xE5) | pb(b[i]) | pb(l >> 8) | pb(l); else while (l-- && !r) r = pb(b[i]); i = j; } if (r) r = -2;
    }
    if (!r && outn && f_write(h, outp, outn) != outn) r = -2; f_close(h); m_free(b); if (r) { f_delete(t); return r == -2 ? fail("There is not enough room to save the disk image there. The old file was not changed.") : -1; }
    extern int f_rename(const char *, const char *); char bak[140]; strcpy(bak, name); q = strrchr(bak, '.'); if (!q || strchr(q, '\\')) q = bak + strlen(bak); strcpy(q, ".BAK");
    int o = f_open(name, 0); if (o >= 0) { f_close(o); int x = f_open(bak, 0); if (x >= 0) { f_close(x); if (f_delete(name)) { f_delete(t); return fail("The old file could not be replaced."); } } else f_rename(name, bak); }     /* the first save keeps the original */
    if (f_rename(t, name)) return fail("The disk was saved as %s, but could not be renamed.", t); D.dirty = 0; return 0;
}

/* ------------------------------------------------ mount and FAT */
static int layout(void) {
    if (!D.spc || (D.spc & (D.spc - 1)) || D.spc > 16 || !D.res || D.res > 20 || D.nfats < 1 || D.nfats > 2 || D.spf < 1 || D.spf > 20 || D.rootents < 16 || D.rootents > 1024) return 0;
    D.rootsec = D.res + D.nfats * D.spf; D.datasec = D.rootsec + (D.rootents * 32 + 511) / 512; if (D.datasec + D.spc > (int)D.nsec) return 0; D.nclus = MIN((D.nsec - D.datasec) / D.spc, (u32)D.spf * 1024 / 3 - 2); if (D.nclus > 4084) D.nclus = 4084;
    if (d_sread(D.res + (D.nfats - 1) * D.spf, 1, sb)) return 0; if (sb[0] < 0xF0 && sb[0]) return 0; if (sb[0] && (sb[1] != 255 || sb[2] != 255)) return 0;
    if (!sb[0]) for (int i = 0; i < D.rootents; i++) { if (!(i & 15) && d_sread(D.rootsec + i / 16, 1, sb)) return 0; u8 *e = sb + (i & 15) * 32; if (!e[0]) { if (!i) return 0; break; } if (e[0] == 0xE5) continue; if ((e[11] & 0xC0) || e[0] < 32 || (int)le16(e + 26) >= D.nclus + 2) return 0; }
    return 1;
}
static void fatload(void) {
    u8 *p = cb; int f = D.res + (D.nfats - 1) * D.spf; memset(fat, 0, sizeof fat); D.clusbytes = D.spc * 512; D.freeclus = 0; fatdirty = 0;          /* TOS reads the last copy */
    for (int i = 0; i < D.spf && i < 16; i++) d_sread(f + i, 1, cb + i * 512);
    for (int c = 0; c < D.nclus + 2; c += 2, p += 3) { fat[c] = p[0] | (p[1] & 15) << 8; fat[c + 1] = p[1] >> 4 | p[2] << 4; } for (int c = 2; c < D.nclus + 2; c++) D.freeclus += !fat[c];
}
static int fatsave(void) {
    if (!fatdirty) return 0; fatdirty = 0; for (int k = 0; k < D.nfats; k++) for (int i = 0; i < D.spf && i < 16; i++) {
        d_sread(D.res + k * D.spf + i, 1, sb); int ch = 0; for (int j = 0; j < 512; j++) { int o = i * 512 + j, c = o / 3 * 2, m = o % 3; if (o < 3 || c >= D.nclus + 2) continue; u8 v = m == 0 ? fat[c] : m == 1 ? (fat[c] >> 8 | (c + 1 < D.nclus + 2 ? fat[c + 1] << 4 : sb[j] & 0xF0)) : c + 1 < D.nclus + 2 ? fat[c + 1] >> 4 : sb[j]; if (sb[j] != v) sb[j] = v, ch = 1; }
        if (ch && d_swrite(D.res + k * D.spf + i, 1, sb)) return -1; } return 0;
}
void d_mount(void) {
    u8 b[512]; static const u8 tries[] = { 5, 3, 9, 2, 4, 6 }; D.dos = D.guessed = D.nclus = 0; if (D.nsec < 12 || d_sread(0, 1, b)) return;
    if (le16(b + 11) == 512) { D.spc = b[13]; D.res = le16(b + 14); D.nfats = b[16]; D.rootents = le16(b + 17); D.spf = le16(b + 22); int tot = le16(b + 19); if (layout()) { if (tot > D.datasec) D.nclus = MIN((int)D.nclus, (tot - D.datasec) / D.spc); D.dos = 1; fatload(); return; } }
    for (int i = 0; i < 6; i++) { u8 c[3]; D.spc = 2; D.res = 1; D.nfats = 2; D.spf = tries[i]; D.rootents = 112; if (d_sread(1, 1, sb) || sb[0] < 0xF0 || sb[1] != 255 || sb[2] != 255) return; memcpy(c, sb, 3); if (d_sread(1 + D.spf, 1, sb) || memcmp(c, sb, 3) || !layout()) continue; D.dos = D.guessed = 1; if (!D.note[0]) strcpy(D.note, "The boot sector has no valid disk parameters; the standard layout was used."); fatload(); return; }
}
#define NEXT(c) (fat[c])
#define GOOD(c) ((c) >= 2 && (c) < D.nclus + 2)
static u32 csect(int c) { return D.datasec + (u32)(c - 2) * D.spc; }
static void freechain(int c) { int n = D.nclus; while (GOOD(c) && n--) { int x = fat[c]; if (fat[c]) D.freeclus++; fat[c] = 0; fatdirty = 1; c = x; } }
static int alloc(int n) {       /* one unbroken run if there is one; returns the first cluster */
    int run = 0, last = 0, first = 0; if (!n) return 0; if ((int)D.freeclus < n) return fail("There is not enough room on the disk."); fatdirty = 1; D.freeclus -= n;
    for (int c = 2; c < D.nclus + 2; c++) { run = fat[c] ? 0 : run + 1; if (run == n) { first = c - n + 1; for (int k = first; k < c; k++) fat[k] = k + 1; fat[c] = 0xFFF; return first; } }
    for (int c = 2; n; c++) if (!fat[c]) { if (last) fat[last] = c; else first = c; fat[c] = 0xFFF; last = c; n--; } return first;
}
u32 d_free(void) { return D.dos ? D.freeclus * D.clusbytes : 0; } u32 d_total(void) { return D.dos ? D.nclus * D.clusbytes : 0; }

/* ------------------------------------------------ folders and files */
typedef struct { int clus, i, n; u32 pos; u8 *p; u8 b[512]; } Dit;
static void dstart(Dit *d, int dir) { d->clus = dir; d->i = -1; d->n = D.nclus + 2; d->p = 0; }
static int dnext(Dit *d) {
    d->i++; if (!d->clus) { if (d->i >= D.rootents) return 0; d->pos = D.rootsec * 512u + d->i * 32; }
    else { int per = D.clusbytes / 32; if (d->i == per) { d->clus = fat[d->clus]; d->i = 0; if (!GOOD(d->clus) || !d->n--) return 0; } if (!GOOD(d->clus)) return 0; d->pos = csect(d->clus) * 512 + d->i * 32; }
    if (!(d->i & 15) && d_sread(d->pos / 512, 1, d->b)) return 0; d->p = d->b + (d->i & 15) * 32; return 1;
}
int d_list(int dir, Ent *e, int max, int del) {
    Dit d; int n = 0; if (!D.dos) return 0; for (dstart(&d, dir); n < max && dnext(&d);) { u8 *p = d.p; if (!p[0]) break; if (del ? p[0] != 0xE5 || (p[11] & 0xD8) : p[0] == 0xE5 || p[0] == '.' || (p[11] & 15) == 15 || (p[11] & 8)) continue; parse(p, d.pos, e); if (del) { e->name[0] = '?'; if (!e->name[1] && !e->size) continue; } e++; n++; } return n;
}
int d_find(int dir, const char *name, Ent *e) { Dit d; if (!D.dos) return 0; char a[14]; sf(a, "%.13s", name); upcase(a); for (dstart(&d, dir); dnext(&d);) { u8 *p = d.p; if (!p[0]) break; if (p[0] == 0xE5 || p[0] == '.' || (p[11] & 8)) continue; parse(p, d.pos, e); char b[14]; strcpy(b, e->name); upcase(b); if (!strcmp(a, b)) return 1; } return 0; }
s32 d_read(const Ent *e, u32 off, void *v, s32 n) {
    u8 *o = v; if (off >= e->size) return 0; if ((u32)n > e->size - off) n = e->size - off; s32 want = n; int c = e->clus; for (u32 k = off / D.clusbytes; k; k--) { if (!GOOD(c)) break; c = fat[c]; } u32 in = off % D.clusbytes;
    while (n > 0) {
        if (!GOOD(c)) return fail("%s is cut short: its cluster chain ends too early.", e->name); u32 s = csect(c) + in / 512, k; int i = in & 511;
        if (i || n < 512) { k = MIN(512 - i, n); if (d_sread(s, 1, sb)) return -1; memcpy(o, sb + i, k); in += k; if (in == D.clusbytes) in = 0, c = fat[c]; }
        else { int secs = D.spc - in / 512, c2 = c; while (fat[c2] == c2 + 1 && GOOD(c2 + 1) && secs < 60) secs += D.spc, c2++; secs = MIN(secs, n / 512); if (d_sread(s, secs, o)) return -1; k = secs * 512; in += k; while (in >= D.clusbytes) { in -= D.clusbytes; c = fat[c]; } }
        o += k; n -= k;
    } return want;
}
static u32 newslot(int dir) {       /* 0 when there is none */
    Dit d; int last = dir; for (dstart(&d, dir); dnext(&d);) { if (d.clus) last = d.clus; if (d.p[0] == 0xE5) return d.pos; if (!d.p[0]) { u32 r = d.pos; if (dnext(&d)) { if (d.p[0]) { d.p[0] = 0; d_swrite(d.pos / 512, 1, d.b); } } return r; } }
    if (!dir) { fail("The main folder is full (%d entries). Put files in a subfolder instead.", D.rootents); return 0; } int c = alloc(1); if (c < 0) return 0; fat[last] = c; memset(sb, 0, 512); for (int i = 0; i < D.spc; i++) d_swrite(csect(c) + i, 1, sb); return csect(c) * 512;
}
static int putent(u32 pos, const u8 *e) { if (d_sread(pos / 512, 1, sb)) return -1; memcpy(sb + (pos & 511), e, 32); return d_swrite(pos / 512, 1, sb); }
static int getent(u32 pos, u8 *e) { if (d_sread(pos / 512, 1, sb)) return -1; memcpy(e, sb + (pos & 511), 32); return 0; }
static int needdos(void) { return D.dos ? 0 : fail("This disk has no GEMDOS file system."); }
static int badname(const char *n) { return fail("\"%s\" is not a valid name.", n); }
s32 srcmem(void *ctx, u8 *b, s32 n) { u8 **p = ctx; memcpy(b, *p, n); *p += n; return n; }
int d_write(int dir, const char *name, Src src, void *ctx, u32 size, u16 date, u16 time, int attr) {
    Ent e; u8 x[32]; u32 slot; int old = 0; if (needdos()) return -1; if (!nameok(name)) return badname(name); int n = (size + D.clusbytes - 1) / D.clusbytes, have = D.freeclus;
    if (d_find(dir, name, &e)) { if (isdir(&e)) return fail("There is already a folder called %s.", name); old = 1; for (int c = e.clus, k = D.nclus; GOOD(c) && k--; c = fat[c]) have++; if (!attr) attr = e.attr; } if (have < n) return fail("There is not enough room on the disk for %s.", name);
    if (old) { freechain(e.clus); slot = e.pos; } else if (!(slot = newslot(dir))) { fatsave(); return -1; } int c0 = alloc(n); if (c0 < 0) { fatsave(); return -1; }
    u32 left = size; int r = 0; for (int c = c0; left && !r;) { int k = D.spc; while (fat[c] == c + 1 && (k + D.spc) * 512 <= (int)sizeof cb) k += D.spc, c++; u32 m = MIN(left, (u32)k * 512); memset(cb, 0, k * 512); if (src(ctx, cb, m) != (s32)m) { r = fail("%s could not be read.", name); break; } r = d_swrite(csect(c) + D.spc - k, k, cb); left -= m; c = fat[c]; }
    if (r) { char keep[200]; strcpy(keep, errmsg); freechain(c0); if (old) { getent(slot, x); x[0] = 0xE5; putent(slot, x); } fatsave(); strcpy(errmsg, keep); return -1; }
    memset(x, 0, 32); packname(name, x); x[11] = attr; wle16(x + 22, time); wle16(x + 24, date); wle16(x + 26, c0); wle32(x + 28, size); r = putent(slot, x); return fatsave() | r;
}
int d_mkdir(int dir, const char *name, u16 date, u16 time) {
    Ent e; u8 x[32]; if (needdos()) return -1; if (!nameok(name)) return badname(name); if (d_find(dir, name, &e)) return fail("%s already exists.", name); if (!D.freeclus) return fail("There is not enough room on the disk."); u32 slot = newslot(dir); if (!slot) return -1; int c = alloc(1); if (c < 0) { fatsave(); return -1; }
    memset(sb, 0, 512); for (int i = D.spc - 1; i >= 0; i--) { if (!i) for (int k = 0; k < 2; k++) { u8 *p = sb + k * 32; packname(k ? ".." : ".", p); p[11] = 16; wle16(p + 22, time); wle16(p + 24, date); wle16(p + 26, k ? dir : c); } d_swrite(csect(c) + i, 1, sb); }
    memset(x, 0, 32); packname(name, x); x[11] = 16; wle16(x + 22, time); wle16(x + 24, date); wle16(x + 26, c); if (putent(slot, x) | fatsave()) return -1; return c;
}
static void freetree(int dir, int depth) { Dit d; Ent e; if (depth > 12) return; for (dstart(&d, dir); dnext(&d);) { u8 *p = d.p; if (!p[0]) break; if (p[0] == 0xE5 || p[0] == '.' || (p[11] & 8)) continue; parse(p, d.pos, &e); if (isdir(&e) && GOOD(e.clus)) freetree(e.clus, depth + 1); freechain(e.clus); } }
int d_remove(const Ent *e) { u8 x[32]; if (isdir(e) && GOOD(e->clus)) freetree(e->clus, 0); freechain(e->clus); if (getent(e->pos, x)) return -1; x[0] = 0xE5; return putent(e->pos, x) | fatsave(); }
int d_rename(int dir, const Ent *e, const char *n) { Ent x; u8 b[32]; if (!nameok(n)) return badname(n); if (d_find(dir, n, &x) && x.pos != e->pos) return fail("%s already exists.", n); getent(e->pos, b); packname(n, b); return putent(e->pos, b); }
int d_parent(int dir) { if (!dir || d_sread(csect(dir), 1, sb) || sb[32] != '.' || sb[33] != '.') return 0; return le16(sb + 32 + 26); }
int d_move(const Ent *e, int to) {
    Ent x; u8 b[32]; if (isdir(e)) for (int c = to, n = 20; c && n--; c = d_parent(c)) if (c == e->clus) return fail("A folder cannot be moved into itself."); if (d_find(to, e->name, &x)) return x.pos == e->pos ? 0 : fail("%s already exists in that folder.", e->name);
    u32 s = newslot(to); if (!s) return -1; getent(e->pos, b); if (putent(s, b)) return -1; b[0] = 0xE5; putent(e->pos, b); if (isdir(e)) { u32 q = csect(e->clus); d_sread(q, 1, sb); wle16(sb + 32 + 26, to); d_swrite(q, 1, sb); } return fatsave();
}
int d_attr(const Ent *e, int a) { u8 b[32]; if (getent(e->pos, b)) return -1; b[11] = (b[11] & 0x18) | (a & ~0x18); return putent(e->pos, b); }
int d_undelete(int dir, const Ent *e, int first) {
    char n[14]; Ent x; u8 b[32]; strcpy(n, e->name); n[0] = first; if (!nameok(n)) return badname(n); if (d_find(dir, n, &x)) return fail("%s already exists.", n); int need = (e->size + D.clusbytes - 1) / D.clusbytes, last = 0;
    if (need) { int k = need, c; if (!GOOD(e->clus) || fat[e->clus]) return fail("The space %s used has been overwritten.", n); for (c = e->clus; GOOD(c) && k; c++) k -= !fat[c]; if (k) return fail("Part of %s has been overwritten.", n); for (c = e->clus, k = need; k; c++) if (!fat[c]) { if (last) fat[last] = c; fat[c] = 0xFFF; last = c; k--; D.freeclus--; } fatdirty = 1; }
    getent(e->pos, b); packname(n, b); return putent(e->pos, b) | fatsave();
}
void d_label(char *o) { Dit d; Ent e; *o = 0; if (!D.dos) return; for (dstart(&d, 0); dnext(&d);) { if (!d.p[0]) return; if (d.p[0] != 0xE5 && (d.p[11] & 8) && (d.p[11] & 15) != 15) { parse(d.p, d.pos, &e); strcpy(o, e.name); return; } } }
int d_setlabel(const char *s) {
    u8 x[32]; u16 da, ti; if (needdos()) return -1; { Dit d; for (dstart(&d, 0); dnext(&d);) { if (!d.p[0]) break; if (d.p[0] != 0xE5 && (d.p[11] & 8) && (d.p[11] & 15) != 15) { d.p[0] = 0xE5; d_swrite(d.pos / 512, 1, d.b); } } } if (!*s) return 0;
    memset(x, 0, 32); memset(x, ' ', 11); for (int i = 0; s[i] && i < 11; i++) { u8 c = s[i]; if (c >= 'a' && c <= 'z') c -= 32; x[i] = c != ' ' && c != '.' && badch(c) ? '_' : c; } x[11] = 8; now(&da, &ti); wle16(x + 22, ti); wle16(x + 24, da); u32 p = newslot(0); return p ? putent(p, x) : -1;
}

/* ------------------------------------------------ format, check, boot sector */
int d_format(const char *label) {
    u8 b[512]; u16 da, ti; int hd = D.spt >= 18, media = hd ? 0xF0 : D.sides == 1 ? 0xF8 : 0xF9; u32 r; now(&da, &ti); r = (u32)da << 16 ^ ti * 40503u ^ (D.nsec << 7); memset(b, 0, 512); b[0] = 0xEB; b[1] = 0x34; b[2] = 0x90; memcpy(b + 3, "TjLaZ", 5); b[8] = r; b[9] = r >> 8; b[10] = r >> 16;
    wle16(b + 11, 512); b[13] = 2; wle16(b + 14, 1); b[16] = 2; wle16(b + 17, hd ? 224 : 112); wle16(b + 19, D.nsec); b[21] = media; wle16(b + 22, 5); wle16(b + 24, D.spt); wle16(b + 26, D.sides); if (d_bootsum(b) == 0x1234) b[511] ^= 1; if (d_swrite(0, 1, b)) return -1;
    memset(b, 0, 512); b[0] = media; b[1] = b[2] = 255; if (d_swrite(1, 1, b) | d_swrite(6, 1, b)) return -1; d_mount(); if (!D.dos) return fail("The disk could not be formatted."); return *label ? d_setlabel(label) : 0;
}
static u8 used[520]; static void (*say)(const char *); static int probs, nfiles, nfolders, crossed;
static void problem(const char *p, const char *w) { char b[160]; sf(b, "%s%s%s", p, *p ? ": " : "", w); probs++; if (say) say(b); }
static void chk(int dir, const char *path, int depth) {
    Dit d; Ent e; char b[100], w[60]; if (depth > 10) return;
    for (dstart(&d, dir); dnext(&d);) { u8 *p = d.p; if (!p[0]) break; if (p[0] == 0xE5 || p[0] == '.' || (p[11] & 15) == 15 || (p[11] & 8)) continue; parse(p, d.pos, &e); sf(b, "%.80s%s", path, e.name); if (isdir(&e)) nfolders++; else nfiles++; int c = e.clus, n = 0, bad = 0;
        if (c && !GOOD(c)) { problem(b, "starts outside the disk"); continue; } if (!c) { if (e.size) problem(b, "has a size but no data"); continue; }
        while (GOOD(c)) { if (used[c >> 3] >> (c & 7) & 1) { problem(b, "shares clusters with another file, or loops"); crossed = bad = 1; break; } used[c >> 3] |= 1 << (c & 7); n++; int x = fat[c]; if (x < 2 || (x >= D.nclus + 2 && x < 0xFF0)) { problem(b, "its chain is broken"); bad = 1; break; } c = x; }
        int need = (e.size + D.clusbytes - 1) / D.clusbytes; if (!isdir(&e) && n < need && !bad) { sf(w, "is cut short (%d of %d clusters)", n, need); problem(b, w); } if (isdir(&e) && GOOD(e.clus) && !bad) { strcat(b, "\\"); chk(e.clus, b, depth + 1); } }
}
int d_check(void (*line)(const char *), int fix) {
    char b[100]; int lost = 0, bad = 0, differ = 0; say = line; probs = nfiles = nfolders = crossed = 0; if (!D.dos) { problem("", "No GEMDOS file system. Many games are like this."); return probs; } memset(used, 0, sizeof used); chk(0, "", 0);
    for (int c = 2; c < D.nclus + 2; c++) { int v = fat[c]; if (v >= 0xFF0 && v <= 0xFF7) bad++; else if (v && !(used[c >> 3] >> (c & 7) & 1)) { lost++; if (fix) fat[c] = 0, fatdirty = 1, D.freeclus++; } }
    if (lost) { sf(b, "%d lost cluster(s): used space that belongs to no file", lost); problem("", b); } if (bad && line) { sf(b, "%d cluster(s) are marked as bad", bad); line(b); }
    if (D.nfats == 2) for (int i = 0; i < D.spf && !differ; i++) { u8 x[512]; d_sread(D.res + i, 1, x); d_sread(D.res + D.spf + i, 1, sb); differ = memcmp(x, sb, 512) != 0; } if (differ) { problem("", "The two copies of the FAT are different"); if (fix) { for (int i = 0; i < D.spf; i++) { d_sread(D.res + D.spf + i, 1, sb); d_swrite(D.res + i, 1, sb); } } }
    if (fix) fatsave(); if (line) { sf(b, "%d file(s), %d folder(s), %u bytes free", nfiles, nfolders, d_free()); line(b); } return probs;
}
unsigned d_bootsum(const u8 *b) { u32 s = 0; for (int i = 0; i < 512; i += 2) s += be16(b + i); return s & 0xFFFF; }
int d_bootexec(int on) { u8 b[512]; if (d_sread(0, 1, b)) return -1; unsigned s = d_bootsum(b); if (on < 0) return s == 0x1234; if (on) wbe16(b + 510, 0x1234 - (s - be16(b + 510))); else if (s == 0x1234) b[511] ^= 1; return d_swrite(0, 1, b); }
int d_bootclean(void) { u8 b[512]; d_sread(0, 1, b); b[0] = 0xEB; b[1] = 0x34; b[2] = 0x90; memset(b + 30, 0, 482); if (d_bootsum(b) == 0x1234) b[511] ^= 1; return d_swrite(0, 1, b); }
int d_bootmsg(const char *t, int clear, int wait) {
    u8 b[512]; int n = 30, fix; if (d_sread(0, 1, b)) return -1; memset(b + 30, 0, 482); static const u16 pr[] = { 0x3F3C, 9, 0x4E41, 0x5C8F }, wa[] = { 0x3F3C, 7, 0x4E41, 0x548F }; wbe16(b + n, 0x487A); fix = n + 2; n += 4; for (int i = 0; i < 4; i++, n += 2) wbe16(b + n, pr[i]); if (wait) for (int i = 0; i < 4; i++, n += 2) wbe16(b + n, wa[i]); wbe16(b + n, 0x4E75); n += 2; wbe16(b + fix, n - fix);
    if (clear) b[n++] = 27, b[n++] = 'E'; b[n++] = 27; b[n++] = 'v'; for (; *t; t++) { if (n > 506) return fail("The message is too long for the boot sector."); if (*t == '\n') b[n++] = 13; b[n++] = *t; } b[n] = 0; b[0] = 0x60; b[1] = 0x1C; b[510] = b[511] = 0; wbe16(b + 510, 0x1234 - d_bootsum(b)); return d_swrite(0, 1, b);
}
