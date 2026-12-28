#include "media.h"
#include <algorithm>
#include <cmath>
#include <cstring>

static int nib(int v) { return (v & 7) << 1 | (v >> 3 & 1); }           // STE keeps the lowest bit on top
static uint32_t stRgb(uint16_t c) {
    bool ste = c & 0x888; int o[3];
    for (int i = 0; i < 3; i++) { int v = c >> (8 - i * 4) & 15; o[i] = ste ? nib(v) * 17 : (v & 7) * 255 / 7; }
    return o[0] << 16 | o[1] << 8 | o[2];
}
static void palette(const uint16_t* pal, int n, uint32_t* out) {
    bool ste = false; for (int i = 0; i < n; i++) if (pal[i] & 0x888) ste = true;
    if ((pal[0] & 0xF000) && !ste) {}
    for (int i = 0; i < n; i++) {
        if (!ste) { out[i] = stRgb(pal[i] & 0x777); continue; }
        int r = nib(pal[i] >> 8), g = nib(pal[i] >> 4), b = nib(pal[i]);
        out[i] = r * 17 << 16 | g * 17 << 8 | b * 17;
    }
}
static const char* RES[] = { "320 x 200, 16 colours", "640 x 200, 4 colours", "640 x 400, mono" };
Pic renderSt(const uint8_t* s, const uint16_t* pal, int res, const std::string& what) {
    Pic p; res &= 3; if (res > 2) return p;
    p.w = res ? 640 : 320; p.h = res == 2 ? 400 : 200; p.ay = res == 1 ? 2 : 1; p.rgb.resize(p.w * p.h);
    int planes = res == 0 ? 4 : res == 1 ? 2 : 1, lineBytes = res == 2 ? 80 : 160;
    uint32_t c[16]; palette(pal, 16, c);
    if (res == 2) { bool inv = !(pal[0] & 1); c[0] = inv ? 0 : 0xFFFFFF; c[1] = inv ? 0xFFFFFF : 0; }
    for (int y = 0; y < p.h; y++) for (int x = 0; x < p.w; x++) {
        const uint8_t* g = s + y * lineBytes + (x >> 4) * planes * 2 + (x >> 3 & 1); int v = 0;
        for (int k = 0; k < planes; k++) v |= (g[k * 2] >> (7 - (x & 7)) & 1) << k;
        p.rgb[y * p.w + x] = c[v];
    }
    p.info = what + ", " + RES[res]; return p;
}
static bool packBits(const uint8_t*& s, const uint8_t* e, uint8_t* d, size_t n) {
    size_t w = 0;
    while (w < n) {
        if (s >= e) return false;
        int c = (int8_t)*s++;
        if (c >= 0) { size_t k = c + 1; if (k > (size_t)(e - s) || w + k > n) return false; memcpy(d + w, s, k); s += k; w += k; }
        else if (c != -128) { size_t k = 1 - c; if (s >= e || w + k > n) return false; memset(d + w, *s++, k); w += k; }
    }
    return true;
}
static void readPal(const uint8_t* p, uint16_t* pal, int n = 16) { for (int i = 0; i < n; i++) pal[i] = be16(p + i * 2); }

