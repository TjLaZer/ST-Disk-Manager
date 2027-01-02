// The boot menu maker, virus check, reading many floppies and making ZIPs: one set of windows for Windows and the Mac - by TjLaZer 2026
#include "hostui.h"
#include "bootmenu.h"
#include "floppy.h"
#include "media.h"
#include "pack.h"
#include "st/stcode.h"
#include "st/stview.h"
#include "miniz.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <ctime>
typedef std::vector<std::string> Strs; typedef std::vector<uint32_t> Px;
std::string stToU8(const std::string& s) { std::string o; for (char32_t c : stToUnicode(s)) { if (c < 0x80) o += (char)c; else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); } else { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); } } return o; }
std::string u8ToSt(const std::string& s) { std::u32string u; for (size_t i = 0; i < s.size();) { unsigned char c = s[i++]; int n = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3; char32_t v = n == 0 ? c : n == 1 ? c & 31 : n == 2 ? c & 15 : c & 7; while (n-- && i < s.size()) v = v << 6 | (s[i++] & 63); u += v; } return unicodeToSt(u); }
// The menu's letters go from space to ~
static std::string plain(const std::string& u8) { std::string o; for (size_t i = 0; i < u8.size(); i++) { unsigned char c = u8[i]; if (c >= 32 && c < 127) o += (char)c; else if (c >= 0xC0) { if (c == 0xE2 && i + 2 < u8.size() && (unsigned char)u8[i + 1] == 0x80) { unsigned char q = u8[i + 2]; o += q == 0x98 || q == 0x99 ? '\'' : q == 0x9C || q == 0x9D ? '"' : q == 0x93 || q == 0x94 ? '-' : ' '; } else o += '?'; } else if (c == 9 || c == 10) o += ' '; } return o; }

// ------------------------------------------------------------ virus check
int virusLook(const Disk& d, std::string& name, std::string& why) { name.clear(); why.clear(); if (d.img.size() < 512) return VR_NONE; const char* n = nullptr; char w[600] = ""; int r = vir_scan(d.img.data(), &n, w); if (n) name = n; why = w; while (!why.empty() && why.back() == '\n') why.pop_back(); return r; }
bool virusWindow(Host& h, const Disk& d, bool opening) {
    std::string n, w; int r = virusLook(d, n, w); if (opening && r < VR_LIKE) return false; std::string found = w.empty() ? "" : "\n\nWhat was found:\n" + w;
    if (r < VR_ODD) { h.message(std::string(r == VR_BOOT ? "No virus found. The boot sector starts a program when the ST starts, as many games do." : "No virus found. The boot sector starts nothing.") + found + "\n\nThis looks at the boot sector, where almost all ST viruses are. A virus that hides its code can be missed, and viruses inside program files are not checked.", { "OK" }); return false; }
    std::string s = r == VR_KNOWN ? "This disk has a virus in its boot sector: " + n + ".\n\nClean the boot sector? The files stay as they are." : r == VR_LIKE ? "The boot sector of this disk acts like a virus" + (n.empty() ? std::string() : " (probably the " + n + ")") + ".\n\nClean it? The files stay as they are. If this is a game that starts by itself, it may need its boot sector: keep a copy of the disk." : "The boot sector does some things that viruses do. Some games, copiers and virus killers do them too.\n\nClean it?";
    return h.message(s + found + "\n\nUndo brings the old boot sector back.", { "Clean", "Leave it" }) == 0;
}

