/* Making Pack-Ice files and ZIPs - by TjLaZer 2026 */
#include "zip.h"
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
/* ------------------------------------------------ deflate */
static const u16 LB[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 }, DB[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
static const u8 LX[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 }, DX[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };
static u32 bbuf; static int bcnt; static void pb(u32 v, int n) { bbuf |= v << bcnt; bcnt += n; while (bcnt >= 8) { if (on < om) O[on] = bbuf; on++; bbuf >>= 8; bcnt -= 8; } }
/* code lengths for the frequencies f, at most lim bits; codes come out bit-reversed */
static void codes(const u16 *f, int n, int lim, u8 *len, u16 *code) {
    static u16 sy[288]; static u32 w[576]; static s16 par[576]; int k = 0, num[33]; memset(len, 0, n); for (int i = 0; i < n; i++) if (f[i]) sy[k++] = i; if (!k) sy[k++] = 0; if (k == 1) sy[k++] = sy[0] ? 0 : 1; for (int g = k / 2; g; g /= 2) for (int i = g; i < k; i++) { int t = sy[i], j = i; for (; j >= g && f[sy[j - g]] > f[t]; j -= g) sy[j] = sy[j - g]; sy[j] = t; }
    for (int i = 0; i < k; i++) w[i] = f[sy[i]]; int a = 0, b = k, e = k; while (e < 2 * k - 1) { int x[2]; for (int t = 0; t < 2; t++) x[t] = a < k && (b >= e || w[a] <= w[b]) ? a++ : b++; w[e] = w[x[0]] + w[x[1]]; par[x[0]] = par[x[1]] = e; e++; } memset(num, 0, sizeof num); w[e - 1] = 0; for (int i = e - 2; i >= 0; i--) { w[i] = w[par[i]] + 1; if (i < k) num[MIN(w[i], 32u)]++; }
    for (int i = lim + 1; i < 33; i++) num[lim] += num[i], num[i] = 0; u32 tot = 0; for (int i = lim; i; i--) tot += (u32)num[i] << (lim - i); while (tot != 1u << lim) { num[lim]--; for (int i = lim - 1; i; i--) if (num[i]) { num[i]--; num[i + 1] += 2; break; } tot--; }
    int q = 0; for (int i = lim; i; i--) for (int j = num[i]; j; j--) len[sy[q++]] = i; u16 nx[17]; int c = 0; for (int i = 1; i <= lim; i++) { nx[i] = c; c = (c + num[i]) << 1; } for (int i = 0; i < n; i++) if (len[i]) { int v = nx[len[i]]++, o = 0; for (int j = 0; j < len[i]; j++) o = o << 1 | (v >> j & 1); code[i] = o; }
}
#define TK 8192
static u32 *tk; static int tn; static u16 fl[288], fd[32], cl_[288], cd_[32], cc[19]; static u8 ll[320], dl[32], xl[19];
static int lsym(u32 l) { int s = 0; while (s < 28 && LB[s + 1] <= l) s++; return s; } static int dsym(u32 d) { int s = 0, b = 16; while (b) { if (s + b < 30 && DB[s + b] <= d) s += b; b >>= 1; } return s; }
static void block(int last) {
    fl[256]++; codes(fl, 286, 15, ll, cl_); codes(fd, 30, 15, dl, cd_); int nl = 286, nd = 30, k = 0; while (nl > 257 && !ll[nl - 1]) nl--; while (nd > 1 && !dl[nd - 1]) nd--; static u8 a[320], rs[320], rx[320]; u16 f[19]; memset(f, 0, sizeof f); memcpy(a, ll, nl); memcpy(a + nl, dl, nd);
    for (int i = 0; i < nl + nd;) { int v = a[i], r = 1; while (i + r < nl + nd && a[i + r] == v) r++; i += r; if (!v) { while (r >= 11) { int m = MIN(r, 138); rs[k] = 18; rx[k++] = m - 11; r -= m; } if (r >= 3) rs[k] = 17, rx[k++] = r - 3, r = 0; } else { rs[k++] = v; r--; while (r >= 3) { int m = MIN(r, 6); rs[k] = 16; rx[k++] = m - 3; r -= m; } } while (r-- > 0) rs[k++] = v; } for (int i = 0; i < k; i++) f[rs[i]]++; codes(f, 19, 7, xl, cc);
    static const u8 OR[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 }; int nx = 19; while (nx > 4 && !xl[OR[nx - 1]]) nx--; pb(last | 4, 3); pb(nl - 257, 5); pb(nd - 1, 5); pb(nx - 4, 4); for (int i = 0; i < nx; i++) pb(xl[OR[i]], 3); for (int i = 0; i < k; i++) { pb(cc[rs[i]], xl[rs[i]]); if (rs[i] == 16) pb(rx[i], 2); else if (rs[i] == 17) pb(rx[i], 3); else if (rs[i] == 18) pb(rx[i], 7); }
    for (int i = 0; i < tn; i++) { u32 t = tk[i], l = t & 511, d = t >> 16; if (!d) { pb(cl_[l], ll[l]); continue; } int s = lsym(l); pb(cl_[257 + s], ll[257 + s]); if (LX[s]) pb(l - LB[s], LX[s]); s = dsym(d); pb(cd_[s], dl[s]); if (DX[s]) pb(d - DB[s], DX[s]); } pb(cl_[256], ll[256]); tn = 0; memset(fl, 0, sizeof fl); memset(fd, 0, sizeof fd);
}
static u32 *zh; static u16 *zp; static u32 zw;
#define ZH(p) (((p)[0] << 4 ^ (p)[1] << 2 ^ (p)[2]) & 4095)
static const u8 *zs; static u32 zn_; static void zins(u32 i) { if (i + 2 < zn_) { int h = ZH(zs + i); u32 d = zh[h] ? i + 1 - zh[h] : 0; zp[i & (zw - 1)] = d < zw ? d : 0; zh[h] = i + 1; } }
static u32 zbest(u32 i, u32 *bd) { u32 b = 2, m = MIN(zn_ - i, 258u); int tr = 32; if (i + 2 >= zn_) return 0; u32 c = zh[ZH(zs + i)]; if (!c) return 0; c--; const u8 *p = zs + i; while (tr-- && i - c < zw) { const u8 *a = zs + c; if (b < m && a[b] == p[b] && a[0] == p[0]) { u32 l = 0; while (l < m && a[l] == p[l]) l++; if (l > b && !(l == 3 && i - c > 4096)) { b = l; *bd = i - c; if (l >= 128) break; } } u32 k = zp[c & (zw - 1)]; if (!k || k > c) break; c -= k; } return b > 2 ? b : 0; }
static int deflate(const u8 *d, u32 n) { /* into O, on bytes; -1 stopped, 1 not smaller */
    zs = d; zn_ = n; memset(zh, 0, 4096 * 4); on = bbuf = bcnt = tn = 0; om = n; memset(fl, 0, sizeof fl); memset(fd, 0, sizeof fd); u32 i = 0; while (i < n) { if (progress && !(i & 255) && progress("Zipping", i, n)) return fail("Stopped."); if (on >= om) return 1; u32 b = 0, b2, q = 0, l = zbest(i, &b); zins(i); if (l && l < 32 && i + 1 < n && zbest(i + 1, &b2) > l) l = 0; (void)q; if (l) { tk[tn++] = b << 16 | l; fl[257 + lsym(l)]++; fd[dsym(b)]++; i++; l--; while (l--) zins(i++); } else { fl[d[i]]++; tk[tn++] = d[i++]; } if (tn == TK) block(0); } block(1); if (bcnt) pb(0, 8 - bcnt); return on >= n;
}
static u32 crct[256]; static u32 crc(const u8 *d, u32 n) { if (!crct[1]) for (int i = 0; i < 256; i++) { u32 c = i; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1; crct[i] = c; } u32 c = ~0u; while (n--) c = crct[(c ^ *d++) & 255] ^ c >> 8; return ~c; }
static int zf; static u8 *cdir; static u32 cdn, cdm; u32 zip_size; int zip_count;
static void zfree(void) { m_free(tk); m_free(zp); m_free(zh); m_free(cdir); tk = 0; zp = 0; zh = 0; cdir = 0; }
int zip_begin(int h) { zf = h; zip_size = cdn = 0; zip_count = 0; cdm = 40000; tk = m_get(TK * 4); zh = m_get(4096 * 4); cdir = m_get(cdm); for (zw = 32768; zw >= 4096 && !(zp = m_get(zw * 2)); ) zw /= 2; if (!tk || !zh || !cdir || !zp) { zfree(); return mem(); } return 0; }
static int zw_(const void *b, u32 n) { if (!n) return 0; zip_size += n; return f_write(zf, b, n) == (s32)n ? 0 : fail("The ZIP could not be written. Is the drive full?"); }
int zip_add(const char *name, const u8 *d, u32 n, u16 date, u16 time, int folder) {
    u8 h[46]; int nl = strlen(name), m = 0, r; u32 c = crc(d, n), z = n; if (cdn + 46 + nl > cdm) return fail("There are too many files for one ZIP."); O = 0; if (n > 32 && (O = m_get(n + 8))) { r = deflate(d, n); if (r < 0) { m_free(O); return -1; } if (!r) m = 8, z = on; }
    memset(h, 0, 46); wle32(h, 0x04034B50); wle16(h + 4, m ? 20 : 10); wle16(h + 8, m); wle16(h + 10, time); wle16(h + 12, date); wle32(h + 14, c); wle32(h + 18, z); wle32(h + 22, n); wle16(h + 26, nl); u8 *q = cdir + cdn; memset(q, 0, 46); wle32(q, 0x02014B50); wle16(q + 4, 20); memcpy(q + 6, h + 4, 26); wle32(q + 38, folder ? 16 : 0); wle32(q + 42, zip_size); memcpy(q + 46, name, nl); cdn += 46 + nl; zip_count++; r = zw_(h, 30) || zw_(name, nl) || zw_(m ? O : d, z) ? -1 : 0; m_free(O); return r;
}
int zip_end(void) { u8 e[22]; memset(e, 0, 22); wle32(e, 0x06054B50); wle16(e + 8, zip_count); wle16(e + 10, zip_count); wle32(e + 12, cdn); wle32(e + 16, zip_size); int r = zw_(cdir, cdn) || zw_(e, 22) ? -1 : 0; zfree(); return r; }
