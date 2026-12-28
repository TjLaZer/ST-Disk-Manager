#include "disk.h"
#include <algorithm>
#include <cstdarg>
#include <cstring>
#include <ctime>
#include <random>
#include <set>

std::string fmt(const char* f, ...) {
    va_list a; va_start(a, f); char b[2048]; vsnprintf(b, sizeof b, f, a); va_end(a); return b;
}
std::string upper(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32; return s; }
std::string extOf(const std::string& n) {
    size_t p = n.rfind('.'); return p == std::string::npos ? "" : upper(n.substr(p + 1));
}

// ------------------------------------------------------------ characters
static const char32_t stHigh[129] =
    U"\u00c7\u00fc\u00e9\u00e2\u00e4\u00e0\u00e5\u00e7\u00ea\u00eb\u00e8\u00ef\u00ee\u00ec\u00c4\u00c5"
    U"\u00c9\u00e6\u00c6\u00f4\u00f6\u00f2\u00fb\u00f9\u00ff\u00d6\u00dc\u00a2\u00a3\u00a5\u00df\u0192"
    U"\u00e1\u00ed\u00f3\u00fa\u00f1\u00d1\u00aa\u00ba\u00bf\u2310\u00ac\u00bd\u00bc\u00a1\u00ab\u00bb"
    U"\u00e3\u00f5\u00d8\u00f8\u0153\u0152\u00c0\u00c3\u00d5\u00a8\u00b4\u2020\u00b6\u00a9\u00ae\u2122"
    U"\u0133\u0132\u05d0\u05d1\u05d2\u05d3\u05d4\u05d5\u05d6\u05d7\u05d8\u05d9\u05db\u05dc\u05de\u05e0"
    U"\u05e1\u05e2\u05e4\u05e6\u05e7\u05e8\u05e9\u05ea\u05df\u05da\u05dd\u05e3\u05e5\u00a7\u2227\u221e"
    U"\u03b1\u03b2\u0393\u03c0\u03a3\u03c3\u00b5\u03c4\u03a6\u0398\u03a9\u03b4\u222e\u03d5\u2208\u2229"
    U"\u2261\u00b1\u2265\u2264\u2320\u2321\u00f7\u2248\u00b0\u2219\u00b7\u221a\u207f\u00b2\u00b3\u00af";
std::u32string stToUnicode(const std::string& s) {
    std::u32string r;
    for (unsigned char c : s) r += c < 128 ? (char32_t)c : stHigh[c - 128];
    return r;
}
std::string unicodeToSt(const std::u32string& s) {
    std::string r;
    for (char32_t c : s) {
        if (c < 128) { r += (char)c; continue; }
        char o = '_';
        for (int i = 0; i < 128; i++) if (stHigh[i] == c) { o = (char)(128 + i); break; }
        if (c == 0x2018 || c == 0x2019) o = '\'';
        if (c == 0x201c || c == 0x201d) o = '"';
        if (c == 0x2013 || c == 0x2014) o = '-';
        r += o;
    }
    return r;
}

// ------------------------------------------------------------ names
static bool badChar(unsigned char c) { return c <= 32 || c == 127 || strchr("\"*+,/:;<=>?[\\]|.", c); }
bool validName(const std::string& n) {
    size_t p = n.find('.');
    std::string a = n.substr(0, p), b = p == std::string::npos ? "" : n.substr(p + 1);
    if (a.empty() || a.size() > 8 || b.size() > 3) return false;
    for (unsigned char c : a + b) if (badChar(c) || (c >= 'a' && c <= 'z')) return false;
    return true;
}
std::string cleanName(const std::string& in) {
    std::string n = upper(in);
    size_t p = n.rfind('.');
    if (p == 0) p = std::string::npos;
    std::string a = n.substr(0, p), b = p == std::string::npos ? "" : n.substr(p + 1), ra, rb;
    for (char c : a) if (!badChar(c)) ra += c; else if (c == ' ' || c == '.') { if (a.size() <= 8) ra += '_'; } else ra += '_';
    for (char c : b) if (!badChar(c)) rb += c; else if (c != ' ') rb += '_';
    if (ra.empty()) ra = "FILE";
    ra = ra.substr(0, 8); rb = rb.substr(0, 3);
    return rb.empty() ? ra : ra + "." + rb;
}
std::string uniqueName(const Disk& d, unsigned dir, const std::string& name) {
    DirEnt e; if (!d.find(dir, name, e)) return name;
    size_t p = name.find('.');
    std::string a = name.substr(0, p), b = p == std::string::npos ? "" : name.substr(p);
    for (int i = 1; i < 1000; i++) {
        std::string s = "_" + std::to_string(i), t = a.substr(0, 8 - s.size()) + s + b;
        if (!d.find(dir, t, e)) return t;
    }
    throw Err("Could not find a free name for " + name + ".");
}
static void packName(const std::string& n, uint8_t* p) {
    memset(p, ' ', 11);
    if (n == "." || n == "..") { memcpy(p, n.data(), n.size()); return; }
    size_t d = n.find('.');
    std::string a = n.substr(0, d), b = d == std::string::npos ? "" : n.substr(d + 1);
    memcpy(p, a.data(), std::min<size_t>(8, a.size()));
    memcpy(p + 8, b.data(), std::min<size_t>(3, b.size()));
    if (p[0] == 0xE5) p[0] = 0x05;
}
static DirEnt parseEnt(const uint8_t* p, uint32_t pos) {
    DirEnt e; e.pos = pos; e.attr = p[11];
    std::string a((const char*)p, 8), b((const char*)p + 8, 3);
    if ((uint8_t)a[0] == 0x05) a[0] = (char)0xE5;
    if (e.attr & 8) { a += b; b.clear(); }
    for (std::string* s : { &a, &b }) {
        size_t z = s->find('\0'); if (z != std::string::npos) s->resize(z);
        while (!s->empty() && s->back() == ' ') s->pop_back();
    }
    e.name = b.empty() ? a : a + "." + b;
    e.time = le16(p + 22); e.date = le16(p + 24); e.cluster = le16(p + 26); e.size = le32(p + 28);
    return e;
}