static Pic degasPacked(const Bytes& f) {
    int res = f[1]; uint16_t pal[16]; readPal(&f[2], pal);
    int planes = res == 0 ? 4 : res == 1 ? 2 : 1, h = res == 2 ? 400 : 200, pb = res ? 80 : 40;
    Bytes scr(32000); const uint8_t *s = &f[34], *e = f.data() + f.size(); uint8_t line[80];
    for (int y = 0; y < h; y++) for (int k = 0; k < planes; k++) {
        if (!packBits(s, e, line, pb)) return Pic();
        for (int i = 0; i < pb; i += 2) memcpy(&scr[y * planes * pb + (i / 2 * planes + k) * 2], line + i, 2);
    }
    return renderSt(scr.data(), pal, res, "Degas Elite (packed)");
}
static Pic tiny(const Bytes& f) {
    size_t p = 0; int res = f[p++]; if (res > 2) { res -= 3; p += 4; }
    if (res > 2 || f.size() < p + 38) return Pic();
    uint16_t pal[16]; readPal(&f[p], pal); p += 32;
    size_t nc = be16(&f[p]), nd = be16(&f[p + 2]); p += 4;
    if (p + nc + nd * 2 > f.size() || nd > 16000 || !nc) return Pic();
    const uint8_t *c = &f[p], *ce = c + nc, *d = ce, *de = d + nd * 2; Bytes scr(32000); int n = 0;
    auto put = [&](const uint8_t* w) { if (n >= 16000) return; int y = n % 200, col = n / 200, pl = col / 20, x = col % 20; memcpy(&scr[y * 160 + x * 8 + pl * 2], w, 2); n++; };
    while (c < ce && n < 16000) {
        int v = (int8_t)*c++, cnt; bool lit;
        if (v < 0) { cnt = -v; lit = true; }
        else if (v < 2) { if (ce - c < 2) return Pic(); cnt = be16(c); c += 2; lit = v == 1; }
        else { cnt = v; lit = false; }
        if (lit) { while (cnt--) { if (de - d < 2) return Pic(); put(d); d += 2; } }
        else { if (de - d < 2) return Pic(); while (cnt--) put(d); d += 2; }
    }
    return n == 16000 ? renderSt(scr.data(), pal, res, "Tiny") : Pic();
}
static Pic spectrum(const uint8_t* scr, const uint16_t* pal, const char* what) {   // 199 lines of 48 colours
    Pic p; p.w = 320; p.h = 200; p.rgb.assign(64000, 0);
    std::vector<uint32_t> c(199 * 48); palette(pal, 199 * 48, c.data());
    for (int y = 1; y < 200; y++) for (int x = 0; x < 320; x++) {
        const uint8_t* g = scr + y * 160 + (x >> 4) * 8 + (x >> 3 & 1); int v = 0;
        for (int k = 0; k < 4; k++) v |= (g[k * 2] >> (7 - (x & 7)) & 1) << k;
        int x1 = v * 10 + (v & 1 ? -5 : 1), i = x < x1 ? v : x >= x1 + 160 ? v + 32 : v + 16;
        p.rgb[y * 320 + x] = c[(y - 1) * 48 + i];
    }
    p.info = std::string(what) + ", 320 x 199, 512 colours"; return p;
}
static Pic spc(const Bytes& f) {
    uint32_t dl = be32(&f[4]), cl = be32(&f[8]); if (12 + (uint64_t)dl + cl > f.size()) return Pic();
    Bytes scr(32000); const uint8_t *s = &f[12], *e = s + dl; int n = 0;
    auto put = [&](uint8_t b) { if (n >= 31840) return; int pl = n / 7960, o = n % 7960; scr[160 + (o / 40) * 160 + (o % 40 >> 1) * 8 + pl * 2 + (o & 1)] = b; n++; };
    while (s < e && n < 31840) { int c = (int8_t)*s++; if (c >= 0) { for (int i = 0; i <= c && s < e; i++) put(*s++); } else if (s < e) { uint8_t b = *s++; for (int i = 0; i < 2 - c; i++) put(b); } }
    std::vector<uint16_t> pal(199 * 48); s = &f[12 + dl]; e = s + cl;
    for (int i = 0; i < 199 * 3; i++) { if (e - s < 2) return Pic(); unsigned v = be16(s); s += 2; for (int b = 0; b < 15; b++) if (v >> b & 1) { if (e - s < 2) return Pic(); pal[i * 16 + b] = be16(s); s += 2; } }
    return spectrum(scr.data(), pal.data(), "Spectrum 512 (compressed)");
}
static Pic crackArt(const Bytes& f) {
    int comp = f[2], res = f[3]; if (res > 2 || comp > 1) return Pic();
    int n = res == 0 ? 16 : res == 1 ? 4 : 0; uint16_t pal[16] = { 0x777 }; if (f.size() < 4u + n * 2 + 4) return Pic();
    readPal(&f[4], pal, n); const uint8_t *s = &f[4 + n * 2], *e = f.data() + f.size(); Bytes scr(32000);
    if (!comp) { if (e - s < 32000) return Pic(); memcpy(&scr[0], s, 32000); return renderSt(scr.data(), pal, res, "CrackArt"); }
    uint8_t esc = *s++, delta = *s++; int off = be16(s); s += 2; std::fill(scr.begin(), scr.end(), delta);
    if (off < 1 || off >= 32000) return Pic();
    int pos = 0, start = 0, left = 32000; auto g = [&]() -> int { return s < e ? *s++ : 0; };
    auto put = [&](uint8_t v, int k) { while (k-- && left) { scr[pos] = v; pos += off; left--; if (pos >= 32000) pos = ++start; if (pos >= 32000) left = 0; } };
    while (left && s < e) {
        int c = g(); if (c != esc) { put(c, 1); continue; }
        int b = g();
        if (b == esc) put(esc, 1);
        else if (b == 0) { int k = g() + 1; put(g(), k); }
        else if (b == 1) { int k = g() << 8; k += g() + 1; put(g(), k); }
        else if (b == 2) { int h = g(); if (!h) break; int k = (h << 8) + g() + 1; put(delta, k); }
        else { put(g(), b + 1); }
    }
    return renderSt(scr.data(), pal, res, "CrackArt");
}
static Pic gemImg(const Bytes& f) {
    unsigned hl = be16(&f[2]) * 2, planes = be16(&f[4]), pat = be16(&f[6]), w = be16(&f[12]), h = be16(&f[14]);
    if (be16(&f[0]) > 3 || hl < 16 || hl >= f.size() || !w || !h || w > 4096 || h > 4096 || pat > 8 || !(planes == 1 || planes == 2 || planes == 4 || planes == 8)) return Pic();
    unsigned lb = (w + 7) / 8; Bytes line(lb * planes), px(w * h); const uint8_t *s = &f[hl], *e = f.data() + f.size();
    for (unsigned y = 0; y < h;) {
        unsigned rep = 1; if (e - s >= 4 && !s[0] && !s[1] && s[2] == 0xFF) { rep = s[3] ? s[3] : 1; s += 4; }
        for (unsigned x = 0; x < line.size();) {
            if (s >= e) return Pic();
            unsigned c = *s++, k, i;
            if (c == 0) { if (s >= e) return Pic(); k = *s++; if ((unsigned)(e - s) < pat) return Pic(); if (!k) continue; for (i = 0; i < k * pat && x < line.size(); i++) line[x++] = s[i % pat]; s += pat; }
            else if (c == 0x80) { if (s >= e) return Pic(); k = *s++; for (i = 0; i < k && x < line.size(); i++) { if (s >= e) return Pic(); line[x++] = *s++; } }
            else for (i = 0; i < (c & 127) && x < line.size(); i++) line[x++] = c & 128 ? 255 : 0;
        }
        for (unsigned r = 0; r < rep && y < h; r++, y++) for (unsigned x = 0; x < w; x++) { int v = 0; for (unsigned p = 0; p < planes; p++) v |= (line[p * lb + x / 8] >> (7 - x % 8) & 1) << p; px[y * w + x] = v; }
    }
    uint32_t c[256]; int n = 1 << planes; for (int i = 0; i < n; i++) c[i] = 0x10101 * (255 - i * 255 / (n - 1));
    if (planes == 4) { static const uint32_t g[16] = { 0xFFFFFF,0xFF0000,0x00FF00,0xFFFF00,0x0000FF,0xFF00FF,0x00FFFF,0xC0C0C0,0x808080,0x800000,0x008000,0x808000,0x000080,0x800080,0x008080,0 }; std::copy(g, g + 16, c); }
    if (hl >= 22u + n * 6 && !memcmp(&f[16], "XIMG", 4) && be16(&f[20]) == 0)
        for (int i = 0; i < n; i++) { const uint8_t* q = &f[22 + i * 6]; auto v = [&](int k) { return std::min(1000u, be16(q + k)) * 255 / 1000; }; c[i] = v(0) << 16 | v(2) << 8 | v(4); }
    Pic p; p.w = w; p.h = h; p.rgb.resize(w * h); for (size_t i = 0; i < px.size(); i++) p.rgb[i] = c[px[i]];
    unsigned pw = be16(&f[8]), ph = be16(&f[10]); if (pw && ph > pw * 3 / 2) p.ay = 2;
    p.info = fmt("GEM Image, %u x %u, %u plane(s)", w, h, planes); return p;
}
static Pic ilbm(const Bytes& f) {
    size_t p = 12; int w = 0, h = 0, np = 0, mask = 0, comp = 0; std::vector<uint32_t> pal; uint32_t mode = 0; const uint8_t* body = nullptr; size_t bl = 0;
    while (p + 8 <= f.size()) {
        uint32_t n = be32(&f[p + 4]); const uint8_t* d = f.data() + p + 8; size_t av = f.size() - p - 8; if (n > av) n = av;
        if (!memcmp(&f[p], "BMHD", 4) && n >= 20) { w = be16(d); h = be16(d + 2); np = d[8]; mask = d[9]; comp = d[10]; }
        if (!memcmp(&f[p], "CMAP", 4)) for (unsigned i = 0; i + 2 < n; i += 3) pal.push_back(d[i] << 16 | d[i + 1] << 8 | d[i + 2]);
        if (!memcmp(&f[p], "CAMG", 4) && n >= 4) mode = be32(d);
        if (!memcmp(&f[p], "BODY", 4)) { body = d; bl = n; }
        p += 8 + (size_t)n + (n & 1);
    }
    if (!body || !w || !h || w > 4096 || h > 4096 || np < 1 || np > 8 || comp > 1) return Pic();
    if ((mode & 0x80) && np == 6 && pal.size() == 32) for (int i = 0; i < 32; i++) pal.push_back(pal[i] >> 1 & 0x7F7F7F);
    pal.resize(256); int rb = (w + 15) / 16 * 2, planes = np + (mask == 1); Bytes line(rb * planes); const uint8_t *s = body, *e = body + bl;
    bool ham = (mode & 0x800) && (np == 6 || np == 8); Pic r; r.w = w; r.h = h; r.rgb.resize((size_t)w * h);
    for (int y = 0; y < h; y++) {
        bool ok = true;
        for (int k = 0; k < planes && ok; k++) { if (comp) ok = packBits(s, e, &line[k * rb], rb); else if (e - s >= rb) { memcpy(&line[k * rb], s, rb); s += rb; } else ok = false; }
        if (!ok) { if (!y) return Pic(); break; }
        uint32_t last = pal[0];
        for (int x = 0; x < w; x++) {
            int v = 0; for (int k = 0; k < np; k++) v |= (line[k * rb + x / 8] >> (7 - x % 8) & 1) << k;
            if (ham) { int b = np - 2, t = v >> b, q = (v & ((1 << b) - 1)) * 255 / ((1 << b) - 1); last = t == 0 ? pal[v] : t == 1 ? (last & 0xFFFF00) | q : t == 2 ? (last & 0x00FFFF) | q << 16 : (last & 0xFF00FF) | q << 8; r.rgb[y * w + x] = last; }
            else r.rgb[y * w + x] = pal[v];
        }
    }
    if (w >= 600 && h <= 256) r.ay = 2;
    r.info = fmt("IFF ILBM, %d x %d, %s", w, h, ham ? "HAM" : fmt("%d colours", 1 << np).c_str()); return r;
}
Pic loadPicture(const Bytes& f, const std::string& x) {
    static const uint16_t mono[16] = { 0x777 }; uint16_t pal[16];
    auto is = [&](std::initializer_list<const char*> l) { for (auto s : l) if (x == s) return true; return false; };
    size_t n = f.size(); if (n < 32) return Pic();
    if (!memcmp(&f[0], "FORM", 4) && !memcmp(&f[8], "ILBM", 4)) return ilbm(f);
    if (n > 40 && f[0] == 0x80 && f[1] <= 2 && (is({ "PC1", "PC2", "PC3" }) || n < 32034)) { Pic p = degasPacked(f); if (p.ok()) return p; }
    if (n >= 32034 && n <= 32200 && !f[0] && f[1] <= 2 && !is({ "NEO" }) && (n == 32034 || n == 32066 || is({ "PI1", "PI2", "PI3", "SUH" }))) { readPal(&f[2], pal); return renderSt(&f[34], pal, f[1], n >= 32066 ? "Degas Elite" : "Degas"); }
    if (n == 32128 && !be16(&f[0]) && be16(&f[2]) <= 2) { readPal(&f[4], pal); return renderSt(&f[128], pal, f[3], "NEOchrome"); }
    if (n == 51104 && (is({ "SPU" }) || !x.size())) { std::vector<uint16_t> p(199 * 48); readPal(&f[32000], p.data(), p.size()); return spectrum(f.data(), p.data(), "Spectrum 512"); }
    if (n > 1200 && f[0] == 'S' && f[1] == 'P' && !f[2] && !f[3]) { Pic p = spc(f); if (p.ok()) return p; }
    if (f[0] == 'C' && f[1] == 'A' && is({ "CA1", "CA2", "CA3" })) return crackArt(f);
    if (is({ "TNY", "TN1", "TN2", "TN3", "TN4" })) return tiny(f);
    if (is({ "IMG" })) return gemImg(f);
    if (n == 32000 && is({ "DOO", "SCR", "PIC", "BLD" })) return renderSt(f.data(), mono, 2, "Doodle");
    if (n == 32032 && !is({ "PRG", "TOS" })) { bool front = true; for (int i = 0; i < 16; i++) if (f[i * 2] & 0xF0) front = false; readPal(front ? &f[0] : &f[32000], pal); return renderSt(front ? &f[32] : &f[0], pal, 0, "Raw screen with palette"); }
    if (n == 32512 && is({ "ART" })) { readPal(&f[32000], pal); return renderSt(f.data(), pal, 0, "Art Director"); }
    return Pic();
}