// ------------------------------------------------------------ packing
Bytes packData(const Bytes& b) { uint32_t n = 0; uint8_t* p = ice_pack(b.data(), (uint32_t)b.size(), &n); if (!p) throw Err(st_error()); Bytes o(p, p + n); free(p); Packed k; if (!findPacked(o, k) || unpack(o, k) != b) throw Err("The packed file did not pass its check, so it was left as it is."); return o; }
static time_t stTime(uint16_t d, uint16_t t) { struct tm m{}; m.tm_year = 80 + (d >> 9); m.tm_mon = std::max(0, (d >> 5 & 15) - 1); m.tm_mday = std::max(1, d & 31); m.tm_hour = t >> 11; m.tm_min = t >> 5 & 63; m.tm_sec = (t & 31) * 2; m.tm_isdst = -1; return mktime(&m); }
Bytes zipOf(const Disk& d, const std::vector<DirEnt>& v) {
    mz_zip_archive z{}; if (!mz_zip_writer_init_heap(&z, 0, 65536)) throw Err("There is not enough memory."); std::string bad;
    auto add = [&](const std::string& path, const DirEnt& e) { std::string n = path; for (auto& c : n) if (c == '\\') c = '/'; if (e.isDir()) n += '/'; Bytes b; if (!e.isDir()) b = d.read(e); MZ_TIME_T t = stTime(e.date, e.time); if (bad.empty() && !mz_zip_writer_add_mem_ex_v2(&z, n.c_str(), b.data(), b.size(), nullptr, 0, e.isDir() ? 0 : MZ_BEST_COMPRESSION, 0, 0, &t, nullptr, 0, nullptr, 0)) bad = n; };
    void* p = nullptr; size_t n = 0; try { for (auto& e : v) { add(e.name, e); if (e.isDir()) d.walk(e.cluster, e.name + "\\", [&](const std::string& path, const DirEnt& x) { add(path, x); }); } } catch (...) { mz_zip_writer_end(&z); throw; }
    if (!bad.empty() || !mz_zip_writer_finalize_heap_archive(&z, &p, &n)) { mz_zip_writer_end(&z); throw Err("The ZIP could not be made" + (bad.empty() ? std::string(".") : ": " + bad)); } Bytes o((uint8_t*)p, (uint8_t*)p + n); mz_free(p); mz_zip_writer_end(&z); return o;
}
bool zipWindow(Host& h, Disk& d, unsigned dir, const std::vector<DirEnt>& v, std::string& made) {
    std::string n = v.size() == 1 ? v[0].name.substr(0, v[0].name.find('.')) : d.label().substr(0, 8); n = cleanName(n.empty() ? "FILES" : n); n = n.substr(0, n.find('.')); auto u = h.window("Make a ZIP", 340, 150);
    u->label(14, 15, 50, "Name:"); int ed = u->edit(64, 12, 120, stToU8(n), 8, nullptr); u->label(190, 15, 60, ".ZIP"); u->label(14, 49, 50, "Put it:"); int to = u->combo(64, 46, 262, { "On this disk", "In a folder on this computer" }, 0, nullptr); u->label(14, 78, 310, v.size() == 1 ? "One item goes into it." : fmt("%d items go into it.", (int)v.size())); Ui* q = u.get();
    u->button(146, 110, 86, "OK", [=] { q->end(1); }, true); u->button(240, 110, 86, "Cancel", [=] { q->end(0); }); if (!u->run(ed)) return false; n = upper(u8ToSt(u->text(ed))); n = cleanName((n.empty() ? "FILES" : n) + ".ZIP");
    Bytes z = zipOf(d, v); if (u->sel(to)) { std::string f = stToU8(n); if (!h.saveAs("Save the ZIP", f, "zip")) return false; h.write(f, z); made = f; return true; }
    DirEnt x; if (d.find(dir, n, x)) { if (x.isDir()) throw Err("There is a folder called " + stToU8(n) + "."); if (h.message(stToU8(n) + " is already on the disk. Replace it?", { "Replace", "Cancel" })) return false; } uint16_t a, t; h.now(a, t); d.write(dir, n, z, a, t); made = n; return true;
}