// ------------------------------------------------------------ containers
Geometry guessGeometry(size_t bytes) {
    int s = (int)(bytes / 512); Geometry g;
    static const int spts[] = { 9, 10, 11, 18, 12, 20, 21, 8, 36, 13 };
    // the usual track counts first
    for (int pass = 0; pass < 2; pass++)
        for (int sides : { 2, 1 }) for (int spt : spts) {
            if (s % (spt * sides)) continue;
            int t = s / (spt * sides);
            if (sides == 1 && spt > 13) continue;
            if (pass == 0 ? (t == 80 || t == 81 || t == 82) : (t >= 78 && t <= 86) || (t >= 39 && t <= 42)) { g = { t, sides, spt }; return g; }
        }
    g.spt = 9; g.sides = s > 900 ? 2 : 1; g.tracks = (s + g.spt * g.sides - 1) / (g.spt * g.sides);
    return g;
}
bool looksLikeImage(const Bytes& f, const std::string& x) {
    if (f.size() >= 10 && f[0] == 0x0E && f[1] == 0x0F) return true;
    if (f.size() >= 16 && !memcmp(f.data(), "RSY\0", 4)) return true;
    if (x == "ST" || x == "MSA" || x == "DIM" || x == "STX") return true;
    return false;
}
void Disk::load(const Bytes& f, const std::string& x) {
    note.clear(); img.clear(); dos = guessed = false;
    if (f.size() >= 10 && f[0] == 0x0E && f[1] == 0x0F) { loadMSA(f); mount(); return; }
    if (f.size() >= 16 && !memcmp(f.data(), "RSY\0", 4)) { loadSTX(f); mount(); return; }
    size_t off = 0;
    if (x == "DIM" && f.size() > 32 && f[0] == 0x42 && f[1] == 0x42) {
        if (f[3]) throw Err("This DIM image only holds the used sectors of the disk, which is not supported.");
        off = 32;
    }
    if (f.size() - off < 512 * 8) throw Err("This file is too small to be a disk image.");
    if (f.size() - off > 4 * 1024 * 1024) throw Err("This file is too big to be a floppy disk image.");
    img.assign(f.begin() + off, f.end());
    if (img.size() % 512) {
        note = "The image did not end on a whole sector and was padded.";
        img.resize((img.size() + 511) / 512 * 512);
    }
    geo = guessGeometry(img.size());
    unsigned spt = le16(&img[0x18]), sides = le16(&img[0x1A]), n = img.size() / 512;
    if (spt >= 8 && spt <= 40 && (sides == 1 || sides == 2) && n % (spt * sides) == 0 && n / (spt * sides) >= 35 && n / (spt * sides) <= 90)
        geo = { (int)(n / (spt * sides)), (int)sides, (int)spt };
    mount();
}
void Disk::loadMSA(const Bytes& f) {
    unsigned spt = be16(&f[2]), sides = be16(&f[4]) + 1, t0 = be16(&f[6]), t1 = be16(&f[8]);
    if (spt < 1 || spt > 60 || sides > 2 || t1 > 90 || t0 > t1) throw Err("The MSA header is damaged.");
    unsigned tl = spt * 512; size_t p = 10;
    geo = { (int)t1 + 1, (int)sides, (int)spt };
    img.assign((size_t)tl * sides * (t1 + 1), 0);
    for (unsigned t = t0; t <= t1; t++) for (unsigned s = 0; s < sides; s++) {
        std::string where = fmt("The MSA file is damaged at track %u side %u.", t, s);
        if (p + 2 > f.size()) throw Err(where);
        unsigned n = be16(&f[p]); p += 2;
        if (p + n > f.size()) throw Err(where);
        uint8_t* o = &img[(size_t)(t * sides + s) * tl];
        if (n == tl) memcpy(o, &f[p], tl);
        else {
            size_t q = p, e = p + n; unsigned w = 0;
            while (q < e && w < tl) {
                uint8_t c = f[q++];
                if (c != 0xE5) { o[w++] = c; continue; }
                if (q + 3 > e) throw Err(where);
                uint8_t v = f[q]; unsigned r = be16(&f[q + 1]); q += 3;
                if (w + r > tl) throw Err(where);
                memset(o + w, v, r); w += r;
            }
            if (w != tl) throw Err(where);
        }
        p += n;
    }
    if (t0) note = fmt("This MSA only holds tracks %u-%u. The missing tracks are blank.", t0, t1);
}
Bytes Disk::saveMSA() const {
    unsigned tl = geo.spt * 512, total = geo.tracks * geo.sides;
    if ((size_t)tl * total != img.size()) throw Err("This image has an odd size that MSA cannot hold. Save it as .ST instead.");
    Bytes o(10);
    wbe16(&o[0], 0x0E0F); wbe16(&o[2], geo.spt); wbe16(&o[4], geo.sides - 1); wbe16(&o[6], 0); wbe16(&o[8], geo.tracks - 1);
    for (unsigned t = 0; t < total; t++) {
        const uint8_t* s = &img[(size_t)t * tl]; Bytes r;
        for (unsigned i = 0; i < tl;) {
            unsigned n = 1; while (i + n < tl && s[i + n] == s[i]) n++;
            if (n > 4 || s[i] == 0xE5) { r.push_back(0xE5); r.push_back(s[i]); r.push_back(n >> 8); r.push_back(n); }
            else r.insert(r.end(), n, s[i]);
            i += n;
        }
        bool raw = r.size() >= tl; unsigned n = raw ? tl : r.size();
        o.push_back(n >> 8); o.push_back(n);
        if (raw) o.insert(o.end(), s, s + tl); else o.insert(o.end(), r.begin(), r.end());
    }
    return o;
}
// Pasti: the standard 512-byte sectors are taken; anything a normal .ST cannot hold is reported.
void Disk::loadSTX(const Bytes& f) {
    struct Sec { int t, s, n; const uint8_t* d; };
    std::vector<Sec> secs; size_t p = 16; int maxT = 0, maxS = 0, maxN = 0, odd = 0, bad = 0, fuzzy = 0;
    int count = f[10];
    for (int k = 0; k < count && p + 16 <= f.size(); k++) {
        const uint8_t* h = &f[p];
        uint32_t rec = le32(h), fuz = le32(h + 4); unsigned n = le16(h + 8), flags = le16(h + 10);
        int trk = h[14] & 0x7F, side = h[14] >> 7;
        if (rec < 16 || rec > f.size() - p) throw Err(fmt("The STX file is damaged at track %d side %d.", trk, side));
        size_t end = p + rec, q = p + 16;
        if (fuz) fuzzy++;
        if (!(flags & 1)) {
            for (unsigned i = 0; i < n && q + 512 <= end; i++, q += 512) secs.push_back({ trk, side, (int)i + 1, &f[q] });
        } else {
            size_t desc = q, data = q + (size_t)n * 16 + fuz;
            if (data > end) throw Err(fmt("The STX file is damaged at track %d side %d.", trk, side));
            for (unsigned i = 0; i < n; i++) {
                const uint8_t* d = &f[desc + i * 16];
                uint32_t off = le32(d); int num = d[10], sz = d[11] & 3, fl = d[14];
                if (fl & 0x10) { bad++; continue; }                 // no data: record not found
                if (sz != 2 || num < 1 || num > 40 || d[8] != trk) { odd++; continue; }
                if (fl & 0x08) bad++;                               // CRC error, data still usable
                if (off > end - data || end - data - off < 512) { bad++; continue; }
                secs.push_back({ trk, side, num, &f[data + off] });
            }
        }
        p = end;
    }
    if (secs.empty()) throw Err("No standard sectors were found in this STX image.");
    for (auto& s : secs) { maxT = std::max(maxT, s.t); maxS = std::max(maxS, s.s); }
    // sectors per track: from the boot sector if sane, otherwise the common maximum
    for (auto& s : secs) if (s.t == 0 && s.s == 0 && s.n == 1) { unsigned v = le16(s.d + 0x18); if (v >= 8 && v <= 21) maxN = v; break; }
    if (!maxN) { int cnt[41] = {}; for (auto& s : secs) cnt[s.n]++; for (int i = 1; i <= 21; i++) if (cnt[i] * 3 > cnt[1]) maxN = i; }
    if (maxN < 1) maxN = 9;
    geo = { maxT + 1, maxS + 1, maxN };
    img.assign((size_t)geo.tracks * geo.sides * maxN * 512, 0);
    std::vector<bool> have(img.size() / 512);
    for (auto& s : secs) {
        if (s.n > maxN) { odd++; continue; }
        size_t i = (size_t)(s.t * geo.sides + s.s) * maxN + s.n - 1;
        if (!have[i]) { memcpy(&img[i * 512], s.d, 512); have[i] = true; }
    }
    int missing = std::count(have.begin(), have.end(), false);
    note = "Read from a Pasti STX. Save it as .ST or .MSA.";
    if (odd || bad || fuzzy || missing)
        note += fmt(" Copy protection found (%d unusual, %d bad and %d missing sectors, %d fuzzy tracks), so a plain copy of the original game will probably not run.", odd, bad, missing, fuzzy);
}

