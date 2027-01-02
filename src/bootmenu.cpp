#include "bootmenu.h"
#include "st/stview.h"
#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>
static const char* const WHERE[] = { "\\AUTO\\MENU.PRG", "\\MENU.PRG" };
static void put(char* d, const std::string& s, size_t n) { memset(d, 0, n + 1); memcpy(d, s.data(), std::min(n, s.size())); }
static void swap16(u16* p, int n) { for (; n--; p++) *p = be16((u8*)p); }
bool runsOnSt(const std::string& n) { std::string x = extOf(n); return x == "PRG" || x == "TOS" || x == "TTP" || x == "APP"; }
int mixColor(int a, int b, int k, int n) { int o = 0; for (int s = 0; s < 12; s += 4) { int x = a >> s & 7, y = b >> s & 7; o |= ((x * (n - k) + y * k + n / 2) / n) << s; } return o; }
static void scan(const Disk& d, unsigned dir, const std::string& pre, int lev, bool pics, std::vector<std::string>& o) {
    for (auto& e : d.list(dir)) {
        if (pre.size() >= 40 || e.name[0] == '.' || e.attr & 8) continue;
        if (e.isDir()) { if (lev < 4 && (lev || pics || e.name != "AUTO")) scan(d, e.cluster, pre + e.name + "\\", lev + 1, pics, o); }
        else if (o.size() < 200 && (pics ? (std::string(" PI1 PI2 PI3 PC1 PC2 PC3 NEO SPU SPC TNY TN1 TN2 TN3 IFF LBM IMG CA1 CA2 CA3 ").find(" " + extOf(e.name) + " ") != std::string::npos) : runsOnSt(e.name) && e.name != "MENU.PRG")) o.push_back(pre + e.name);
    }
}
std::vector<std::string> programsOn(const Disk& d) { std::vector<std::string> o; if (d.dos) scan(d, 0, "\\", 0, false, o); return o; }
std::vector<std::string> picturesOn(const Disk& d) { std::vector<std::string> o; if (d.dos) scan(d, 0, "\\", 0, true, o); return o; }
bool findPath(const Disk& d, const std::string& path, DirEnt& e) {
    unsigned dir = 0; size_t p = 0; for (;;) { while (p < path.size() && path[p] == '\\') p++; size_t q = path.find('\\', p); if (!d.find(dir, path.substr(p, q == std::string::npos ? q : q - p), e)) return false; if (q == std::string::npos) return true; if (!e.isDir()) return false; dir = e.cluster; p = q; }
}
static std::string fileName(const std::string& path) { return path.substr(path.find_last_of('\\') + 1); }
static std::string plainName(const std::string& path) { std::string s = fileName(path); s = s.substr(0, s.find('.')); for (auto& ch : s) if (ch == '_') ch = ' '; return s.substr(0, LABELN); }

