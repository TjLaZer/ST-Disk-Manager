// ST Disk Manager for macOS - by TjLaZer 2026
// Native Cocoa interface on the same disk, picture, unpacking and crunching code as the Windows version.
#include "ui.h"
#include "../src/crunch.h"
#include "../src/disasm.h"
#include "../src/floppy.h"
#include "../src/pack.h"
#include "../src/bootmenu.h"
#include "../src/st/stcode.h"
#include "hostui.h"
#include "miniz.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <memory>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
#define VER "1.5.2"
enum { CM_WINDOW_CLOSE = 2300 };
static const char* APP = "ST Disk Manager";
@class Ctl, Table, Bar, Strip, Root; @interface Ctl : NSObject @end
struct Part { std::string name; unsigned cluster; };
static struct { Disk disk; bool open = false, dirty = false, msa = false, backed = false; std::string path, title; std::vector<Part> cwd; std::vector<DirEnt> items; } A;
struct Snap { Bytes img; std::vector<Part> cwd; bool dirty; std::string what; };
static std::vector<Snap> undoS, redoS;
static struct { std::string hatari, upx; bool bak = true, packAsk = true; int pack = 0; std::string flPort; int flDrive = -1; /* -1: not chosen yet */ int picAdd = 0; /* Mac pictures: 0 ask, 1 convert, 2 as they are */ int picRes = 0, picFit = 0, picDit = 1, picFmt = 0; bool picSte = false; double split = 0; std::vector<std::string> recent; } S;
static struct { bool valid = false; DirEnt e; Bytes data; Pic pic; Sound snd; Kind kind = K_DATA; std::string head, info; } P;
static NSWindow* win; static Ctl* ctl; static Table* table; static NSScrollView *tableS, *textS, *codeS, *hexS; static NSTextView *textV, *codeV; static HexView* hexV; static PicView* picV; static NSSegmentedControl* tabs; static NSButton* playB; static Root* root; static Bar* bar; static Strip *pathV, *headV, *statV; static NSMenu* recentM; static NSSound* playing;
static std::string statMsg; static int sortCol = -1; static bool sortDown = false, busy = false;

// ------------------------------------------------------------ files on the Mac
static std::string baseName(const std::string& p) { size_t s = p.rfind('/'); return s == std::string::npos ? p : p.substr(s + 1); }
static std::string dirName(const std::string& p) { size_t s = p.rfind('/'); return s == std::string::npos ? "." : p.substr(0, s); }
static bool exists(const std::string& p) { struct stat s; return !p.empty() && stat(p.c_str(), &s) == 0; }
static bool isDirP(const std::string& p) { struct stat s; return stat(p.c_str(), &s) == 0 && S_ISDIR(s.st_mode); }
static Bytes readFile(const std::string& p) {
    FILE* f = fopen(p.c_str(), "rb"); if (!f) throw Err("Could not open " + baseName(p) + "."); struct stat s; fstat(fileno(f), &s); if (s.st_size > 64 << 20) { fclose(f); throw Err(baseName(p) + " is too big."); }
    Bytes b((size_t)s.st_size); size_t n = b.empty() ? 0 : fread(b.data(), 1, b.size(), f); fclose(f); if (n != b.size()) throw Err("Could not read " + baseName(p) + "."); return b;
}
static void writeFile(const std::string& p, const Bytes& b) {       // through a temporary file, so a failed save never damages the original
    std::string t = p + ".tmp~"; FILE* f = fopen(t.c_str(), "wb"); if (!f) throw Err("Could not write to " + p + ".\n\nCheck that the folder is not locked, and that macOS lets this app use it (Privacy & Security, Files and Folders).");
    bool ok = b.empty() || fwrite(b.data(), 1, b.size(), f) == b.size(); ok &= fclose(f) == 0; struct stat s; if (stat(p.c_str(), &s) == 0) chmod(t.c_str(), s.st_mode & 0777); if (!ok || rename(t.c_str(), p.c_str())) { unlink(t.c_str()); throw Err("Could not write " + baseName(p) + ".\n\nThe disk may be full, or the file locked."); }
}
static void toDos(time_t t, uint16_t& d, uint16_t& m) { struct tm x; localtime_r(&t, &x); int y = std::clamp(x.tm_year - 80, 0, 119); d = y << 9 | (x.tm_mon + 1) << 5 | x.tm_mday; m = x.tm_hour << 11 | x.tm_min << 5 | x.tm_sec / 2; }
static void nowSt(uint16_t& d, uint16_t& t) { toDos(time(nullptr), d, t); }
static std::string tempRoot() { std::string d = us(NSTemporaryDirectory()); if (d.empty() || d.back() != '/') d += '/'; return d + "STDiskManager"; }
static std::string tempDir(const char* sub) { static int n; std::string d = tempRoot(); mkdir(d.c_str(), 0700); d += "/" + std::to_string(getpid()); mkdir(d.c_str(), 0700); d += "/" + std::string(sub) + std::to_string(++n); mkdir(d.c_str(), 0700); return d; }
static void cleanTemp() { std::string d = tempRoot(); DIR* h = opendir(d.c_str()); if (!h) return; std::vector<std::string> del; while (dirent* e = readdir(h)) { int id = atoi(e->d_name); struct stat s; if (id > 0 && stat((d + "/" + e->d_name).c_str(), &s) == 0 && time(nullptr) - s.st_mtime > 86400 && kill(id, 0) != 0) del.push_back(d + "/" + e->d_name); } closedir(h); for (auto& p : del) [[NSFileManager defaultManager] removeItemAtPath:ns(p) error:nullptr]; }
static int runTool(const std::vector<std::string>& a, std::string* out) {       // no shell, so any file name is safe
    int p[2]; if (pipe(p)) return -1; std::vector<char*> v; for (auto& s : a) v.push_back((char*)s.c_str()); v.push_back(nullptr); pid_t k = fork(); if (k < 0) return -1;
    if (!k) { dup2(p[1], 1); dup2(p[1], 2); close(p[0]); close(p[1]); execv(v[0], v.data()); _exit(127); } close(p[1]); char b[4096]; ssize_t n; while ((n = read(p[0], b, sizeof b)) > 0) if (out) out->append(b, n); close(p[0]); int st = 0; waitpid(k, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

// ------------------------------------------------------------ settings
static std::string pref(const char* k, const char* def = "") { NSString* s = [[NSUserDefaults standardUserDefaults] stringForKey:ns(k)]; return s ? us(s) : def; }
static void setPref(const char* k, const std::string& v) { [[NSUserDefaults standardUserDefaults] setObject:ns(v) forKey:ns(k)]; }
static void loadSettings() { S.hatari = pref("Emulator"); S.upx = pref("UPX"); S.bak = pref("Backup", "1") == "1"; S.pack = std::clamp(atoi(pref("Crunch", "0").c_str()), 0, 2); S.packAsk = pref("CrunchAsk", "1") == "1"; auto num = [](const char* k, const char* d, int hi) { return std::clamp(atoi(pref(k, d).c_str()), 0, hi); }; S.flPort = pref("FloppyPort"); S.flDrive = std::clamp(atoi(pref("FloppyDrive", "-1").c_str()), -1, 5); S.picAdd = num("PicAdd", "0", 2); S.picRes = num("PicScreen", "0", 2); S.picFit = num("PicFit", "0", 2); S.picDit = num("PicDither", "1", 2); S.picFmt = num("PicFormat", "0", 2); S.picSte = num("PicSTE", "0", 1); S.split = atof(pref("Split", "0").c_str()); for (int i = 0; i < 9; i++) { std::string r = pref(("Recent" + std::to_string(i)).c_str()); if (!r.empty()) S.recent.push_back(r); }
    if (S.hatari.empty()) for (auto p : { "/Applications/Hatari.app", "/Applications/Hatari/Hatari.app" }) if (exists(p)) { S.hatari = p; break; } if (S.upx.empty()) for (auto p : { "/opt/homebrew/bin/upx", "/usr/local/bin/upx", "/opt/local/bin/upx" }) if (exists(p)) { S.upx = p; break; } }
static void saveSettings() { setPref("Emulator", S.hatari); setPref("UPX", S.upx); setPref("Backup", S.bak ? "1" : "0"); setPref("Crunch", std::to_string(S.pack)); setPref("CrunchAsk", S.packAsk ? "1" : "0"); setPref("FloppyPort", S.flPort); setPref("FloppyDrive", std::to_string(S.flDrive)); setPref("PicAdd", std::to_string(S.picAdd)); setPref("PicScreen", std::to_string(S.picRes)); setPref("PicFit", std::to_string(S.picFit)); setPref("PicDither", std::to_string(S.picDit)); setPref("PicFormat", std::to_string(S.picFmt)); setPref("PicSTE", S.picSte ? "1" : "0"); setPref("Split", std::to_string(S.split)); for (size_t i = 0; i < 9; i++) setPref(("Recent" + std::to_string(i)).c_str(), i < S.recent.size() ? S.recent[i] : ""); [[NSUserDefaults standardUserDefaults] synchronize]; }

// ------------------------------------------------------------ what is it?
static Kind kindFromName(const std::string& n) {
    std::string x = " " + extOf(n) + " "; auto in = [&](const char* l) { return x != "  " && std::string(l).find(x) != std::string::npos; };
    if (in(" PRG TOS TTP APP GTP ACC PRX ACX CPX SYS ")) return K_PROG; if (in(" PI1 PI2 PI3 PC1 PC2 PC3 NEO SPU SPC TNY TN1 TN2 TN3 CA1 CA2 CA3 IMG IFF LBM ART DOO ")) return K_PIC; if (in(" TXT DOC ME ASC INF S C H BAS LST DOK ASM INC NFO DIZ 1ST HLP PAS BAT CFG ")) return K_TEXT; if (in(" AVR WAV SND SAM SPL SMP SVX 8SV ")) return K_SOUND; if (in(" ZIP LZH LHA ARC ZOO LZS ")) return K_ARC; return K_DATA;
}
static std::string kindLabel(const std::string& n, Kind k) {
    static const std::map<std::string, const char*> m = { {"PRG","GEM program"},{"APP","GEM program"},{"TOS","TOS program"},{"TTP","TOS program, takes parameters"},{"GTP","GEM program, takes parameters"},{"ACC","Desk accessory"},{"RSC","GEM resource"},{"INF","Settings"},{"SYS","System file"},{"ZIP","ZIP archive"},{"LZH","LZH archive"},{"LHA","LZH archive"},{"PI1","Degas, low res"},{"PI2","Degas, medium res"},{"PI3","Degas, high res"},{"PC1","Degas packed, low res"},{"PC2","Degas packed, medium res"},{"PC3","Degas packed, high res"},{"NEO","NEOchrome picture"},{"SPU","Spectrum 512 picture"},{"SPC","Spectrum 512 picture"},{"SND","Sound or SNDH music"},{"MOD","Music module"},{"BAS","BASIC program"},{"FNT","Font"} };
    if (k == K_FOLDER) return "Folder"; auto i = m.find(extOf(n)); if (i != m.end()) return i->second; static const char* d[] = { "", "Folder", "Program", "Picture", "Text", "Sound", "Archive", "Data" }; return d[k];
}
static bool looksText(const Bytes& b) { if (b.empty()) return true; size_t n = std::min<size_t>(b.size(), 8192), bad = 0, hi = 0; for (size_t i = 0; i < n; i++) { uint8_t c = b[i]; if (!c && i + 1 < b.size()) return false; if (c < 32 && c != 9 && c != 10 && c != 13 && c != 27 && c != 26 && c != 12) bad++; if (c > 127) hi++; } return bad * 50 <= n && hi * 4 <= n; }
static std::string plain(const std::string& s) { std::string o; for (size_t i = 0; i < s.size(); i++) { if (s[i] == '\r') { o += '\n'; if (i + 1 < s.size() && s[i + 1] == '\n') i++; } else o += s[i] ? s[i] : ' '; } return o; }      // one kind of line end
static bool isProgram(const Bytes& b) { return b.size() > 28 && b[0] == 0x60 && b[1] == 0x1A && (uint64_t)be32(&b[2]) + be32(&b[6]) + 28 <= b.size() + 2; }
static std::string programInfo(const Bytes& b) { uint32_t t = be32(&b[2]), d = be32(&b[6]), s = be32(&b[10]), y = be32(&b[14]), f = be32(&b[22]); std::string r = fmt("Code %u, data %u, workspace %u bytes", t, d, s); if (y) r += fmt(", symbols %u", y); if (f & 7) r += std::string("\nFlags:") + (f & 1 ? " fast load" : "") + (f & 2 ? " TT-RAM load" : "") + (f & 4 ? " TT-RAM memory" : ""); return r; }
static std::string codeText(const Bytes& b, size_t lines) { if (b.empty()) return ""; if (!isProgram(b)) return stU(plain(listing68k(b.data(), b.size(), 0, lines))); std::string i = programInfo(b); size_t p; while ((p = i.find('\n')) != std::string::npos) i.replace(p, 1, ". "); return "; " + i + "\n; Addresses count from the start of the program's code\n\n" + stU(plain(listing68k(&b[28], std::min<size_t>(be32(&b[2]), b.size() - 28), 0, lines))); }

// ------------------------------------------------------------ views
@interface Table : NSTableView @end
@interface Bar : NSView { @public int down, hot; } @end
@interface Strip : NSView @end
@interface Root : Flip { @public bool drag; } @end
@interface Ctl (Fwd) - (void)cmd:(id)s; - (void)tab:(id)s; - (void)play:(id)s; - (void)open:(id)s; @end
static void command(int id); static void refresh(const std::string& sel = ""); static void loadPreview(); static bool enabled(int id); static void onDrop(std::vector<std::string> v, int row, bool own); static bool canDrop(NSPasteboard* pb); static Fn dropFn(NSPasteboard* pb, int row); static void later(Fn f); static NSMenu* contextMenu();
static std::string here(const std::string& name) { std::string p = "\\"; for (auto& c : A.cwd) p += c.name + "\\"; return p + name; }     // the path of a file in the open folder
static unsigned curDir() { return A.cwd.empty() ? 0 : A.cwd.back().cluster; }
static int upRow() { return A.cwd.empty() ? 0 : 1; }          // the ".." line takes row 0 inside folders
static void redraw() { [bar setNeedsDisplay:YES]; [pathV setNeedsDisplay:YES]; [statV setNeedsDisplay:YES]; [headV setNeedsDisplay:YES]; }
static void status(const std::string& s) { statMsg = s; [statV setNeedsDisplay:YES]; }
static void updateState() { [win setTitle:ns(A.open ? A.title + " - " + APP : APP)]; [win setDocumentEdited:A.dirty]; [win setRepresentedFilename:ns(A.path)]; redraw(); }
template<class F> static bool change(const std::string& what, F f) {      // every edit goes through here: undo on success, rollback on failure
    Snap s{ A.disk.img, A.cwd, A.dirty, what }; try { f(); } catch (Err& e) { A.disk.img = s.img; A.disk.mount(); refresh(); errorBox(e.what()); return false; }
    if (A.disk.img == s.img) return true; undoS.push_back(std::move(s)); if (undoS.size() > 30) undoS.erase(undoS.begin()); redoS.clear(); A.dirty = true; return true;
}
static void swapUndo(std::vector<Snap>& from, std::vector<Snap>& to, const char* verb) { if (from.empty()) return; Snap s = std::move(from.back()); from.pop_back(); to.push_back({ A.disk.img, A.cwd, A.dirty, s.what }); A.disk.img = s.img; A.cwd = s.cwd; A.dirty = s.dirty; A.disk.note.clear(); A.disk.mount(); refresh(); status(verb + s.what); }
static bool needDisk() { if (!A.open) { status("Open or create a disk first."); NSBeep(); } return A.open; }
static bool needDos() { if (!needDisk()) return false; if (!A.disk.dos) { errorBox("This disk has no GEMDOS file system, so it has no files to work with.\n\nMany games are like this. You can still look at the boot sector and edit sectors."); return false; } return true; }
static std::vector<int> selection(bool up = false) { std::vector<int> r; NSIndexSet* s = [table selectedRowIndexes]; for (NSUInteger i = [s firstIndex]; i != (NSUInteger)NSNotFound; i = [s indexGreaterThanIndex:i]) { int k = (int)i - upRow(); if ((k >= 0 && k < (int)A.items.size()) || (up && k < 0)) r.push_back(k); } return r; }
static std::vector<DirEnt> selected() { std::vector<DirEnt> r; if (A.open && A.disk.dos) for (int i : selection()) r.push_back(A.items[i]); return r; }
static void selectRow(int r) { [table selectRowIndexes:[NSIndexSet indexSetWithIndex:r] byExtendingSelection:NO]; [table scrollRowToVisible:r]; }
static std::string stDate(uint16_t d, uint16_t t) { return d ? fmt("%04d-%02d-%02d %02d:%02d", 1980 + (d >> 9), d >> 5 & 15, d & 31, t >> 11, t >> 5 & 63) : ""; }
static void refresh(const std::string& sel) {
    busy = true; A.items.clear();
    if (A.open && A.disk.dos) { A.items = A.disk.list(curDir()); auto& v = A.items; std::stable_sort(v.begin(), v.end(), [](const DirEnt& a, const DirEnt& b) { if (a.isDir() != b.isDir()) return a.isDir(); int c = 0; uint32_t x = a.date << 16 | a.time, y = b.date << 16 | b.time; switch (sortCol) { case 0: c = a.name.compare(b.name); break; case 1: c = a.size < b.size ? -1 : a.size > b.size; break; case 2: c = extOf(a.name).compare(extOf(b.name)); break; case 3: c = x < y ? -1 : x > y; break; } return sortDown ? c > 0 : c < 0; }); }
    [table reloadData]; [table deselectAll:nil]; if (!sel.empty()) for (size_t i = 0; i < A.items.size(); i++) if (A.items[i].name == sel) { selectRow((int)i + upRow()); break; }
    busy = false; updateState(); loadPreview();
}
static void enterDir(const DirEnt& e) { if (e.cluster < 2) { errorBox("This folder is damaged.\n\nRun Check Disk from the Disk menu."); return; } A.cwd.push_back({ e.name, e.cluster }); statMsg.clear(); refresh(); }
static void goUp() { if (A.cwd.empty()) return; std::string n = A.cwd.back().name; A.cwd.pop_back(); statMsg.clear(); refresh(n); }

struct Btn { Art a; const char* t; int id; bool gap; const char* hint; };
static const Btn BTN[] = {
    { A_NEW, "New", CM_NEW, false, "Create an empty disk" }, { A_OPEN, "Open", CM_OPEN, false, "Open an ST, MSA, DIM or STX disk image" }, { A_SAVE, "Save", CM_SAVE, false, "Save the disk image" }, { A_FLOPPY, "Floppy", CM_FLOPPY, false, "Read or write a real floppy with a Greaseweazle" },
    { A_ADD, "Add", CM_ADD, true, "Copy files from the Mac onto the disk" }, { A_ADDDIR, "Add folder", CM_ADDFOLDER, false, "Copy a whole folder from the Mac onto the disk" }, { A_EXTRACT, "Extract", CM_EXTRACT, false, "Copy the selected files to the Mac" }, { A_FOLDER, "New folder", CM_NEWFOLDER, false, "Make an empty folder on the disk" }, { A_DELETE, "Delete", CM_DELETE, false, "Delete the selected files" },
    { A_VIEW, "View", CM_VIEW, true, "Look at the file in its own window" }, { A_EDIT, "Edit", CM_EDIT, false, "Change the file as text or hex" }, { A_UNPACK, "Unpack", CM_UNPACK, false, "Unpack a crunched file or an archive" }, { A_PICTURE, "Picture", CM_PICTURE, false, "Convert a Mac picture to ST format and put it on the disk" },
    { A_BOOT, "Boot", CM_BOOT, true, "Look at the boot sector, or add a boot message" }, { A_MENU, "Boot menu", CM_BOOTMENU, false, "Make a menu that starts the games on this disk" }, { A_CHECK, "Check", CM_CHECK, false, "Look for errors on the disk" }, { A_TEST, "Test", CM_TEST, false, "Start the disk in Hatari" },
};
static const int NBTN = sizeof BTN / sizeof *BTN;
@implementation Bar
- (id)initWithFrame:(NSRect)r { self = [super initWithFrame:r]; down = hot = -1;
#ifndef GNUSTEP
    [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:r options:NSTrackingMouseEnteredAndExited | NSTrackingMouseMoved | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect owner:self userInfo:nil]];
#endif
    return self; }
- (BOOL)isFlipped { return YES; }
- (BOOL)mouseDownCanMoveWindow { return NO; }
- (BOOL)acceptsFirstMouse:(NSEvent*)e { return YES; }
- (NSRect)rect:(int)i { double W = [self bounds].size.width, w = std::min((W - 12 - 3 * 13) / NBTN, 68.0), x = 6; for (int k = 0; k <= i; k++) { if (BTN[k].gap) x += 13; if (k < i) x += w; } return NSMakeRect(x, 4, w, [self bounds].size.height - 9); }
- (int)hit:(NSEvent*)e { NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil]; for (int i = 0; i < NBTN; i++) if (NSPointInRect(p, [self rect:i])) return i; return -1; }
- (void)mouseMoved:(NSEvent*)e { int k = [self hit:e]; if (k == hot) return; hot = k; status(k >= 0 ? BTN[k].hint : ""); [self setNeedsDisplay:YES]; }
- (void)mouseExited:(NSEvent*)e { hot = -1; status(""); [self setNeedsDisplay:YES]; }
- (void)mouseDown:(NSEvent*)e { down = [self hit:e]; if (down >= 0 && !enabled(BTN[down].id)) down = -1; [self setNeedsDisplay:YES]; }
- (void)mouseUp:(NSEvent*)e { int d = down; down = -1; [self setNeedsDisplay:YES]; if (d >= 0 && d == [self hit:e]) [ctl performSelector:@selector(later:) withObject:[NSNumber numberWithInt:BTN[d].id] afterDelay:0]; }
- (void)drawRect:(NSRect)r {
    NSRect b = [self bounds]; [[NSColor windowBackgroundColor] set]; NSRectFill(b); [rgb(0x267856) set]; NSRectFill(NSMakeRect(0, b.size.height - 2, b.size.width, 2));
    for (int i = 0; i < NBTN; i++) {
        NSRect q = [self rect:i]; bool on = enabled(BTN[i].id); double w = q.size.width, x = q.origin.x; if (BTN[i].gap) { [rgb(0x808080, .35) set]; NSRectFill(NSMakeRect(x - 7, 9, 1, b.size.height - 22)); }
        if (on && (i == hot || i == down)) { [rgb(0x26A06C, i == down ? .40 : .20) set]; NSBezierPath* p = [NSBezierPath bezierPath]; [p appendBezierPathWithRect:NSMakeRect(x + 1, 3, w - 2, b.size.height - 9)]; [p fill]; }
        double s = std::min(34.0, w - 4); drawArt(BTN[i].a, x + (w - s) / 2, 7 + (i == down), s, on); if (BTN[i].id == CM_FLOPPY) { NSBezierPath* t = [NSBezierPath bezierPath]; double k = x + w - 11; [t moveToPoint:NSMakePoint(k, 11)]; [t lineToPoint:NSMakePoint(k + 7, 11)]; [t lineToPoint:NSMakePoint(k + 3.5, 15)]; [t closePath]; [[NSColor controlTextColor] set]; [t fill]; } [ns(BTN[i].t) drawInRect:NSMakeRect(x - 2, b.size.height - 22, w + 4, 15) withAttributes:attrs(ui(11), on ? [NSColor controlTextColor] : [NSColor disabledControlTextColor], 1)];
    }
}
@end
@implementation Strip
- (BOOL)isFlipped { return YES; }
- (void)mouseDown:(NSEvent*)e { if (self == pathV) goUp(); }
- (void)drawRect:(NSRect)r {
    NSRect b = [self bounds]; double W = b.size.width, H = b.size.height; [[NSColor windowBackgroundColor] set]; NSRectFill(b); NSColor* c = [NSColor controlTextColor];
    if (self == pathV) { if (!A.open) return; drawArt(A.cwd.empty() ? A_DISK : A_UP, 7, 5, 17); std::string s = A.disk.dos ? "A:\\" : "No file system"; for (auto& p : A.cwd) s += stU(p.name) + "\\"; [ns(s) drawInRect:NSMakeRect(30, 5, W - 34, 18) withAttributes:attrs(ui(13, true), c)]; return; }
    if (self == headV) { if (P.head.empty()) return; drawArt(P.kind == K_UP ? A_DISK : artFor(P.kind), 9, 9, 34); double w = W - 56 - (P.snd.ok() ? 80 : 4); [ns(P.head) drawInRect:NSMakeRect(52, 7, w, 20) withAttributes:attrs(ui(15, true), c)]; [ns(P.info) drawInRect:NSMakeRect(52, 28, w, 17) withAttributes:attrs(ui(12), c)]; return; }
    [rgb(0x808080, .35) set]; NSRectFill(NSMakeRect(0, 0, W, 1)); double tw = W - 16;
    if (A.open && A.disk.dos) { uint32_t tot = A.disk.totalBytes(), fr = A.disk.freeBytes(); double x = W - 160; [rgb(0x808080, .3) set]; NSRectFill(NSMakeRect(x, 8, 150, H - 15)); [rgb(tot && fr * 10ull < tot ? 0xD9452F : 0x268C60) set]; if (tot) NSRectFill(NSMakeRect(x, 8, 150.0 * (tot - fr) / tot, H - 15)); [ns(commas(fr) + " bytes free") drawInRect:NSMakeRect(x - 170, 5, 162, 16) withAttributes:attrs(ui(12), c, 2)]; tw = W - 350; }
    std::string s = statMsg; if (s.empty() && A.open && A.disk.dos) { auto v = selected(); uint32_t z = 0; for (auto& e : v) z += e.size; s = v.empty() ? fmt("%d item(s)", (int)A.items.size()) : fmt("%d selected, ", (int)v.size()) + commas(z) + " bytes"; } if (s.empty() && !A.open) s = "Drop a disk image here to open it"; [ns(s) drawInRect:NSMakeRect(8, 5, tw, 16) withAttributes:attrs(ui(12), c)];
}
@end
@implementation Table
- (void)keyDown:(NSEvent*)e {
    NSString* s = [e charactersIgnoringModifiers]; unichar c = [s length] ? [s characterAtIndex:0] : 0; bool cm = [e modifierFlags] & NSEventModifierFlagCommand, sh = [e modifierFlags] & NSEventModifierFlagShift; int id = 0;
    switch (c) { case 13: case 3: id = CM_ENTER; break; case ' ': id = CM_VIEW; break; case 8: case 127: id = cm ? CM_DELETE : CM_UP; break; case 0xF728: id = CM_DELETE; break; case 0xF700: if (cm) id = CM_UP; break; case 0xF701: if (cm) id = CM_ENTER; break; case 0xF704: id = CM_KEYS; break; case 0xF705: id = CM_RENAME; break; case 0xF706: id = CM_VIEW; break; case 0xF707: id = CM_EDIT; break; case 0xF708: id = CM_TEST; break; case 0xF709: id = CM_UNPACK; break; case 0xF70A: id = CM_NEWFOLDER; break; case 0xF727: id = sh ? CM_ADDFOLDER : CM_ADD; break; }
    if (id) { if (enabled(id)) command(id); else NSBeep(); } else [super keyDown:e];
}
- (NSMenu*)menuForEvent:(NSEvent*)e { NSInteger r = [self rowAtPoint:[self convertPoint:[e locationInWindow] fromView:nil]]; if (r >= 0 && ![self isRowSelected:r]) [self selectRowIndexes:[NSIndexSet indexSetWithIndex:r] byExtendingSelection:NO]; else if (r < 0) [self deselectAll:nil]; return A.open && A.disk.dos ? contextMenu() : nil; }
@end
static const double BARH = 68, GAP = 5;
static void layout() {
    NSRect b = [root bounds]; double W = b.size.width, H = b.size.height, sh = 25, ph = 27, hh = 50; if (S.split <= 0) S.split = W * .55; double x = std::clamp(S.split, 260.0, std::max(260.0, W - 260)), px = x + GAP, pw = W - px, bh = H - BARH - sh;
    [bar setFrame:NSMakeRect(0, 0, W, BARH)]; [pathV setFrame:NSMakeRect(0, BARH, x, ph)]; [tableS setFrame:NSMakeRect(0, BARH + ph, x, bh - ph)]; [headV setFrame:NSMakeRect(px, BARH, pw, hh)]; [playB setFrame:NSMakeRect(W - 82, BARH + 10, 76, 30)]; [tabs setFrame:NSMakeRect(px + 6, BARH + hh, std::min(300.0, pw - 12), 26)]; double cy = BARH + hh + 30; for (NSView* v : { (NSView*)textS, (NSView*)codeS, (NSView*)hexS, (NSView*)picV }) [v setFrame:NSMakeRect(px, cy, pw, H - sh - cy)]; [statV setFrame:NSMakeRect(0, H - sh, W, sh)]; [win invalidateCursorRectsForView:root];
}
@implementation Root
- (NSRect)grip { NSRect t = [tableS frame]; return NSMakeRect(t.size.width, BARH, GAP, [self bounds].size.height - BARH - 25); }
- (void)resetCursorRects { [self addCursorRect:[self grip] cursor:[NSCursor resizeLeftRightCursor]]; }
- (void)mouseDown:(NSEvent*)e { drag = NSPointInRect([self convertPoint:[e locationInWindow] fromView:nil], [self grip]); }
- (void)mouseDragged:(NSEvent*)e { if (drag) { S.split = [self convertPoint:[e locationInWindow] fromView:nil].x; layout(); [self setNeedsDisplay:YES]; } }
- (void)drawRect:(NSRect)r { [[NSColor windowBackgroundColor] set]; NSRectFill([self bounds]); }
- (NSDragOperation)draggingEntered:(id)i { return [i draggingSource] == table || !canDrop([i draggingPasteboard]) || [NSApp modalWindow] ? NSDragOperationNone : NSDragOperationCopy; }
- (NSDragOperation)draggingUpdated:(id)i { return [self draggingEntered:i]; }
- (BOOL)performDragOperation:(id)i { Fn f = dropFn([i draggingPasteboard], -1); if (!f) return NO; later(f); return YES; }
@end