// ------------------------------------------------------------ mount
bool Disk::tryLayout() {
    unsigned secs = img.size() / 512;
    if (!spc || (spc & (spc - 1)) || spc > 16 || !res || res > 20 || nfats < 1 || nfats > 2 || spf < 1 || spf > 20) return false;
    if (rootEnts < 16 || rootEnts > 1024 || dataSec() + spc > secs) return false;
    nclus = (secs - dataSec()) / spc;
    nclus = std::min(nclus, spf * 512 * 2 / 3 - 2);
    const uint8_t* f = &img[fatSec(nfats - 1) * 512];
    if (f[0] < 0xF0 && f[0] != 0) return false;
    if (f[0] && (f[1] != 0xFF || f[2] != 0xFF)) return false;
    if (!f[0]) { // some formatters leave the media bytes clear: accept only with a sane root folder
        const uint8_t* r = &img[rootSec() * 512];
        for (unsigned i = 0; i < rootEnts; i++) {
            const uint8_t* e = r + i * 32;
            if (!e[0]) { if (!i) return false; break; }
            if (e[0] == 0xE5) continue;
            if ((e[11] & 0xC0) || e[0] < 0x20 || le16(e + 26) >= nclus + 2) return false;
        }
    }
    return true;
}
void Disk::mount() {
    dos = guessed = false; nclus = 0;
    if (img.size() < 512 * 12) return;
    const uint8_t* b = img.data();
    if (le16(b + 0x0B) == 512) {
        spc = b[0x0D]; res = le16(b + 0x0E); nfats = b[0x10]; rootEnts = le16(b + 0x11); spf = le16(b + 0x16);
        unsigned total = le16(b + 0x13);
        if (tryLayout()) {
            if (total > dataSec()) nclus = std::min(nclus, (total - dataSec()) / spc);
            dos = true; return;
        }
    }
    for (unsigned f : { 5u, 3u, 9u, 2u, 4u, 6u }) {
        spc = 2; res = 1; nfats = 2; spf = f;
        const uint8_t *a = b + 512, *c = b + (1 + f) * 512;
        if (a[0] < 0xF0 || a[1] != 0xFF || a[2] != 0xFF || memcmp(a, c, 3)) continue;
        rootEnts = 112;
        if (!tryLayout()) continue;
        dos = guessed = true;
        note += std::string(note.empty() ? "" : " ") + "The boot sector has no valid disk parameters; the standard layout was used.";
        return;
    }
}

