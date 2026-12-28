#include "disasm.h"
#include <map>
namespace {
struct D {
    const uint8_t* p; size_t n; uint32_t pc; unsigned at = 2; bool bad = false; int64_t target = -1;
    unsigned w() { if (at + 2 > n) { bad = true; return 0; } unsigned v = be16(p + at); at += 2; return v; }
    uint32_t l() { uint32_t h = w(); return h << 16 | w(); }
};
const char* SZ[] = { ".b", ".w", ".l", "" };
std::string hx(int64_t v) { return v < 0 ? fmt("-$%llx", (long long)-v) : fmt("$%llx", (long long)v); }
std::string dn(int r) { return fmt("d%d", r); }
std::string an(int r) { return r == 7 ? "sp" : fmt("a%d", r); }
std::string index(D& d, const std::string& base, uint32_t pcBase, bool pcRel) {
    unsigned x = d.w(); if (x & 0x700) d.bad = true;
    std::string r = (x & 0x8000 ? an(x >> 12 & 7) : dn(x >> 12 & 7)) + (x & 0x800 ? ".l" : ".w");
    int8_t o = (int8_t)x;
    return (pcRel ? hx((uint32_t)(pcBase + o)) : hx(o)) + "(" + base + "," + r + ")";
}
// allowed: bit per mode; 0 dn,1 an,2 (an),3 (an)+,4 -(an),5 d16,6 index,7 abs.w,8 abs.l,9 pc16,10 pcidx,11 imm
enum { DN = 1, AN = 2, IND = 4, INC = 8, DEC = 16, D16 = 32, IDX = 64, ABW = 128, ABL = 256, PC16 = 512, PCX = 1024, IMM = 2048 };
const int ALL = 4095, DATA = ALL & ~AN, ALT = 511, DALT = ALT & ~AN, MALT = DALT & ~DN, CTRL = IND | D16 | IDX | ABW | ABL | PC16 | PCX, CALT = CTRL & ~(PC16 | PCX);
std::string ea(D& d, int mode, int reg, int size, int allow) {
    int k = mode < 7 ? mode : 7 + reg;
    if (k > 11 || !(allow >> k & 1)) { d.bad = true; return ""; }
    uint32_t here = d.pc + d.at;
    switch (k) {
    case 0: return dn(reg);
    case 1: if (size == 0) d.bad = true; return an(reg);
    case 2: return "(" + an(reg) + ")";
    case 3: return "(" + an(reg) + ")+";
    case 4: return "-(" + an(reg) + ")";
    case 5: { int16_t o = d.w(); return hx(o) + "(" + an(reg) + ")"; }
    case 6: return index(d, an(reg), 0, false);
    case 7: { uint32_t a = (int32_t)(int16_t)d.w(); d.target = a; return hx(a) + ".w"; }
    case 8: { uint32_t a = d.l(); d.target = a; return hx(a); }
    case 9: { int16_t o = d.w(); d.target = (uint32_t)(here + o); return hx((uint32_t)(here + o)) + "(pc)"; }
    case 10: return index(d, "pc", here, true);
    default:
        if (size == 2) return "#" + hx(d.l());
        { unsigned v = d.w(); return "#" + hx(size == 0 ? v & 0xFF : v); }
    }
}
std::string regList(unsigned m, bool rev) {
    if (rev) { unsigned r = 0; for (int i = 0; i < 16; i++) if (m >> i & 1) r |= 0x8000 >> i; m = r; }
    std::string s;
    for (int g = 0; g < 2; g++) for (int i = 0; i < 8;) {
        if (!(m >> (g * 8 + i) & 1)) { i++; continue; }
        int j = i; while (j < 7 && (m >> (g * 8 + j + 1) & 1)) j++;
        char c = g ? 'a' : 'd'; if (!s.empty()) s += "/";
        s += j > i ? fmt("%c%d-%c%d", c, i, c, j) : fmt("%c%d", c, i); i = j + 1;
    }
    return s.empty() ? "#0" : s;
}
const char* CC[] = { "t","f","hi","ls","cc","cs","ne","eq","vc","vs","pl","mi","ge","lt","gt","le" };
std::string decode(D& d, unsigned op, bool& call) {
    int hi = op >> 12, r9 = op >> 9 & 7, m = op >> 3 & 7, r = op & 7, s = op >> 6 & 3, om = op >> 6 & 7;
    auto bad = [&] { d.bad = true; return std::string(); };
    switch (hi) {
    case 0: {
        if (op & 0x100) {
            if (m == 1) { int16_t o = d.w(); std::string a = hx(o) + "(" + an(r) + ")", z = om & 1 ? ".l" : ".w";
                return om & 2 ? "movep" + z + " " + dn(r9) + "," + a : "movep" + z + " " + a + "," + dn(r9); }
            static const char* b[] = { "btst", "bchg", "bclr", "bset" };
            return std::string(b[s]) + " " + dn(r9) + "," + ea(d, m, r, 0, s ? DALT : DATA);
        }
        if (r9 == 4) { static const char* b[] = { "btst", "bchg", "bclr", "bset" }; unsigned v = d.w(); if (v & 0xFF00) d.bad = true;
            return std::string(b[s]) + " #" + std::to_string(v & (m ? 7 : 31)) + "," + ea(d, m, r, 0, s ? DALT : DATA & ~IMM); }
        static const char* b[] = { "ori", "andi", "subi", "addi", "", "eori", "cmpi", "" };
        if (r9 == 7 || s == 3) return bad();
        if (m == 7 && r == 4) { if (r9 != 0 && r9 != 1 && r9 != 5) return bad(); if (s == 2) return bad();
            unsigned v = d.w(); return std::string(b[r9]) + SZ[s] + " #" + hx(s ? v : v & 255) + (s ? ",sr" : ",ccr"); }
        std::string i = s == 2 ? "#" + hx(d.l()) : s == 1 ? "#" + hx(d.w()) : "#" + hx(d.w() & 255);
        return std::string(b[r9]) + SZ[s] + " " + i + "," + ea(d, m, r, s, DALT);
    }
    case 1: case 2: case 3: {
        int z = hi == 1 ? 0 : hi == 3 ? 1 : 2; std::string a = ea(d, m, r, z, ALL); int64_t t = d.target;
        if (om == 1) { if (!z) return bad(); return std::string("movea") + SZ[z] + " " + a + "," + an(r9); }
        std::string b = ea(d, om, r9, z, DALT); if (d.target < 0) d.target = t;
        return std::string("move") + SZ[z] + " " + a + "," + b;
    }
    case 4: {
        if (op == 0x4AFC) return "illegal"; if (op == 0x4E70) return "reset"; if (op == 0x4E71) return "nop";
        if (op == 0x4E72) return "stop #" + hx(d.w()); if (op == 0x4E73) return "rte"; if (op == 0x4E75) return "rts";
        if (op == 0x4E76) return "trapv"; if (op == 0x4E77) return "rtr";
        if ((op & 0xFFF0) == 0x4E40) return "trap #" + std::to_string(op & 15);
        if ((op & 0xFFF8) == 0x4E50) { int16_t o = d.w(); return "link " + an(r) + ",#" + hx(o); }
        if ((op & 0xFFF8) == 0x4E58) return "unlk " + an(r);
        if ((op & 0xFFF8) == 0x4E60) return "move.l " + an(r) + ",usp";
        if ((op & 0xFFF8) == 0x4E68) return "move.l usp," + an(r);
        if ((op & 0xFF80) == 0x4E80) { call = !(op & 0x40); return std::string(op & 0x40 ? "jmp " : "jsr ") + ea(d, m, r, 3, CTRL); }
        if ((op & 0x1C0) == 0x1C0) return "lea " + ea(d, m, r, 3, CTRL) + "," + an(r9);
        if ((op & 0x1C0) == 0x180) return "chk.w " + ea(d, m, r, 1, DATA) + "," + dn(r9);
        if (op & 0x100) return bad();
        switch (r9) {
        case 0: return s == 3 ? "move.w sr," + ea(d, m, r, 1, DALT) : std::string("negx") + SZ[s] + " " + ea(d, m, r, s, DALT);
        case 1: return s == 3 ? bad() : std::string("clr") + SZ[s] + " " + ea(d, m, r, s, DALT);
        case 2: return s == 3 ? "move.w " + ea(d, m, r, 1, DATA) + ",ccr" : std::string("neg") + SZ[s] + " " + ea(d, m, r, s, DALT);
        case 3: return s == 3 ? "move.w " + ea(d, m, r, 1, DATA) + ",sr" : std::string("not") + SZ[s] + " " + ea(d, m, r, s, DALT);
        case 4:
            if (s == 0) return "nbcd " + ea(d, m, r, 0, DALT);
            if (s == 1) return m == 0 ? "swap " + dn(r) : "pea " + ea(d, m, r, 3, CTRL);
            if (m == 0) return std::string(s == 2 ? "ext.w " : "ext.l ") + dn(r);
            { unsigned l = d.w(); std::string e = ea(d, m, r, 3, CALT | DEC); return std::string("movem") + (s == 2 ? ".w " : ".l ") + regList(l, m == 4) + "," + e; }
        case 5: return s == 3 ? "tas " + ea(d, m, r, 0, DALT) : std::string("tst") + SZ[s] + " " + ea(d, m, r, s, DALT);
        case 6: if (s < 2) return bad(); { unsigned l = d.w(); std::string e = ea(d, m, r, 3, CTRL | INC); return std::string("movem") + (s == 2 ? ".w " : ".l ") + e + "," + regList(l, false); }
        }
        return bad();
    }
    case 5: {
        int c = op >> 8 & 15;
        if (s == 3) {
            if (m == 1) { uint32_t h = d.pc + d.at; int16_t o = d.w(); d.target = (uint32_t)(h + o); return std::string("db") + (c == 1 ? "ra" : CC[c]) + " " + dn(r) + "," + hx((uint32_t)(h + o)); }
            return std::string("s") + CC[c] + " " + ea(d, m, r, 0, DALT);
        }
        return std::string(op & 0x100 ? "subq" : "addq") + SZ[s] + " #" + std::to_string(r9 ? r9 : 8) + "," + ea(d, m, r, s, ALT);
    }
    case 6: {
        int c = op >> 8 & 15; uint32_t t; int8_t o = (int8_t)op; bool sh = o != 0;
        if (o == -1) return bad();
        if (sh) t = d.pc + 2 + o; else { int16_t v = d.w(); t = d.pc + 2 + v; }
        if (t & 1) return bad();
        d.target = t; call = c == 1;
        return std::string("b") + (c == 0 ? "ra" : c == 1 ? "sr" : CC[c]) + (sh ? ".s " : ".w ") + hx(t);
    }
    case 7: if (op & 0x100) return bad(); return "moveq #" + hx((int8_t)op) + "," + dn(r9);
    case 8: case 12: {
        if (s == 3) return std::string(hi == 8 ? "div" : "mul") + (op & 0x100 ? "s.w " : "u.w ") + ea(d, m, r, 1, DATA) + "," + dn(r9);
        if ((op & 0x1F0) == 0x100) { std::string n = hi == 8 ? "sbcd " : "abcd "; return m ? n + "-(" + an(r) + "),-(" + an(r9) + ")" : n + dn(r) + "," + dn(r9); }
        if (hi == 12 && (op & 0x130) == 0x100) {
            int o = op >> 3 & 31;
            if (o == 8) return "exg " + dn(r9) + "," + dn(r); if (o == 9) return "exg " + an(r9) + "," + an(r); if (o == 17) return "exg " + dn(r9) + "," + an(r);
            return bad();
        }
        std::string n = std::string(hi == 8 ? "or" : "and") + SZ[s] + " ";
        return op & 0x100 ? n + dn(r9) + "," + ea(d, m, r, s, MALT) : n + ea(d, m, r, s, DATA) + "," + dn(r9);
    }
    case 9: case 13: {
        std::string n = hi == 9 ? "sub" : "add";
        if (s == 3) { int z = op & 0x100 ? 2 : 1; return n + "a" + SZ[z] + " " + ea(d, m, r, z, ALL) + "," + an(r9); }
        if ((op & 0x130) == 0x100) return n + "x" + SZ[s] + " " + (m ? "-(" + an(r) + "),-(" + an(r9) + ")" : dn(r) + "," + dn(r9));
        return op & 0x100 ? n + SZ[s] + " " + dn(r9) + "," + ea(d, m, r, s, MALT) : n + SZ[s] + " " + ea(d, m, r, s, ALL) + "," + dn(r9);
    }
    case 11: {
        if (s == 3) { int z = op & 0x100 ? 2 : 1; return std::string("cmpa") + SZ[z] + " " + ea(d, m, r, z, ALL) + "," + an(r9); }
        if (!(op & 0x100)) return std::string("cmp") + SZ[s] + " " + ea(d, m, r, s, ALL) + "," + dn(r9);
        if (m == 1) return std::string("cmpm") + SZ[s] + " (" + an(r) + ")+,(" + an(r9) + ")+";
        return std::string("eor") + SZ[s] + " " + dn(r9) + "," + ea(d, m, r, s, DALT);
    }
    case 14: {
        static const char* b[] = { "as", "ls", "rox", "ro" }; std::string dir = op & 0x100 ? "l" : "r";
        if (s == 3) { if (op & 0x800) return bad(); return b[r9 & 3] + dir + ".w " + ea(d, m, r, 1, MALT); }
        return b[m & 3] + dir + SZ[s] + " " + (op & 0x20 ? dn(r9) : "#" + std::to_string(r9 ? r9 : 8)) + "," + dn(r);
    }
    case 10: return "dc.w " + fmt("$%04x", op) + (op & 0x0FF0 ? "" : "              ; Line-A");
    }
    return bad();
}
const std::map<int, const char*> GEMDOS = { {0,"Pterm0"},{1,"Cconin"},{2,"Cconout"},{3,"Cauxin"},{4,"Cauxout"},{5,"Cprnout"},{6,"Crawio"},{7,"Crawcin"},{8,"Cnecin"},{9,"Cconws"},{10,"Cconrs"},{11,"Cconis"},{14,"Dsetdrv"},{16,"Cconos"},{17,"Cprnos"},{18,"Cauxis"},{19,"Cauxos"},{25,"Dgetdrv"},{26,"Fsetdta"},{32,"Super"},{42,"Tgetdate"},{43,"Tsetdate"},{44,"Tgettime"},{45,"Tsettime"},{47,"Fgetdta"},{48,"Sversion"},{49,"Ptermres"},{54,"Dfree"},{57,"Dcreate"},{58,"Ddelete"},{59,"Dsetpath"},{60,"Fcreate"},{61,"Fopen"},{62,"Fclose"},{63,"Fread"},{64,"Fwrite"},{65,"Fdelete"},{66,"Fseek"},{67,"Fattrib"},{68,"Mxalloc"},{69,"Fdup"},{70,"Fforce"},{71,"Dgetpath"},{72,"Malloc"},{73,"Mfree"},{74,"Mshrink"},{75,"Pexec"},{76,"Pterm"},{78,"Fsfirst"},{79,"Fsnext"},{86,"Frename"},{87,"Fdatime"} };
const std::map<int, const char*> BIOS = { {0,"Getmpb"},{1,"Bconstat"},{2,"Bconin"},{3,"Bconout"},{4,"Rwabs"},{5,"Setexc"},{6,"Tickcal"},{7,"Getbpb"},{8,"Bcostat"},{9,"Mediach"},{10,"Drvmap"},{11,"Kbshift"} };
const std::map<int, const char*> XBIOS = { {0,"Initmous"},{1,"Ssbrk"},{2,"Physbase"},{3,"Logbase"},{4,"Getrez"},{5,"Setscreen"},{6,"Setpalette"},{7,"Setcolor"},{8,"Floprd"},{9,"Flopwr"},{10,"Flopfmt"},{12,"Midiws"},{13,"Mfpint"},{14,"Iorec"},{15,"Rsconf"},{16,"Keytbl"},{17,"Random"},{18,"Protobt"},{19,"Flopver"},{20,"Scrdmp"},{21,"Cursconf"},{22,"Settime"},{23,"Gettime"},{24,"Bioskeys"},{25,"Ikbdws"},{26,"Jdisint"},{27,"Jenabint"},{28,"Giaccess"},{29,"Offgibit"},{30,"Ongibit"},{31,"Xbtimer"},{32,"Dosound"},{33,"Setprt"},{34,"Kbdvbase"},{35,"Kbrate"},{36,"Prtblk"},{37,"Vsync"},{38,"Supexec"},{39,"Puntaes"},{64,"Blitmode"} };
const char* hwName(uint32_t a) {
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
    return nullptr;
}
}
Insn disasm68k(const uint8_t* p, size_t n, uint32_t pc) {
    Insn i; if (n < 2) { i.len = n; i.text = n ? fmt("dc.b $%02x", p[0]) : ""; return i; }
    D d{ p, n, pc }; unsigned op = be16(p); bool call = false; std::string t = decode(d, op, call);
    if (d.bad || t.empty()) { i.text = fmt("dc.w $%04x", op); return i; }
    i.len = d.at; i.text = t; i.target = d.target; i.isCall = call; return i;
}
std::string listing68k(const uint8_t* p, size_t n, uint32_t base, size_t maxLines) {
    std::string out; int pushed = -1; size_t a = 0, lines = 0; bool flow = true;   // flow: the last instruction runs on into the next
    while (a < n && lines++ < maxLines) {
        // readable text is shown as text
        size_t e = a; while (e < n && ((p[e] >= 32 && p[e] < 127) || p[e] == 13 || p[e] == 10 || p[e] == 27)) e++;
        size_t letters = 0; for (size_t k = a; k < e; k++) letters += (p[k] >= 'a' && p[k] <= 'z') || (p[k] >= 'A' && p[k] <= 'Z') || p[k] == ' ';
        if (e - a >= (flow ? 40u : 10u) && !(a + 2 <= n && be16(p + a) == 0x4E75) && letters * 10 >= (e - a) * 7) {
            std::string s, str; bool q = false; size_t stop = std::min(e, a + 48);
            for (size_t k = a; k < stop; k++) {
                if (p[k] >= 32 && p[k] != '\'') { if (!q) { str += str.empty() ? "'" : ",'"; q = true; } str += (char)p[k]; }
                else { if (q) { str += "'"; q = false; } str += (str.empty() ? "" : ",") + std::to_string(p[k]); }
            }
            if (q) str += "'";
            out += fmt("%06X  %-22s", (unsigned)(base + a), "") + "dc.b " + str + "\r\n"; a = stop; pushed = -1; flow = false; continue;
        }
        if (a & 1) { out += fmt("%06X  %-22sdc.b $%02x\r\n", (unsigned)(base + a), fmt("%02X", p[a]).c_str(), p[a]); a++; flow = false; continue; }
        size_t z = a; while (z < n && !p[z]) z++;
        if (z - a >= 16) { z = z == n ? n : z & ~(size_t)1; out += fmt("%06X  %-22sds.b %u\r\n", (unsigned)(base + a), "00 ...", (unsigned)(z - a)); a = z; pushed = -1; flow = false; continue; }
        Insn i = disasm68k(p + a, n - a, base + a); std::string hex, note;
        for (unsigned k = 0; k + 1 < i.len; k += 2) hex += fmt("%04X ", be16(p + a + k));
        unsigned op = n - a >= 2 ? be16(p + a) : 0;
        if (op == 0x3F3C && n - a >= 4) pushed = be16(p + a + 2);
        else if (op == 0x4267) pushed = 0;
        else if (op == 0x2F3C || op == 0x487A || op == 0x4879) {}
        if (i.text.rfind("trap #", 0) == 0) {
            int t = atoi(i.text.c_str() + 6); const std::map<int, const char*>* m = t == 1 ? &GEMDOS : t == 13 ? &BIOS : t == 14 ? &XBIOS : nullptr;
            note = t == 1 ? "GEMDOS" : t == 13 ? "BIOS" : t == 14 ? "XBIOS" : t == 2 ? "GEM (AES/VDI)" : "";
            if (m && pushed >= 0 && m->count(pushed)) note += std::string(" ") + m->at(pushed);
            pushed = -1;
        } else if (i.target >= 0 && i.text.find("(pc") == std::string::npos && op >> 12 != 6 && (op & 0xF0F8) != 0x50C8) { if (const char* h = hwName((uint32_t)i.target)) note = h; }
        size_t sp = i.text.find(' '); std::string mn = i.text.substr(0, sp), ar = sp == std::string::npos ? "" : i.text.substr(sp + 1);
        std::string l = fmt("%06X  %-22s%-8s", (unsigned)(base + a), hex.c_str(), mn.c_str()) + ar;
        if (!note.empty()) { if (l.size() < 62) l.resize(62, ' '); l += " ; " + note; }
        while (!l.empty() && l.back() == ' ') l.pop_back();
        out += l + "\r\n"; a += i.len ? i.len : 1;
        flow = !(op == 0x4E75 || op == 0x4E73 || op == 0x4E77 || op >> 8 == 0x60 || (op & 0xFFC0) == 0x4EC0 || (op & 0xFFF0) == 0x4E40 || i.text.rfind("dc.", 0) == 0);
        if (op == 0x4E75 || op == 0x4E73) out += "\r\n";
    }
    if (a < n) out += fmt("... %u more bytes\r\n", (unsigned)(n - a));
    return out;
}