// ------------------------------------------------------------ preview
static void showPreview() {
    int t = (int)[tabs selectedSegment]; bool pic = P.valid && P.pic.ok() && t == 0; [picV setHidden:!pic]; [hexS setHidden:!(P.valid && t == 1)]; [codeS setHidden:!(P.valid && t == 2)]; [textS setHidden:pic || (P.valid && t)]; [playB setHidden:!(P.valid && P.snd.ok())];
    if (pic) { [picV setPic:P.pic]; return; } if (P.valid && t == 1) { [hexV setBytes:P.data]; return; } const Bytes& b = P.data; if (P.valid && t == 2) { setText(codeV, codeText(b.size() > 400000 ? Bytes(b.begin(), b.begin() + 400000) : b, 3000)); return; }
    std::string s;
    if (!P.valid) { if (!A.open) s = "Open a disk, or drop one here.\n\n.ST, .MSA, .DIM and .STX images all open, also inside a ZIP."; else if (!A.disk.dos) s = "This disk has no files that TOS can see. Many games load straight from sectors.\n\nBoot shows its boot code. Edit sectors in the Disk menu shows the raw data."; else s = "Select a file to see it here."; }
    else if (P.snd.ok()) s = P.snd.info + "\n\nPress Play to hear it.";
    else if (b.size() && isProgram(b)) { std::string h = packerHint(b); Packed k; s = programInfo(b) + "\n"; if (isCrunched(b)) { try { s += "Crunched with ST Disk Manager, " + commas(uncrunchProgram(b).size()) + " bytes when unpacked. Unpack restores it.\n"; } catch (Err& e) { s += std::string(e.what()) + "\n"; } } else if (findPacked(b, k)) s += "Packed with " + k.name + ". Unpack opens it.\n"; else if (!h.empty()) s += "Packed with " + h + (h == "UPX" ? ". Unpack opens it with UPX.\n" : ".\n"); s += "\nText found inside:\n\n"; std::string run; int n = 0; for (size_t i = 28; i <= b.size() && n < 400; i++) { uint8_t c = i < b.size() ? b[i] : 0; if (c >= 32 && c < 127) run += c; else { int l = 0; for (char q : run) l += isalpha((uint8_t)q) || q == ' '; if (run.size() >= 6 && l * 10 >= (int)run.size() * 7) { s += run + "\n"; n++; } run.clear(); } } }
    else if (std::string k; isArchive(b, "", &k)) { s = k + "\n\n"; try { for (auto& i : openArchive(b)) s += stU(i.name) + (i.dir ? "\\" : "   " + commas(i.data.size())) + "\n"; } catch (Err& e) { s += e.what(); } }
    else if (looksText(b)) { s = stU(plain(std::string(b.begin(), b.begin() + std::min<size_t>(b.size(), 65536)))); if (b.size() > 65536) s += "\n\n... (more in View)"; }
    else { Packed k; if (findPacked(b, k)) s = "Packed with " + k.name + ", " + commas(k.rawSize) + " bytes when unpacked.\n\nPress Unpack to unpack it."; else { std::string h = packerHint(b); s = h.empty() ? "Data file. The Hex tab shows what is in it." : "Packed with " + h + "."; } }
    setText(textV, s);
}
static void loadPreview() {
    [playing stop]; P.valid = false; P.pic = Pic(); P.snd = Sound(); P.data.clear(); P.head.clear(); P.info.clear(); auto v = selected();
    if (v.size() == 1) {
        DirEnt& e = v[0]; P.e = e; P.head = stU(e.name); P.kind = e.isDir() ? K_FOLDER : kindFromName(e.name);
        if (e.isDir()) { int n = 0; uint32_t z = 0; if (e.cluster >= 2) A.disk.walk(e.cluster, "", [&](const std::string&, const DirEnt& x) { if (!x.isDir()) { n++; z += x.size; } }); P.info = fmt("Folder with %d file(s), ", n) + commas(z) + " bytes"; }
        else try { P.data = A.disk.read(e); P.valid = true; P.pic = loadPicture(P.data, extOf(e.name)); if (P.pic.ok()) P.kind = K_PIC; else P.snd = loadSound(P.data, extOf(e.name)); if (P.snd.ok()) P.kind = K_SOUND; P.info = commas(e.size) + " bytes   " + (P.pic.ok() ? P.pic.info : kindLabel(e.name, P.kind)); } catch (Err& x) { P.info = x.what(); }
    } else if (v.size() > 1) { uint32_t z = 0; for (auto& e : v) z += e.size; P.head = fmt("%d items selected", (int)v.size()); P.info = commas(z) + " bytes"; P.kind = K_DATA; }
    else if (A.open) { P.head = A.disk.dos && !A.disk.label().empty() ? stU(A.disk.label()) : A.title; P.info = fmt("%d tracks, %d side(s), %d sectors%s", A.disk.geo.tracks, A.disk.geo.sides, A.disk.geo.spt, A.disk.bootExecutable() ? ", bootable" : ""); P.kind = K_UP; }
    showPreview(); redraw();
}

// ------------------------------------------------------------ windows for looking and editing
static Bytes parseFind(const std::string& t) { std::string s = uSt(t); Bytes r; if (!s.empty() && s[0] == '$') { int n = 0, v = 0; for (char c : s.substr(1)) { int k = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; if (k < 0) continue; v = v << 4 | k; if (++n == 2) { r.push_back(v); n = v = 0; } } return r; } return Bytes(s.begin(), s.end()); }
static Dlg* editing; static Fn editSave, editFind, editNext;      // the open editor, for the menu shortcuts
static bool editor(const std::string& title, Bytes& data, bool hex, bool ro, int spt = 0, int sides = 0, const std::string* fixed = nullptr) {
    Dlg d(title, hex ? 780 : 820, 600, true); double x = 8; NSTextField *go = nil, *find, *info = nil; HexView* hv = nil; NSTextView* tv = nil; NSScrollView* sv; std::string eol, orig; bool saved = false;
    Fn doGo = [&] { std::string t = us([go stringValue]); if (t.empty()) return; if (t[0] == '$') t.erase(0, 1); long v = strtol(t.c_str(), nullptr, spt ? 10 : 16); [hv go:spt ? v * 512 : v]; [d.win makeFirstResponder:hv]; };
    Fn doFind = [&] {
        std::string t = us([find stringValue]); if (t.empty()) { [d.win makeFirstResponder:find]; return; }
        if (hex) { Bytes f = parseFind(t); if (f.empty()) return; Bytes& b = *hv->d; bool txt = t[0] != '$'; auto eq = [&](uint8_t p, uint8_t q) { return p == q || (txt && toupper(p) == toupper(q)); }; size_t p = hv->cur + 1; auto it = p < b.size() ? std::search(b.begin() + p, b.end(), f.begin(), f.end(), eq) : b.end(); if (it == b.end()) it = std::search(b.begin(), b.end(), f.begin(), f.end(), eq); if (it == b.end()) NSBeep(); else { [hv go:it - b.begin()]; [d.win makeFirstResponder:hv]; } return; }
        NSString *s = [tv string], *n = ns(t); NSRange r = [tv selectedRange]; NSUInteger p = r.location + r.length, L = [s length]; NSRange q = [s rangeOfString:n options:1 range:NSMakeRange(p, L - p)]; if (q.location == (NSUInteger)NSNotFound) q = [s rangeOfString:n options:1 range:NSMakeRange(0, L)]; if (q.location == (NSUInteger)NSNotFound) { NSBeep(); return; } [d.win makeFirstResponder:tv]; [tv setSelectedRange:q]; [tv scrollRangeToVisible:q];
    };
    if (hex) { d.label(x, 12, 62, 18, spt ? "Sector:" : "Offset $:"); go = d.edit(x + 62, 9, 74, "", doGo); d.button(x + 140, 6, 56, "Go", doGo); x += 210; }
    d.label(x, 12, hex ? 120 : 36, 18, hex ? "Find text or $hex:" : "Find:"); x += hex ? 122 : 38; find = d.edit(x, 9, 170, "", doFind); d.button(x + 174, 6, 64, "Next", doFind);
    auto text = [&] { return uSt(us([tv string])); }; auto dirty = [&] { return !ro && (hex ? *hv->d != data : text() != orig); };
    auto store = [&] { if (hex) data = *hv->d; else { std::string o; for (char c : text()) if (c == '\n') o += eol; else o += c; data.assign(o.begin(), o.end()); } saved = true; d.end(1); };
    NSButton* sb = d.button(d.W - 98, 6, 90, ro ? "Close" : spt ? "Apply" : "Save", [&] { if (ro) d.end(0); else store(); });
    if (hex) { hv = newHex(NSMakeRect(0, 42, d.W, d.H - 66), &sv); hv->ro = ro; [hv setBytes:data]; info = d.label(8, d.H - 20, d.W - 16, 17, "", true); hv->moved = new Fn([&] { long p = hv->cur; std::string s = fmt("Offset $%lX (%ld)", p, p); if (spt) { long n = p / 512; s += fmt("     Sector %ld: track %ld, side %ld, sector %ld", n, n / (spt * sides), n / spt % sides, n % spt + 1); } [info setStringValue:ns(s)]; }); (*hv->moved)(); }
    else { tv = newText(NSMakeRect(0, 42, d.W, d.H - 42), &sv, !ro, false); std::string s(data.begin(), data.end()); eol = s.find("\r\n") != std::string::npos ? "\r\n" : s.find('\n') != std::string::npos ? "\n" : s.find('\r') != std::string::npos ? "\r" : "\r\n"; if (fixed) setText(tv, *fixed); else { std::string o; for (size_t i = 0; i < s.size(); i++) { if (s[i] == '\r') { o += '\n'; if (i + 1 < s.size() && s[i + 1] == '\n') i++; } else o += s[i]; } setText(tv, stU(o)); } orig = text(); }
    [d.v addSubview:sv]; d.v->onLayout = new Fn([&] { NSRect b = [d.v bounds]; double W = b.size.width, H = b.size.height; [sv setFrame:NSMakeRect(0, 42, W, H - 42 - (hex ? 24 : 0))]; [sb setFrame:NSMakeRect(W - 98, 6, 90, 30)]; if (info) [info setFrame:NSMakeRect(8, H - 20, W - 16, 17)]; }); (*d.v->onLayout)();
    auto close = [&] { if (dirty()) { int a = alertBox("Keep your changes?", { "Keep", "Cancel", "Don't Keep" }); if (a == 1) return; if (a == 0) { store(); return; } } d.end(0); }; d.f->onClose = new Fn(close); if (tv) [tv setDelegate:(id)d.f]; d.button(-200, -200, 10, "", close, "\033"); 
    editing = &d; editSave = [&] { if (!ro) store(); }; editFind = [&] { [d.win makeFirstResponder:find]; [find selectText:nil]; }; editNext = doFind; NSView* first = hex ? (NSView*)hv : (NSView*)tv; d.run(first); editing = nullptr; if (hv) hv->moved = nullptr; d.v->onLayout = nullptr; return saved;
}
static void pictureWin(const std::string& t, const Pic& p) { double pw = p.w * p.ax, ph = p.h * p.ay; int s = std::max(1, (int)std::min(1000 / pw, 700 / ph)); Dlg d(t, std::min(1000.0, pw * s), std::min(700.0, ph * s), true); PicView* v = [[PicView alloc] initWithFrame:NSMakeRect(0, 0, d.W, d.H)]; v->whole = true; [v setPic:p]; [v setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable]; v->onClick = new Fn([&] { d.end(0); }); [d.v addSubview:v]; d.run(v); v->onClick = nullptr; }
static bool report(const std::string& title, const std::string& text, const char* extra = nullptr) { Dlg d(title, 520, 340); NSScrollView* s; NSTextView* t = newText(NSMakeRect(12, 12, 496, 276), &s, false, true); [d.v addSubview:s]; setText(t, text); [t setFont:ui(13)]; if (extra) d.button(12, d.H - 42, 100, extra, [&] { d.end(2); }); d.ok("Close"); return d.run() == 2; }
static bool inputDlg(const std::string& title, const std::string& prompt, std::string& text) { Dlg d(title, 360, 126); d.label(16, 14, 330, 18, prompt); NSTextField* e = d.edit(16, 38, 328, text); d.ok(); d.cancel(); if (d.run(e) != 1) return false; text = us([e stringValue]); return true; }