// ------------------------------------------------------------ FAT
unsigned Disk::getFat(unsigned c) const {
    if (c >= nclus + 2) return 0xFFF;
    const uint8_t* p = &img[fatSec(nfats - 1) * 512 + c * 3 / 2];   // TOS reads the last copy
    unsigned v = le16(p); return c & 1 ? v >> 4 : v & 0xFFF;
}
void Disk::setFat(unsigned c, unsigned v) {
    for (unsigned n = 0; n < nfats; n++) {
        uint8_t* p = &img[fatSec(n) * 512 + c * 3 / 2]; unsigned o = le16(p);
        wle16(p, c & 1 ? (o & 0x000F) | v << 4 : (o & 0xF000) | (v & 0xFFF));
    }
}
std::vector<unsigned> Disk::chain(unsigned c, bool strict) const {
    std::vector<unsigned> r; std::vector<bool> seen(nclus + 2);
    while (c >= 2 && c < nclus + 2) {
        if (seen[c]) { if (strict) throw Err("A file's cluster chain loops back on itself. Run Check Disk."); break; }
        seen[c] = true; r.push_back(c); c = getFat(c);
    }
    return r;
}
std::vector<unsigned> Disk::alloc(unsigned n) {
    std::vector<unsigned> r; if (!n) return r;
    unsigned run = 0;
    for (unsigned c = 2; c < nclus + 2; c++) {          // one unbroken run if there is one
        run = getFat(c) ? 0 : run + 1;
        if (run == n) { for (unsigned i = 0; i < n; i++) r.push_back(c - n + 1 + i); break; }
    }
    if (r.empty()) for (unsigned c = 2; c < nclus + 2 && r.size() < n; c++) if (!getFat(c)) r.push_back(c);
    if (r.size() < n) throw Err("There is not enough room on the disk.");
    for (unsigned i = 0; i < n; i++) setFat(r[i], i + 1 < n ? r[i + 1] : 0xFFF);
    return r;
}
void Disk::freeChain(unsigned c) { for (unsigned x : chain(c)) setFat(x, 0); }
uint32_t Disk::freeBytes() const {
    if (!dos) return 0;
    unsigned n = 0; for (unsigned c = 2; c < nclus + 2; c++) n += !getFat(c);
    return n * clusterBytes();
}