// ------------------------------------------------------------ samples
static void addPcm(Sound& s, const uint8_t* p, size_t n, int bits, bool sgn, bool be) {
    if (bits == 16) for (size_t i = 0; i + 1 < n; i += 2) { int v = be ? be16(p + i) : le16(p + i); s.pcm.push_back((int16_t)(sgn ? v : v ^ 0x8000)); }
    else for (size_t i = 0; i < n; i++) s.pcm.push_back((int16_t)((sgn ? p[i] : p[i] ^ 0x80) << 8));
}
Sound rawSound(const Bytes& f, int rate, bool sgn) { Sound s; s.rate = rate; addPcm(s, f.data(), f.size(), 8, sgn, true); s.info = fmt("Raw 8-bit sample, %d Hz", rate); return s; }
Sound loadSound(const Bytes& f, const std::string&) {
    Sound s; size_t n = f.size(); if (n < 44) return s;
    if (!memcmp(&f[0], "2BIT", 4) && n > 128) {
        int bits = be16(&f[14]); s.channels = be16(&f[12]) ? 2 : 1; bool sg = be16(&f[16]) != 0; s.rate = be32(&f[22]) & 0xFFFFFF;
        if (s.rate < 8) { static const int r[] = { 6258, 12517, 25033, 50066, 6258, 12517, 25033, 50066 }; s.rate = r[s.rate]; }
        if (s.rate > 100000) s.rate = 12517;
        uint64_t len = (uint64_t)be32(&f[26]) * s.channels * (bits == 16 ? 2 : 1); addPcm(s, &f[128], std::min<uint64_t>(len, n - 128), bits == 16 ? 16 : 8, sg, true);
        s.info = "AVR sample";
    } else if (!memcmp(&f[0], "RIFF", 4) && !memcmp(&f[8], "WAVE", 4)) {
        int bits = 8, tag = 1; for (size_t p = 12; p + 8 <= n;) { uint32_t k = le32(&f[p + 4]); k = std::min<size_t>(k, n - p - 8); if (!memcmp(&f[p], "fmt ", 4) && k >= 16) { tag = le16(&f[p + 8]); s.channels = le16(&f[p + 10]); s.rate = le32(&f[p + 12]); bits = le16(&f[p + 22]); } if (!memcmp(&f[p], "data", 4) && tag == 1 && (bits == 8 || bits == 16)) addPcm(s, &f[p + 8], k, bits, bits == 16, false); p += 8 + (size_t)k + (k & 1); }
        s.info = "WAV sample";
    } else if (!memcmp(&f[0], "FORM", 4) && !memcmp(&f[8], "8SVX", 4)) {
        int comp = 0; for (size_t p = 12; p + 8 <= n;) { uint32_t k = be32(&f[p + 4]); k = std::min<size_t>(k, n - p - 8); if (!memcmp(&f[p], "VHDR", 4) && k >= 20) { s.rate = be16(&f[p + 20]); comp = f[p + 23]; } if (!memcmp(&f[p], "BODY", 4) && !comp) addPcm(s, &f[p + 8], k, 8, true, true); p += 8 + (size_t)k + (k & 1); }
        s.info = "IFF 8SVX sample";
    }
    if (s.channels < 1 || s.channels > 2 || s.rate < 1000 || s.rate > 100000) return Sound();
    if (s.ok()) s.info += fmt(", %d Hz %s, %.1f seconds", s.rate, s.channels == 2 ? "stereo" : "mono", s.pcm.size() / (double)s.channels / s.rate);
    return s;
}
Bytes makeWav(const Sound& s) {
    uint32_t n = s.pcm.size() * 2; Bytes w(44 + n); memcpy(&w[0], "RIFF", 4); wle32(&w[4], 36 + n); memcpy(&w[8], "WAVEfmt ", 8); wle32(&w[16], 16); wle16(&w[20], 1); wle16(&w[22], s.channels);
    wle32(&w[24], s.rate); wle32(&w[28], s.rate * s.channels * 2); wle16(&w[32], s.channels * 2); wle16(&w[34], 16); memcpy(&w[36], "data", 4); wle32(&w[40], n);
    for (size_t i = 0; i < s.pcm.size(); i++) wle16(&w[44 + i * 2], s.pcm[i]);
    return w;
}