// ------------------------------------------------------------ open and save
static bool doSave(bool as);
static FloppyDisk onFloppy; static bool haveFloppy = false; static std::string floppyReport;      // the real disk the open one came from or was written to
static bool floppyChanged() { return A.open && haveFloppy && !onFloppy.changed(A.disk.img).empty(); }
static bool floppyBack();
static bool okToLose() {
    if (!A.open || !A.dirty) return true; if (floppyChanged() && A.path.empty()) { int q = alertBox("This disk has changes that are not on the floppy yet.\n\nWrite them to the floppy now? To save it as a disk image instead, press Cancel and use Save.", { "Write to Floppy", "Cancel", "Forget the Changes" }); return q == 2 || (q == 0 && floppyBack()); }
    int r = alertBox("Save the changes to " + A.title + "?\n\nYour changes will be lost if you don't save them.", { "Save", "Cancel", "Don't Save" }); return r == 2 || (r == 0 && doSave(false)); }
static void setDisk(Disk d, const std::string& path, const std::string& title, bool dirty) { A.disk = std::move(d); A.open = true; A.dirty = dirty; A.path = path; A.title = title; A.backed = false; A.cwd.clear(); undoS.clear(); redoS.clear(); haveFloppy = false; sortCol = -1; sortDown = false; statMsg = A.disk.note; refresh(); [win makeFirstResponder:table]; }
static void recentMenu() { NSArray* a = [recentM itemArray]; for (int i = (int)[a count] - 1; i >= 0; i--) [recentM removeItem:[a objectAtIndex:i]]; int k = 0; for (auto& r : S.recent) { NSMenuItem* m = [[[NSMenuItem alloc] initWithTitle:ns(baseName(r)) action:@selector(cmd:) keyEquivalent:@""] autorelease]; [m setTarget:ctl]; [m setTag:CM_RECENT0 + k++]; [recentM addItem:m]; } if (!k) [recentM addItem:[[[NSMenuItem alloc] initWithTitle:@"(none)" action:nullptr keyEquivalent:@""] autorelease]]; }
static void addRecent(const std::string& p) { auto& r = S.recent; r.erase(std::remove(r.begin(), r.end(), p), r.end()); r.insert(r.begin(), p); if (r.size() > 9) r.resize(9); saveSettings(); recentMenu(); }
static int pick(const std::vector<std::string>& v) { Dlg d("Choose a disk", 420, 122); d.label(16, 14, 390, 18, "This archive holds more than one disk image:"); NSPopUpButton* c = d.combo(14, 38, 392, v, 0); d.ok("Open"); d.cancel(); return d.run() == 1 ? (int)[c indexOfSelectedItem] : -1; }
static void lookForVirus();
static void openPath(const std::string& p) {
    try {
        Bytes f = readFile(p); std::string x = extOf(p), kind, title = baseName(p); Disk d;
        if (isArchive(f, x, &kind) || x == "GZ") {
            std::vector<ArcItem> all, im; if (x == "GZ") { Packed k; if (!findPacked(f, k)) throw Err("This GZ file could not be unpacked."); all.push_back({ uSt(title.substr(0, title.size() - 3)), unpack(f, k) }); } else all = openArchive(f); for (auto& i : all) if (!i.dir && i.name.find("__MACOSX") == std::string::npos && looksLikeImage(i.data, extOf(i.name))) im.push_back(i);
            if (im.empty()) throw Err("There is no ST or MSA disk image in this archive.\n\nTo put its files on a disk, open or create the disk first and use Add."); int n = 0; if (im.size() > 1) { std::vector<std::string> v; for (auto& i : im) v.push_back(stU(i.name)); n = pick(v); if (n < 0) return; }
            if (!okToLose()) return; d.load(im[n].data, extOf(im[n].name)); std::string nm = im[n].name; size_t s = nm.rfind('\\'); if (s != std::string::npos) nm = nm.substr(s + 1); if (d.note.empty()) d.note = "Opened from " + title + ". Use Save to keep it as a disk image."; A.msa = extOf(nm) == "MSA"; setDisk(std::move(d), "", stU(nm), false); lookForVirus(); return;
        }
        if (!okToLose()) return; d.load(f, x); bool native = x == "ST" || x == "MSA"; A.msa = f[0] == 0x0E && f[1] == 0x0F; setDisk(std::move(d), native ? p : "", title, false); addRecent(p); lookForVirus();
    } catch (Err& e) { errorBox(e.what()); }
}
static bool doSave(bool as) {
    if (!A.open) return false; std::string p = A.path; bool msa = A.msa;
    if (as || p.empty()) {
        std::string n = baseName(p.empty() ? A.title : p); size_t dot = n.rfind('.'); if (dot != std::string::npos && dot) n.resize(dot);
        Dlg d("Save disk image", 380, 130); d.label(16, 16, 60, 18, "Format:"); NSPopUpButton* c = d.combo(78, 11, 286, { "ST - plain disk image", "MSA - packed, smaller" }, msa); d.label(16, 46, 350, 34, "ST works everywhere. MSA is packed, and Hatari, STEEM and most Atari tools open it.", true); d.ok("Next"); d.cancel(); if (d.run() != 1) return false; msa = [c indexOfSelectedItem] == 1;
        p = saveFile("Save disk image", n + (msa ? ".msa" : ".st"), msa ? "msa" : "st"); if (p.empty()) return false; std::string x = extOf(p); if (x != "ST" && x != "MSA") p += msa ? ".msa" : ".st"; msa = extOf(p) == "MSA";
    }
    try { Bytes b = msa ? A.disk.saveMSA() : A.disk.saveST(); if (S.bak && !A.backed && p == A.path && exists(p) && !exists(p + ".bak")) writeFile(p + ".bak", readFile(p)); writeFile(p, b); A.backed = true; A.path = p; A.msa = msa; A.title = baseName(p); A.dirty = false; for (auto& s : undoS) s.dirty = true; for (auto& s : redoS) s.dirty = true; addRecent(p); updateState(); status("Saved " + A.title + ", " + commas(b.size()) + " bytes"); return true; } catch (Err& e) { errorBox(e.what()); return false; }
}
static void batchConvert(bool msa) {
    std::vector<std::string> f; if (!openFiles(msa ? "Choose disk images to convert to MSA" : "Choose disk images to convert to ST", f, true, false)) return; std::string rep; int ok = 0;
    for (auto& p : f) try {
        Bytes b = readFile(p); std::vector<ArcItem> v; if (isArchive(b, "")) { for (auto& i : openArchive(b)) if (!i.dir && looksLikeImage(i.data, extOf(i.name))) v.push_back(i); if (v.empty()) throw Err("no disk image inside"); } else v.push_back({ "", b });
        for (auto& i : v) { Disk d; d.load(i.data, i.name.empty() ? extOf(p) : extOf(i.name)); std::string n = i.name.empty() ? baseName(p) : stU(i.name); size_t k = n.rfind('\\'); if (k != std::string::npos) n = n.substr(k + 1); k = n.rfind('.'); if (k != std::string::npos) n.resize(k); std::string x = msa ? ".msa" : ".st", o = dirName(p) + "/" + n + x; for (int q = 2; exists(o); q++) o = dirName(p) + "/" + n + fmt(" (%d)", q) + x; writeFile(o, msa ? d.saveMSA() : d.saveST()); rep += baseName(p) + "  ->  " + baseName(o) + (d.note.empty() ? "" : "\n      " + d.note) + "\n"; ok++; }
    } catch (Err& e) { rep += baseName(p) + "  -  not converted: " + e.what() + "\n"; }
    report(fmt("%d disk image(s) written", ok), rep + "\nNew files are next to the originals. Nothing was overwritten.");
}

// ------------------------------------------------------------ crunching and adding
static bool isPrgName(const std::string& n) { std::string x = extOf(n); return x == "PRG" || x == "TOS" || x == "TTP" || x == "APP" || x == "GTP"; }
static bool findUpx() { if (exists(S.upx)) return true; if (alertBox("UPX was not found.\n\nIf you use Homebrew, type \"brew install upx\" in Terminal. If you already have UPX, choose it now.", { "Choose...", "Cancel" }) != 0) return false; std::vector<std::string> f; if (!openFiles("Choose the upx program", f, false, false)) return false; S.upx = f[0]; saveSettings(); return true; }
static Bytes upx(const Bytes& b, bool pack) { std::string f = tempDir("upx") + "/WORK.PRG", log; writeFile(f, b); int c = pack ? runTool({ S.upx, "--best", f }, &log) : runTool({ S.upx, "-d", f }, &log); Bytes r = readFile(f); if (c || r == b) { size_t p = log.find("WORK.PRG: "); std::string why = p == std::string::npos ? "" : log.substr(p + 10, log.find_first_of("\r\n", p) - p - 10); throw Err("UPX could not do this" + (why.empty() ? std::string(".") : ": " + why)); } return r; }
struct Adder { int policy = 0, added = 0, renamed = 0, skipped = 0; bool stop = false; std::string last; int pack = -1, crunched = 0, failed = 0, pic = 0, pics = 0; bool more = false; long long saved = 0; std::string why; };
static bool packDlg(const std::string& t) { Dlg d("Crunch programs?", 430, 262); d.label(16, 14, 398, 36, t); auto r = d.radios(18, 58, 390, 24, { "Add them as they are", "Crunch with the built-in packer", "Crunch with UPX (needs the upx program)" }, S.pack); d.label(18, 136, 396, 44, "Crunched programs take less room and unpack themselves in memory when they start. Only PRG, TOS, TTP, APP and GTP files are crunched.", true); NSButton* c = d.check(18, 188, 390, "Always do this without asking", !S.packAsk); d.ok(); d.cancel(); if (d.run() != 1) return false; S.pack = radioSel(r); S.packAsk = [c state] != 1; saveSettings(); return true; }
static bool maybeCrunch(Adder& a, const std::string& n, const Bytes& b, Bytes& out) {      // false: the user cancelled
    out = b; std::string why; if (!isPrgName(n) || b.size() < 28 || be16(&b[0]) != 0x601A) return true; bool can = canCrunch(b, why); if (!can && why == "already crunched") return true;
    if (a.pack < 0) { if (S.packAsk && !packDlg("You are adding " + stU(n) + ". How should it and any other programs in this batch be added?")) return false; a.pack = S.pack; if (a.pack == 2 && !findUpx()) return false; } if (!a.pack) return true;
    try { if (!can) throw Err(why); Bytes r = a.pack == 2 ? upx(b, true) : crunchProgram(b); if (r.size() < b.size()) { a.crunched++; a.saved += b.size() - r.size(); out.swap(r); } else throw Err("it does not get any smaller"); } catch (Err& e) { a.failed++; a.why += stU(n) + ": " + e.what() + "\n"; } return true;
}
static int conflict(const std::string& n, bool& all) { Dlg d("File already on the disk", 470, 118); d.label(16, 14, 440, 18, n + " is already in this folder."); NSButton* c = d.check(16, 42, 300, "Do the same for the rest", false); double x = 10; for (auto& p : { std::pair<const char*, int>{ "Skip", 3 }, { "Keep Both", 2 }, { "Cancel", 0 }, { "Replace", 1 } }) { int k = p.second; d.button(x, d.H - 42, 108, p.first, [&d, k] { d.end(k); }, k == 1 ? "\r" : k ? "" : "\033"); x += 113; } int r = d.run(); all = [c state] == 1; return r; }
static std::string stName(const std::string& u, bool& changed) { std::string s = uSt(u), c = cleanName(s); changed = c != upper(s); return c; }
static void addData(Adder& a, unsigned dir, const std::string& name, const Bytes& raw, uint16_t d, uint16_t t) {
    if (a.stop) return; bool ch; std::string n = stName(name, ch); DirEnt e;
    if (A.disk.find(dir, n, e)) { if (ch || e.isDir()) n = uniqueName(A.disk, dir, n); else { int p = a.policy; if (!p) { bool all; p = conflict(stU(n), all); if (!p) { a.stop = true; return; } if (all) a.policy = p; } if (p == 3) { a.skipped++; return; } if (p == 2) n = uniqueName(A.disk, dir, n); } }
    Bytes b; if (!maybeCrunch(a, n, raw, b)) { a.stop = true; return; } A.disk.write(dir, n, b, d, t); a.added++; a.renamed += ch; a.last = n;
}
static unsigned addDir(Adder& a, unsigned dir, const std::string& name) { bool ch; std::string n = stName(name, ch); DirEnt e; uint16_t d, t; nowSt(d, t); if (A.disk.find(dir, n, e)) { if (e.isDir() && !ch) { a.last = n; return e.cluster; } n = uniqueName(A.disk, dir, n); } a.renamed += ch; a.last = n; return A.disk.mkdir(dir, n, d, t); }
static bool macJunk(const std::string& n) { return n == ".DS_Store" || n == ".localized" || n == "Icon\r" || n.rfind("._", 0) == 0; }
static bool isMacPicture(const std::string& n) { std::string x = extOf(upper(n)); for (auto k : { "JPG", "JPEG", "JPE", "JFIF", "PNG", "BMP", "GIF", "TIF", "TIFF", "WEBP", "HEIC", "HEIF" }) if (x == k) return true; return false; }
static bool fileToSt(const std::string& path, std::string& ext, Bytes& out);        // with the settings used last
static int askPicture(const std::string& path, bool more, std::string& name, Bytes& data);      // 0 cancel, 1 converted, 2 as it is, 3 unreadable
static void addPath(Adder& a, unsigned dir, const std::string& p, int depth = 0) {
    if (a.stop || macJunk(baseName(p))) return; struct stat s; if (stat(p.c_str(), &s)) throw Err("Could not open " + baseName(p) + ".");
    if (S_ISDIR(s.st_mode)) { if (depth > 12) throw Err("The folders are nested too deeply."); unsigned c = addDir(a, dir, baseName(p)); std::string me = a.last; DIR* h = opendir(p.c_str()); if (!h) throw Err("Could not read the folder " + baseName(p) + "."); std::vector<std::string> v; while (dirent* e = readdir(h)) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) v.push_back(e->d_name); closedir(h); std::sort(v.begin(), v.end()); for (auto& n : v) addPath(a, c, p + "/" + n, depth + 1); a.last = me; return; }
    if (isMacPicture(baseName(p))) {
        int how = a.pic ? a.pic : S.picAdd; std::string x, n = baseName(p); Bytes o;
        if (how == 1) { if (fileToSt(p, x, o)) { n.resize(n.rfind('.')); for (char& c : n) if (c == '.') c = '_'; n += "." + x; } else how = 3; }
        if (!how) { how = askPicture(p, a.more, x, o); if (how < 3) a.pic = how; if (how == 1) n = stU(x); } if (!how) { a.stop = true; return; }
        if (how == 1) { uint16_t d, t; toDos(s.st_mtime, d, t); int was = a.added; addData(a, dir, n, o, d, t); a.pics += a.added - was; return; } if (how == 3) { a.failed++; a.why += baseName(p) + ": could not be read as a picture\n"; }
    }
    if ((uint64_t)s.st_size > (uint64_t)A.disk.totalBytes() * 4) throw Err(baseName(p) + " is much bigger than the whole disk."); uint16_t d, t; toDos(s.st_mtime, d, t); addData(a, dir, baseName(p), readFile(p), d, t);
}
static void addArc(Adder& a, unsigned dir, const std::vector<ArcItem>& v) {
    uint16_t d, t; nowSt(d, t); std::map<std::string, unsigned> dirs; std::string top;
    for (auto& i : v) { if (i.name.rfind("__MACOSX", 0) == 0) continue; unsigned c = dir; std::string rest = i.name, so; size_t p; while ((p = rest.find('\\')) != std::string::npos || (i.dir && !rest.empty())) { std::string part = p == std::string::npos ? rest : rest.substr(0, p); rest = p == std::string::npos ? "" : rest.substr(p + 1); so += part + "\\"; auto k = dirs.find(so); if (k == dirs.end()) { k = dirs.emplace(so, addDir(a, c, stU(part))).first; if (c == dir) top = a.last; } c = k->second; } if (!i.dir && !macJunk(rest)) { addData(a, c, stU(rest), i.data, i.date ? i.date : d, i.date ? i.time : t); if (c == dir) top = a.last; } if (a.stop) break; } a.last = top;
}
static void finishAdd(Adder& a) { refresh(a.last); std::string s = fmt("Added %d file(s)", a.added); if (a.renamed) s += fmt(". %d name(s) were changed to fit 8.3", a.renamed); if (a.skipped) s += fmt(". %d skipped", a.skipped); if (a.crunched) s += fmt(". Crunched %d, saving ", a.crunched) + commas((unsigned long)a.saved) + " bytes"; if (a.pics) s += fmt(". Converted %d picture(s)", a.pics); status(s); if (a.failed) report("Added as they are", "These were added as they are:\n\n" + a.why); }
static void addPaths(const std::vector<std::string>& v, unsigned dir) {
    if (!needDos()) return; Adder a; a.more = v.size() > 1 || isDirP(v[0]); bool arc = false; std::vector<ArcItem> items;
    if (v.size() == 1 && !isDirP(v[0])) try { Bytes b = readFile(v[0]); std::string k; if (isArchive(b, "", &k)) { int r = alertBox(baseName(v[0]) + " is a " + k + ".\n\nUnpack its files onto the disk, or copy the archive itself?", { "Unpack", "Cancel", "Copy Archive" }); if (r == 1) return; if (r == 0) { items = openArchive(b); arc = true; } } } catch (Err& e) { errorBox(e.what()); return; }
    if (change("adding files", [&] { if (arc) addArc(a, dir, items); else for (auto& p : v) addPath(a, dir, p); })) finishAdd(a);
}