// ------------------------------------------------------------ folders and files
std::vector<uint32_t> Disk::dirSlots(unsigned dir) const {
    std::vector<uint32_t> r;
    if (!dir) for (unsigned i = 0; i < rootEnts; i++) r.push_back(rootSec() * 512 + i * 32);
    else for (unsigned c : chain(dir)) for (unsigned i = 0; i < clusterBytes(); i += 32) r.push_back(clusPos(c) + i);
    return r;
}
std::vector<DirEnt> Disk::list(unsigned dir) const {
    std::vector<DirEnt> r; if (!dos) return r;
    for (uint32_t s : dirSlots(dir)) {
        const uint8_t* p = &img[s];
        if (!p[0]) break;
        if (p[0] == 0xE5 || p[0] == '.' || (p[11] & 0x0F) == 0x0F || (p[11] & 8)) continue;
        r.push_back(parseEnt(p, s));
    }
    return r;
}
std::vector<DirEnt> Disk::listDeleted(unsigned dir) const {
    std::vector<DirEnt> r; if (!dos) return r;
    for (uint32_t s : dirSlots(dir)) {
        const uint8_t* p = &img[s];
        if (!p[0]) break;
        if (p[0] != 0xE5 || (p[11] & 0x18) || (p[11] & 0xC0)) continue;
        DirEnt e = parseEnt(p, s); e.name[0] = '?';
        if (e.name.find_first_not_of('?') != std::string::npos || e.size) r.push_back(e);
    }
    return r;
}
bool Disk::find(unsigned dir, const std::string& name, DirEnt& out) const {
    for (auto& e : list(dir)) if (upper(e.name) == upper(name)) { out = e; return true; }
    return false;
}
Bytes Disk::read(const DirEnt& e) const {
    needDos(); Bytes r; if (!e.size || e.isDir()) return r;
    for (unsigned c : chain(e.cluster)) {
        uint32_t p = clusPos(c), n = std::min<uint32_t>(clusterBytes(), e.size - r.size());
        r.insert(r.end(), img.begin() + p, img.begin() + p + n);
        if (r.size() == e.size) return r;
    }
    throw Err(e.name + " is cut short: its cluster chain ends too early.");
}
uint32_t Disk::newSlot(unsigned dir) {
    auto s = dirSlots(dir);
    for (size_t i = 0; i < s.size(); i++) {
        uint8_t f = img[s[i]];
        if (f == 0xE5) return s[i];
        if (!f) { if (i + 1 < s.size()) img[s[i + 1]] = 0; return s[i]; }
    }
    if (!dir) throw Err(fmt("The main folder is full (%u entries). Put files in a subfolder instead.", rootEnts));
    auto ch = chain(dir); unsigned c = alloc(1)[0];
    setFat(ch.back(), c);
    memset(&img[clusPos(c)], 0, clusterBytes());
    return clusPos(c);
}
void Disk::write(unsigned dir, const std::string& name, const Bytes& data, uint16_t date, uint16_t time, uint8_t attr) {
    needDos(); if (!validName(name)) throw Err("\"" + name + "\" is not a valid 8.3 name.");
    Bytes backup = img;
    try {
        DirEnt e; uint32_t slot;
        if (find(dir, name, e)) {
            if (e.isDir()) throw Err("There is already a folder called " + name + ".");
            freeChain(e.cluster); slot = e.pos;
            if (!attr) attr = e.attr;
        } else slot = newSlot(dir);
        auto ch = alloc((data.size() + clusterBytes() - 1) / clusterBytes());
        for (size_t i = 0; i < ch.size(); i++) {
            size_t off = i * clusterBytes(), n = std::min<size_t>(clusterBytes(), data.size() - off);
            uint8_t* p = &img[clusPos(ch[i])]; memcpy(p, &data[off], n); memset(p + n, 0, clusterBytes() - n);
        }
        uint8_t* p = &img[slot]; memset(p, 0, 32); packName(name, p); p[11] = attr;
        wle16(p + 22, time); wle16(p + 24, date); wle16(p + 26, ch.empty() ? 0 : ch[0]); wle32(p + 28, data.size());
    } catch (...) { img.swap(backup); throw; }
}
unsigned Disk::mkdir(unsigned dir, const std::string& name, uint16_t date, uint16_t time) {
    needDos(); if (!validName(name)) throw Err("\"" + name + "\" is not a valid 8.3 name.");
    DirEnt e; if (find(dir, name, e)) throw Err(name + " already exists.");
    Bytes backup = img;
    try {
        uint32_t slot = newSlot(dir); unsigned c = alloc(1)[0];
        uint8_t* d = &img[clusPos(c)]; memset(d, 0, clusterBytes());
        for (int i = 0; i < 2; i++) {
            uint8_t* p = d + i * 32; packName(i ? ".." : ".", p); p[11] = 0x10;
            wle16(p + 22, time); wle16(p + 24, date); wle16(p + 26, i ? dir : c);
        }
        uint8_t* p = &img[slot]; memset(p, 0, 32); packName(name, p); p[11] = 0x10;
        wle16(p + 22, time); wle16(p + 24, date); wle16(p + 26, c);
        return c;
    } catch (...) { img.swap(backup); throw; }
}
void Disk::walk(unsigned dir, const std::string& path, const std::function<void(const std::string&, const DirEnt&)>& f, int depth) const {
    if (depth > 16) return;                 // damaged disks can contain folder loops
    for (auto& e : list(dir)) { f(path + e.name, e); if (e.isDir() && e.cluster >= 2) walk(e.cluster, path + e.name + "\\", f, depth + 1); }
}
void Disk::remove(const DirEnt& e) {
    needDos();
    if (e.isDir() && e.cluster >= 2) {
        std::vector<DirEnt> all; walk(e.cluster, "", [&](const std::string&, const DirEnt& x) { all.push_back(x); });
        for (auto& x : all) freeChain(x.cluster);
    }
    freeChain(e.cluster); img[e.pos] = 0xE5;
}
void Disk::rename(unsigned dir, const DirEnt& e, const std::string& n) {
    needDos(); if (!validName(n)) throw Err("\"" + n + "\" is not a valid 8.3 name.");
    DirEnt x; if (find(dir, n, x) && x.pos != e.pos) throw Err(n + " already exists.");
    packName(n, &img[e.pos]);
}
void Disk::move(const DirEnt& e, unsigned to) {
    needDos(); DirEnt x;
    if (e.isDir()) {
        bool inside = e.cluster == to;
        walk(e.cluster, "", [&](const std::string&, const DirEnt& y) { if (y.isDir() && y.cluster == to) inside = true; });
        if (inside) throw Err("A folder cannot be moved into itself.");
    }
    if (find(to, e.name, x)) { if (x.pos == e.pos) return; throw Err(e.name + " already exists in that folder."); }
    uint32_t s = newSlot(to); memcpy(&img[s], &img[e.pos], 32); img[e.pos] = 0xE5;
    if (e.isDir()) wle16(&img[clusPos(e.cluster) + 32 + 26], to);
}
void Disk::setAttr(const DirEnt& e, uint8_t a) { img[e.pos + 11] = (e.attr & 0x18) | (a & ~0x18); }
void Disk::undelete(unsigned dir, const DirEnt& e, char first) {
    std::string n = e.name; n[0] = first; DirEnt x;
    if (!validName(n)) throw Err("\"" + n + "\" is not a valid 8.3 name.");
    if (find(dir, n, x)) throw Err(n + " already exists.");
    unsigned need = (e.size + clusterBytes() - 1) / clusterBytes(); std::vector<unsigned> c;
    // GEMDOS wipes the chain on delete, so take the free clusters following the start
    if (need) {
        if (e.cluster < 2 || e.cluster >= nclus + 2 || getFat(e.cluster)) throw Err("The space " + n + " used has been overwritten.");
        for (unsigned k = e.cluster; k < nclus + 2 && c.size() < need; k++) if (!getFat(k)) c.push_back(k);
        if (c.size() < need) throw Err("Part of " + n + " has been overwritten.");
        for (size_t i = 0; i < c.size(); i++) setFat(c[i], i + 1 < c.size() ? c[i + 1] : 0xFFF);
    }
    packName(n, &img[e.pos]);
}
std::string Disk::label() const {
    if (!dos) return "";
    for (uint32_t s : dirSlots(0)) {
        const uint8_t* p = &img[s]; if (!p[0]) break;
        if (p[0] != 0xE5 && (p[11] & 8) && (p[11] & 0x0F) != 0x0F) return parseEnt(p, s).name;
    }
    return "";
}
void Disk::setLabel(const std::string& in, uint16_t date, uint16_t time) {
    needDos(); std::string s;
    for (char c : upper(in)) s += (c != ' ' && c != '.' && badChar(c)) ? '_' : c;
    s = s.substr(0, 11); while (!s.empty() && s.back() == ' ') s.pop_back();
    for (uint32_t q : dirSlots(0)) { uint8_t* p = &img[q]; if (!p[0]) break; if (p[0] != 0xE5 && (p[11] & 8) && (p[11] & 0x0F) != 0x0F) p[0] = 0xE5; }
    if (s.empty()) return;
    uint8_t* p = &img[newSlot(0)]; memset(p, 0, 32); memset(p, ' ', 11); memcpy(p, s.data(), s.size());
    p[11] = 8; wle16(p + 22, time); wle16(p + 24, date);
}