BootMenu::BootMenu() { memset(&c, 0, sizeof c); memcpy(c.magic, MMAGIC, 16); c.cols = 2; c.speed = 2; c.tfont = 1; c.teff = 4; c.tsize = 1; c.letters = 1; theme(0); put(c.title, "GAMES", 40); put(c.foot, "Letter, or arrows + Return/fire", 40); }
void BootMenu::theme(int t) { const Theme& q = TH[t]; c.theme = t; c.bg = q.bg; c.alt = q.alt; c.nband = q.nband; memcpy(c.col, q.col, sizeof c.col); memcpy(c.band, q.band, sizeof c.band); own = false; }
bool BootMenu::sameTheme() const { return c.theme < NTHEME && !memcmp(c.col, TH[c.theme].col, sizeof c.col) && c.bg == TH[c.theme].bg; }
void BootMenu::bands() {
    if (c.bg != 1 && c.bg != 2) { c.nband = 0; return; } if (c.nband) return;      // kept until the background or its colors change
    c.nband = 16; for (int i = 0; i < 16; i++) c.band[i] = mixColor(c.col[K_BG], c.col[K_BG2], std::min(30, c.bg == 1 ? i * 2 : i < 8 ? i * 4 : (16 - i) * 4), 30);
}
void BootMenu::background(int bg) {
    c.pic = 0; if (c.bg == bg) return; c.bg = bg; c.nband = 0; if (TH[c.theme].bg == bg && !own) theme(c.theme); else own = true;
    if (own && bg && bg != 3 && c.col[K_BG] == c.col[K_BG2]) c.col[K_BG2] = mixColor(c.col[K_BG], 0x777, 1, 3);
}
void BootMenu::name(int i, std::string s) { while (!s.empty() && s.back() == ' ') s.pop_back(); put(c.it[i].label, s.empty() ? plainName(c.it[i].path) : s, LABELN); }
void BootMenu::move(int a, int b) { if (a < 0 || b < 0 || a >= c.n || b >= c.n) return; auto t = c.it[a]; if (a < b) memmove(&c.it[a], &c.it[a + 1], (b - a) * sizeof t); else memmove(&c.it[b + 1], &c.it[b], (a - b) * sizeof t); c.it[b] = t; }
void BootMenu::games(const std::vector<std::string>& paths) {
    MCfg o = c; std::vector<std::string> left = paths; c.n = 0; memset(c.it, 0, sizeof c.it); for (int i = 0; i < o.n; i++) { auto f = std::find(left.begin(), left.end(), o.it[i].path); if (f != left.end()) { c.it[c.n++] = o.it[i]; left.erase(f); } }
    for (auto& p : left) if (c.n < MITEMS) { put(c.it[c.n].path, p, 61); c.n++; name(c.n - 1, ""); }
}
void BootMenu::fill(const Disk& d) { games(programsOn(d)); sort(c.all == 1 ? 3 : 1, d); }
void BootMenu::sort(int how, const Disk& d) {
    std::vector<std::string> g; if (how == 3) g = programsOn(d); auto at = [&](const char* p) { return std::find(g.begin(), g.end(), p) - g.begin(); };
    std::stable_sort(c.it, c.it + c.n, [&](const auto& a, const auto& b) { if (how == 3) return at(a.path) < at(b.path); std::string x = upper(a.label), y = upper(b.label); return how == 2 ? y < x : x < y; });
}
static long settingsAt(const Bytes& b) { for (size_t k = 28; k + offsetof(OCfg, text) <= b.size(); k += 2) if (!memcmp(&b[k], MMAGIC, 15)) return (long)k; return -1; }
static void tidy(MCfg& c) {     // from the byte order of the ST; a damaged one must not hurt
    swap16(c.col, NCOL); swap16(c.band, 16); c.preview = c.blob = 0; c.title[40] = c.sub[40] = c.foot[40] = c.text[TEXTN] = 0; c.n = std::min<int>(c.n, MITEMS); for (auto& q : c.it) q.label[LABELN] = q.path[61] = 0;
    if (c.theme >= NTHEME) c.theme = 0; if (c.tfont > 4) c.tfont = 1; if (c.ifont > 4) c.ifont = 0; if (c.tsize > 3) c.tsize = 0; if (c.isize > 3) c.isize = 0; if (c.nband > 16) c.nband = 16; if (c.bg > 4) c.bg = 0; if (c.scr >> 4 > 3) c.scr &= 15; if (c.tstyle > 5) c.tstyle = 0; if (c.istyle > 5) c.istyle = 0; if (c.teff > 4) c.teff = 0; if (c.ieff > 4) c.ieff = 0; if (c.sel > 2) c.sel = 0;
}
bool BootMenu::load(const Disk& d) {
    for (int i = 0; i < 2; i++) {
        DirEnt x; if (!findPath(d, WHERE[i], x)) continue; Bytes b = d.read(x); long k = settingsAt(b); if (k < 0) continue; int v = b[k + 15]; size_t room = b.size() - k;
        if (v == '3' && room >= sizeof c) memcpy(&c, &b[k], sizeof c);
        else { static OCfg o; memset(&o, 0, sizeof o); memcpy(&o, &b[k], std::min(room, sizeof o)); if (v == '1' || room < sizeof o) memset(o.text, 0, sizeof o.text); memset(&c, 0, sizeof c); memcpy(&c, &o, offsetof(OCfg, old)); for (int j = 0; j < MITEMS; j++) { o.it[j].label[29] = 0; put(c.it[j].label, o.it[j].label, 29); memcpy(c.it[j].path, o.it[j].path, 62); }
            std::string t; if (v == '2') t = o.text; else { for (auto& l : o.old) { l[63] = 0; t += l; } while (!t.empty() && t.back() == ' ') t.pop_back(); if (c.all == 1) c.all = 2; } put(c.text, t, TEXTN); c.magic[15] = '3'; }
        tidy(c);
        desktop = i; own = !sameTheme(); if (c.pic) { c.pic = 0; if (findPath(d, i ? "\\MENU.PIC" : "\\AUTO\\MENU.PIC", x) && x.size == 32032) { pic = d.read(x); c.pic = pic.size() == 32032; } } if (c.all) fill(d); return true;
    }
    std::string l = d.label(); if (!l.empty()) put(c.title, l, 40); games(programsOn(d)); return false;
}
Bytes BootMenu::file() const { MCfg s = c; s.preview = desktop; s.blob = 0; swap16(s.col, NCOL); swap16(s.band, 16); Bytes o((u8*)&s, (u8*)&s + sizeof s); if (c.pic) o.insert(o.end(), pic.begin(), pic.end()); return o; }
void BootMenu::fromFile(const Bytes& b, const Disk& d) {
    if (b.size() < sizeof c || memcmp(&b[0], MMAGIC, 16)) throw Err("This is not a menu that was saved with ST Disk Manager."); MCfg o = c; memcpy(&c, &b[0], sizeof c); desktop = c.preview; tidy(c); c.n = o.n; memcpy(c.it, o.it, sizeof c.it);
    if (c.pic) { if (b.size() >= sizeof c + 32032) pic.assign(b.begin() + sizeof c, b.begin() + sizeof c + 32032); else c.pic = 0; } own = !sameTheme(); if (!c.all) c.all = o.all; else if (c.all != o.all) fill(d);
}
Bytes BootMenu::program() {
    bands(); u32 raw, at, bn; const char* n; const u8* m = stmake_menu(&raw, &at); u8* blob = stmake_blob(&c, &bn, &n); note = n ? n : "";
    u32 pd = be32(m + 2) + be32(m + 6), bss = bn ? be32(m + 10) : 0; Bytes o(m, m + 28 + pd); MCfg s = c; s.blob = bn != 0; s.preview = 0; swap16(s.col, NCOL); swap16(s.band, 16); memcpy(&o[at], &s, sizeof s);
    if (bn) { stmake_swap(blob, bn); o.resize(o.size() + bss); o.insert(o.end(), blob, blob + bn); wbe32(&o[6], be32(&o[6]) + bss + bn); wbe32(&o[10], 0); } free(blob); o.insert(o.end(), m + 28 + pd, m + raw); return o;
}
void BootMenu::begin(const MCfg* other) { bands(); u32 bn; const char* n; const MCfg* q = other ? other : &c; u8* blob = stmake_blob(q, &bn, &n); if (!other) note = n ? n : ""; Bytes p = pic; if (p.size() == 32032) swap16((u16*)&p[0], 16016); stv_begin(q, blob, bn, p.size() == 32032 ? (u16*)&p[0] : nullptr); free(blob); }
void BootMenu::save(Disk& d, uint16_t date, uint16_t time) {
    if (!c.n && !c.all) throw Err("Choose some games first."); Bytes b = program(); DirEnt x; Disk was = d;
    try {
        for (int i = 0; i < 2; i++) if (findPath(d, WHERE[i], x) && settingsAt(d.read(x)) >= 0) { d.remove(x); if (findPath(d, i ? "\\MENU.PIC" : "\\AUTO\\MENU.PIC", x) && x.size == 32032) d.remove(x); }
        unsigned to = 0; if (!desktop) { if (d.find(0, "AUTO", x)) { if (!x.isDir()) throw Err("There is a file called AUTO on this disk, so the AUTO folder cannot be made."); to = x.cluster; } else to = d.mkdir(0, "AUTO", date, time); }
        if (d.find(to, "MENU.PRG", x)) throw Err("There is another program called MENU.PRG in that place. Rename it first."); d.write(to, "MENU.PRG", b, date, time); if (c.pic && pic.size() == 32032) { if (d.find(to, "MENU.PIC", x)) d.remove(x); d.write(to, "MENU.PIC", pic, date, time); }
    } catch (...) { d = was; throw; }
}
int menuFollow(Disk& d, const std::string& from, const std::string& to) {
    int all = 0; for (int i = 0; i < 2; i++) {
        DirEnt x, a; if (!findPath(d, WHERE[i], x)) continue; Bytes b = d.read(x); long k = settingsAt(b); if (k < 0) continue; bool v3 = b[k + 15] > '2' && k + sizeof(MCfg) <= b.size(); MCfg* c = (MCfg*)&b[k]; int f = 0;
        for (int j = 0; j < c->n && j < MITEMS; j++) { char* t = v3 ? c->it[j].path : ((OCfg*)c)->it[j].path; std::string s(t, strnlen(t, 61)); if (s.compare(0, from.size(), from) || (s.size() > from.size() && s[from.size()] != '\\') || s.size() - from.size() + to.size() > 61) continue; put(t, to + s.substr(from.size()), 61); f++; }
        if (f) { unsigned dir = !i && d.find(0, "AUTO", a) ? a.cluster : 0; Disk was = d; try { d.remove(x); d.write(dir, "MENU.PRG", b, x.date, x.time, x.attr); } catch (...) { d = was; throw; } all += f; }
    } return all;
}
// The menu's letters use the other 8 colors. Picks the 8 that are worst covered, moves them to the middle of what they stand for, then spreads the error
Bytes pictureTo8(const std::vector<uint32_t>& px) {
    std::vector<u32> hist(512); for (u32 c : px) hist[(c >> 21 & 7) << 6 | (c >> 13 & 7) << 3 | (c >> 5 & 7)]++; float pal[8][3]; int nc = 0;
    auto lev = [](int i, int k) { return (float)(k == 0 ? i >> 6 : k == 1 ? i >> 3 & 7 : i & 7); }; auto dist = [&](const float* p, float r, float g, float b) { float x = p[0] - r, y = p[1] - g, z = p[2] - b; return x * x * 3 + y * y * 5 + z * z * 2; };
    for (; nc < 8; nc++) { double best = 0; int w = -1; for (int i = 0; i < 512; i++) if (hist[i]) { double m = 24; for (int k = 0; k < nc; k++) m = std::min<double>(m, dist(pal[k], lev(i, 0), lev(i, 1), lev(i, 2))); double s = hist[i] * m; if (s > best) best = s, w = i; } if (w < 0) break; for (int k = 0; k < 3; k++) pal[nc][k] = lev(w, k); }
    for (int it = 0; it < 12; it++) { double s[8][4] = {}; for (int i = 0; i < 512; i++) if (hist[i]) { int b = 0; for (int k = 1; k < nc; k++) if (dist(pal[k], lev(i, 0), lev(i, 1), lev(i, 2)) < dist(pal[b], lev(i, 0), lev(i, 1), lev(i, 2))) b = k; for (int k = 0; k < 3; k++) s[b][k] += lev(i, k) * hist[i]; s[b][3] += hist[i]; } for (int k = 0; k < nc; k++) if (s[k][3]) for (int j = 0; j < 3; j++) pal[k][j] = (float)(s[k][j] / s[k][3]); }
    for (int k = 0; k < 8; k++) for (int j = 0; j < 3; j++) pal[k][j] = k < nc ? (float)(int)(pal[k][j] + .5f) : 0; int dark = 0; for (int k = 1; k < nc; k++) if (pal[k][0] + pal[k][1] + pal[k][2] < pal[dark][0] + pal[dark][1] + pal[dark][2]) dark = k; for (int j = 0; j < 3; j++) std::swap(pal[0][j], pal[dark][j]);
    Bytes o(32032); for (int k = 0; k < 8; k++) wbe16(&o[k * 2], (int)pal[k][0] << 8 | (int)pal[k][1] << 4 | (int)pal[k][2]); std::vector<float> e(322 * 3 * 2);
    for (int y = 0; y < 200; y++) { float *a = &e[(y & 1) * 966], *b = &e[(~y & 1) * 966]; std::fill(b, b + 966, 0.f); for (int x = 0; x < 320; x++) { float v[3]; for (int j = 0; j < 3; j++) v[j] = std::clamp((px[y * 320 + x] >> (16 - j * 8) & 255) * 7 / 255.f + a[(x + 1) * 3 + j], -.5f, 7.5f); int w = 0; for (int k = 1; k < std::max(nc, 1); k++) if (dist(pal[k], v[0], v[1], v[2]) < dist(pal[w], v[0], v[1], v[2])) w = k;
        for (int j = 0; j < 3; j++) { float q = (v[j] - pal[w][j]) * .9f; a[(x + 2) * 3 + j] += q * 7 / 16; b[x * 3 + j] += q * 3 / 16; b[(x + 1) * 3 + j] += q * 5 / 16; b[(x + 2) * 3 + j] += q / 16; } u8* s = &o[32 + y * 160 + (x >> 4) * 8 + (x >> 3 & 1)]; for (int k = 0; k < 3; k++) if (w >> k & 1) s[k * 2] |= 128 >> (x & 7); } }
    return o;
}