// ------------------------------------------------------------ getting files out
static std::string macName(const std::string& n) { std::string s = stU(n); for (char& c : s) if ((unsigned char)c < 32 || c == '/' || c == ':') c = '_'; return s; }
struct Out { int files = 0, policy = 0; std::string errs; bool stop = false; };
static void extractOne(Out& o, const DirEnt& e, const std::string& dir, bool prompt, int depth = 0) {
    if (o.stop || depth > 16) return; std::string p = dir + "/" + macName(e.name); if (e.isDir()) { mkdir(p.c_str(), 0755); if (e.cluster >= 2) for (auto& x : A.disk.list(e.cluster)) extractOne(o, x, p, prompt, depth + 1); return; }
    if (prompt && exists(p) && o.policy != 1) { int r = alertBox(baseName(p) + " already exists in that folder.\n\nReplace it, and any others like it?", { "Replace", "Cancel", "Skip" }); if (r == 1) { o.stop = true; return; } if (r == 2) return; o.policy = 1; }
    try { writeFile(p, A.disk.read(e)); o.files++; if (e.date) { struct tm x{}; x.tm_year = 80 + (e.date >> 9); x.tm_mon = (e.date >> 5 & 15) - 1; x.tm_mday = e.date & 31; x.tm_hour = e.time >> 11; x.tm_min = e.time >> 5 & 63; x.tm_sec = (e.time & 31) * 2; x.tm_isdst = -1; time_t t = mktime(&x); if (t > 0) { struct timeval tv[2] = { { t, 0 }, { t, 0 } }; utimes(p.c_str(), tv); } } } catch (Err& x) { o.errs += std::string(x.what()) + "\n"; }
}
static void extract(const std::vector<DirEnt>& v, const char* title) { if (v.empty()) { status("Select some files first."); return; } std::vector<std::string> d; if (!openFiles(title, d, false, true, false)) return; Out o; for (auto& e : v) extractOne(o, e, d[0], true); status(fmt("Extracted %d file(s) to ", o.files) + d[0]); if (!o.errs.empty()) report("Some files could not be read", o.errs); }
static bool toBoard(NSPasteboard* pb) { auto v = selected(); if (v.empty()) return false; std::string d = tempDir("copy"); Out o; std::vector<std::string> f; for (auto& e : v) { extractOne(o, e, d, false); f.push_back(d + "/" + macName(e.name)); } if (!o.errs.empty()) { errorBox(o.errs); return false; } put(pb, f); return true; }
static void onDrop(std::vector<std::string> v, int row, bool own) {
    if (v.empty()) return; unsigned dir = curDir(); bool folder = false; std::string into; if (row >= 0 && A.open) { int k = row - upRow(); if (k < 0) { dir = A.cwd.size() > 1 ? A.cwd[A.cwd.size() - 2].cluster : 0; folder = true; into = here(""); into.pop_back(); into.resize(into.rfind('\\') + 1); } else if (k < (int)A.items.size() && A.items[k].isDir()) { dir = A.items[k].cluster; folder = true; into = here(A.items[k].name) + "\\"; } }
    if (own) { if (!folder) return; auto s = selected(); int follow = 0; if (change("moving files", [&] { for (auto& e : s) if (!(e.isDir() && e.cluster == dir)) A.disk.move(e, dir); for (auto& e : s) if (!(e.isDir() && e.cluster == dir)) follow += menuFollow(A.disk, here(e.name), into + e.name); })) { refresh(); status(follow ? "Moved. The boot menu on this disk starts it from its new place." : "Moved."); } return; }
    std::string x = extOf(v[0]); bool image = v.size() == 1 && (x == "ST" || x == "MSA" || x == "STX" || x == "DIM"); if (v.size() == 1 && (x == "ZIP" || x == "LZH" || x == "LHA" || x == "GZ")) { if (!A.open) image = true; else try { Bytes b = readFile(v[0]); if (isArchive(b, "")) for (auto& i : openArchive(b)) { std::string e = extOf(i.name); if (e == "ST" || e == "MSA" || e == "STX") image = true; } } catch (Err&) {} }
    if (image) openPath(v[0]); else if (!A.open) errorBox("Open or create a disk first, then drop files on it."); else addPaths(v, dir);
}

// ------------------------------------------------------------ picture converter
struct Raw { int w = 0, h = 0; std::vector<uint32_t> px; };
static bool fromPic(const Pic& p, Raw& r) { if (!p.ok()) return false; r.w = p.w; r.h = p.h * p.ay; r.px.resize((size_t)r.w * r.h); for (int y = 0; y < r.h; y++) memcpy(&r.px[(size_t)y * r.w], &p.rgb[(size_t)(y / p.ay) * p.w], p.w * 4); return true; }
static bool decodePicture(const Bytes& b, const std::string& ext, Raw& r) {
    if (fromPic(loadPicture(b, ext), r)) return true; NSData* d = [NSData dataWithBytes:b.data() length:b.size()];
#ifdef GNUSTEP
    NSBitmapImageRep* i = [NSBitmapImageRep imageRepWithData:d]; if (!i || [i bitsPerSample] != 8 || [i isPlanar]) return false; r.w = [i pixelsWide]; r.h = [i pixelsHigh]; r.px.resize((size_t)r.w * r.h); int sp = [i bitsPerPixel] / 8; for (int y = 0; y < r.h; y++) for (int x = 0; x < r.w; x++) { unsigned char* p = [i bitmapData] + y * [i bytesPerRow] + x * sp; r.px[(size_t)y * r.w + x] = sp >= 3 ? p[0] << 16 | p[1] << 8 | p[2] : p[0] * 0x10101; } return true;
#else
    CGImageSourceRef s = CGImageSourceCreateWithData((CFDataRef)d, nullptr); if (!s) return false;
    NSDictionary* o = [NSDictionary dictionaryWithObjectsAndKeys:[NSNumber numberWithBool:YES], (NSString*)kCGImageSourceCreateThumbnailFromImageAlways, [NSNumber numberWithBool:YES], (NSString*)kCGImageSourceCreateThumbnailWithTransform, [NSNumber numberWithInt:2400], (NSString*)kCGImageSourceThumbnailMaxPixelSize, nil];
    CGImageRef im = CGImageSourceCreateThumbnailAtIndex(s, 0, (CFDictionaryRef)o); CFRelease(s); if (!im) return false; r.w = (int)CGImageGetWidth(im); r.h = (int)CGImageGetHeight(im); r.px.assign((size_t)r.w * r.h, 0);
    CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB); CGContextRef c = CGBitmapContextCreate(r.px.data(), r.w, r.h, 8, (size_t)r.w * 4, cs, 6 | 2 << 12 /* no alpha, first, little-endian words: 0x00RRGGBB */); if (c) { CGContextSetRGBFillColor(c, 1, 1, 1, 1); CGContextFillRect(c, NSMakeRect(0, 0, r.w, r.h)); CGContextDrawImage(c, NSMakeRect(0, 0, r.w, r.h), im); CGContextRelease(c); } CGColorSpaceRelease(cs); CGImageRelease(im); for (auto& v : r.px) v &= 0xFFFFFF; return c != nullptr;
#endif
}
static bool boardHasPicture(NSPasteboard* pb) { return [pb availableTypeFromArray:[NSArray arrayWithObjects:@"public.png", @"public.tiff", @"NSTIFFPboardType", @"public.jpeg", nil]] != nil; }
static bool clipPicture(Raw& r, NSPasteboard* pb = nil) { if (!pb) pb = [NSPasteboard generalPasteboard]; for (NSString* t : { @"public.png", @"public.tiff", @"NSTIFFPboardType", @"public.jpeg" }) { NSData* d = [pb dataForType:t]; if (d && [d length]) { const uint8_t* p = (const uint8_t*)[d bytes]; if (decodePicture(Bytes(p, p + [d length]), "", r)) return true; } } return false; }
static std::vector<uint32_t> cropScale(const Raw& s, double cx, double cy, double cw, double ch, int W, int H, double dx, double dy, double dw, double dh) {     // averages when shrinking, blends when enlarging
    std::vector<uint32_t> o((size_t)W * H); double kx = cw / dw, ky = ch / dh; bool sharp = kx <= .5 && s.w <= 320;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        double mx = x + .5 - dx, my = y + .5 - dy; if (mx < 0 || my < 0 || mx >= dw || my >= dh) continue; double u = cx + mx * kx, v = cy + my * ky, rx = std::max(kx, sharp ? 1e-3 : 1.) / 2, ry = std::max(ky, sharp ? 1e-3 : 1.) / 2, u0 = u - rx, u1 = u + rx, v0 = v - ry, v1 = v + ry, t[3] = {}, n = 0;
        for (int j = (int)std::floor(v0); j < v1; j++) { double fy = std::min(v1, j + 1.) - std::max(v0, (double)j); if (fy <= 0) continue; int q = std::clamp(j, 0, s.h - 1); for (int i = (int)std::floor(u0); i < u1; i++) { double f = fy * (std::min(u1, i + 1.) - std::max(u0, (double)i)); if (f <= 0) continue; uint32_t c = s.px[(size_t)q * s.w + std::clamp(i, 0, s.w - 1)]; t[0] += (c >> 16 & 255) * f; t[1] += (c >> 8 & 255) * f; t[2] += (c & 255) * f; n += f; } }
        if (n > 0) o[(size_t)y * W + x] = (uint32_t)(t[0] / n + .5) << 16 | (uint32_t)(t[1] / n + .5) << 8 | (uint32_t)(t[2] / n + .5);
    }
    return o;
}
@interface Crop : NSView { @public Raw* src; Pic* small; NSRect crop; NSPoint a; Fn* changed; bool drag; } @end
@implementation Crop
- (id)initWithFrame:(NSRect)r { self = [super initWithFrame:r]; src = new Raw; small = new Pic; crop = NSMakeRect(0, 0, 1, 1); changed = nullptr; drag = false; return self; }
- (BOOL)isFlipped { return YES; }
- (NSRect)pict { NSRect b = [self bounds]; double s = std::min(b.size.width / src->w, b.size.height / src->h); return NSMakeRect((b.size.width - src->w * s) / 2, (b.size.height - src->h * s) / 2, src->w * s, src->h * s); }
- (void)resetCursorRects { [self addCursorRect:[self bounds] cursor:[NSCursor crosshairCursor]]; }
- (NSPoint)at:(NSEvent*)e { NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil]; NSRect q = [self pict]; return NSMakePoint(std::clamp((p.x - q.origin.x) / q.size.width, (CGFloat)0, (CGFloat)1), std::clamp((p.y - q.origin.y) / q.size.height, (CGFloat)0, (CGFloat)1)); }
- (void)mouseDown:(NSEvent*)e { if (!src->w) return; if ([e clickCount] > 1) { drag = false; crop = NSMakeRect(0, 0, 1, 1); [self setNeedsDisplay:YES]; (*changed)(); return; } drag = true; a = [self at:e]; }
- (void)mouseDragged:(NSEvent*)e { if (!drag) return; NSPoint b = [self at:e]; double w = std::fabs(a.x - b.x), h = std::fabs(a.y - b.y); if (w > .02 && h > .02) { crop = NSMakeRect(std::min(a.x, b.x), std::min(a.y, b.y), w, h); [self setNeedsDisplay:YES]; } }
- (void)mouseUp:(NSEvent*)e { if (drag) { drag = false; (*changed)(); } }
- (void)drawRect:(NSRect)r {
    NSRect b = [self bounds]; if (!src->w) { [rgb(0x181A1E) set]; NSRectFill(b); [@"Drop a picture here, or load or paste one" drawInRect:NSMakeRect(0, b.size.height / 2 - 9, b.size.width, 18) withAttributes:attrs(ui(13), rgb(0xAAB2BA), 1)]; return; }
    drawPic(*small, b, [self window], false); if (crop.size.width >= 1 && crop.size.height >= 1) return; NSRect q = [self pict]; double x = q.origin.x + crop.origin.x * q.size.width, y = q.origin.y + crop.origin.y * q.size.height, w = crop.size.width * q.size.width, h = crop.size.height * q.size.height;
    [rgb(0, .55) set]; NSBezierPath* p = [NSBezierPath bezierPath]; [p appendBezierPathWithRect:NSMakeRect(q.origin.x, q.origin.y, q.size.width, y - q.origin.y)]; [p appendBezierPathWithRect:NSMakeRect(q.origin.x, y + h, q.size.width, q.origin.y + q.size.height - y - h)]; [p appendBezierPathWithRect:NSMakeRect(q.origin.x, y, x - q.origin.x, h)]; [p appendBezierPathWithRect:NSMakeRect(x + w, y, q.origin.x + q.size.width - x - w, h)]; [p fill]; [rgb(0xFFD23F) set]; p = [NSBezierPath bezierPath]; [p appendBezierPathWithRect:NSMakeRect(x, y, w, h)]; [p setLineWidth:1.5]; [p stroke];
}
@end
static StPic stFrom(const Raw& s, NSRect crop, const ConvertOpts& q, int f) {
    int w = q.res ? 640 : 320, h = q.res == 2 ? 400 : 200; double iw = s.w, ih = s.h, cx = crop.origin.x * iw, cy = crop.origin.y * ih, cw = std::max(1., crop.size.width * iw), ch = std::max(1., crop.size.height * ih), x = 0, y = 0, dw = 320, dh = 200;
    if (f == 0) { double s = std::min(320 / cw, 200 / ch); dw = cw * s; dh = ch * s; x = (320 - dw) / 2; y = (200 - dh) / 2; } if (f == 1) { double s = std::max(320 / cw, 200 / ch), vw = 320 / s, vh = 200 / s; cx += (cw - vw) / 2; cy += (ch - vh) / 2; cw = vw; ch = vh; } double kx = w / 320., ky = h / 200.;
    return convertToSt(cropScale(s, cx, cy, cw, ch, w, h, x * kx, y * ky, dw * kx, dh * ky), q);
}
static std::vector<uint32_t> fill320(const Raw& s) { double k = std::max(320. / s.w, 200. / s.h), vw = 320 / k, vh = 200 / k; return cropScale(s, (s.w - vw) / 2, (s.h - vh) / 2, vw, vh, 320, 200, 0, 0, 320, 200); }
static std::string picExtOf(int f, int r) { return f == 2 ? std::string("NEO") : (f ? "PC" : "PI") + std::to_string(r + 1); }
static Bytes picSave(const StPic& p, int f) { return f == 2 ? saveNeo(p) : f ? saveDegasPacked(p) : saveDegas(p); }
static bool fileToSt(const std::string& p, std::string& ext, Bytes& out) { Raw r; if (!decodePicture(readFile(p), extOf(upper(p)), r)) return false; ConvertOpts q; q.res = S.picRes; q.dither = S.picDit; q.ste = S.picSte; out = picSave(stFrom(r, NSMakeRect(0, 0, 1, 1), q, S.picFit), S.picFmt); ext = picExtOf(S.picFmt, S.picRes); return true; }
static int pictureDlg(const Raw* given, const std::string& file, bool asking, bool more, std::string& name, Bytes& data) {
    Dlg d("Convert picture to ST format" + (asking ? " - " + baseName(file) : ""), 700, 452); d.label(14, 10, 340, 16, "Your picture (drag a box to crop, double-click for all of it)", true); d.label(358, 10, 200, 16, "On the ST", true); Crop* c = [[Crop alloc] initWithFrame:NSMakeRect(14, 30, 328, 206)]; PicView* o = [[PicView alloc] initWithFrame:NSMakeRect(358, 30, 328, 206)]; [d.v addSubview:c]; [d.v addSubview:o];
    NSPopUpButton *res, *fit, *dit, *form; NSButton *ste, *okb; NSSlider *br, *co; NSTextField *nm, *ex; StPic st; auto ext = [&] { return picExtOf((int)[form indexOfSelectedItem], (int)[res indexOfSelectedItem]); };
    Fn conv = [&] {
        [ste setEnabled:[res indexOfSelectedItem] != 2]; [ex setStringValue:ns("." + ext())]; [okb setEnabled:c->src->w > 0]; if (!c->src->w) return; ConvertOpts q; q.res = (int)[res indexOfSelectedItem]; q.dither = (int)[dit indexOfSelectedItem]; q.ste = [ste state] == 1; q.bright = (int)[br doubleValue] - 50; q.contrast = (int)[co doubleValue] - 50;
        st = stFrom(*c->src, c->crop, q, (int)[fit indexOfSelectedItem]); [o setPic:renderSt(st.screen.data(), st.pal, q.res, "")];
    };
    auto take = [&](const Raw& r) { *c->src = r; c->small->w = r.w; c->small->h = r.h; c->small->rgb = r.px; c->crop = NSMakeRect(0, 0, 1, 1); [c setNeedsDisplay:YES]; conv(); }; Fn cc = conv; c->changed = new Fn(conv);
    auto naming = [&](const std::string& f) { std::string n = cleanName(uSt(baseName(f))); [nm setStringValue:ns(stU(n.substr(0, n.find('.'))))]; }; auto load = [&](const std::string& f) { try { Raw r; if (!decodePicture(readFile(f), extOf(upper(f)), r)) throw Err("This picture could not be read.\n\nPNG, JPG, HEIC, BMP, GIF, TIFF and Atari ST pictures work."); naming(f); if (asking) [d.win setTitle:ns("Convert picture to ST format - " + baseName(f))]; take(r); } catch (Err& e) { errorBox(e.what()); } };
    d.label(14, 252, 60, 18, "Screen:"); res = d.combo(76, 247, 266, { "Low: 320 x 200, 16 colors", "Medium: 640 x 200, 4 colors", "High: 640 x 400, mono" }, S.picRes, conv); d.label(14, 282, 60, 18, "Fit:"); fit = d.combo(76, 277, 266, { "Fit all of it", "Fill the screen", "Stretch" }, S.picFit, conv); d.label(14, 312, 60, 18, "Dither:"); dit = d.combo(76, 307, 266, { "None", "Smooth (Floyd-Steinberg)", "Pattern" }, S.picDit, conv); ste = d.check(78, 340, 260, "STE palette (4096 colors)", S.picSte, conv);
    d.label(358, 252, 76, 18, "Brightness:"); br = d.slider(438, 250, 248, conv); d.label(358, 282, 76, 18, "Contrast:"); co = d.slider(438, 280, 248, conv); d.label(358, 312, 76, 18, "Save as:"); form = d.combo(436, 307, 180, { "Degas", "Degas packed", "NEOchrome" }, S.picFmt, conv); d.label(358, 344, 76, 18, "Name:"); nm = d.edit(438, 341, 110, "PICTURE"); ex = d.label(552, 344, 60, 18, "");
    NSButton* every = nil; if (asking) { every = d.check(16, d.H - 37, 260, "Do this every time, do not ask", false); if (more) d.label(358, 372, 330, 16, "Also used for the other pictures you are adding.", true); d.button(d.W - 358, d.H - 42, 120, "Add As It Is", [&] { if ([every state] == 1) { S.picAdd = 2; saveSettings(); } d.end(2); }); }
    else { d.button(10, d.H - 42, 120, "Load picture...", [&] { std::vector<std::string> f; if (openFiles("Choose a picture", f, false, false)) load(f[0]); }); d.button(132, d.H - 42, 80, "Paste", [&] { Raw r; if (clipPicture(r)) take(r); else errorBox("There is no picture on the clipboard."); }); }
    d.v->onBoard = new std::function<Fn(NSPasteboard*)>([&](NSPasteboard* pb) -> Fn { auto v = dropped(pb); if (!v.empty()) { std::string f = v[0]; return [&load, f] { load(f); }; } auto r = std::make_shared<Raw>(); if (!clipPicture(*r, pb)) return nullptr; return [&take, r] { take(*r); }; }); [d.v registerForDraggedTypes:dropTypes()];
    okb = d.ok("Put on Disk", [&] { std::string n = upper(uSt(us([nm stringValue]))) + "." + ext(); if (!validName(n)) { errorBox("Type a name of 1 to 8 letters or numbers."); return; } int f = (int)[form indexOfSelectedItem]; data = picSave(st, f); name = n; S.picRes = (int)[res indexOfSelectedItem]; S.picFit = (int)[fit indexOfSelectedItem]; S.picDit = (int)[dit indexOfSelectedItem]; S.picFmt = f; S.picSte = [ste state] == 1; if (every && [every state] == 1) S.picAdd = 1; saveSettings(); d.end(1); }); d.cancel();
    if (!file.empty()) naming(file); if (given) take(*given); else conv(); int r = d.run(); d.v->onBoard = nullptr; c->changed = new Fn([] {}); return r;
}
static int askPicture(const std::string& p, bool more, std::string& name, Bytes& data) { Raw r; if (!decodePicture(readFile(p), extOf(upper(p)), r)) return 3; return pictureDlg(&r, p, true, more, name, data); }