// ------------------------------------------------------------ format / rebuild
Disk Disk::format(Geometry g, const std::string& label) {
    Disk d; d.geo = g; unsigned n = g.tracks * g.sides * g.spt;
    d.img.assign(n * 512u, 0);
    uint8_t* b = d.img.data(); bool hd = g.spt >= 18;
    b[0] = 0xEB; b[1] = 0x34; b[2] = 0x90; memcpy(b + 3, "TjLaZ", 5);
    std::random_device rd; uint32_t r = rd() ^ (uint32_t)time(nullptr);
    b[8] = r; b[9] = r >> 8; b[10] = r >> 16;               // serial: lets TOS notice a disk change
    unsigned spf = 5;                                       // two sectors per cluster, the TOS desktop layout
    uint8_t media = hd ? 0xF0 : g.sides == 1 ? 0xF8 : 0xF9;
    wle16(b + 0x0B, 512); b[0x0D] = 2; wle16(b + 0x0E, 1); b[0x10] = 2; wle16(b + 0x11, hd ? 224 : 112);
    wle16(b + 0x13, n); b[0x15] = media; wle16(b + 0x16, spf); wle16(b + 0x18, g.spt); wle16(b + 0x1A, g.sides);
    for (unsigned k = 0; k < 2; k++) { uint8_t* f = b + (1 + k * spf) * 512; f[0] = media; f[1] = f[2] = 0xFF; }
    d.mount(); if (!d.dos) throw Err("Could not format the disk.");
    d.setBootExecutable(false);
    if (!label.empty()) d.setLabel(label, 0, 0);
    return d;
}
Disk Disk::rebuild(Geometry g) const {
    needDos(); Disk d = format(g, label());
    std::function<void(unsigned, unsigned, int)> cp = [&](unsigned from, unsigned to, int depth) {
        if (depth > 16) return;
        for (auto& e : list(from)) {
            // names already on a disk are kept exactly, even ones GEMDOS would not create
            std::string tmp = uniqueName(d, to, "STDMTMP.$$$"); DirEnt x; unsigned sub = 0;
            if (e.isDir()) sub = d.mkdir(to, tmp, e.date, e.time); else d.write(to, tmp, read(e), e.date, e.time, e.attr);
            d.find(to, tmp, x); memcpy(&d.img[x.pos], &img[e.pos], 12);
            if (e.isDir() && e.cluster >= 2) cp(e.cluster, sub, depth + 1);
        }
    };
    cp(0, 0, 0); return d;
}

