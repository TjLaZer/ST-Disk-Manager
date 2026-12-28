#include "crunch.h"
#include "pack.h"
#include "stub.h"
#include <algorithm>
#include <cstring>
static const uint32_t MAXOFF = 65536;
static int gbits(uint32_t v) { int n = 0; while (v >>= 1) n++; return n * 2 + 1; }
namespace {
struct Bits {
    Bytes o; size_t at = 0; int left = 0;
    void bit(int b) { if (!left) { at = o.size(); o.push_back(0); left = 8; } left--; o[at] |= b << left; }
    void gamma(uint32_t v) { int n = 0; while (v >> (n + 1)) n++; while (n--) { bit(0); bit(v >> n & 1); } bit(1); }
};
struct Node { uint32_t cost = ~0u, from = 0, off = 0, len = 0; uint8_t prev = 0; };       // len: match length, or literals so far in this run
}
static Bytes pack(const Bytes& in) {
    const uint32_t n = in.size(); std::vector<Node> L(n + 1), M(n + 1);   // cheapest way here ending in a literal / in a match
    std::vector<int> head(65536, -1), prv(n, -1);
    L[1] = { 8 + (uint32_t)gbits(1), 0, 0, 1, 1 };
    auto ins = [&](uint32_t i) { if (i + 1 < n) { int h = in[i] << 8 | in[i + 1]; prv[i] = head[h]; head[h] = i; } };
    auto mlen = [&](uint32_t a, uint32_t b) { uint32_t k = 0; while (b + k < n && in[a + k] == in[b + k] && k < 65000) k++; return k; };
    ins(0); uint32_t skip = 0;
    for (uint32_t i = 1; i < n; i++) {
        auto toL = [&](const Node& s, bool lit) { uint32_t r = lit ? s.len + 1 : 1, c = s.cost + 8 + (lit ? gbits(r) - gbits(r - 1) : 1 + gbits(1)); if (c < L[i + 1].cost) L[i + 1] = { c, i, s.off, r, (uint8_t)lit }; };
        if (L[i].cost != ~0u) toL(L[i], true);
        if (M[i].cost != ~0u) toL(M[i], false);
        auto toM = [&](uint32_t l, uint32_t c, uint32_t off, bool lit) { if (c < M[i + l].cost) M[i + l] = { c, i, off, l, (uint8_t)lit }; };
        if (i >= skip) {
            if (uint32_t off = L[i].off; off && L[i].cost != ~0u) { uint32_t m = mlen(i - off, i); for (uint32_t l = 1; l <= m; l = l < 300 || l == m ? l + 1 : std::min(m, l * 2)) toM(l, L[i].cost + 1 + gbits(l), off, true); }
            bool lit = L[i].cost <= M[i].cost; uint32_t base = std::min(L[i].cost, M[i].cost), best = 1; int tries = 400;
            for (int p = i + 1 < n ? head[in[i] << 8 | in[i + 1]] : -1; p >= 0 && i - p <= MAXOFF && tries--; p = prv[p]) {
                if (best > 1 && (i + best >= n || in[p + best] != in[i + best])) continue;
                uint32_t m = mlen(p, i), off = i - p; int oc = 1 + gbits(((off - 1) >> 8) + 1) + 8;
                for (uint32_t l = best + 1; l <= m; l = l < 300 || l == m ? l + 1 : std::min(m, l * 2)) toM(l, base + oc + gbits(l - 1), off, lit);
                best = std::max(best, m); if (best >= 1000) { skip = i + best - 300; break; }        // long runs need no finer search
            }
        }
        ins(i);
    }
    struct Tok { bool lit; uint32_t len, off, pos; }; std::vector<Tok> t; uint32_t i = n; bool lit = L[n].cost <= M[n].cost;
    while (i) { if (lit) { Node s = L[i]; uint32_t st = i - s.len; t.push_back({ true, s.len, 0, st }); i = st; lit = false; } else { Node s = M[i]; t.push_back({ false, s.len, s.off, s.from }); i = s.from; lit = s.prev; } }
    std::reverse(t.begin(), t.end()); Bits b; uint32_t last = 0; bool afterLit = false, first = true;
    for (auto& k : t) {
        if (k.lit) { if (!first) b.bit(0); b.gamma(k.len); b.o.insert(b.o.end(), in.begin() + k.pos, in.begin() + k.pos + k.len); afterLit = true; }
        else if (afterLit && k.off == last) { b.bit(0); b.gamma(k.len); afterLit = false; }
        else { b.bit(1); b.gamma(((k.off - 1) >> 8) + 1); b.o.push_back((k.off - 1) & 255); b.gamma(k.len - 1); last = k.off; afterLit = false; }
        first = false;
    }
    b.bit(1); b.gamma(257); if (b.o.size() & 1) b.o.push_back(0); return b.o;
}
static Bytes unpackLz(const uint8_t* s, size_t n, size_t limit, uint32_t* gap) {      // gap: how far ahead the packed data must start to unpack in place
    Bytes o; size_t p = 0; unsigned buf = 0; int left = 0; uint32_t off = 0, g = 0; auto bad = [] { throw Err("The crunched data is damaged."); };
    auto byte = [&]() -> uint8_t { if (p >= n) bad(); return s[p++]; }; auto bit = [&] { if (!left) { buf = byte(); left = 8; } return (int)(buf >> --left & 1); };
    auto gam = [&] { uint32_t v = 1; while (!bit()) { v = v << 1 | bit(); if (v > 1 << 24) bad(); } return v; };
    auto room = [&](uint32_t l) { if (o.size() + l > limit) bad(); }; auto mark = [&] { if (o.size() > p) g = std::max<uint32_t>(g, o.size() - p); };
    for (;;) {
        uint32_t l = gam(); room(l); if (l > n - p) bad(); o.insert(o.end(), s + p, s + p + l); p += l; mark(); bool nw = bit();
        for (;;) {
            if (!nw) l = gam(); else { uint32_t h = gam() - 1; if (h == 256) { if (gap) *gap = g; return o; } off = (h << 8 | byte()) + 1; l = gam() + 1; }
            room(l); if (!off || off > o.size()) bad(); for (; l; l--) o.push_back(o[o.size() - off]); mark(); if (!bit()) break; nw = true;
        }
    }
}
struct Prg { uint32_t t, d, s, y, flags, rel = 0; size_t relAt = 0, relEnd = 0; };
static bool parse(const Bytes& f, Prg& p, std::string& why) {
    if (f.size() < 32 || be16(&f[0]) != 0x601A) { why = "not a program"; return false; }
    p.t = be32(&f[2]); p.d = be32(&f[6]); p.s = be32(&f[10]); p.y = be32(&f[14]); p.flags = be32(&f[22]); uint64_t e = 28ull + p.t + p.d + p.y;
    if (e > f.size() || p.s > 14u << 20 || !p.t) { why = "damaged program header"; return false; } if ((p.t | p.d) & 1) { why = "odd-sized sections"; return false; }
    size_t q = e; if (!be16(&f[26])) {
        if (q + 4 > f.size()) { why = "damaged relocation table"; return false; } p.rel = be32(&f[q]); q += 4; p.relAt = q;
        if (p.rel) { uint64_t a = p.rel; for (;;) { if ((a & 1) || a + 4 > p.t + p.d || q >= f.size()) { why = "damaged relocation table"; return false; } uint8_t b; while (q < f.size() && (b = f[q]) == 1) a += 254, q++; if (q >= f.size()) { why = "damaged relocation table"; return false; } b = f[q++]; if (!b) break; a += b; } }
    }
    p.relEnd = q; for (size_t i = q; i < f.size(); i++) if (f[i]) { why = "it has extra data after the program, which crunching would lose"; return false; }
    return true;
}
bool isCrunched(const Bytes& f) { return f.size() > 28 + sizeof STUB && be16(&f[0]) == 0x601A && !memcmp(&f[32], "TJP1", 4) && !memcmp(&f[64], STUB + 36, sizeof STUB - 36); }
bool canCrunch(const Bytes& f, std::string& why) {
    Prg p; if (!parse(f, p, why)) return false; Packed k; if (isCrunched(f) || !packerHint(f).empty() || findPacked(f, k)) { why = "already crunched"; return false; } return true;
}
Bytes crunchProgram(const Bytes& f) {
    std::string why; Prg p; if (!canCrunch(f, why) || !parse(f, p, why)) throw Err("This file cannot be crunched: " + why + ".");
    Bytes u(f.begin() + 28, f.begin() + 28 + p.t + p.d); if (p.rel) u.insert(u.end(), f.begin() + p.relAt, f.begin() + p.relEnd);
    Bytes z = pack(u); uint32_t gap = 0; if (unpackLz(z.data(), z.size(), u.size(), &gap) != u) throw Err("The built-in packer failed its own check on this file.");
    const uint32_t code = sizeof STUB; uint32_t H = std::max(code, gap + 4) + 1 & ~1u, tail = std::max<uint32_t>(H + z.size(), p.t + p.d + p.s) + 1 & ~1u, text = code + z.size();
    if (H < code) H = code; Bytes o(28); wbe16(&o[0], 0x601A); wbe32(&o[2], text); uint32_t top = tail + TAIL_BYTES + 512; wbe32(&o[10], top > text ? top - text : 0); wbe32(&o[22], p.flags);
    o.insert(o.end(), STUB, STUB + code); uint32_t v[7] = { H, (uint32_t)z.size(), tail, p.t, p.d, p.s, p.rel }; for (int i = 0; i < 7; i++) wbe32(&o[36 + i * 4], v[i]);
    o.insert(o.end(), z.begin(), z.end()); o.insert(o.end(), 4, 0); if (o.size() >= f.size()) throw Err("This program does not get any smaller."); return o;
}
Bytes uncrunchProgram(const Bytes& f) {
    if (!isCrunched(f)) throw Err("This program was not crunched by ST Disk Manager."); uint32_t z = be32(&f[40]), t = be32(&f[48]), d = be32(&f[52]), s = be32(&f[56]), r = be32(&f[60]);
    if (t > 16u << 20 || d > 16u << 20 || z > f.size() - 28 - sizeof STUB) throw Err("The crunched data is damaged."); Bytes u = unpackLz(&f[28 + sizeof STUB], z, (size_t)(t + d) * 2 + 64, nullptr); if (u.size() < t + d) throw Err("The crunched data is damaged.");
    Bytes o(28); wbe16(&o[0], 0x601A); wbe32(&o[2], t); wbe32(&o[6], d); wbe32(&o[10], s); memcpy(&o[22], &f[22], 4); o.insert(o.end(), u.begin(), u.begin() + t + d); o.resize(o.size() + 4); wbe32(&o[o.size() - 4], r); o.insert(o.end(), u.begin() + t + d, u.end()); return o;
}