// ------------------------------------------------------------ boot sector
struct Col { const char* n; int c; }; static const Col COLS[] = { { "White", 0x777 }, { "Black", 0x000 }, { "Red", 0x700 }, { "Green", 0x070 }, { "Blue", 0x007 }, { "Dark blue", 0x003 }, { "Yellow", 0x770 }, { "Orange", 0x740 }, { "Cyan", 0x077 }, { "Magenta", 0x707 }, { "Grey", 0x444 }, { "Dark green", 0x030 } };
static bool bootMsg(Disk& disk) {
    Dlg d("Boot message", 460, 372); d.label(16, 12, 430, 34, "Text shown when the ST starts from this disk (40 characters a line in low resolution):"); NSScrollView* sv; NSTextView* t = newText(NSMakeRect(16, 50, 428, 150), &sv, true, true); [sv setBorderType:(NSBorderType)1]; [d.v addSubview:sv]; [t setDelegate:(id)d.f]; NSTextField* room = d.label(16, 206, 428, 18, "", true); NSButton *clr, *wait, *col, *okb; NSPopUpButton *fg, *bg; std::vector<std::string> names; for (auto& c : COLS) names.push_back(c.n);
    auto apply = [&](Disk& x) { bool k = [col state] == 1; x.setBootMessage(uSt(us([t string])), [clr state] == 1, [wait state] == 1, k ? COLS[[bg indexOfSelectedItem]].c : -1, k ? COLS[[fg indexOfSelectedItem]].c : -1); };
    Fn chk = [&] { Disk x; x.img = disk.bootSector(); try { apply(x); [room setStringValue:@"It fits."]; [okb setEnabled:[[t string] length] > 0]; } catch (Err& e) { [room setStringValue:ns(e.what())]; [okb setEnabled:NO]; } };
    clr = d.check(16, 230, 200, "Clear the screen first", true, chk); wait = d.check(226, 230, 200, "Wait for a key", true, chk); col = d.check(16, 262, 110, "Set colors:", false, chk); fg = d.combo(126, 258, 130, names, 0, chk); d.label(260, 263, 50, 18, "text on"); bg = d.combo(312, 258, 134, names, 5, chk); okb = d.ok("Install"); [okb setKeyEquivalent:@""]; d.cancel(); d.f->onText = new Fn(chk); chk(); if (d.run(t) != 1) return false; try { apply(disk); return true; } catch (Err& e) { errorBox(e.what()); return false; }
}
static bool bootDlg(Disk& k) {
    Dlg d("Boot sector", 720, 520); bool changed = false; NSTextField* info = d.label(14, 10, 692, 70, ""); NSScrollView* sv; NSTextView* t = newText(NSMakeRect(14, 84, 692, 344), &sv, false, false); [sv setBorderType:(NSBorderType)1]; [d.v addSubview:sv]; NSButton* mk;
    auto show = [&] {
        const uint8_t* p = k.img.data(); bool x = k.bootExecutable(); [info setStringValue:ns(std::string(x ? "Bootable: the ST runs this boot sector's code when it starts." : "Not bootable: the ST ignores any code in this boot sector.") + fmt("  Checksum $%04X (a bootable disk has $1234).\n%u bytes a sector, %u sectors a cluster, %u FATs of %u sectors, %u main folder entries, %u sectors in all,\n%u sectors a track, %u sides, media $%02X, serial number $%02X%02X%02X", k.bootSum(), le16(p + 11), p[13], p[16], le16(p + 22), le16(p + 17), le16(p + 19), le16(p + 24), le16(p + 26), p[21], p[8], p[9], p[10]))];
        unsigned s = 0x1E; if (p[0] == 0x60) { s = p[1] ? 2 + (int8_t)p[1] : 2 + be16(p + 2); if (s < 2 || s > 500 || (s & 1)) s = 0x1E; } setText(t, stU(plain((p[0] == 0x60 ? listing68k(p, p[1] ? 2 : 4, 0, 1) : fmt("000000  %02X%02X (no branch, so not started by TOS)\n", p[0], p[1])) + "\n" + listing68k(p + s, 512 - s, s, 400)))); [mk setTitle:ns(x ? "Make Not Bootable" : "Make Bootable")];
    };
    auto edit = [&](Fn f) { try { f(); changed = true; show(); } catch (Err& e) { errorBox(e.what()); } };
    d.button(8, 436, 140, "Boot Message...", [&] { if (k.bootExecutable() && alertBox("This disk already has boot code.\n\nMany games need theirs to start. Replace it with a message?", { "Cancel", "Replace" }) != 1) return; if (bootMsg(k)) { changed = true; show(); } }); mk = d.button(150, 436, 160, "", [&] { edit([&] { k.setBootExecutable(!k.bootExecutable()); }); }); d.button(312, 436, 160, "Remove Boot Code", [&] { if (alertBox("Remove the code from this boot sector?\n\nThe disk's size details are kept. Many games will not start without their boot code.", { "Cancel", "Remove" }) == 1) edit([&] { k.cleanBoot(); }); });
    d.button(8, 478, 140, "Save to File...", [&] { std::string f = saveFile("Save boot sector", "BOOT.BIN", ""); if (!f.empty()) try { writeFile(f, k.bootSector()); } catch (Err& e) { errorBox(e.what()); } }); d.button(150, 478, 160, "Load from File...", [&] { std::vector<std::string> f; if (openFiles("Load a boot sector", f, false, false)) edit([&] { k.importBoot(readFile(f[0])); }); }); d.ok("Close"); show(); d.run(); return changed;
}

// ------------------------------------------------------------ commands on files
static bool one(DirEnt& e, bool file = true) { auto v = selected(); if (v.size() != 1 || (file && v[0].isDir())) { status(file ? "Select one file first." : "Select one item first."); NSBeep(); return false; } e = v[0]; return true; }
static void replaceFile(const DirEnt& e, const Bytes& b, const std::string& what) { uint16_t d, t; nowSt(d, t); if (change(what, [&] { A.disk.write(curDir(), e.name, b, d, t, e.attr); })) refresh(e.name); }
static void doDisasm() { DirEnt e; if (!needDos() || !one(e)) return; try { Bytes b = A.disk.read(e); std::string t = codeText(b, 200000); editor(stU(e.name) + " - 68000 code", b, false, true, 0, 0, &t); } catch (Err& x) { errorBox(x.what()); } }
static void doView() { DirEnt e; if (!needDos() || !one(e)) return; try { Bytes b = A.disk.read(e); std::string n = stU(e.name); Pic p = loadPicture(b, extOf(e.name)); if (p.ok()) { pictureWin(n + " - " + p.info, p); return; } if (b.size() && isProgram(b)) { doDisasm(); return; } editor(n, b, !looksText(b), true); } catch (Err& x) { errorBox(x.what()); } }
static void doEdit(bool hex) { DirEnt e; if (!needDos() || !one(e)) return; try { Bytes b = A.disk.read(e), o = b; bool h = hex || !looksText(b); if (editor(stU(e.name) + (h ? " - Edit hex" : " - Edit text"), b, h, false) && b != o) { replaceFile(e, b, "editing " + stU(e.name)); status("Changed " + stU(e.name) + ". Use Save to write the disk image."); } } catch (Err& x) { errorBox(x.what()); } }
static void doDelete() { if (!needDos()) return; auto v = selected(); if (v.empty()) return; bool f = false; for (auto& e : v) f |= e.isDir(); std::string m = v.size() == 1 ? "Delete " + stU(v[0].name) + "?" : fmt("Delete these %d items?", (int)v.size()); m += f ? "\n\nEverything inside the folder goes too. Undo gets it back." : "\n\nUndo gets it back."; if (alertBox(m, { "Delete", "Cancel" }) != 0) return; if (change("deleting", [&] { for (auto& e : v) A.disk.remove(e); })) { refresh(); status("Deleted. Use Undo to get it back."); } }
static void doRename() { DirEnt e; if (!needDos() || !one(e, false)) return; std::string n = stU(e.name); if (!inputDlg("Rename", "New name (8 letters, a dot, 3 letters):", n)) return; std::string s = upper(uSt(n)); int follow = 0; if (s != e.name && change("renaming " + stU(e.name), [&] { A.disk.rename(curDir(), e, s); follow = menuFollow(A.disk, here(e.name), here(s)); })) { refresh(s); if (follow) status("The boot menu on this disk starts it by its new name now."); } }
static void doMkdir(bool text) { if (!needDos()) return; std::string n = text ? "README.TXT" : "NEWDIR"; if (!inputDlg(text ? "New text file" : "New folder", "Name (8 letters, a dot, 3 letters):", n)) return; std::string s = upper(uSt(n)); uint16_t d, t; nowSt(d, t); DirEnt e; if (text && A.disk.find(curDir(), s, e)) { errorBox(n + " already exists."); return; } if (change(text ? "new file" : "new folder", [&] { if (text) A.disk.write(curDir(), s, Bytes(), d, t); else A.disk.mkdir(curDir(), s, d, t); })) { refresh(s); if (text) doEdit(false); } }
static void doAttr() { if (!needDos()) return; auto v = selected(); if (v.empty()) return; static const int bit[] = { 1, 2, 4 }; Dlg d("Attributes", 260, 150); static const char* nm[] = { "Read only", "Hidden", "System" }; NSButton* c[3]; for (int i = 0; i < 3; i++) { int n = 0; for (auto& e : v) n += (e.attr & bit[i]) != 0; c[i] = d.check(18, 14 + i * 24, 220, nm[i], false); if (n && n != (int)v.size()) { [c[i] setAllowsMixedState:YES]; [c[i] setState:NSMixedState]; } else [c[i] setState:n > 0]; } d.ok(); d.cancel(); if (d.run() != 1) return; if (change("attributes", [&] { for (auto& e : v) { int a = e.attr; for (int i = 0; i < 3; i++) if ([c[i] state] == 1) a |= bit[i]; else if (![c[i] state]) a &= ~bit[i]; A.disk.setAttr(e, a); } })) refresh(v[0].name); }
static void uncrunch(bool useUpx) { DirEnt e; if (!needDos() || !one(e) || (useUpx && !findUpx())) return; try { Bytes b = A.disk.read(e), r = useUpx ? upx(b, false) : uncrunchProgram(b); replaceFile(e, r, "uncrunching"); status(stU(e.name) + ": " + commas(b.size()) + " -> " + commas(r.size()) + " bytes"); } catch (Err& x) { errorBox(x.what()); } }
static void crunchSel(int how) {      // every selected program, as one undo step
    if (!needDos()) return; std::vector<DirEnt> v; for (auto& e : selected()) if (!e.isDir() && isPrgName(e.name)) v.push_back(e); if (v.empty()) { errorBox("Select a program first.\n\nPRG, TOS, TTP, APP and GTP files can be crunched."); return; } if (how == 2 && !findUpx()) return; int ok = 0; unsigned long was = 0, now = 0; std::string bad;
    bool done = change("crunching", [&] { for (auto& e : v) try { Bytes b = A.disk.read(e), o; std::string why; if (!canCrunch(b, why)) throw Err("It cannot be crunched: " + why + "."); o = how == 2 ? upx(b, true) : crunchProgram(b); if (o.size() >= b.size()) throw Err("It does not get any smaller."); A.disk.write(curDir(), e.name, o, e.date, e.time, e.attr); ok++; was += b.size(); now += o.size(); } catch (Err& x) { bad += stU(e.name) + ": " + x.what() + "\n"; } });
    if (!done) return; if (ok) { refresh(v[0].name); status((v.size() == 1 ? stU(v[0].name) : fmt("Crunched %d program(s)", ok)) + ": " + commas(was) + " -> " + commas(now) + " bytes"); } if (!bad.empty()) { if (v.size() == 1) errorBox(bad); else report("Not crunched", bad); }
}
static void doUnpack() {
    DirEnt e; if (!needDos() || !one(e)) return;
    try {
        Bytes b = A.disk.read(e); std::string k, base = e.name.substr(0, e.name.find('.')); uint16_t d, t; nowSt(d, t);
        if (isArchive(b, "", &k)) { auto v = openArchive(b); int r = alertBox(stU(e.name) + fmt(" holds %d item(s).\n\nUnpack into the new folder ", (int)v.size()) + stU(base) + ", or right here?", { "New Folder", "Cancel", "Right Here" }); if (r == 1) return; Adder a; if (change("unpacking " + stU(e.name), [&] { unsigned c = curDir(); if (r == 0) { base = uniqueName(A.disk, c, base); c = A.disk.mkdir(c, base, d, t); } addArc(a, c, v); if (r == 0) a.last = base; })) finishAdd(a); return; }
        if (isCrunched(b)) { uncrunch(false); return; } Packed p;
        if (findPacked(b, p)) {
            Bytes o = unpack(b, p); std::string m = stU(e.name) + " is packed with " + p.name + ".\n\n" + commas(b.size()) + " -> " + commas(o.size()) + " bytes. "; if (p.offset && !isProgram(o)) { if (alertBox(m + "This is a self-unpacking program. What is inside is not a complete program file, so it will be saved next to it as raw data.", { "Save Data", "Cancel" }) != 0) return; std::string n = uniqueName(A.disk, curDir(), base + ".BIN"); if (change("unpacking", [&] { A.disk.write(curDir(), n, o, d, t); })) refresh(n); return; }
            int r = alertBox(m + "Replace the packed file, or keep both?", { "Replace", "Cancel", "Keep Both" }); if (r == 1) return; std::string n = r == 0 ? e.name : uniqueName(A.disk, curDir(), e.name); if (change("unpacking", [&] { A.disk.write(curDir(), n, o, d, t); })) { refresh(n); status(stU(n) + " unpacked, " + commas(o.size()) + " bytes"); } return;
        }
        std::string h = packerHint(b); if (h == "UPX") { uncrunch(true); return; } errorBox(h.empty() ? stU(e.name) + " is not packed in a way this program knows.\n\nIt unpacks ZIP, LZH, Pack-Ice, JAM, Rob Northen, PowerPacker, UPX and others." : stU(e.name) + " looks like it is packed with " + h + ", which cannot be unpacked here.");
    } catch (Err& x) { errorBox(x.what()); }
}
static void addPicture(const Raw* given = nullptr) { if (!needDos()) return; std::string n; Bytes b; if (pictureDlg(given, "", false, false, n, b) != 1) return; Adder a; uint16_t d, t; nowSt(d, t); if (change("adding a picture", [&] { addData(a, curDir(), stU(n), b, d, t); })) finishAdd(a); }
static void doPaste() { if (!needDos()) return; auto v = dropped([NSPasteboard generalPasteboard]); if (!v.empty()) { addPaths(v, curDir()); return; } Raw r; if (clipPicture(r)) addPicture(&r); else status("There are no files on the clipboard."); }
static bool canDrop(NSPasteboard* pb) { return !dropped(pb).empty() || boardHasPicture(pb); }
static Fn dropFn(NSPasteboard* pb, int row) { auto v = dropped(pb); if (!v.empty()) return [v, row] { onDrop(v, row, false); }; auto r = std::make_shared<Raw>(); if (!clipPicture(*r, pb)) return nullptr; return [r] { if (!A.open) errorBox("Open or create a disk first, then drop files on it."); else addPicture(r.get()); }; }
static void later(Fn f) { static Flip* k = [[Flip alloc] initWithFrame:NSMakeRect(0, 0, 1, 1)]; [k later:f]; }
static void exportMedia() { DirEnt e; if (!needDos() || !one(e)) return; try { Bytes b = A.disk.read(e); std::string base = macName(e.name.substr(0, e.name.find('.'))); if (Sound w = loadSound(b, extOf(e.name)); w.ok()) { std::string f = saveFile("Save as a WAV sound", base + ".wav", "wav"); if (!f.empty()) { writeFile(f, makeWav(w)); status("Saved " + f); } return; } Raw r; if (!fromPic(loadPicture(b, extOf(e.name)), r)) { errorBox(stU(e.name) + " is not a picture or sound this program can read."); return; } std::string f = saveFile("Save as a PNG picture", base + ".png", "png"); if (f.empty()) return; Bytes px((size_t)r.w * r.h * 3); for (size_t i = 0; i < r.px.size(); i++) { px[i * 3] = r.px[i] >> 16; px[i * 3 + 1] = r.px[i] >> 8; px[i * 3 + 2] = r.px[i]; } size_t n = 0; void* z = tdefl_write_image_to_png_file_in_memory(px.data(), r.w, r.h, 3, &n); if (!z) throw Err("The PNG could not be made."); Bytes out((uint8_t*)z, (uint8_t*)z + n); mz_free(z); writeFile(f, out); status("Saved " + f); } catch (Err& x) { errorBox(x.what()); } }
static void doAutorun() {
    DirEnt e; if (!needDos() || !one(e)) return; std::string x = extOf(e.name); if (!isPrgName(e.name)) { errorBox("Select a program (PRG, TOS or APP) first."); return; } Dlg g("Start a program at boot", 480, 236); g.label(16, 12, 450, 18, "Program: " + stU(e.name)); bool gem = x == "APP" || x == "GTP"; auto r = g.radios(16, 40, 440, 72, { "Copy it to the AUTO folder", "Start it from the desktop (DESKTOP.INF)" }, gem); g.label(36, 62, 430, 44, "Works on every TOS. For games, demos and TOS programs that do not use GEM. If it loads other files, they must be found from the main folder.", true); g.label(36, 134, 430, 18, "For GEM programs. Needs TOS 1.04 or newer.", true); g.ok(); g.cancel(); if (g.run() != 1) return; uint16_t d, t; nowSt(d, t);
    try {
        Bytes b = A.disk.read(e); if (radioSel(r) == 0) { std::string n = e.name.substr(0, e.name.find('.')) + ".PRG"; if (change("start at boot", [&] { DirEnt a; unsigned c = A.disk.find(0, "AUTO", a) && a.isDir() ? a.cluster : A.disk.mkdir(0, "AUTO", d, t); A.disk.write(c, n, b, d, t); })) { refresh(e.name); status("Copied to AUTO\\" + stU(n) + ". The ST runs it when it starts."); } return; }
        std::string path = "A:\\"; for (auto& p : A.cwd) path += p.name + "\\"; path += e.name; std::string z = "#Z " + std::string(x == "TOS" || x == "TTP" ? "00 " : "01 ") + path + "@ \r\n", inf; DirEnt o;
        if (A.disk.find(0, "DESKTOP.INF", o)) { Bytes q = A.disk.read(o); std::string s(q.begin(), q.end()), l; for (size_t i = 0; i <= s.size(); i++) if (i == s.size() || s[i] == '\n') { if (!l.empty() && l.back() == '\r') l.pop_back(); if (l.rfind("#Z", 0) && (!l.empty() || i < s.size())) inf += l + (l == "\x1A" ? "" : "\r\n"); l.clear(); } else l += s[i]; }
        else inf = "#a000000\r\n#b000000\r\n#c7770007000600070055200505552220770557075055507703111103\r\n#d                                             \r\n#E 98 01 \r\n#W 00 00 02 06 26 0C 00 @\r\n#W 00 00 02 08 26 0C 00 @\r\n#W 00 00 02 0A 26 0C 00 @\r\n#W 00 00 02 0D 26 0C 00 @\r\n#M 00 00 00 FF A FLOPPY DISK@ @ \r\n#M 01 00 00 FF B FLOPPY DISK@ @ \r\n#T 00 03 02 FF   TRASH@ @ \r\n#F FF 04   @ *.*@ \r\n#D FF 01   @ *.*@ \r\n#G 03 FF   *.APP@ @ \r\n#G 03 FF   *.PRG@ @ \r\n#P 03 FF   *.TTP@ @ \r\n#F 03 04   *.TOS@ @ \r\n";
        inf = z + inf; if (change("start at boot", [&] { A.disk.write(0, "DESKTOP.INF", Bytes(inf.begin(), inf.end()), d, t); })) { refresh(e.name); status("DESKTOP.INF now starts " + stU(path) + " on TOS 1.04 or newer."); }
    } catch (Err& q) { errorBox(q.what()); }
}

// ------------------------------------------------------------ disk commands
static const struct { const char* name; Geometry g; const char* note; } FORMATS[] = {
    { "720 KB - double sided, 9 sectors, 80 tracks", { 80, 2, 9 }, "The standard double-sided disk." }, { "360 KB - single sided, 9 sectors, 80 tracks", { 80, 1, 9 }, "The standard single-sided disk (SF354 drive)." }, { "400 KB - single sided, 10 sectors, 80 tracks", { 80, 1, 10 }, "Works on real drives." }, { "800 KB - double sided, 10 sectors, 80 tracks", { 80, 2, 10 }, "Works on real drives and is the usual choice for more room." }, { "820 KB - double sided, 10 sectors, 82 tracks", { 82, 2, 10 }, "Works on most real drives." }, { "880 KB - double sided, 11 sectors, 80 tracks", { 80, 2, 11 }, "Fine in emulators and Goteks. Unreliable on real floppies." }, { "902 KB - double sided, 11 sectors, 82 tracks", { 82, 2, 11 }, "Fine in emulators and Goteks. Unreliable on real floppies." }, { "1.44 MB - high density, 18 sectors, 80 tracks", { 80, 2, 18 }, "Needs a TT, a Falcon or an ST with an HD drive." } };