// ------------------------------------------------------------ check
CheckReport Disk::check() const {
    CheckReport r; auto add = [&](std::string s) { r.lines.push_back(s); r.problems++; };
    if (!dos) { add("No GEMDOS file system. This is normal for many games, which load straight from sectors."); return r; }
    std::vector<int> owner(nclus + 2, 0); std::vector<std::string> names{ "" }; int files = 0, folders = 0;
    walk(0, "", [&](const std::string& p, const DirEnt& e) {
        names.push_back(p); int me = names.size() - 1; e.isDir() ? folders++ : files++;
        if (e.cluster && (e.cluster < 2 || e.cluster >= nclus + 2)) { add(p + ": starts outside the disk"); return; }
        if (!e.cluster) { if (e.size) add(p + ": has a size but no data"); return; }
        unsigned c = e.cluster, n = 0;
        while (c >= 2 && c < nclus + 2) {
            if (owner[c] == me) { add(p + ": its chain loops back on itself"); r.crossLinked = true; break; }
            if (owner[c]) { add(p + ": shares clusters with " + names[owner[c]]); r.crossLinked = true; break; }
            owner[c] = me; n++; unsigned nx = getFat(c);
            if (nx == 0 || nx == 1 || (nx >= nclus + 2 && nx < 0xFF0)) { add(p + ": its chain is broken"); break; }
            c = nx;
        }
        unsigned need = (e.size + clusterBytes() - 1) / clusterBytes();
        if (!e.isDir() && n < need) add(p + fmt(": is cut short (%u of %u clusters)", n, need));
        if (!e.isDir() && n > need) r.lines.push_back(p + fmt(": note - has %u spare cluster(s)", n - need));
    });
    int bad = 0;
    for (unsigned c = 2; c < nclus + 2; c++) { unsigned v = getFat(c); if (v >= 0xFF0 && v <= 0xFF7) bad++; else if (v && !owner[c]) r.lostClusters++; }
    if (r.lostClusters) add(fmt("%d lost cluster(s): space marked as used that belongs to no file", r.lostClusters));
    if (bad) r.lines.push_back(fmt("%d cluster(s) are marked as bad", bad));
    if (nfats == 2 && memcmp(&img[fatSec(0) * 512], &img[fatSec(1) * 512], spf * 512)) { r.fatsDiffer = true; add("The two copies of the FAT are different"); }
    r.repairable = r.lostClusters || r.fatsDiffer;
    r.lines.insert(r.lines.begin(), fmt("%d file(s), %d folder(s), %u bytes free", files, folders, freeBytes()));
    return r;
}
void Disk::repair() {
    needDos();
    if (nfats == 2) memcpy(&img[fatSec(0) * 512], &img[fatSec(1) * 512], spf * 512);
    std::vector<bool> used(nclus + 2);
    walk(0, "", [&](const std::string&, const DirEnt& e) { for (unsigned c : chain(e.cluster)) used[c] = true; });
    for (unsigned c = 2; c < nclus + 2; c++) { unsigned v = getFat(c); if (v && !used[c] && !(v >= 0xFF0 && v <= 0xFF7)) setFat(c, 0); }
}