// ------------------------------------------------------------ many floppies in a row
static std::string nextName(std::string s) {     // DISK009 to DISK010
    size_t i = s.size(); while (i && isdigit((unsigned char)s[i - 1])) { if (s[--i] != '9') { s[i]++; return s; } s[i] = '0'; } if (i == s.size()) return s + "002"; return s.substr(0, i) + "1" + s.substr(i);
}
static std::string safeFile(std::string s) { for (auto& c : s) if ((unsigned char)c < 32 || strchr("/\\:*?\"<>|", c)) c = '_'; while (!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back(); while (!s.empty() && s[0] == ' ') s.erase(0, 1); return s; }
void manyFloppies(Host& h) {
    static std::string dir, name = "DISK001"; static int msa = 1; { auto u = h.window("Read many floppies", 460, 236); Ui* q = u.get();
        u->label(14, 14, 432, "Reads one floppy after the other and saves each as a disk image. The number in the name goes up by itself, and DISKLOG.TXT lists every disk.", 3); u->label(14, 75, 76, "First name:"); int ed = u->edit(92, 72, 180, name, 60, nullptr); u->label(14, 107, 76, "Save as:"); int fm = u->combo(92, 104, 300, { "MSA, smaller", "ST, exact copy" }, !msa, nullptr); u->label(14, 139, 76, "In folder:"); int fo = u->edit(92, 136, 268, dir, 1000, nullptr);
        u->button(366, 134, 80, "Browse...", [=, &h] { std::string p; if (h.folder("Save the disks in", p)) q->setText(fo, p); }); u->button(262, 194, 88, "Start", [=, &h] { if (q->text(fo).empty()) { std::string p; if (!h.folder("Save the disks in", p)) return; q->setText(fo, p); } q->end(1); }, true); u->button(358, 194, 88, "Cancel", [=] { q->end(0); });
        if (!u->run(ed)) return; name = safeFile(q->text(ed)); msa = !q->sel(fm); dir = q->text(fo); if (name.empty()) name = "DISK001"; }
    std::string ext = msa ? ".msa" : ".st", log; int cnt = 0, bads = 0, vir = 0; std::string last;
    for (;;) {
        while (h.exists(h.join(dir, name + ext))) name = nextName(name); bool go; std::string path; { auto u = h.window("Next floppy", 400, last.empty() ? 128 : 170); Ui* q = u.get(); int y = 14; if (!last.empty()) { u->label(14, y, 372, last, 2); y += 42; } u->label(14, y, 372, fmt("Put floppy %d in the drive.", cnt + 1)); y += 30; u->label(14, y + 3, 60, "Save as:"); int ed = u->edit(76, y, 220, name, 60, nullptr); u->label(302, y + 3, 60, ext); y += 44; u->button(202, y, 88, "Read", [=] { q->end(1); }, true); u->button(298, y, 88, "Finish", [=] { q->end(0); }); go = u->run(ed); if (go && !safeFile(q->text(ed)).empty()) name = safeFile(q->text(ed)); }
        if (!go) break; path = h.join(dir, name + ext); if (h.exists(path) && h.message(name + ext + " is already there. Replace it?", { "Replace", "Cancel" })) continue;
        FloppyJob j; j.kind = FloppyJob::READ; if (!h.floppy(j)) break; if (!j.ok) { if (!j.error.empty()) h.message(j.error, { "OK" }); last = "The last one was not read."; continue; }
        int bad = j.disk.badSectors(); if (bad) { int q = h.message(fmt("%d sector(s) of this floppy could not be read correctly.\n\nCleaning the drive's heads may help.", bad), { "Keep it", "Read it again", "Skip it" }); if (q == 1) { last = "The same floppy again."; continue; } if (q == 2) { last = "Skipped. Put the next one in."; continue; } }
        try {
            Disk d; d.load(j.disk.img, "ST"); d.geo = j.disk.geo; h.write(path, msa ? d.saveMSA() : d.saveST()); cnt++; bads += bad > 0; std::string vn, why; int v = virusLook(d, vn, why); vir += v >= VR_LIKE; int files = 0; if (d.dos) d.walk(0, "", [&](const std::string&, const DirEnt& e) { files += !e.isDir(); });
            std::string li = fmt("%-20s %5dK  %-12s %3d files  ", (name + ext).c_str(), (int)(d.img.size() / 1024), d.dos ? stToU8(d.label()).c_str() : "(no files)", files) + (bad ? fmt("%d bad sector(s)", bad) : !j.disk.hard.empty() ? "ok, weak" : "ok"); if (v >= VR_ODD) li += v == VR_ODD ? ", boot sector looks odd" : v == VR_LIKE ? ", boot sector ACTS LIKE A VIRUS" + (vn.empty() ? "" : " (" + vn + ")") : ", VIRUS: " + vn; log += li + "\n"; li += "\r\n"; h.write(h.join(dir, "DISKLOG.TXT"), Bytes(li.begin(), li.end()), true);
            last = name + ext + " is saved." + (v >= VR_LIKE ? " It has a virus in its boot sector: open it and use Disk, Check for viruses." : bad ? fmt(" It has %d bad sector(s).", bad) : ""); name = nextName(name);
        } catch (Err& e) { h.message(e.what(), { "OK" }); last = "The last one was not saved."; }
    }
    if (cnt) h.report("Floppies read", fmt("%d floppies saved in ", cnt) + dir + "\n" + (bads ? fmt("%d with bad sectors\n", bads) : "") + (vir ? fmt("%d with a virus in the boot sector\n", vir) : "") + "\n" + log);
}

// ------------------------------------------------------------ boot menu maker
static uint32_t pc(int c) { return (c >> 8 & 7) * 255 / 7 << 16 | (c >> 4 & 7) * 255 / 7 << 8 | (c & 7) * 255 / 7; }
namespace {
struct Maker {
    Host& h; Disk& d; BootMenu m; bool had, changed = false, saved = false, busy = false; std::unique_ptr<Ui> u; Ui* q; enum { GAMES, TEXT, LETTERS, THEME, COLORS, LAYOUT, SPACING }; int pg = 0; std::chrono::steady_clock::time_point t0; double owed = 0;
    int tabs, prev, note, list, lname, how, themes[NTHEME], tnames[NTHEME], back, sws[NCOL], sname, rgbc, grid, sel = K_TITLE, f[2], st[2], ef[2], sz[2], sm[2], bUp, bDown, bSort, bDel, bAdd; Strs pics;
    Maker(Host& x, Disk& y) : h(x), d(y) { had = m.load(d); }
    void live() { m.begin(); stv_tick(1); draw(); u->setText(note, !m.note.empty() ? m.note : m.c.pic && (m.c.tsmooth || m.c.ismooth) ? "Smooth letters are not used on a picture. You see them with another background." : crowded() ? "Some names are too long for this size, so they get smaller letters." : changed && had ? "Save on disk replaces the menu that this disk has." : had ? "This disk has a menu already, and this is it. Save on disk replaces it." : "Click a game in the preview to choose it. On a real ST the plain letters look a little different."); }
    bool crowded() { if (!m.c.isize || m.c.isize == 3) return false; for (int i = 0; i < m.c.n; i++) if (!stv_fits(i)) return true; return false; }
    void draw() { Px p(64000); stv_rgb(p.data()); u->paint(prev, 320, 200, p); }
    void touch() { if (busy) return; changed = true; live(); if (pg == GAMES) { stv_select(u->sel(list)); draw(); } if (pg == THEME) thumbs(); if (pg == COLORS) colors(); }
    void line(int i, std::string& o) { std::string p = m.c.it[i].path; o = std::string(1, i < 26 ? 'A' + i : '1' + i - 26) + "\t" + stToU8(m.c.it[i].label) + "    (" + stToU8(p.substr(p.rfind('\\') + 1)) + ")"; }
    void fillList(int s) { Strs v(m.c.n); for (int i = 0; i < m.c.n; i++) line(i, v[i]); u->items(list, v, std::min<int>(s, m.c.n - 1)); picked(); bool own = !m.c.all; for (int i : { bUp, bDown, bDel, bAdd, bSort }) u->enable(i, own); }
    void picked() { int i = u->sel(list); busy = true; u->setText(lname, i < 0 ? "" : stToU8(m.c.it[i].label)); u->enable(lname, i >= 0); busy = false; stv_select(i); draw(); }
    void shift(int a, int b) { if (m.c.all || b < 0 || b >= m.c.n || a < 0) return; m.move(a, b); fillList(b); touch(); stv_select(b); draw(); }
    void addGames() {
        Strs all = programsOn(d), v; for (auto& p : all) { bool in = false; for (int i = 0; i < m.c.n; i++) in |= p == m.c.it[i].path; if (!in) v.push_back(p); } if (v.empty()) { h.message(all.empty() ? "There are no programs on this disk yet. Add some first." : "Every program on this disk is in the menu already.", { "OK" }); return; }
        auto w = h.window("Add games", 360, 380); Ui* x = w.get(); w->label(12, 12, 336, "Programs on this disk. Choose one or more:"); Strs s; for (auto& p : v) s.push_back(stToU8(p.substr(1))); int li = w->list(12, 34, 336, 296, true, nullptr, [=] { x->end(1); }, nullptr); w->items(li, s, 0); w->button(12, 342, 86, "All", [=] { x->end(2); }); w->button(166, 342, 86, "Add", [=] { x->end(1); }, true); w->button(262, 342, 86, "Cancel", [=] { x->end(0); });
        int r = w->run(li); if (!r) return; Strs g; for (int i = 0; i < m.c.n; i++) g.push_back(m.c.it[i].path); if (r == 2) g.insert(g.end(), v.begin(), v.end()); else for (int i : x->sels(li)) g.push_back(v[i]); m.games(g); fillList(m.c.n - 1); touch(); if (g.size() > MITEMS) h.message(fmt("There is room for %d games. %d were left out.", MITEMS, (int)g.size() - MITEMS), { "OK" });
    }
    void thumbs() {     // each theme with this menu's own text and letters
        for (int i = 0; i < NTHEME; i++) { BootMenu t = m; t.theme(i); t.c.pic = 0; t.bands(); t.begin(&t.c); stv_tick(1); Px p(64000); stv_rgb(p.data()); Px o(100 * 64); bool on = m.c.theme == i && !m.own && !m.c.pic; for (int y = 0; y < 64; y++) for (int x = 0; x < 100; x++) { if (x < 3 || y < 2 || x > 96 || y > 61) { o[y * 100 + x] = on ? 0xFF8A00 : 0x9AA4AE; if (!on && (x < 2 || y < 1 || x > 97 || y > 62)) o[y * 100 + x] = 0xE8ECEF; continue; } int r = 0, g = 0, b = 0, n = 0; for (int yy = (y - 2) * 200 / 60; yy < (y - 1) * 200 / 60; yy++) for (int xx = (x - 3) * 320 / 94; xx < (x - 2) * 320 / 94; xx++) { uint32_t c = p[yy * 320 + xx]; r += c >> 16; g += c >> 8 & 255; b += c & 255; n++; } o[y * 100 + x] = r / n << 16 | g / n << 8 | b / n; } u->paint(themes[i], 100, 64, o); }
        m.begin(); stv_tick(1);
    }
    static const char* colorName(int k) { static const char* const N[NCOL] = { "Background", "Background 2", "Title", "Title, lower half", "Small text", "Games", "Chosen game", "Bar", "Scrolling text", "Shadow" }; return N[k]; }
    int shown(int k) { return k == K_SEL ? SELCOL(&m.c) : m.c.col[k]; }
    void colors() {
        for (int k = 0; k < NCOL; k++) { Px p(28 * 20, pc(shown(k))); for (int y = 0; y < 20; y++) for (int x = 0; x < 28; x++) { bool e = x < 1 || y < 1 || x > 26 || y > 18, i = x < 3 || y < 3 || x > 24 || y > 16; if (k == sel && i) p[y * 28 + x] = e ? 0x303840 : 0xFF8A00; else if (e) p[y * 28 + x] = 0x808890; } u->paint(sws[k], 28, 20, p); }
        u->setText(sname, std::string(colorName(sel)) + (stv_used(sel) ? "" : ": not used in this menu now")); int c = shown(sel); const int W = 272; Px p(W * 66, 0x7A828C);
        for (int j = 0; j < 3; j++) { int s = 8 - j * 4, v = c >> s & 7; for (int i = 0; i < 8; i++) for (int y = 0; y < 18; y++) for (int x = 0; x < 31; x++) { bool e = x < 1 || y < 1 || x > 29 || y > 16, on = i == v && (x < 3 || y < 3 || x > 27 || y > 14); p[(j * 22 + y + 2) * W + i * 34 + x] = on ? e ? 0x303840 : 0xFF8A00 : e ? 0x808890 : pc((c & ~(7 << s)) | i << s); } } u->paint(rgbc, W, 66, p);
        Px g(296 * 146, 0x7A828C); for (int i = 0; i < 512; i++) { int R = i >> 6, G = i >> 3 & 7, B = i & 7, X = (R & 3) * 74 + B * 9, Y = (R >> 2) * 74 + G * 9, v = R << 8 | G << 4 | B; for (int y = 0; y < 9; y++) for (int x = 0; x < 9; x++) { bool e = x < 1 || y < 1 || x > 7 || y > 7; g[(Y + y) * 296 + X + x] = v == c && e ? (G * 2 + R + B > 14 ? 0 : 0xFFFFFF) : pc(v); } } u->paint(grid, 296, 146, g);
    }
    void setColor(int v) { if (shown(sel) == v) return; if (sel == K_SEL && m.c.sel && v == TH[m.c.theme].col[K_SEL]) v ^= 1; /* that one means: like the frame */ m.c.col[sel] = v; if (sel < 2) m.c.nband = 0; m.own = !m.sameTheme(); touch(); }
    void pick(int k) { if (k < 0 || k >= NCOL) return; sel = k; colors(); }
    void backItems() { Strs s = { "One color", "Color bands", "Moving bands", "Stars", "Frame", "A picture from this computer..." }; for (auto& p : pics) s.push_back("Picture: " + stToU8(p.substr(1))); u->items(back, s, m.c.pic ? 5 : m.c.bg); }
    void setBack() {
        int i = u->sel(back); if (i < 5) { m.background(i); touch(); return; } try { Px rgb; if (i == 5) { if (!h.picture(rgb)) { backItems(); return; } } else { DirEnt e; if (!findPath(d, pics[i - 6], e)) return; Pic p = loadPicture(d.read(e), extOf(e.name)); if (!p.ok()) throw Err("This picture cannot be read."); rgb.resize(64000); for (int y = 0; y < 200; y++) for (int x = 0; x < 320; x++) { int r = 0, g = 0, b = 0, n = 0, x0 = x * p.w / 320, x1 = std::max(x0 + 1, (x + 1) * p.w / 320), y0 = y * p.h / 200, y1 = std::max(y0 + 1, (y + 1) * p.h / 200); for (int a = y0; a < y1 && a < p.h; a++) for (int c = x0; c < x1 && c < p.w; c++) { uint32_t v = p.rgb[(size_t)a * p.w + c]; r += v >> 16 & 255; g += v >> 8 & 255; b += v & 255; n++; } rgb[y * 320 + x] = r / n << 16 | g / n << 8 | b / n; } }
            m.pic = pictureTo8(rgb); m.c.pic = 1; touch(); } catch (Err& e) { h.message(e.what(), { "OK" }); } backItems();
    }
    // ST in Small is the 8 x 8 font of the ST, the other sizes are made from its 8 x 16 one
    void letters(int w) { auto& c = m.c; int F = u->sel(f[w]), Z = u->sel(sz[w]); static const u8 S[4] = { 3, 0, 1, 2 }; (w ? c.ifont : c.tfont) = F ? F + 1 : Z > 0; (w ? c.isize : c.tsize) = F || Z ? S[Z] : 0; if (!F) { (w ? c.ismooth : c.tsmooth) = 0; u->setSel(sm[w], 0); } (w ? c.istyle : c.tstyle) = u->sel(st[w]); (w ? c.ieff : c.teff) = u->sel(ef[w]); touch(); }
    void smooth(int w) { auto& c = m.c; bool on = u->sel(sm[w]); (w ? c.ismooth : c.tsmooth) = on; if (on && !u->sel(f[w])) { u->setSel(f[w], 3); letters(w); return; } touch(); }
    void put(char* to, int id, int n) { std::string s = plain(u->text(id)); memset(to, 0, n + 1); memcpy(to, s.data(), std::min<size_t>(s.size(), n)); touch(); }
    // spacing: as it is on the screen, in pixels
    static const int NSP = 5; int sps[NSP], spv[NSP];
    static int spNormal(int i) { static const int D[NSP] = { 5, 4, 3, 4, 1 }; return D[i]; }
    int space(int i) { const MCfg& c = m.c; int k = (u8)SP_LAST(&c); return spNormal(i) + (i == 0 ? (signed char)SP_TOP(&c) : i == 1 ? (signed char)SP_SUB(&c) : i == 2 ? k & 15 : i == 3 ? (signed char)SP_FOOT(&c) : (k >> 4) * 2); }
    void spaces(bool normal) { int v[NSP]; for (int i = 0; i < NSP; i++) { if (normal) u->setSel(sps[i], i == 4 ? 0 : spNormal(i)); v[i] = u->sel(sps[i]) - (i == 4 ? 0 : spNormal(i)); } MCfg& c = m.c; SP_TOP(&c) = (char)v[0]; SP_SUB(&c) = (char)v[1]; SP_LAST(&c) = (char)(v[2] | v[4] << 4); SP_FOOT(&c) = (char)v[3]; for (int i = 0; i < NSP; i++) u->setText(spv[i], std::to_string(space(i))); touch(); }
    bool save() { try { uint16_t a, t; h.now(a, t); m.save(d, a, t); saved = true; return true; } catch (Err& e) { h.message(e.what(), { "OK" }); return false; } }
    void close() { if (changed) { int r = h.message("Your changes are not saved yet. Save the menu on the disk first?", { "Save", "Don't save", "Back" }); if (r == 2) return; if (r == 0 && !save()) return; } u->end(saved); }
    // a menu in a file of its own, for other disks
    void saveFile() { std::string n; for (const char* p = m.c.title; *p; p++) n += strchr("/\\:*?\"<>|", *p) ? '_' : *p; while (!n.empty() && (n.back() == ' ' || n.back() == '.')) n.pop_back(); n = (n.empty() ? "Menu" : n) + ".mnu"; try { m.bands(); if (!h.saveAs("Save the menu for other disks", n, "mnu")) return; h.write(n, m.file()); u->setText(note, "The menu is saved. On another disk, press Load menu to use it: the games stay those of that disk."); } catch (Err& e) { h.message(e.what(), { "OK" }); } }
    void loadFile() { try { Bytes b; if (!h.openFile("Load a menu", "mnu", b)) return; m.fromFile(b, d); changed = true; u->end(AGAIN); } catch (Err& e) { h.message(e.what(), { "OK" }); } }
    enum { AGAIN = 7 }; bool run() { int r; while ((r = once()) == AGAIN) ; return r && saved; }      // after loading, the window is made again with the new settings
    int once() {
        bool big = h.screenWidth() >= 1036; int PW = big ? 640 : 480; pg = 0; int PH = PW * 5 / 8, X = 12, L = 350, R = X + L + 14, W = R + PW + 12, H = 498; u = h.window("Boot menu maker", W, H); q = u.get(); pics = picturesOn(d); int x = X + 16, y0 = 46; auto& c = m.c; Ui& o = *u;
        prev = o.canvas(R, 12, PW, PH, [=, this](int a, int b) { if (pg == COLORS) { pick(stv_color(a, b)); return; } int i = stv_item(a, b); if (i < 0) return; stv_select(i); if (pg == GAMES) { u->setSel(list, i); picked(); } draw(); }); note = o.label(R, PH + 20, PW, "", 2); o.button(R, H - 40, 106, "Load menu...", [=, this] { loadFile(); }); o.button(R + 112, H - 40, 120, "Save menu as...", [=, this] { saveFile(); }); o.button(R + PW - 210, H - 40, 112, "Save on disk", [=, this] { if (save()) u->end(1); }); o.button(R + PW - 92, H - 40, 92, "Cancel", [=, this] { close(); }); o.closing = [=, this] { close(); };
        tabs = o.tabs(X, 10, L, 448, { "Games", "Text", "Letters", "Theme", "Colors", "Layout", "Spacing" }, [=, this] { pg = u->sel(tabs); u->show(pg); if (pg == THEME) thumbs(); if (pg == COLORS) colors(); });
        // games
        o.page = GAMES; how = o.combo(x, y0, 296, { "Games I choose, in my order", "Every program on the disk, A to Z", "Every program, in the order on the disk" }, c.all == 2 ? 1 : c.all == 1 ? 2 : 0, [=, this] { int k = u->sel(how); m.c.all = k == 1 ? 2 : k == 2; if (k) m.fill(d); fillList(0); touch(); });
        list = o.list(x, y0 + 32, 296, 252, false, [=, this] { picked(); }, nullptr, [=, this](int a, int b) { shift(a, b); }); int y = y0 + 292; bUp = o.button(x, y, 56, "Up", [=, this] { int i = u->sel(list); shift(i, i - 1); }); bDown = o.button(x + 60, y, 56, "Down", [=, this] { int i = u->sel(list); if (i >= 0) shift(i, i + 1); });
        bSort = o.button(x + 120, y, 56, "Sort...", [=, this] { int r = h.message("Sort the games by name, or put them in the order on the disk? You can still move them after that.", { "A to Z", "Z to A", "As on the disk", "Cancel" }); if (r < 3) m.sort(r + 1, d), fillList(0), touch(); }); bAdd = o.button(x + 180, y, 54, "Add...", [=, this] { addGames(); }); bDel = o.button(x + 238, y, 58, "Remove", [=, this] { int i = u->sel(list); if (i < 0) return; Strs g; for (int k = 0; k < m.c.n; k++) if (k != i) g.push_back(m.c.it[k].path); m.games(g); fillList(i); touch(); });
        o.label(x, y + 39, 90, "Name shown:"); lname = o.edit(x + 84, y + 36, 212, "", LABELN, [=, this] { int i = u->sel(list); if (busy || i < 0) return; m.name(i, plain(u->text(lname))); std::string s; Strs v(m.c.n); for (int k = 0; k < m.c.n; k++) line(k, v[k]); u->items(list, v, i); touch(); stv_select(i); draw(); }); o.label(x, y + 64, 296, "Drag a line to move it. Names: up to 35 letters.");
        // text
        o.page = TEXT; y = y0; struct { const char* n; char* p; } T[3] = { { "Title at the top:", c.title }, { "Small text below the title:", c.sub }, { "Line at the bottom:", c.foot } }; for (auto& t : T) { o.label(x, y, 296, t.n); char* p = t.p; auto id = std::make_shared<int>(); *id = o.edit(x, y + 18, 296, stToU8(t.p), 40, [=, this] { put(p, *id, 40); }); y += 50; }
        o.label(x, y, 296, "Scrolling text, up to 1000 letters. Empty: none."); int sc = -1; { auto id = std::make_shared<int>(); *id = sc = o.memo(x, y + 18, 296, 138, stToU8(c.text), TEXTN, [=, this] { put(m.c.text, *id, TEXTN); }); } y += 164; o.label(x, y, 90, "Size:"); o.label(x + 100, y, 90, "Letters:"); o.label(x + 200, y, 90, "Speed:"); int z = c.scr & 15; static int ids[3];
        auto scr = [=, this] { m.c.scr = (u->sel(ids[0]) == 0 ? 1 : u->sel(ids[0]) == 2 ? 2 : 0) | u->sel(ids[1]) << 4; int v = u->sel(ids[2]); m.c.speed = v == 2 ? 4 : v + 1; touch(); }; ids[0] = o.combo(x, y + 17, 92, { "Small", "Normal", "Large" }, z == 1 ? 0 : z == 2 ? 2 : 1, scr); ids[1] = o.combo(x + 100, y + 17, 92, { "ST", "Serif", "Comic", "Round" }, c.scr >> 4, scr); ids[2] = o.combo(x + 200, y + 17, 96, { "Slow", "Normal", "Fast" }, c.speed < 2 ? 0 : c.speed < 3 ? 1 : 2, scr);
        // letters
        o.page = LETTERS; y = y0; static const u8 ZO[4] = { 1, 2, 3, 0 };
        for (int w = 0; w < 2; w++) { o.label(x, y, 296, w ? "LETTERS OF THE GAMES" : "LETTERS OF THE TITLE"); y += 24; auto go = [=, this] { letters(w); }; const Strs N[4] = { { "ST", "Serif", "Comic", "Round" }, { "Normal", "Bold", "Slanted", "Techno", "Hollow", "Striped" }, { "Plain", "Shadow", "Outline", "Two colors", "Two colors and shadow" }, { "Small", "Normal", "Wide", "Large" } }; const char* const K[4] = { "Letters:", "Style:", "Effect:", "Size:" }; int F = w ? c.ifont : c.tfont, Z = w ? c.isize : c.tsize; int cur[4] = { std::max(0, F - 1), w ? c.istyle : c.tstyle, w ? c.ieff : c.teff, F ? F < 2 && Z == 3 ? 0 : ZO[Z] : Z && Z < 3 ? 2 : 0 }, *id[4] = { f + w, st + w, ef + w, sz + w }; for (int k = 0; k < 4; k++) { o.label(x, y + 3, 64, K[k]); *id[k] = o.combo(x + 66, y, 190, N[k], cur[k], go); y += 28; } sm[w] = o.check(x + 66, y + 2, 220, "Smooth, with shades", w ? c.ismooth : c.tsmooth, [=, this] { smooth(w); }); y += 48; }
        o.label(x, y - 8, 296, "Smooth needs Serif, Comic or Round.", 1);
        // themes
        o.page = THEME; for (int i = 0; i < NTHEME; i++) { int a = x + i % 3 * 99, b = y0 + i / 3 * 82; themes[i] = o.canvas(a, b, 98, 62, [=, this](int, int) { m.c.pic = 0; m.theme(i); backItems(); touch(); }); tnames[i] = o.label(a + 2, b + 63, 96, TH[i].name); } y = y0 + 4 * 82 + 6; o.label(x, y + 3, 80, "Background:"); back = o.combo(x + 78, y, 218, { "-" }, 0, [=, this] { setBack(); }); backItems(); o.label(x, y + 29, 296, "A picture is changed to 8 colors.");
        // colors
        o.page = COLORS; for (int k = 0; k < NCOL; k++) { int a = x + k / 5 * 150, b = y0 + k % 5 * 25; sws[k] = o.canvas(a, b, 28, 20, [=, this](int, int) { pick(k); }); o.label(a + 34, b + 2, 112, colorName(k)); } y = y0 + 130; sname = o.label(x, y, 296, ""); for (int j = 0; j < 3; j++) o.label(x + 4, y + 21 + j * 22, 16, std::string(1, "RGB"[j])); rgbc = o.canvas(x + 24, y + 18, 272, 66, [=, this](int a, int b) { int j = std::min(b / 22, 2), i = std::min(a / 34, 7), s = 8 - j * 4; setColor((shown(sel) & ~(7 << s)) | i << s); }); grid = o.canvas(x, y + 90, 296, 146, [=, this](int a, int b) { int R = std::min(a / 74, 3) + std::min(b / 74, 1) * 4, B = a % 74 / 9, G = b % 74 / 9; if (B < 8 && G < 8) setColor(R << 8 | G << 4 | B); });
        o.label(x, y + 242, 200, "Click a color, or the preview."); o.button(x + 196, y + 238, 100, "Theme colors", [=, this] { m.theme(m.c.theme); backItems(); touch(); });
        // layout
        o.page = LAYOUT; y = y0; static int la[8]; auto lay = [=, this] { auto& c = m.c; c.cols = u->sel(la[0]) ? 1 : 2; c.left = u->sel(la[1]); c.sel = u->sel(la[2]); c.letters = u->sel(la[3]); c.alt = u->sel(la[4]); c.secs = std::clamp(atoi(u->text(la[5]).c_str()), 0, 99); touch(); }; auto row = [&](int k, const char* n, const Strs& s, int v) { o.label(x, y + 3, 110, n); la[k] = o.combo(x + 112, y, 184, s, v, lay); y += 32; };
        row(0, "Games in:", { "Two columns", "One column" }, c.cols < 2); row(1, "Place:", { "Centered", "To the left" }, c.left); row(2, "The chosen one:", { "Bar", "Frame", "Arrow" }, c.sel); la[3] = o.check(x, y, 296, "A letter in front of each game", c.letters, lay); y += 26; la[4] = o.check(x, y, 296, "Every other game in the second title color", c.alt, lay); y += 36;
        o.label(x, y + 3, 210, "Start the first game by itself after:"); la[5] = o.edit(x + 212, y, 34, fmt("%d", c.secs), 2, lay); o.label(x + 252, y + 3, 50, "seconds"); y += 24; o.label(x, y, 296, "0: it waits for you"); y += 34; o.label(x, y + 3, 110, "The menu starts:"); la[6] = o.combo(x + 112, y, 184, { "At boot (AUTO folder)", "From the desktop" }, m.desktop, [=, this] { m.desktop = u->sel(la[6]); changed = true; }); y += 34; o.label(x, y, 296, "At boot: the menu comes up when the ST starts. Good for games. From the desktop: you start MENU.PRG yourself. Use this when the programs need GEM, with windows and menus. Long names may put the games in one column.", 7);
        // spacing
        o.page = SPACING; y = y0; static const char* const SN[NSP] = { "Above the title", "Between the title and the small text", "Between the games", "Between the bottom line and the scrolling text", "Below the scrolling text" }; static const int SL[NSP] = { 0, 0, 3, 0, 0 }, SH[NSP] = { 45, 44, 18, 44, 15 };
        for (int i = 0; i < NSP; i++) { o.label(x, y, 296, SN[i]); sps[i] = o.slider(x - 4, y + 19, 262, SL[i], SH[i], i == 4 ? space(i) / 2 : space(i), [=, this] { spaces(false); }); spv[i] = o.label(x + 266, y + 22, 30, std::to_string(space(i))); y += 56; }
        o.button(x, y + 2, 110, "Normal", [=, this] { spaces(true); }); o.label(x, y + 42, 296, "The games are centered in the room that is left. If they do not fit, the menu uses less spacing.", 2);
        o.page = -1; stv_reset(); fillList(0); u->show(GAMES); live(); t0 = std::chrono::steady_clock::now(); o.every(20, [=, this] { auto t = std::chrono::steady_clock::now(); owed += std::chrono::duration<double>(t - t0).count() * 60; t0 = t; int n = (int)owed; owed -= n; if (n > 0) stv_tick(std::min(n, 10)), draw(); });
        return u->run(list);
    }
};
}
bool bootMenuMaker(Host& h, Disk& d) { if (programsOn(d).empty()) { h.message("There are no programs on this disk yet. Add some games first, then make the menu that starts them.", { "OK" }); return false; } return Maker(h, d).run(); }