static const int NFORMATS = sizeof FORMATS / sizeof *FORMATS;
// ------------------------------------------------------------ real floppies
@interface Grid : NSView { @public FloppyJob* j; } @end
@implementation Grid
- (BOOL)isFlipped { return YES; }
- (void)drawRect:(NSRect)r {        // a square for each track, ten across, side 0 on the left
    if (!j) return; const double C = 19, x0 = 26, x1 = x0 + C * 10 + 44, top = 22; static const unsigned K[] = { 0xD6DBE3, 0x2F6FC4, 0x3A9E54, 0xE8A317, 0xCA3428, 0xA8B2C0 }; NSColor* ink = [NSColor controlTextColor];
    for (int h = 0; h < j->sides; h++) {
        double x = h ? x1 : x0; [ns("Side " + std::to_string(h)) drawInRect:NSMakeRect(x, 0, C * 10, 18) withAttributes:attrs(ui(12), ink, 0)];
        for (int c = 0; c < j->tracks; c++) { int st = std::min((int)j->state[c][h], 5); NSRect b = NSMakeRect(x + c % 10 * C, top + c / 10 * C, C - 2, C - 2); [rgb(K[st]) set]; NSRectFill(b); if (st == FloppyJob::PARTLY || st == FloppyJob::BAD) [ns(st == FloppyJob::BAD ? "\u00d7" : "!") drawInRect:NSMakeRect(b.origin.x, b.origin.y, C - 2, C - 2) withAttributes:attrs(ui(12), st == FloppyJob::BAD ? rgb(0xFFFFFF) : rgb(0), 1)]; }
        for (int k = 0; k * 10 < j->tracks; k++) [ns(std::to_string(k * 10)) drawInRect:NSMakeRect(x - 26, top + k * C + 1, 20, 16) withAttributes:attrs(ui(11), ink, 2)];
    }
}
@end
static void* floppyThread(void* p) { ((FloppyJob*)p)->run(); return nullptr; }
static bool floppyStart(FloppyJob& j, pthread_t& t) { return pthread_create(&t, nullptr, floppyThread, &j) == 0; }
static bool floppySetup() {
    Dlg d("Floppy drive setup", 520, 200); d.label(16, 14, 488, 34, "Real Atari ST disks are read and written with a Greaseweazle and a 3.5 inch drive connected to it."); std::vector<std::string> n(FLOPPY_DRIVES, FLOPPY_DRIVES + 6), pn{ "(find it automatically)" }; auto ports = floppyPorts(); int sel = 0; for (size_t i = 0; i < ports.size(); i++) { pn.push_back(ports[i].name); if (ports[i].path == S.flPort) sel = (int)i + 1; } if (!sel && !S.flPort.empty()) { pn.push_back(baseName(S.flPort) + " (not connected)"); sel = (int)ports.size() + 1; }
    d.label(16, 62, 60, 18, "Drive:"); auto* dr = d.combo(76, 57, 428, n, std::max(0, S.flDrive)); d.label(16, 94, 60, 18, "Port:"); auto* po = d.combo(76, 89, 428, pn, sel); auto* note = d.label(78, 122, 424, 18, "Test only looks: put any disk in the drive first.", true);
    auto port = [&] { int i = (int)[po indexOfSelectedItem]; return i < 1 ? std::string() : i <= (int)ports.size() ? ports[i - 1].path : S.flPort; }; std::unique_ptr<FloppyJob> j; pthread_t th; bool on = false; NSButton *test = nil, *ok = nil, *no = nil;
    test = d.button(10, d.H - 42, 90, "Test", [&] { if (on) return; j.reset(new FloppyJob); j->kind = FloppyJob::TEST; j->port = port(); j->drive = (int)[dr indexOfSelectedItem]; if (!floppyStart(*j, th)) return; on = true; for (NSButton* b : { test, ok, no }) [b setEnabled:NO]; [note setStringValue:@"Testing..."];
        Fn look = [&] { if (!on || !j->done) return; delete d.v->tick; d.v->tick = nullptr; pthread_join(th, nullptr); on = false; for (NSButton* b : { test, ok, no }) [b setEnabled:YES]; [note setStringValue:@"Test only looks: put any disk in the drive first."]; alertBox((j->device.empty() ? "" : j->device + "\n\n") + (j->ok ? fmt("The drive works, and there is a disk in it turning at %.0f rpm.", j->rpm) : j->error), { "OK" }); }; [d.v every:look]; });
    ok = d.ok("OK", [&] { if (on) return; S.flPort = port(); S.flDrive = (int)[dr indexOfSelectedItem]; saveSettings(); d.end(1); }); no = d.cancel(); delete d.f->onClose; d.f->onClose = new Fn([&] { if (!on) d.end(0); }); return d.run() == 1;
}
static bool floppyRun(FloppyJob& j) {
    if (S.flDrive < 0 && !floppySetup()) return false; j.port = S.flPort; j.drive = S.flDrive; pthread_t th;       // the setup comes up the first time
    Dlg d(j.kind == FloppyJob::READ ? "Reading floppy" : "Writing floppy", 480, 284); auto* top = d.label(14, 12, 452, 18, "Starting the drive..."); Grid* g = [[[Grid alloc] initWithFrame:NSMakeRect(14, 40, 452, 194)] autorelease]; g->j = &j; [d.v addSubview:g]; auto* low = d.label(14, d.H - 34, 330, 18, "");
    NSButton* b = nil; auto stop = [&] { if (j.stop) return; if (j.touched && alertBox("Stop writing?\n\nThe floppy will be left half written, and may not be readable until you write it again.", { "Keep Writing", "Stop" }) != 1) return; j.stop = true; [b setEnabled:NO]; }; b = d.button(d.W - 114, d.H - 42, 104, "Cancel", stop); delete d.f->onClose; d.f->onClose = new Fn(stop);
    if (!floppyStart(j, th)) return false; id awake = [[NSProcessInfo processInfo] respondsToSelector:@selector(beginActivityWithOptions:reason:)] ? [[(id)[NSProcessInfo processInfo] beginActivityWithOptions:0x00FFFFFFULL reason:@"Using a floppy drive"] retain] : nil;
    Fn look = [&] {
        [g setNeedsDisplay:YES]; if (j.done && ![NSApp modalWindow]) return; if (j.done) { if ([NSApp modalWindow] != d.win) return; delete d.v->tick; d.v->tick = nullptr; d.end(1); return; }
        int fin = 0; for (int c = 0; c < j.tracks; c++) for (int k = 0; k < j.sides; k++) { int s = j.state[c][k]; fin += s >= FloppyJob::GOOD && s <= FloppyJob::BAD; }
        [top setStringValue:ns(j.stop ? "Stopping..." : j.cyl < 0 ? "Starting the drive..." : (j.kind == FloppyJob::READ ? "Reading" : j.kind == FloppyJob::UPDATE && !j.touched ? "Making sure it is the same disk:" : "Writing and checking") + fmt(" track %d, side %d", (int)j.cyl, (int)j.head))]; [low setStringValue:ns(j.kind == FloppyJob::UPDATE ? "Only the tracks that need it are written" : fmt("%d of %d tracks", fin, j.tracks * j.sides))];
    }; [d.v every:look];
    d.run(); g->j = nullptr; pthread_join(th, nullptr); if (awake) { [(id)[NSProcessInfo processInfo] endActivity:awake]; [awake release]; } return true;
}
struct MacHost : Host {
    std::unique_ptr<Ui> window(const std::string& t, int w, int h) override { return macUi(t, w, h); } int screenWidth() override { return (int)[(NSScreen*)[NSScreen mainScreen] visibleFrame].size.width; }
    int message(const std::string& s, const Ui::Strs& b) override { int r = alertBox(s, b); return r < 0 || r >= (int)b.size() ? (int)b.size() - 1 : r; }
    bool folder(const std::string& t, std::string& o) override { std::vector<std::string> f; if (!openFiles(t, f, false, true, false)) return false; o = f[0]; return true; }
    bool picture(std::vector<uint32_t>& rgb) override { std::vector<std::string> f; if (!openFiles("Choose a picture", f, false, false)) return false; Raw r; if (!decodePicture(readFile(f[0]), extOf(upper(f[0])), r)) throw Err("This picture could not be read.\n\nPNG, JPG, HEIC, BMP, GIF, TIFF and Atari ST pictures work."); rgb = fill320(r); return true; }
    bool saveAs(const std::string& t, std::string& n, const char* ext) override { std::string p = saveFile(t, n, ext); if (p.empty()) return false; n = p; return true; }
    bool openFile(const std::string& t, const char*, Bytes& b) override { std::vector<std::string> f; if (!openFiles(t, f, false, false)) return false; b = readFile(f[0]); return true; }
    bool exists(const std::string& p) override { return ::exists(p); } void write(const std::string& p, const Bytes& b, bool add) override { Bytes o; if (add && ::exists(p)) o = readFile(p); o.insert(o.end(), b.begin(), b.end()); writeFile(p, o); } std::string join(const std::string& d, const std::string& n) override { return d + (!d.empty() && d.back() == '/' ? "" : "/") + n; }
    bool floppy(FloppyJob& j) override { return floppyRun(j); } void report(const std::string& t, const std::string& s) override { ::report(t, s); } void now(uint16_t& d, uint16_t& t) override { nowSt(d, t); }
};
static void cleanVirus() { if (change("cleaning the boot sector", [&] { A.disk.cleanBoot(); })) { refresh(); status("The boot sector is clean now. Save the disk."); } }
static void lookForVirus() { MacHost h; if (A.open && virusWindow(h, A.disk, true)) cleanVirus(); }
static void doVirus() { MacHost h; if (needDisk() && virusWindow(h, A.disk, false)) cleanVirus(); }
static void doPackData() {      // Pack-Ice, for the data files of programs that know it
    if (!needDos()) return; std::vector<DirEnt> v; for (auto& e : selected()) if (!e.isDir()) v.push_back(e); if (v.empty()) { errorBox("Select one or more files first."); return; }
    if (alertBox("Pack " + (v.size() == 1 ? stU(v[0].name) : fmt("these %d files", (int)v.size())) + " as Pack-Ice?\n\nOnly programs that know Pack-Ice can use a packed file. Unpack makes it normal again. For programs, use Crunch.", { "Pack", "Cancel" }) != 0) return;
    int ok = 0; unsigned long was = 0, now = 0; std::string bad; bool done = change("packing data", [&] { for (auto& e : v) try { Bytes b = A.disk.read(e), o; Packed k; if (b.size() > 28 && be16(&b[0]) == 0x601A) throw Err("This is a program. Use Crunch."); if (findPacked(b, k) || isArchive(b, "")) throw Err("It is packed already."); o = packData(b); A.disk.write(curDir(), e.name, o, e.date, e.time, e.attr); ok++; was += b.size(); now += o.size(); } catch (Err& x) { bad += stU(e.name) + ": " + x.what() + "\n"; } });
    if (!done) return; if (ok) { refresh(v[0].name); status((v.size() == 1 ? stU(v[0].name) : fmt("Packed %d file(s)", ok)) + ": " + commas(was) + " -> " + commas(now) + " bytes"); } if (!bad.empty()) { if (v.size() == 1) errorBox(bad); else report("Not packed", bad); }
}
static void doZip() {
    if (!needDos()) return; auto v = selected(); if (v.empty()) { errorBox("Select the files and folders for the ZIP first."); return; } std::string made; bool ok = false; Disk d = A.disk; MacHost h; try { ok = zipWindow(h, d, curDir(), v, made); } catch (Err& x) { errorBox(x.what()); return; }
    if (!ok) return; if (d.img != A.disk.img) { change("making a ZIP", [&] { A.disk.img = d.img; A.disk.mount(); }); refresh(made); status(stU(made) + " is on the disk."); } else status("Saved " + made);
}
static void doBootMenu() { if (!needDos()) return; Disk d = A.disk; MacHost h; try { if (!bootMenuMaker(h, d)) return; } catch (Err& x) { errorBox(x.what()); return; } A.cwd.clear(); if (change("the boot menu", [&] { A.disk.img = d.img; A.disk.mount(); })) { refresh("AUTO"); status("The boot menu is on the disk. Save the disk, or press Test to try it."); } }
static std::string floppyTime() { time_t t = time(nullptr); struct tm x; localtime_r(&t, &x); char b[40]; strftime(b, sizeof b, "%Y-%m-%d %H:%M", &x); return b; }
static std::string few(const std::vector<std::string>& f) { std::string s; for (size_t i = 0; i < f.size() && i < 10; i++) s += "\n  " + stU(f[i]); if (f.size() > 10) s += fmt("\n  and %d more", (int)f.size() - 10); return s; }
static std::vector<std::string> filesOn(const std::vector<int>& tracks) { std::vector<uint8_t> v((size_t)A.disk.geo.tracks * A.disk.geo.sides * A.disk.geo.spt, 0); for (int t : tracks) for (int k = 0; k < A.disk.geo.spt; k++) v[t * A.disk.geo.spt + k] = 1; return filesUsing(A.disk, v); }
static void floppyRead() {
    if (!okToLose()) return; FloppyJob j; j.kind = FloppyJob::READ; if (!floppyRun(j)) return; floppyReport = j.report(floppyTime()); if (!j.ok) { if (!j.error.empty()) errorBox(j.error); else status("Reading was stopped."); return; }
    Disk d; try { d.load(j.disk.img, "ST"); } catch (Err& e) { errorBox(e.what()); return; } d.geo = j.disk.geo; std::string l = d.dos ? d.label() : ""; for (char& c : l) if ((unsigned char)c < 32 || strchr("./\\:*?\"<>|", c)) c = '_'; A.msa = false; bool same = d.img == j.disk.img; setDisk(std::move(d), "", (l.empty() ? std::string("Floppy") : stU(l)) + ".st", false); onFloppy = j.disk; haveFloppy = same; int bad = onFloppy.badSectors(), kept = 0; for (auto k : onFloppy.kept) kept += k;
    if (!bad) { status("The floppy was read. Save keeps it as a disk image on your Mac."); lookForVirus(); return; }
    std::vector<uint8_t> b; for (auto g : onFloppy.good) b.push_back(!g); auto f = filesUsing(A.disk, b); if (!f.empty()) { floppyReport += "\nDamaged:\n"; for (auto& x : f) floppyReport += "  " + stU(x) + "\n"; } status(fmt("%d sector(s) could not be read.", bad));
    alertBox(fmt("%d sector(s) of this floppy could not be read correctly.", bad) + (kept ? fmt(" %d had a wrong checksum, and what was read has been kept.", kept) : "") + (bad > kept ? fmt(" %d could not be read at all and are filled with zeros.", bad - kept) : "") + (f.empty() ? "\n\nNo files use them." : "\n\nDamaged:" + few(f)) + "\n\nCleaning the drive's heads, or another drive, may help. Floppy > Report on the last read or write says more about each one.", { "OK" });
}
static bool floppyWrote(FloppyJob& j) {
    floppyReport = j.report(floppyTime()); if (j.ok) {
        if (haveFloppy && j.kind == FloppyJob::UPDATE) { auto f = filesOn(onFloppy.changed(A.disk.img)); if (!f.empty()) { floppyReport += "\nFiles with parts on the tracks that were written:\n"; for (auto& x : f) floppyReport += "  " + stU(x) + "\n"; } for (int t : onFloppy.changed(A.disk.img)) for (int k = 0; k < onFloppy.geo.spt; k++) onFloppy.good[t * onFloppy.geo.spt + k] = 1; if (!j.also.empty()) onFloppy.hard.clear(); }
        else { onFloppy = FloppyDisk(); onFloppy.good.assign((size_t)j.geo.tracks * j.geo.sides * j.geo.spt, 1); } onFloppy.img = A.disk.img; onFloppy.geo = j.geo; haveFloppy = A.disk.img.size() == j.image.size(); if (A.path.empty()) { A.dirty = false; updateState(); } [bar setNeedsDisplay:YES];
        if (j.weak.empty()) { status("Written to the floppy and checked.");  return true; }
        auto f = filesOn(j.weak); status("Written, but parts are hard to read."); alertBox(fmt("The disk was written, but %d track(s) are hard to read back. This drive manages, but a real Atari may give a read error.", (int)j.weak.size()) + (f.empty() ? "" : "\n\nFiles on them:" + few(f)) + "\n\nWrite the disk to another floppy" + (j.geo.spt < 18 ? ": a double density one, without the second hole." : "."), { "OK" }); return true;
    }
    if (j.touched) haveFloppy = false; std::string e = j.error; if (e.empty()) e = "Writing was stopped."; if (j.otherDisk) e += "\n\nPut the right disk back in. To replace the contents of this one, use Floppy > Write this disk to a floppy."; if (j.touched) e += "\n\nThe floppy is now only partly written. Your disk is still safe here: write it again, or save it as a disk image."; status(""); if (!j.error.empty() || j.touched) alertBox(e, { "OK" }); return false;
}
static bool floppyFits(const Geometry& g) { std::string why; if (floppyCanWrite(g, why)) return true; errorBox(why + "\n\nDisk > Copy to a new disk size makes a copy that fits."); return false; }
static void floppyWrite() {
    if (!needDisk() || !floppyFits(A.disk.geo)) return; std::string l = A.disk.dos ? A.disk.label() : ""; int spt = A.disk.geo.spt;
    if (alertBox("Write " + (l.empty() ? A.title : "\"" + stU(l) + "\"") + " to the floppy in the drive?\n\nEverything on that floppy will be replaced." + (spt >= 18 ? "\n\nIt has to be a high density (HD) floppy." : " Use a double density (DD) floppy.") + (spt == 11 ? "\n\n11 sectors a track is unreliable on real floppies." : "") + (A.disk.geo.tracks > 82 ? "\n\nThis disk has more than 82 tracks, which many drives cannot reach." : ""), { "Write", "Cancel" }) != 0) return;
    FloppyJob j; j.kind = FloppyJob::WRITE; j.image = A.disk.img; j.geo = A.disk.geo; j.tracks = j.geo.tracks; j.sides = j.geo.sides; if (floppyRun(j)) floppyWrote(j);
}
static bool floppyBack() {
    if (!floppyChanged()) { status(!A.open || !haveFloppy ? "This disk was not read from a floppy. Use Write this disk to a floppy." : "The floppy already has everything."); return A.open && haveFloppy; }
    if (onFloppy.badSectors() && alertBox("Parts of this floppy could not be read. Writing to it could make them impossible to rescue later.\n\nIt is safer to write this disk to another floppy.\n\nWrite the changes to the damaged floppy anyway?", { "Cancel", "Write Anyway" }) != 1) return false;
    FloppyJob j; auto c = onFloppy.changed(A.disk.img); for (int t : onFloppy.hard) if (std::find(c.begin(), c.end(), t) == c.end()) j.also.push_back(t);
    if (!j.also.empty()) { int q = alertBox(fmt("%d other track(s) on this floppy were hard to read. A real Atari may give a read error there.\n\nWrite them again too, to refresh them?", (int)j.also.size()), { "Refresh Them", "Cancel", "Only the Changes" }); if (q == 1) return false; if (q == 2) j.also.clear(); }
    j.kind = FloppyJob::UPDATE; j.disk = onFloppy; j.image = A.disk.img; j.geo = onFloppy.geo; j.tracks = j.geo.tracks; j.sides = j.geo.sides; return floppyRun(j) && floppyWrote(j);
}
static void doNew() { static int last; std::vector<std::string> n; for (auto& f : FORMATS) n.push_back(f.name); Dlg d("New disk", 440, 156); d.label(16, 18, 50, 18, "Size:"); NSTextField* note; NSPopUpButton* c = nil; c = d.combo(66, 13, 358, n, last, [&] { [note setStringValue:ns(FORMATS[[c indexOfSelectedItem]].note)]; }); d.label(16, 52, 50, 18, "Label:"); NSTextField* e = d.edit(68, 49, 150, ""); note = d.label(68, 80, 360, 18, FORMATS[last].note, true); d.ok("Create"); d.cancel(); if (d.run(e) != 1 || !okToLose()) return; last = (int)[c indexOfSelectedItem]; try { Disk k = Disk::format(FORMATS[last].g, ""); std::string l = uSt(us([e stringValue])); if (!l.empty()) { uint16_t a, b; nowSt(a, b); k.setLabel(l, a, b); } A.msa = false; setDisk(std::move(k), "", "NewDisk.st", true); status("New disk. Drop files on it, then press Save."); } catch (Err& x) { errorBox(x.what()); } }
static void doCheck() { if (!needDisk()) return; auto show = [&](bool rep) { CheckReport r = A.disk.check(); std::string s; for (auto& l : r.lines) s += stU(l) + "\n"; s += r.problems ? fmt("\n%d problem(s) found.", r.problems) : "\nNo problems found."; if (r.repairable) s += "\n\nRepair frees the lost clusters and makes both FAT copies match. It does not change any file. Undo reverses it."; else if (r.crossLinked) s += "\n\nFiles that share clusters need sorting out by hand: extract them, delete them and add the good one back."; return report("Check disk - " + A.title, s, rep && r.repairable ? "Repair" : nullptr); }; if (show(true) && change("repairing the disk", [&] { A.disk.repair(); })) { refresh(); show(false); } }
static void doProps() { if (!needDisk()) return; Disk& d = A.disk; int files = 0, dirs = 0; d.walk(0, "", [&](const std::string&, const DirEnt& e) { e.isDir() ? dirs++ : files++; }); std::string s = "File:  " + (A.path.empty() ? A.title + " (not saved yet)" : A.path) + fmt("\nLayout:  %d tracks, %d side(s), %d sectors\nSize:  ", d.geo.tracks, d.geo.sides, d.geo.spt) + commas(d.img.size()) + " bytes\nBoot sector:  " + (d.bootExecutable() ? "bootable" : "not bootable") + "\n"; if (d.dos) s += "Label:  " + (d.label().empty() ? "(none)" : stU(d.label())) + fmt("\nFiles:  %d, in %d folder(s)\nFree:  ", files, dirs) + commas(d.freeBytes()) + " of " + commas(d.totalBytes()) + fmt(" bytes\nCluster:  %u bytes\nMain folder:  %u entries at most", d.clusterBytes(), d.rootEnts); else s += "\nNo GEMDOS file system. The disk loads its data straight from sectors, or it is not formatted."; try { s += "\n\nAs .MSA:  " + commas(d.saveMSA().size()) + " bytes"; } catch (Err&) {} if (!d.note.empty()) s += "\n\n" + d.note; report("Disk information", s); }
static void doRebuild(int i) { if (!needDos()) return; if (alertBox(std::string("Copy all files onto a new disk of this size?\n\n") + FORMATS[i].name + "\n\nThe files end up in one piece each. The original image is not touched; you name the new disk when you save it." + (A.disk.bootExecutable() ? "\n\nThis disk has its own boot code, which will not be copied. A game that starts from it may not work on the new disk." : ""), { "Copy", "Cancel" }) != 0) return; try { Disk d = A.disk.rebuild(FORMATS[i].g); if (!okToLose()) return; std::string t = A.title; size_t k = t.rfind('.'); t.insert(k == std::string::npos ? t.size() : k, "_new"); setDisk(std::move(d), "", t, true); status("All files were copied to the new disk. Use Save to name it."); } catch (Err& e) { errorBox(e.what()); } }
static void doUndelete() {
    if (!needDos()) return; Disk k = A.disk; bool changed = false; for (;;) { auto l = k.listDeleted(curDir()); if (l.empty()) { if (!changed) errorBox("No deleted files were found in this folder."); break; } std::vector<std::string> n; for (auto& e : l) n.push_back(stU(e.name) + "   " + commas(e.size) + " bytes"); Dlg d("Undelete files in this folder", 420, 190); d.label(16, 12, 390, 34, "Deleting wipes the first letter of a name. Pick a file and type that letter."); NSPopUpButton* c = d.combo(14, 52, 392, n, 0); d.label(16, 90, 80, 18, "First letter:"); NSTextField* e = d.edit(98, 87, 34, ""); d.ok("Recover"); d.cancel("Done"); if (d.run(e) != 1) break; std::string s = upper(uSt(us([e stringValue]))); if (s.empty()) { errorBox("Type the first letter of the name."); continue; } try { k.undelete(curDir(), l[[c indexOfSelectedItem]], s[0]); changed = true; } catch (Err& x) { errorBox(x.what()); } }
    if (changed && change("undeleting", [&] { A.disk.img = k.img; })) refresh();
}
static bool settingsDlg() { Dlg d("Settings", 520, 190); NSTextField *h, *u; d.label(16, 20, 80, 18, "Emulator:"); h = d.edit(98, 17, 310, S.hatari); d.button(410, 13, 100, "Browse...", [&] { std::vector<std::string> f; if (openFiles("Choose Hatari or another ST emulator", f, false, false)) [h setStringValue:ns(f[0])]; }); d.label(16, 54, 80, 18, "UPX:"); u = d.edit(98, 51, 310, S.upx); d.button(410, 47, 100, "Browse...", [&] { std::vector<std::string> f; if (openFiles("Choose the upx program", f, false, false)) [u setStringValue:ns(f[0])]; }); NSButton* b = d.check(98, 88, 400, "Keep a .bak copy the first time a disk image is saved", S.bak); d.ok(); d.cancel(); if (d.run() != 1) return false; S.hatari = us([h stringValue]); S.upx = us([u stringValue]); S.bak = [b state] == 1; saveSettings(); return true; }
static void doTest() {
    if (!needDisk()) return; if (!exists(S.hatari)) { if (alertBox("Which emulator should open the disk?\n\nHatari is a free ST emulator for the Mac. Choose it from your Applications folder.", { "Choose...", "Cancel" }) != 0) return; std::vector<std::string> f; if (!openFiles("Choose Hatari or another ST emulator", f, false, false)) return; S.hatari = f[0]; saveSettings(); }
    try { std::string f = tempDir("test") + "/TEST.ST", log, n = baseName(S.hatari), l = n; for (char& c : l) c = tolower(c); writeFile(f, A.disk.saveST()); bool hat = l.find("hatari") != std::string::npos, app = extOf(n) == "APP"; int c; if (app && hat) c = runTool({ "/usr/bin/open", "-n", "-a", S.hatari, "--args", "--disk-a", f }, &log); else if (app) c = runTool({ "/usr/bin/open", "-a", S.hatari, f }, &log); else { signal(SIGCHLD, SIG_IGN); pid_t k = fork(); if (!k) { if (hat) execl(S.hatari.c_str(), S.hatari.c_str(), "--disk-a", f.c_str(), nullptr); else execl(S.hatari.c_str(), S.hatari.c_str(), f.c_str(), nullptr); _exit(127); } c = k < 0; signal(SIGCHLD, SIG_DFL); } if (c) throw Err("The emulator would not start.\n\n" + log); status("Started " + n + " with a copy of the disk. Nothing the emulator writes comes back here."); } catch (Err& e) { errorBox(e.what()); }
}
static const char* KEYS = "Getting files in and out\n  Drag files or folders from the Finder onto the list to add them.\n  Drag files out of the list to copy them to the Finder.\n  Copy and Paste work with the Finder too.\n  Drag onto a folder in the list to move files into it.\n  Names are changed to 8.3 capitals. Long names that clash get _1, _2...\n  ZIP and LZH files can be unpacked straight onto the disk.\n  Drop a picture (JPG, PNG...) to turn it into an ST picture.\n  Right-click the list to choose if it asks each time.\n\nDisk images\n  Opens .ST, .MSA, .DIM and .STX, also inside ZIP. Saves .ST and .MSA.\n  Nothing is written until you press Save. The first Save keeps a .bak copy.\n  Undo goes back 30 steps.\n\nCrunching\n  Right-click programs to crunch them; you can select several.\n  Right-click also sets what happens when you add programs.\n\nKeys\n  Return\tOpen a folder, or view a file\n  Space\tView\n  Backspace, Cmd+Up\tGo up a folder\n  Cmd+Backspace\tDelete\n  Cmd+Z, Shift+Cmd+Z\tUndo, redo\n  Cmd+I, Shift+Cmd+I\tAdd files, add a folder\n  Cmd+E, Shift+Cmd+E\tExtract selected, extract all\n  F2 to F7\tRename, view, edit, test, unpack, new folder\n\nIn the hex and text editors\n  Cmd+F finds, Cmd+G finds the next one, Cmd+S saves, Esc closes.\n  In hex, Tab switches between numbers and letters. Start a search with $ for hex, like $4E 75.";
static void about() { Dlg d("About ST Disk Manager", 400, 196); NSTextField* t = d.label(16, 14, 368, 24, "ST Disk Manager " VER " for Mac"); [t setFont:ui(17, true)]; d.label(16, 42, 368, 18, "by TjLaZer 2026"); d.label(16, 66, 368, 34, "Views, edits and copies files on Atari ST .ST and .MSA disk images."); d.label(16, 104, 368, 44, "Uses ancient by Teemu Suutari, lhasa by Simon Howard and miniz by Rich Geldreich. Their licences come with the app.", true); d.ok(); d.run(); }