// ------------------------------------------------------------ boot sector
unsigned Disk::bootSum() const { unsigned s = 0; for (int i = 0; i < 512; i += 2) s += be16(&img[i]); return s & 0xFFFF; }
void Disk::setBootExecutable(bool on) {
    unsigned s = bootSum() - be16(&img[510]);
    if (on) wbe16(&img[510], 0x1234 - s);
    else if (bootExecutable()) wbe16(&img[510], be16(&img[510]) ^ 1);
}
void Disk::cleanBoot() {
    img[0] = 0xEB; img[1] = 0x34; img[2] = 0x90;
    memset(&img[0x1E], 0, 512 - 0x1E); setBootExecutable(false);
}
void Disk::importBoot(const Bytes& b) {
    if (b.size() < 512) throw Err("A boot sector file must be at least 512 bytes.");
    Bytes keep(img.begin() + 8, img.begin() + 0x1E); Disk t; t.img.assign(b.begin(), b.begin() + 512);
    bool x = t.bootExecutable();
    memcpy(&img[0], &b[0], 512);
    if (dos && !guessed) memcpy(&img[8], &keep[0], keep.size());
    setBootExecutable(x);
}
void Disk::setBootMessage(const std::string& text, bool clear, bool wait, int bg, int fg) {
    Bytes c; auto w = [&](unsigned v) { c.push_back(v >> 8); c.push_back(v); };
    bool col = bg >= 0 && fg >= 0;
    if (col) {
        if (wait) { w(0x3F38); w(0x8240); w(0x3F38); w(0x8246); w(0x3F38); w(0x825E); }     // move.w colour,-(sp)
        w(0x31FC); w(bg); w(0x8240); w(0x31FC); w(fg); w(0x8246); w(0x31FC); w(fg); w(0x825E);  // move.w #x,colour
    }
    w(0x487A); size_t fix = c.size(); w(0);                         // pea     text(pc)
    w(0x3F3C); w(9); w(0x4E41); w(0x5C8F);                          // Cconws
    if (wait) { w(0x3F3C); w(7); w(0x4E41); w(0x548F); }            // Crawcin
    if (col && wait) { w(0x31DF); w(0x825E); w(0x31DF); w(0x8246); w(0x31DF); w(0x8240); }
    w(0x4E75);
    wbe16(&c[fix], c.size() - fix);
    if (clear) { c.push_back(27); c.push_back('E'); }
    c.push_back(27); c.push_back('v');                              // wrap long lines
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '\r') continue;
        if (text[i] == '\n') c.push_back(13);
        c.push_back(text[i]);
    }
    c.push_back(0);
    const int room = 510 - 0x1E;
    if ((int)c.size() > room) throw Err(fmt("The message is %d characters too long for the boot sector.", (int)c.size() - room));
    memset(&img[0x1E], 0, room); memcpy(&img[0x1E], c.data(), c.size());
    img[0] = 0x60; img[1] = 0x1C;
    setBootExecutable(true);
}