// ------------------------------------------------------------ conversion
StPic convertToSt(const std::vector<uint32_t>& in, const ConvertOpts& o) {
    StPic r; r.res = o.res; r.screen.assign(32000, 0);
    const int w = o.res ? 640 : 320, h = o.res == 2 ? 400 : 200, nc = o.res == 0 ? 16 : o.res == 1 ? 4 : 2, planes = o.res == 0 ? 4 : o.res == 1 ? 2 : 1;
    if ((int)in.size() != w * h) throw Err("Wrong picture size.");
    struct V { float c[3]; }; std::vector<V> px(w * h);
    float k = o.contrast >= 0 ? 1 + o.contrast / 50.f : 1 + o.contrast / 100.f;
    for (int i = 0; i < w * h; i++) for (int j = 0; j < 3; j++) { float v = in[i] >> (16 - j * 8) & 255; px[i].c[j] = std::clamp((v - 128) * k + 128 + o.bright * 1.28f, 0.f, 255.f); }
    const int lv = o.ste ? 15 : 7; auto snap = [&](float v) { return std::clamp(std::lround(v * lv / 255), 0L, (long)lv) * 255.f / lv; };
    static const float W[3] = { 0.9f, 1.4f, 0.6f };
    auto dist = [&](const V& a, const V& b) { float d = 0; for (int j = 0; j < 3; j++) { float e = (a.c[j] - b.c[j]) * W[j]; d += e * e; } return d; };
    std::vector<V> pal;
    if (nc == 2) pal = { V{ { 255, 255, 255 } }, V{ { 0, 0, 0 } } };
    else {
        // histogram of 15-bit colours, then median cut, then k-means
        std::vector<int> cnt(32768); std::vector<V> sum(32768, V{});
        for (auto& p : px) { int i = (int)p.c[0] >> 3 << 10 | (int)p.c[1] >> 3 << 5 | (int)p.c[2] >> 3; cnt[i]++; for (int j = 0; j < 3; j++) sum[i].c[j] += p.c[j]; }
        struct H { V v; float n; }; std::vector<H> hs; for (int i = 0; i < 32768; i++) if (cnt[i]) { H q; q.n = cnt[i]; for (int j = 0; j < 3; j++) q.v.c[j] = sum[i].c[j] / cnt[i]; hs.push_back(q); }
        struct Box { size_t a, b; }; std::vector<Box> bx{ { 0, hs.size() } };
        while ((int)bx.size() < nc) {
            float best = 0; int bi = -1, bj = 0;
            for (size_t i = 0; i < bx.size(); i++) if (bx[i].b - bx[i].a > 1) for (int j = 0; j < 3; j++) { double m = 0, n = 0, s = 0; for (size_t q = bx[i].a; q < bx[i].b; q++) { m += hs[q].v.c[j] * hs[q].n; n += hs[q].n; } m /= n; for (size_t q = bx[i].a; q < bx[i].b; q++) { double e = (hs[q].v.c[j] - m) * W[j]; s += e * e * std::sqrt(hs[q].n); } if (s > best) { best = s; bi = i; bj = j; } }
            if (bi < 0) break;
            Box b = bx[bi]; std::sort(hs.begin() + b.a, hs.begin() + b.b, [&](const H& x, const H& y) { return x.v.c[bj] < y.v.c[bj]; });
            double tot = 0, acc = 0; for (size_t q = b.a; q < b.b; q++) tot += std::sqrt(hs[q].n); size_t m = b.a; while (m < b.b - 1 && acc + std::sqrt(hs[m].n) < tot / 2) acc += std::sqrt(hs[m++].n);
            m = std::clamp(m, b.a + 1, b.b - 1); bx[bi] = { b.a, m }; bx.push_back({ m, b.b });
        }
        for (auto& b : bx) { V v{}; float n = 0; for (size_t q = b.a; q < b.b; q++) { n += hs[q].n; for (int j = 0; j < 3; j++) v.c[j] += hs[q].v.c[j] * hs[q].n; } for (int j = 0; j < 3; j++) v.c[j] /= n; pal.push_back(v); }
        for (int it = 0; it < 12; it++) {
            std::vector<V> s(pal.size(), V{}); std::vector<float> n(pal.size());
            for (auto& q : hs) { size_t b = 0; float bd = 1e30f; for (size_t i = 0; i < pal.size(); i++) { float d = dist(q.v, pal[i]); if (d < bd) { bd = d; b = i; } } float wt = std::sqrt(q.n); n[b] += wt; for (int j = 0; j < 3; j++) s[b].c[j] += q.v.c[j] * wt; }
            for (size_t i = 0; i < pal.size(); i++) if (n[i]) for (int j = 0; j < 3; j++) pal[i].c[j] = s[i].c[j] / n[i];
        }
        for (auto& p : pal) for (int j = 0; j < 3; j++) p.c[j] = snap(p.c[j]);
        std::sort(pal.begin(), pal.end(), [](const V& a, const V& b) { return a.c[0] * 3 + a.c[1] * 6 + a.c[2] < b.c[0] * 3 + b.c[1] * 6 + b.c[2]; });
        while ((int)pal.size() < nc) pal.push_back(pal.back());
    }
    static const int B[8][8] = { {0,32,8,40,2,34,10,42},{48,16,56,24,50,18,58,26},{12,44,4,36,14,46,6,38},{60,28,52,20,62,30,54,22},{3,35,11,43,1,33,9,41},{51,19,59,27,49,17,57,25},{15,47,7,39,13,45,5,37},{63,31,55,23,61,29,53,21} };
    float amp = nc == 2 ? 255 : nc == 4 ? 90 : o.ste ? 26 : 36;
    std::vector<float> e0((w + 2) * 3), e1((w + 2) * 3);
    for (int y = 0; y < h; y++) {
        bool rev = o.dither == 1 && (y & 1);
        for (int q = 0; q < w; q++) {
            int x = rev ? w - 1 - q : q; V v = px[y * w + x];
            if (nc == 2) { float g = v.c[0] * .3f + v.c[1] * .59f + v.c[2] * .11f; v = { { g, g, g } }; }
            for (int j = 0; j < 3; j++) { if (o.dither == 1) v.c[j] = std::clamp(v.c[j] + e0[(x + 1) * 3 + j], -20.f, 275.f); if (o.dither == 2) v.c[j] += ((B[y & 7][x & 7] + .5f) / 64 - .5f) * amp; }
            int b = 0; float bd = 1e30f; for (int i = 0; i < nc; i++) { float d = dist(v, pal[i]); if (d < bd) { bd = d; b = i; } }
            if (o.dither == 1) for (int j = 0; j < 3; j++) { float er = v.c[j] - pal[b].c[j]; int s = rev ? -1 : 1; e0[(x + 1 + s) * 3 + j] += er * 7 / 16; e1[(x + 1 - s) * 3 + j] += er * 3 / 16; e1[(x + 1) * 3 + j] += er * 5 / 16; e1[(x + 1 + s) * 3 + j] += er / 16; }
            uint8_t* g = &r.screen[y * (o.res == 2 ? 80 : 160) + (x >> 4) * planes * 2 + (x >> 3 & 1)];
            for (int i = 0; i < planes; i++) if (b >> i & 1) g[i * 2] |= 0x80 >> (x & 7);
        }
        e0.swap(e1); std::fill(e1.begin(), e1.end(), 0.f);
    }
    for (int i = 0; i < nc; i++) { unsigned c = 0; for (int j = 0; j < 3; j++) { int v = std::lround(pal[i].c[j] * lv / 255); if (o.ste) v = v >> 1 | (v & 1) << 3; c = c << 4 | v; } r.pal[i] = c; }
    if (o.res == 2) { r.pal[0] = 0x777; r.pal[1] = 0; }
    return r;
}
static Bytes degasHead(const StPic& p, int flag) { Bytes f(34); wbe16(&f[0], flag | p.res); for (int i = 0; i < 16; i++) wbe16(&f[2 + i * 2], p.pal[i]); return f; }
Bytes saveDegas(const StPic& p) { Bytes f = degasHead(p, 0); f.insert(f.end(), p.screen.begin(), p.screen.end()); f.resize(32066); return f; }
Bytes saveDegasPacked(const StPic& p) {
    Bytes f = degasHead(p, 0x8000); int planes = p.res == 0 ? 4 : p.res == 1 ? 2 : 1, h = p.res == 2 ? 400 : 200, pb = p.res ? 80 : 40; uint8_t l[80];
    for (int y = 0; y < h; y++) for (int k = 0; k < planes; k++) {
        for (int i = 0; i < pb; i += 2) memcpy(l + i, &p.screen[y * planes * pb + (i / 2 * planes + k) * 2], 2);
        for (int i = 0; i < pb;) {
            int n = 1; while (i + n < pb && n < 128 && l[i + n] == l[i]) n++;
            if (n >= 3 || (n == 2 && i + 2 >= pb)) { f.push_back(1 - n); f.push_back(l[i]); i += n; continue; }
            int s = i; while (i < pb && i - s < 128 && !(i + 2 < pb && l[i] == l[i + 1] && l[i] == l[i + 2])) i++;
            f.push_back(i - s - 1); f.insert(f.end(), l + s, l + i);
        }
    }
    f.resize(f.size() + 32); return f;
}
Bytes saveNeo(const StPic& p) { Bytes f(128); wbe16(&f[2], p.res); for (int i = 0; i < 16; i++) wbe16(&f[4 + i * 2], p.pal[i]); memcpy(&f[36], "        .   ", 12); wbe16(&f[58], 320); wbe16(&f[60], 200); f.insert(f.end(), p.screen.begin(), p.screen.end()); return f; }