static bool enabled(int id) {
    bool dos = A.open && A.disk.dos; if (id >= CM_RECENT0 && id < CM_RECENT0 + 20) return true; if (id >= CM_RESIZE0 && id < CM_RESIZE0 + NFORMATS) return dos;
    switch (id) {
    case CM_SAVE: case CM_SAVEAS: case CM_BOOT: case CM_CHECK: case CM_SECTORS: case CM_PROPS: case CM_TEST: case CM_FL_WRITE: case CM_VIRUS: return A.open; case CM_FL_UPDATE: return floppyChanged(); case CM_FL_REPORT: return !floppyReport.empty();
    case CM_ADD: case CM_ADDFOLDER: case CM_EXTRACTALL: case CM_NEWFOLDER: case CM_NEWTEXT: case CM_LABEL: case CM_UNDEL: case CM_PICTURE: case CM_PASTEPIC: case CM_PASTE: case CM_SELALL: return dos; case CM_UP: return !A.cwd.empty(); case CM_UNDO: return !undoS.empty(); case CM_REDO: return !redoS.empty(); }
    if (id == CM_ENTER) return selection(true).size() == 1; auto v = selected(); bool file = v.size() == 1 && !v[0].isDir();
    switch (id) { case CM_EXTRACT: case CM_DELETE: case CM_COPY: case CM_ATTR: case CM_PACKDATA: case CM_MAKEZIP: return !v.empty(); case CM_RENAME: return v.size() == 1; case CM_VIEW: case CM_EDIT: case CM_EDITHEX: case CM_UNPACK: case CM_UPXUNPACK: case CM_DISASM: return file; case CM_AUTORUN: return file && isPrgName(v[0].name); case CM_SAVEPNG: return file && (P.pic.ok() || P.snd.ok()); case CM_CRUNCH: case CM_UPXPACK: for (auto& e : v) if (!e.isDir() && isPrgName(e.name)) return true; return false; } return true;
}
static NSMenu* floppyMenu();
static void dropMenu(NSMenu* m, NSPoint p) {
#ifndef GNUSTEP
    [m popUpMenuPositioningItem:nil atLocation:p inView:bar];
#endif
}
static void command(int id) {
    if (id >= CM_RECENT0 && id < CM_RECENT0 + (int)S.recent.size()) { openPath(std::string(S.recent[id - CM_RECENT0])); return; } if (id >= CM_RESIZE0 && id < CM_RESIZE0 + NFORMATS) { doRebuild(id - CM_RESIZE0); return; } std::vector<std::string> f; statMsg.clear();
    switch (id) {
    case CM_NEW: doNew(); break; case CM_OPEN: if (openFiles("Choose an Atari ST disk image", f, false, false, true, { "st", "msa", "dim", "stx", "zip", "lzh", "lha", "gz", "ST", "MSA", "DIM", "STX", "ZIP", "LZH" })) openPath(f[0]); break; case CM_SAVE: doSave(false); break; case CM_SAVEAS: doSave(true); break; case CM_TOMSA: batchConvert(true); break; case CM_TOST: batchConvert(false); break;
    case CM_ADD: if (needDos() && openFiles("Choose files to add to the disk", f, true, true)) addPaths(f, curDir()); break; case CM_ADDFOLDER: if (needDos() && openFiles("Choose a folder to add to the disk", f, true, true, false)) addPaths(f, curDir()); break; case CM_EXTRACT: extract(selected(), "Extract the selected files to"); break; case CM_EXTRACTALL: if (needDos()) extract(A.disk.list(0), "Extract all files to"); break;
    case CM_NEWFOLDER: doMkdir(false); break; case CM_NEWTEXT: doMkdir(true); break; case CM_DELETE: doDelete(); break; case CM_RENAME: doRename(); break; case CM_ATTR: doAttr(); break; case CM_UNDO: swapUndo(undoS, redoS, "Undid "); break; case CM_REDO: swapUndo(redoS, undoS, "Redid "); break; case CM_COPY: if (toBoard([NSPasteboard generalPasteboard])) status("Copied. Paste in the Finder, or on another disk."); break; case CM_PASTE: doPaste(); break; case CM_SELALL: [table selectRowIndexes:[NSIndexSet indexSetWithIndexesInRange:NSMakeRange(upRow(), A.items.size())] byExtendingSelection:NO]; break; case CM_UP: goUp(); break;
    case CM_ENTER: { auto v = selection(true); if (v.size() == 1) { if (v[0] < 0) goUp(); else if (A.items[v[0]].isDir()) enterDir(DirEnt(A.items[v[0]])); else doView(); } break; }
    case CM_VIEW: doView(); break; case CM_EDIT: doEdit(false); break; case CM_EDITHEX: doEdit(true); break; case CM_UNPACK: doUnpack(); break; case CM_CRUNCH: crunchSel(1); break; case CM_UPXPACK: crunchSel(2); break; case CM_UPXUNPACK: uncrunch(true); break; case CM_DISASM: doDisasm(); break; case CM_PICTURE: addPicture(); break; case CM_PASTEPIC: { Raw r; if (clipPicture(r)) addPicture(&r); else status("There is no picture on the clipboard."); break; } case CM_PI_ASK: case CM_PI_ALWAYS: case CM_PI_NEVER: S.picAdd = id - CM_PI_ASK; saveSettings(); status(S.picAdd == 1 ? "Pictures are converted to ST format when you add them." : S.picAdd ? "Pictures are added as they are." : "It will ask when you add pictures."); break; case CM_SAVEPNG: exportMedia(); break;
    case CM_PK_ASK: S.packAsk = true; saveSettings(); status("It will ask when you add programs."); break; case CM_PK_NEVER: S.packAsk = false; S.pack = 0; saveSettings(); status("Programs are added as they are."); break; case CM_PK_BUILTIN: S.packAsk = false; S.pack = 1; saveSettings(); status("Programs are crunched with the built-in packer when you add them."); break; case CM_PK_UPX: if (findUpx()) { S.packAsk = false; S.pack = 2; saveSettings(); status("Programs are crunched with UPX when you add them."); } break;
    case CM_BOOT: if (needDisk()) { Disk d = A.disk; if (bootDlg(d) && change("boot sector", [&] { A.disk.img = d.img; })) refresh(); } break; case CM_CHECK: doCheck(); break; case CM_VIRUS: doVirus(); break; case CM_BOOTMENU: doBootMenu(); break; case CM_PACKDATA: doPackData(); break; case CM_MAKEZIP: doZip(); break; case CM_FL_MANY: { MacHost h; manyFloppies(h); break; } case CM_FL_READ: floppyRead(); break; case CM_FL_UPDATE: floppyBack(); break; case CM_FL_WRITE: floppyWrite(); break; case CM_FL_SETUP: floppySetup(); break; case CM_FL_REPORT: if (!floppyReport.empty()) report("Floppy report", floppyReport); break; case CM_FLOPPY: { NSRect q = NSMakeRect(0, 0, 0, 0); for (int i = 0; i < NBTN; i++) if (BTN[i].id == CM_FLOPPY) q = [bar rect:i]; dropMenu(floppyMenu(), NSMakePoint(q.origin.x, q.origin.y + q.size.height)); break; } case CM_PROPS: doProps(); break; case CM_AUTORUN: doAutorun(); break; case CM_UNDEL: doUndelete(); break;
    case CM_LABEL: if (needDos()) { std::string s = stU(A.disk.label()); if (inputDlg("Disk label", "Label (up to 11 letters, empty for none):", s)) { uint16_t d, t; nowSt(d, t); if (change("disk label", [&] { A.disk.setLabel(uSt(s), d, t); })) refresh(); } } break;
    case CM_SECTORS: if (needDisk()) { Bytes b = A.disk.img; if (editor(A.title + " - Edit sectors", b, true, false, A.disk.geo.spt, A.disk.geo.sides) && b != A.disk.img) { change("editing sectors", [&] { A.disk.img = b; A.disk.note.clear(); A.disk.mount(); }); A.cwd.clear(); refresh(); } } break;
    case CM_TEST: doTest(); break; case CM_SETTINGS: settingsDlg(); break; case CM_ABOUT: about(); break; case CM_KEYS: report("Tips and keys", KEYS); break; case CM_WINDOW_CLOSE: { [win performClose:nullptr]; } break;
    } [statV setNeedsDisplay:YES];
}

// ------------------------------------------------------------ menus
static NSMenuItem* item(NSMenu* m, const char* t, int id, const char* key = "", NSUInteger mod = NSEventModifierFlagCommand) { NSMenuItem* i = [[[NSMenuItem alloc] initWithTitle:ns(t) action:@selector(cmd:) keyEquivalent:ns(key)] autorelease]; if (*key) [i setKeyEquivalentModifierMask:mod]; [i setTarget:ctl]; [i setTag:id]; [m addItem:i]; return i; }
static NSMenuItem* sys(NSMenu* m, const char* t, SEL a, const char* key = "", NSUInteger mod = NSEventModifierFlagCommand) { NSMenuItem* i = [[[NSMenuItem alloc] initWithTitle:ns(t) action:a keyEquivalent:ns(key)] autorelease]; if (*key) [i setKeyEquivalentModifierMask:mod]; [m addItem:i]; return i; }
static void sep(NSMenu* m) { [m addItem:[NSMenuItem separatorItem]]; }
static NSMenu* sub(NSMenu* m, const char* t) { NSMenuItem* i = [[[NSMenuItem alloc] initWithTitle:ns(t) action:nullptr keyEquivalent:@""] autorelease]; NSMenu* s = [[[NSMenu alloc] initWithTitle:ns(t)] autorelease]; [m addItem:i]; [i setSubmenu:s]; return s; }
#define SH (NSEventModifierFlagShift | NSEventModifierFlagCommand)
static void crunchMenus(NSMenu* m, bool which) { if (which) { NSMenu* c = sub(m, "Crunch program"); item(c, "With the built-in packer", CM_CRUNCH); item(c, "With UPX", CM_UPXPACK); } else { NSMenu* c = sub(m, "Crunch programs when adding"); item(c, "Ask", CM_PK_ASK); item(c, "Always, with the built-in packer", CM_PK_BUILTIN); item(c, "Always, with UPX", CM_PK_UPX); item(c, "Never", CM_PK_NEVER); c = sub(m, "Make pictures ST format when adding"); item(c, "Ask", CM_PI_ASK); item(c, "Always", CM_PI_ALWAYS); item(c, "Never", CM_PI_NEVER); } }
static void floppyItems(NSMenu* m) { item(m, "Read a Floppy...", CM_FL_READ, "r"); item(m, "Read Many Floppies in a Row...", CM_FL_MANY); sep(m); item(m, "Write Changes Back to the Floppy", CM_FL_UPDATE, "R", SH); item(m, "Write This Disk to a Floppy...", CM_FL_WRITE); sep(m); item(m, "Report on the Last Read or Write...", CM_FL_REPORT); item(m, "Drive Setup...", CM_FL_SETUP); }
static NSMenu* floppyMenu() { NSMenu* m = [[[NSMenu alloc] initWithTitle:@""] autorelease]; floppyItems(m); return m; }
static NSMenu* contextMenu() {
    NSMenu* m = [[[NSMenu alloc] initWithTitle:@""] autorelease]; item(m, "Open", CM_ENTER); item(m, "Edit", CM_EDIT); item(m, "Edit as hex", CM_EDITHEX); item(m, "Unpack...", CM_UNPACK); crunchMenus(m, true); item(m, "Pack data as Pack-Ice...", CM_PACKDATA); item(m, "Make a ZIP...", CM_MAKEZIP); item(m, "Disassemble", CM_DISASM); item(m, "Save picture or sound for the Mac...", CM_SAVEPNG); item(m, "Start at boot...", CM_AUTORUN); sep(m); item(m, "Add files...", CM_ADD); item(m, "Add folder...", CM_ADDFOLDER); crunchMenus(m, false); item(m, "Convert picture to ST format...", CM_PICTURE); item(m, "Extract selected to Mac folder...", CM_EXTRACT); item(m, "Extract all files to Mac folder...", CM_EXTRACTALL); sep(m); item(m, "Copy", CM_COPY); item(m, "Paste", CM_PASTE); sep(m); item(m, "New folder...", CM_NEWFOLDER); item(m, "New text file...", CM_NEWTEXT); item(m, "Rename...", CM_RENAME); item(m, "Delete", CM_DELETE); sep(m); item(m, "Attributes...", CM_ATTR); return m;
}
static void buildMenu() {
    NSMenu *bar = [[NSMenu alloc] initWithTitle:@""], *m = sub(bar, APP); item(m, "About ST Disk Manager", CM_ABOUT); sep(m); item(m, "Settings...", CM_SETTINGS, ","); sep(m); [NSApp setServicesMenu:sub(m, "Services")]; sep(m); sys(m, "Hide ST Disk Manager", @selector(hide:), "h"); sys(m, "Hide Others", @selector(hideOtherApplications:), "h", NSEventModifierFlagCommand | NSEventModifierFlagOption); sys(m, "Show All", @selector(unhideAllApplications:)); sep(m); sys(m, "Quit ST Disk Manager", @selector(terminate:), "q");
    m = sub(bar, "File"); item(m, "New Disk...", CM_NEW, "n"); item(m, "Open Disk...", CM_OPEN, "o"); recentM = sub(m, "Open Recent"); sep(m); item(m, "Close", CM_WINDOW_CLOSE, "w"); item(m, "Save", CM_SAVE, "s"); item(m, "Save As ST or MSA...", CM_SAVEAS, "S", SH); sep(m); item(m, "Convert Disk Images to MSA...", CM_TOMSA); item(m, "Convert Disk Images to ST...", CM_TOST);
    m = sub(bar, "Edit"); item(m, "Undo", CM_UNDO, "z"); item(m, "Redo", CM_REDO, "Z", SH); sep(m); sys(m, "Cut", @selector(cut:), "x"); sys(m, "Copy", @selector(copy:), "c"); sys(m, "Paste", @selector(paste:), "v"); sys(m, "Select All", @selector(selectAll:), "a"); sep(m); sys(m, "Find", @selector(findText:), "f"); sys(m, "Find Next", @selector(findNext:), "g"); sep(m); item(m, "Rename...", CM_RENAME); item(m, "Delete", CM_DELETE, "\b"); item(m, "Attributes...", CM_ATTR);
    m = sub(bar, "Files"); item(m, "Add Files...", CM_ADD, "i"); item(m, "Add Folder...", CM_ADDFOLDER, "I", SH); item(m, "Extract Selected to Mac Folder...", CM_EXTRACT, "e"); item(m, "Extract All Files to Mac Folder...", CM_EXTRACTALL, "E", SH); sep(m); item(m, "New Folder...", CM_NEWFOLDER, "N", SH); item(m, "New Text File...", CM_NEWTEXT); sep(m); item(m, "View", CM_VIEW, "y"); item(m, "Edit", CM_EDIT); item(m, "Edit as Hex", CM_EDITHEX); item(m, "Disassemble", CM_DISASM, "d"); item(m, "Save Picture or Sound for the Mac...", CM_SAVEPNG); sep(m); item(m, "Unpack...", CM_UNPACK, "u"); crunchMenus(m, true); item(m, "Uncrunch with UPX", CM_UPXUNPACK); item(m, "Pack Data as Pack-Ice...", CM_PACKDATA); item(m, "Make a ZIP...", CM_MAKEZIP); crunchMenus(m, false);
    m = sub(bar, "Disk"); item(m, "Disk Label...", CM_LABEL); item(m, "Boot Sector...", CM_BOOT, "b"); item(m, "Start a Program at Boot...", CM_AUTORUN); item(m, "Boot Menu Maker...", CM_BOOTMENU, "M", SH); sep(m); item(m, "Check Disk...", CM_CHECK); item(m, "Check for Viruses...", CM_VIRUS); item(m, "Undelete Files...", CM_UNDEL); item(m, "Edit Sectors...", CM_SECTORS); NSMenu* z = sub(m, "Copy to a New Disk Size"); for (int i = 0; i < NFORMATS; i++) item(z, FORMATS[i].name, CM_RESIZE0 + i); sep(m); item(m, "Disk Information...", CM_PROPS);
    floppyItems(sub(bar, "Floppy"));
    m = sub(bar, "Tools"); item(m, "Convert Picture to ST Format...", CM_PICTURE, "p"); item(m, "Paste Picture from Clipboard...", CM_PASTEPIC); sep(m); item(m, "Test in Emulator", CM_TEST, "t"); m = sub(bar, "Help"); item(m, "Tips and Keys...", CM_KEYS, "?"); [NSApp setMainMenu:bar]; recentMenu();
}

// ------------------------------------------------------------ the controller
static bool textFocus() { id r = [[NSApp keyWindow] firstResponder]; return r && [r isKindOfClass:[NSText class]]; }
static void buildWindow();
#ifdef GNUSTEP
@interface FakeDrag : NSObject { @public NSPasteboard* pb; } @end
@implementation FakeDrag
- (id)draggingPasteboard { return pb; }
- (id)draggingSource { return nil; }
@end
#endif
@implementation Ctl
#ifdef GNUSTEP      // test builds run commands from a file; +path drops a file on the list, *path on the open window
- (void)script:(id)x { FILE* f = fopen("/tmp/cmd", "r"); if (f) { char b[512] = {}; if (!fgets(b, sizeof b, f)) b[0] = 0; fclose(f); remove("/tmp/cmd"); std::string l = b; while (!l.empty() && l.back() == '\n') l.pop_back(); size_t p;
        if (l[0] == '+' || l[0] == '*') { FakeDrag* d = [[FakeDrag alloc] init]; d->pb = [NSPasteboard pasteboardWithName:@"fake"]; std::vector<std::string> v; std::string t = l.substr(1) + "|"; while ((p = t.find('|')) != std::string::npos) { v.push_back(t.substr(0, p)); t = t.substr(p + 1); } if (v[0] == "clip") d->pb = [NSPasteboard generalPasteboard]; else put(d->pb, v);
            BOOL k; if (l[0] == '+') k = [ctl tableView:table validateDrop:d proposedRow:-1 proposedDropOperation:NSTableViewDropOn] != 0 && [ctl tableView:table acceptDrop:d row:-1 dropOperation:NSTableViewDropOn]; else { NSView* c = [[NSApp modalWindow] contentView]; k = [(id)c draggingEntered:d] != 0 && [(id)c performDragOperation:d]; } printf("drop %d\n", k); fflush(stdout); [self performSelector:@selector(script:) withObject:nil afterDelay:.2 inModes:[NSArray arrayWithObjects:NSDefaultRunLoopMode, NSModalPanelRunLoopMode, nil]]; return; } [table deselectAll:nil]; while ((p = l.find(' ')) != std::string::npos) { std::string n = l.substr(0, p); l = l.substr(p + 1); for (size_t i = 0; i < A.items.size(); i++) if (A.items[i].name == n) [table selectRowIndexes:[NSIndexSet indexSetWithIndex:i + upRow()] byExtendingSelection:YES]; if (n[0] == '>') for (size_t i = 0; i < A.items.size(); i++) if (A.items[i].name == n.substr(1)) { onDrop({ "x" }, (int)i + upRow(), true); } } [self performSelector:@selector(script:) withObject:nil afterDelay:.2 inModes:[NSArray arrayWithObjects:NSDefaultRunLoopMode, NSModalPanelRunLoopMode, nil]]; if (atoi(l.c_str())) { int c = atoi(l.c_str()); if (enabled(c)) command(c); else status("disabled"); } return; } [self performSelector:@selector(script:) withObject:nil afterDelay:.2 inModes:[NSArray arrayWithObjects:NSDefaultRunLoopMode, NSModalPanelRunLoopMode, nil]]; }
#endif
- (void)later:(NSNumber*)n { if (![NSApp modalWindow]) command([(id)n intValue]); }
- (void)cmd:(id)s { int id_ = (int)[s tag]; if ([NSApp modalWindow]) { if (id_ == CM_SAVE && editing) editSave(); else if ((id_ == CM_UNDO || id_ == CM_REDO) && textFocus()) { NSUndoManager* u = [(NSTextView*)[[NSApp keyWindow] firstResponder] undoManager]; if (id_ == CM_UNDO) { if ([u canUndo]) [u undo]; } else if ([u canRedo]) [u redo]; } else if (id_ == CM_WINDOW_CLOSE) [[NSApp keyWindow] performClose:nil]; return; } command(id_); }
- (BOOL)validateMenuItem:(NSMenuItem*)m {
    int t = (int)[m tag]; SEL a = [m action]; if (a == @selector(findText:) || a == @selector(findNext:)) return editing != nullptr; if (a == @selector(copy:) || a == @selector(paste:)) return ![NSApp modalWindow] && enabled(a == @selector(copy:) ? CM_COPY : CM_PASTE);
    if (a != @selector(cmd:)) return YES; if ([NSApp modalWindow]) return (t == CM_SAVE && editing) || t == CM_UNDO || t == CM_REDO || t == CM_WINDOW_CLOSE; if (t == CM_UNDO) [m setTitle:ns(undoS.empty() ? "Undo" : "Undo " + undoS.back().what)]; if (t == CM_REDO) [m setTitle:ns(redoS.empty() ? "Redo" : "Redo " + redoS.back().what)]; if (t >= CM_PI_ASK && t <= CM_PI_NEVER) [m setState:t - CM_PI_ASK == S.picAdd]; if (t >= CM_PK_ASK && t <= CM_PK_NEVER) [m setState:t == (S.packAsk ? CM_PK_ASK : S.pack == 1 ? CM_PK_BUILTIN : S.pack == 2 ? CM_PK_UPX : CM_PK_NEVER)]; return enabled(t);
}
- (void)findText:(id)s { if (editing) editFind(); }
- (void)findNext:(id)s { if (editing) editNext(); }
- (void)copy:(id)s { if (![NSApp modalWindow]) command(CM_COPY); }
- (void)paste:(id)s { if (![NSApp modalWindow]) command(CM_PASTE); }
- (void)tab:(id)s { showPreview(); }
- (void)play:(id)s { if (!P.snd.ok()) return; [playing stop]; [playing release]; Bytes w = makeWav(P.snd); playing = [[NSSound alloc] initWithData:[NSData dataWithBytes:w.data() length:w.size()]]; [playing play]; }
- (void)open:(id)s { NSInteger r = [table clickedRow]; if (r >= 0 && ![NSApp modalWindow]) command(CM_ENTER); }
- (NSInteger)numberOfRowsInTableView:(NSTableView*)t { return A.open && A.disk.dos ? (NSInteger)A.items.size() + upRow() : 0; }
- (id)tableView:(NSTableView*)t objectValueForTableColumn:(NSTableColumn*)c row:(NSInteger)r {
    int k = (int)r - upRow(), col = atoi(us([c identifier]).c_str()); if (k >= (int)A.items.size()) return nil; Kind kd = k < 0 ? K_UP : A.items[k].isDir() ? K_FOLDER : kindFromName(A.items[k].name);
    if (col == 9) { static NSImage* im[8]; if (!im[kd]) { im[kd] = [[NSImage alloc] initWithSize:NSMakeSize(18, 18)]; [im[kd] lockFocus]; drawArt(artFor(kd), 1, 1, 16, true, false); [im[kd] unlockFocus]; } return im[kd]; }
    if (k < 0) return col == 0 ? @".." : @""; auto& e = A.items[k]; switch (col) { case 0: return ns(stU(e.name)); case 1: return ns(e.isDir() ? "" : commas(e.size)); case 2: return ns(kindLabel(e.name, kd)); case 3: return ns(stDate(e.date, e.time)); case 4: return ns(std::string(e.attr & 1 ? "R" : "") + (e.attr & 2 ? "H" : "") + (e.attr & 4 ? "S" : "")); } return @"";
}
- (BOOL)tableView:(NSTableView*)t shouldEditTableColumn:(NSTableColumn*)c row:(NSInteger)r { return NO; }
- (void)tableViewSelectionDidChange:(NSNotification*)n { if (!busy) { statMsg.clear(); loadPreview(); } }
- (void)tableView:(NSTableView*)t didClickTableColumn:(NSTableColumn*)c { int k = atoi(us([c identifier]).c_str()); if (k == 9) k = 0; if (k > 3) return; if (sortCol == k && sortDown) { sortCol = -1; sortDown = false; } else if (sortCol == k) sortDown = true; else { sortCol = k; sortDown = false; } auto v = selected(); refresh(v.empty() ? "" : v[0].name); }
- (BOOL)tableView:(NSTableView*)t writeRowsWithIndexes:(NSIndexSet*)s toPasteboard:(NSPasteboard*)pb { NSUInteger r = [s firstIndex]; if (![t isRowSelected:r]) [t selectRowIndexes:s byExtendingSelection:NO]; return toBoard(pb); }
- (NSDragOperation)tableView:(NSTableView*)t validateDrop:(id)i proposedRow:(NSInteger)r proposedDropOperation:(NSTableViewDropOperation)o { if (!canDrop([i draggingPasteboard]) || [NSApp modalWindow]) return NSDragOperationNone; bool own = [i draggingSource] == table; int k = (int)r - upRow(); bool folder = A.open && r >= 0 && o == NSTableViewDropOn && (k < 0 ? !A.cwd.empty() : k < (int)A.items.size() && A.items[k].isDir()); if (!folder) { if (own) return NSDragOperationNone; [t setDropRow:-1 dropOperation:NSTableViewDropOn]; } return own ? NSDragOperationMove : NSDragOperationCopy; }
- (BOOL)tableView:(NSTableView*)t acceptDrop:(id)i row:(NSInteger)r dropOperation:(NSTableViewDropOperation)o { if ([i draggingSource] == table) { onDrop(dropped([i draggingPasteboard]), (int)r, true); return YES; } Fn f = dropFn([i draggingPasteboard], (int)r); if (!f) return NO; later(f); return YES; }
- (BOOL)application:(id)a openFile:(NSString*)f { if ([NSApp modalWindow]) return NO; openPath(us(f)); return YES; }
- (BOOL)windowShouldClose:(id)w { return okToLose(); }
- (void)windowWillClose:(NSNotification*)n { A.dirty = false; [NSApp terminate:nil]; }
- (BOOL)applicationShouldHandleReopen:(id)a hasVisibleWindows:(BOOL)v { [win makeKeyAndOrderFront:nil]; return YES; }
- (NSApplicationTerminateReply)applicationShouldTerminate:(id)a { if (!okToLose()) return (NSApplicationTerminateReply)NSTerminateCancel; saveSettings(); return (NSApplicationTerminateReply)NSTerminateNow; }
- (BOOL)applicationSupportsSecureRestorableState:(id)a { return YES; }
- (void)applicationWillFinishLaunching:(NSNotification*)n { buildMenu(); buildWindow(); }
- (void)applicationDidFinishLaunching:(NSNotification*)n { [win makeKeyAndOrderFront:nil]; [win makeFirstResponder:table];
#ifdef GNUSTEP
    [self script:nil];
#endif
    [NSApp activateIgnoringOtherApps:YES]; NSArray* a = [[NSProcessInfo processInfo] arguments]; if ([a count] > 1 && !A.open) { std::string p = us([a objectAtIndex:1]); if (p[0] != '-' && exists(p)) openPath(p); } }
@end
static void buildWindow() {
    win = [[NSWindow alloc] initWithContentRect:NSMakeRect(80, 80, 1100, 680) styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO]; [win setReleasedWhenClosed:NO]; [win setMinSize:NSMakeSize(760, 440)]; [win setTitle:ns(APP)]; [win setDelegate:(id)ctl]; NSRect z = NSMakeRect(0, 0, 100, 100);
    root = [[Root alloc] initWithFrame:NSMakeRect(0, 0, 1100, 680)]; root->onLayout = new Fn(layout); bar = [[Bar alloc] initWithFrame:NSMakeRect(0, 0, 1100, BARH)]; pathV = [[Strip alloc] initWithFrame:z]; headV = [[Strip alloc] initWithFrame:z]; statV = [[Strip alloc] initWithFrame:z];
    table = [[Table alloc] initWithFrame:z]; static const struct { const char *id, *t; double w; int al; } co[] = { { "9", "", 24, 0 }, { "0", "Name", 126, 0 }, { "1", "Size", 74, 1 }, { "2", "Type", 160, 0 }, { "3", "Date", 128, 0 }, { "4", "Attr", 40, 0 } };
    for (auto& c : co) { NSTableColumn* k = [[NSTableColumn alloc] initWithIdentifier:ns(c.id)]; [k setMinWidth:c.id[0] == '9' ? 24 : 36]; [k setWidth:c.w]; [k setEditable:NO]; [[k headerCell] setStringValue:ns(c.t)]; if (c.id[0] == '9') { [k setMaxWidth:24]; [k setDataCell:[[NSImageCell alloc] init]]; } else { id d = [k dataCell]; [d setFont:ui(12.5)]; [d setLineBreakMode:NSLineBreakByTruncatingTail]; if (c.al) { [d setAlignment:NSTextAlignmentRight]; [[k headerCell] setAlignment:NSTextAlignmentRight]; } } [table addTableColumn:k]; }
    [table setRowHeight:20]; [table setUsesAlternatingRowBackgroundColors:YES]; [table setAllowsMultipleSelection:YES]; [table setAllowsColumnReordering:NO]; [table setColumnAutoresizingStyle:(NSTableViewColumnAutoresizingStyle)0]; [table setDataSource:(id)ctl]; [table setDelegate:(id)ctl]; [table setTarget:ctl]; [table setDoubleAction:@selector(open:)]; [table registerForDraggedTypes:dropTypes()]; [table setDraggingSourceOperationMask:NSDragOperationCopy forLocal:NO]; [table setDraggingSourceOperationMask:NSDragOperationMove forLocal:YES];
#ifndef GNUSTEP
    if ([table respondsToSelector:@selector(setStyle:)]) [table setStyle:(NSTableViewStyle)4]; if ([win respondsToSelector:@selector(setTabbingMode:)]) [win setTabbingMode:(NSWindowTabbingMode)2];
#endif
    tableS = [[NSScrollView alloc] initWithFrame:z]; [tableS setHasVerticalScroller:YES]; [tableS setHasHorizontalScroller:YES]; [tableS setAutohidesScrollers:YES]; [tableS setBorderType:(NSBorderType)0]; [tableS setDocumentView:table];
    tabs = [[NSSegmentedControl alloc] initWithFrame:z]; [tabs setSegmentCount:3]; int i = 0; for (auto s : { @"Preview", @"Hex", @"68000 code" }) { [tabs setLabel:s forSegment:i]; [tabs setWidth:90 forSegment:i++]; } [tabs setSelectedSegment:0]; [tabs setTarget:ctl]; [tabs setAction:@selector(tab:)]; playB = [[NSButton alloc] initWithFrame:z]; [playB setButtonType:(NSButtonType)7]; [playB setBezelStyle:(NSBezelStyle)1]; [playB setTitle:@"Play"]; [playB setTarget:ctl]; [playB setAction:@selector(play:)];
    NSRect q = NSMakeRect(0, 0, 400, 400); textV = newText(q, &textS, false, true); codeV = newText(q, &codeS, false, false); hexV = newHex(q, &hexS); picV = [[PicView alloc] initWithFrame:q]; for (NSView* v : { (NSView*)bar, (NSView*)pathV, (NSView*)tableS, (NSView*)headV, (NSView*)tabs, (NSView*)textS, (NSView*)codeS, (NSView*)hexS, (NSView*)picV, (NSView*)statV, (NSView*)playB }) [root addSubview:v];
    [root registerForDraggedTypes:dropTypes()]; [win setContentView:root]; layout(); if (![win setFrameAutosaveName:@"Main"]) [win center]; refresh();
}
int main(int, char**) { NSAutoreleasePool* p = [[NSAutoreleasePool alloc] init]; signal(SIGPIPE, SIG_IGN); [NSApplication sharedApplication];
#ifndef GNUSTEP
    [NSApp setActivationPolicy:(NSApplicationActivationPolicy)0];
#endif
    loadSettings(); cleanTemp(); ctl = [[Ctl alloc] init]; [NSApp setDelegate:(id)ctl]; [NSApp run]; [p release]; return 0; }
