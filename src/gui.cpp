// ST Disk Manager - main window - by TjLaZer 2026
#include "gui.h"
#include "floppy.h"
#include "disasm.h"
#include "pack.h"
#include "crunch.h"
#include "hostui.h"
#include "bootmenu.h"
#include "st/stcode.h"
#include <algorithm>
#include <cstdarg>
#include <cstring>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <mmsystem.h>
using namespace Gdiplus;

HINSTANCE hInst; int dpi = 96; HFONT uiFont, monoFont, boldFont, smallFont; Settings S;
static HWND hMain, hBar, hPath, hList, hPrev, hTabs, hText, hCode, hHex, hPic, hStat, hPlay; static HACCEL hAcc; static HIMAGELIST imgs;
static const wchar_t* APP = L"ST Disk Manager";

struct Part { std::string name; unsigned cluster; };
static struct { Disk disk; bool open = false, dirty = false, msa = false, backed = false; std::wstring path, title; std::vector<Part> cwd; std::vector<DirEnt> items; } A;
struct Snap { Bytes img; std::vector<Part> cwd; bool dirty; std::wstring what; };
static std::vector<Snap> undoS, redoS;
static bool dragging = false; static int sortCol = -1; static bool sortDown = false;
static struct { bool valid = false; DirEnt e; Bytes data; Pic pic; HBITMAP bmp = nullptr; Sound snd; Kind kind = K_DATA; std::wstring head, info; } P;

// ------------------------------------------------------------ helpers
std::wstring wide(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w; }
std::string narrow(const std::wstring& w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s; }
std::wstring stW(const std::string& s) { std::u32string u = stToUnicode(s); return std::wstring(u.begin(), u.end()); }
std::string wSt(const std::wstring& w) { std::u32string u; for (size_t i = 0; i < w.size(); i++) if (w[i] < 0xDC00 || w[i] > 0xDFFF) u += (char32_t)w[i]; return unicodeToSt(u); }
std::wstring wfmt(const wchar_t* f, ...) { wchar_t b[2048]; va_list a; va_start(a, f); _vsnwprintf(b, 2047, f, a); b[2047] = 0; va_end(a); return b; }
std::wstring commas(unsigned long v) { std::wstring s = std::to_wstring(v); for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert(i, L","); return s; }
static std::wstring baseName(const std::wstring& p) { size_t s = p.find_last_of(L"\\/"); return s == std::wstring::npos ? p : p.substr(s + 1); }
static std::wstring wext(const std::wstring& p) { std::wstring b = baseName(p); size_t d = b.rfind(L'.'); if (d == std::wstring::npos) return L""; b = b.substr(d + 1); CharUpperBuffW(&b[0], (DWORD)b.size()); return b; }
Bytes readFile(const std::wstring& path) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) throw Err("Could not open " + narrow(baseName(path)) + ".");
    LARGE_INTEGER n; GetFileSizeEx(h, &n); if (n.QuadPart > 64 << 20) { CloseHandle(h); throw Err(narrow(baseName(path)) + " is too big."); } Bytes b((size_t)n.QuadPart); DWORD got = 0; BOOL ok = b.empty() || ReadFile(h, b.data(), (DWORD)b.size(), &got, nullptr); CloseHandle(h); if (!ok || got != b.size()) throw Err("Could not read " + narrow(baseName(path)) + "."); return b;
}
void writeFile(const std::wstring& path, const Bytes& b) {      // through a temporary file, so a failed save never damages the original
    std::wstring t = path + L".tmp~"; HANDLE h = CreateFileW(t.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (h == INVALID_HANDLE_VALUE) throw Err("Could not write to " + narrow(path) + ".");
    DWORD got = 0; BOOL ok = b.empty() || WriteFile(h, b.data(), (DWORD)b.size(), &got, nullptr); CloseHandle(h);
    if (!ok || got != b.size() || !MoveFileExW(t.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(t.c_str()); throw Err("Could not write " + narrow(baseName(path)) + ". The disk may be full, or the file read-only."); }
}
static void toDos(const FILETIME& f, uint16_t& d, uint16_t& t) { FILETIME l; FileTimeToLocalFileTime(&f, &l); WORD a = 0, b = 0; FileTimeToDosDateTime(&l, &a, &b); d = a; t = b; }
void nowSt(uint16_t& d, uint16_t& t) { FILETIME f; GetSystemTimeAsFileTime(&f); toDos(f, d, t); }
void errorBox(HWND h, const std::string& m) { MessageBoxW(h, wide(m).c_str(), APP, MB_OK | MB_ICONWARNING); }
int ask(HWND h, const std::wstring& m, UINT f) { return MessageBoxW(h, m.c_str(), APP, f); }
bool openDlg(HWND h, const wchar_t* title, const wchar_t* filter, std::vector<std::wstring>& out, bool multi) {
    std::vector<wchar_t> b(65536); OPENFILENAMEW o{ sizeof o }; o.hwndOwner = h; o.lpstrTitle = title; o.lpstrFilter = filter; o.lpstrFile = b.data(); o.nMaxFile = (DWORD)b.size(); o.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | (multi ? OFN_ALLOWMULTISELECT : 0);
    if (!GetOpenFileNameW(&o)) { if (CommDlgExtendedError() == FNERR_BUFFERTOOSMALL) errorBox(h, "Too many files were picked at once. Add the folder instead."); return false; }
    out.clear(); std::wstring d = b.data(); const wchar_t* p = b.data() + d.size() + 1; if (!*p) out.push_back(d); else while (*p) { out.push_back(d + (d.back() == L'\\' ? L"" : L"\\") + p); p += lstrlenW(p) + 1; } return true;
}
bool saveDlg(HWND h, const wchar_t* title, const wchar_t* filter, std::wstring& path, int* idx, const wchar_t* def) {
    wchar_t b[2048] = {}; lstrcpynW(b, path.c_str(), 2048); OPENFILENAMEW o{ sizeof o }; o.hwndOwner = h; o.lpstrTitle = title; o.lpstrFilter = filter; o.nFilterIndex = idx ? *idx : 1; o.lpstrFile = b; o.nMaxFile = 2048; o.lpstrDefExt = def; o.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameW(&o)) return false; path = b; if (idx) *idx = o.nFilterIndex; return true;
}
bool folderDlg(HWND h, const wchar_t* title, std::wstring& out) {
    IFileOpenDialog* d = nullptr; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_IFileOpenDialog, (void**)&d))) return false;
    DWORD o; d->GetOptions(&o); d->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR); d->SetTitle(title); bool ok = false; IShellItem* i = nullptr; if (SUCCEEDED(d->Show(h)) && SUCCEEDED(d->GetResult(&i))) { PWSTR s; if (SUCCEEDED(i->GetDisplayName(SIGDN_FILESYSPATH, &s))) { out = s; CoTaskMemFree(s); ok = true; } i->Release(); } d->Release(); return ok;
}

// ------------------------------------------------------------ settings
static std::wstring iniPath() { wchar_t p[MAX_PATH]; SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p); std::wstring d = std::wstring(p) + L"\\TjLaZer"; CreateDirectoryW(d.c_str(), nullptr); return d + L"\\STDiskManager.ini"; }
static std::wstring iniGet(const wchar_t* k, const wchar_t* def = L"") { wchar_t b[2048]; GetPrivateProfileStringW(L"ST Disk Manager", k, def, b, 2048, iniPath().c_str()); return b; }
static void iniSet(const wchar_t* k, const std::wstring& v) { WritePrivateProfileStringW(L"ST Disk Manager", k, v.c_str(), iniPath().c_str()); }
static void loadSettings() { S.hatari = iniGet(L"Hatari"); S.steem = iniGet(L"Steem"); S.upx = iniGet(L"UPX"); S.useSteem = iniGet(L"UseSteem", L"0") == L"1"; S.bak = iniGet(L"Backup", L"1") == L"1"; S.pack = std::clamp(_wtoi(iniGet(L"Crunch", L"0").c_str()), 0, 2); S.packAsk = iniGet(L"CrunchAsk", L"1") == L"1"; auto num = [](const wchar_t* k, const wchar_t* d, int hi) { return std::clamp(_wtoi(iniGet(k, d).c_str()), 0, hi); }; S.flPort = narrow(iniGet(L"FloppyPort")); S.flDrive = std::clamp(_wtoi(iniGet(L"FloppyDrive", L"-1").c_str()), -1, 5); S.picAdd = num(L"PicAdd", L"0", 2); S.picRes = num(L"PicScreen", L"0", 2); S.picFit = num(L"PicFit", L"0", 2); S.picDit = num(L"PicDither", L"1", 2); S.picFmt = num(L"PicFormat", L"0", 2); S.picSte = num(L"PicSTE", L"0", 1); S.split = _wtoi(iniGet(L"Split", L"0").c_str()); for (int i = 0; i < 9; i++) { std::wstring r = iniGet(wfmt(L"Recent%d", i).c_str()); if (!r.empty()) S.recent.push_back(r); } }
void saveSettings() { // the ini file is written as UTF-16 so that any folder name survives
    std::wstring f = iniPath(); if (GetFileAttributesW(f.c_str()) == INVALID_FILE_ATTRIBUTES) { try { writeFile(f, Bytes{ 0xFF, 0xFE }); } catch (Err&) {} }
    iniSet(L"Hatari", S.hatari); iniSet(L"Steem", S.steem); iniSet(L"UPX", S.upx); iniSet(L"UseSteem", S.useSteem ? L"1" : L"0"); iniSet(L"Backup", S.bak ? L"1" : L"0"); iniSet(L"Crunch", std::to_wstring(S.pack)); iniSet(L"CrunchAsk", S.packAsk ? L"1" : L"0"); iniSet(L"FloppyPort", wide(S.flPort)); iniSet(L"FloppyDrive", std::to_wstring(S.flDrive)); iniSet(L"PicAdd", std::to_wstring(S.picAdd)); iniSet(L"PicScreen", std::to_wstring(S.picRes)); iniSet(L"PicFit", std::to_wstring(S.picFit)); iniSet(L"PicDither", std::to_wstring(S.picDit)); iniSet(L"PicFormat", std::to_wstring(S.picFmt)); iniSet(L"PicSTE", S.picSte ? L"1" : L"0"); iniSet(L"Split", std::to_wstring(S.split)); for (size_t i = 0; i < 9; i++) iniSet(wfmt(L"Recent%d", (int)i).c_str(), i < S.recent.size() ? S.recent[i] : L"");
}
static void recentMenu() {
    HMENU m = GetSubMenu(GetSubMenu(GetMenu(hMain), 0), 2); while (GetMenuItemCount(m)) DeleteMenu(m, 0, MF_BYPOSITION);
    if (S.recent.empty()) AppendMenuW(m, MF_GRAYED, CM_RECENT0, L"(none)"); for (size_t i = 0; i < S.recent.size(); i++) { std::wstring t = S.recent[i]; for (size_t p = 0; (p = t.find(L'&', p)) != std::wstring::npos; p += 2) t.insert(p, L"&"); AppendMenuW(m, MF_STRING, CM_RECENT0 + i, wfmt(L"&%d  %ls", (int)i + 1, t.c_str()).c_str()); }
}
static void addRecent(const std::wstring& p) { auto& r = S.recent; r.erase(std::remove_if(r.begin(), r.end(), [&](const std::wstring& x) { return !lstrcmpiW(x.c_str(), p.c_str()); }), r.end()); r.insert(r.begin(), p); if (r.size() > 9) r.resize(9); saveSettings(); recentMenu(); }
static std::wstring tempDir(const wchar_t* sub) { wchar_t p[MAX_PATH]; GetTempPathW(MAX_PATH, p); std::wstring d = std::wstring(p) + L"STDiskManager"; CreateDirectoryW(d.c_str(), nullptr); d += wfmt(L"\\%u", GetCurrentProcessId()); CreateDirectoryW(d.c_str(), nullptr); static int n; d += wfmt(L"\\%ls%d", sub, ++n); CreateDirectoryW(d.c_str(), nullptr); return d; }

// ------------------------------------------------------------ what is it?
Kind kindFromName(const std::string& n) {
    std::string x = " " + extOf(n) + " "; auto in = [&](const char* l) { return x != "  " && std::string(l).find(x) != std::string::npos; };
    if (in(" PRG TOS TTP APP GTP ACC PRX ACX CPX SYS ")) return K_PROG;
    if (in(" PI1 PI2 PI3 PC1 PC2 PC3 NEO SPU SPC TNY TN1 TN2 TN3 CA1 CA2 CA3 IMG IFF LBM ART DOO ")) return K_PIC;
    if (in(" TXT DOC ME ASC INF S C H BAS LST DOK ASM INC NFO DIZ 1ST HLP PAS BAT CFG ")) return K_TEXT;
    if (in(" AVR WAV SND SAM SPL SMP SVX 8SV ")) return K_SOUND;
    if (in(" ZIP LZH LHA ARC ZOO LZS ")) return K_ARC;
    return K_DATA;
}
const wchar_t* kindLabel(const std::string& n, Kind k) {
    static const std::map<std::string, const wchar_t*> m = { {"PRG",L"GEM program"},{"APP",L"GEM program"},{"TOS",L"TOS program"},{"TTP",L"TOS program, takes parameters"},{"GTP",L"GEM program, takes parameters"},{"ACC",L"Desk accessory"},{"RSC",L"GEM resource"},{"INF",L"Settings"},{"SYS",L"System file"},{"ZIP",L"ZIP archive"},{"LZH",L"LZH archive"},{"LHA",L"LZH archive"},{"PI1",L"Degas, low res"},{"PI2",L"Degas, medium res"},{"PI3",L"Degas, high res"},{"PC1",L"Degas packed, low res"},{"PC2",L"Degas packed, medium res"},{"PC3",L"Degas packed, high res"},{"NEO",L"NEOchrome picture"},{"SPU",L"Spectrum 512 picture"},{"SPC",L"Spectrum 512 picture"},{"SND",L"Sound or SNDH music"},{"MOD",L"Music module"},{"BAS",L"BASIC program"},{"FNT",L"Font"} };
    if (k == K_FOLDER) return L"Folder"; auto i = m.find(extOf(n)); if (i != m.end()) return i->second;
    static const wchar_t* d[] = { L"", L"Folder", L"Program", L"Picture", L"Text", L"Sound", L"Archive", L"Data" }; return d[k];
}
bool looksText(const Bytes& b) { if (b.empty()) return true; size_t n = std::min<size_t>(b.size(), 8192), bad = 0, hi = 0; for (size_t i = 0; i < n; i++) { uint8_t c = b[i]; if (!c && i + 1 < b.size()) return false; if (c < 32 && c != 9 && c != 10 && c != 13 && c != 27 && c != 26 && c != 12) bad++; if (c > 127) hi++; } return bad * 50 <= n && hi * 4 <= n; }
std::wstring textForView(const Bytes& b, size_t lim) {
    std::string s(b.begin(), b.begin() + std::min(lim, b.size())), o; for (size_t i = 0; i < s.size(); i++) { char c = s[i]; if (c == '\r') { o += "\r\n"; if (i + 1 < s.size() && s[i + 1] == '\n') i++; } else if (c == '\n') o += "\r\n"; else o += c ? c : ' '; }
    std::wstring w = stW(o); if (b.size() > lim) w += L"\r\n\r\n... (more in View)"; return w;
}
static bool isProgram(const Bytes& b) { return b.size() > 28 && b[0] == 0x60 && b[1] == 0x1A && (uint64_t)be32(&b[2]) + be32(&b[6]) + 28 <= b.size() + 2; }
std::string programInfo(const Bytes& b) {
    uint32_t t = be32(&b[2]), d = be32(&b[6]), s = be32(&b[10]), y = be32(&b[14]), f = be32(&b[22]);
    std::string r = fmt("Code %u, data %u, workspace %u bytes", t, d, s); if (y) r += fmt(", symbols %u", y); if (f & 7) r += std::string("\r\nFlags:") + (f & 1 ? " fast load" : "") + (f & 2 ? " TT-RAM load" : "") + (f & 4 ? " TT-RAM memory" : ""); return r;
}
std::string programListing(const Bytes& b, size_t lines) { size_t t = std::min<size_t>(be32(&b[2]), b.size() - 28); return "; " + programInfo(b) + "\r\n; Addresses count from the start of the program's code\r\n\r\n" + listing68k(&b[28], t, 0, lines); }

// ------------------------------------------------------------ state
static unsigned curDir() { return A.cwd.empty() ? 0 : A.cwd.back().cluster; }
static std::string here(const std::string& name) { std::string p = "\\"; for (auto& c : A.cwd) p += c.name + "\\"; return p + name; }     // the path of a file in the open folder
static void updateTitle() { std::wstring t = A.open ? A.title + (A.dirty ? L" *" : L"") + L" - " + APP : APP; SetWindowTextW(hMain, t.c_str()); }
static void refresh(const std::string& select = ""); static void loadPreview();
static void updateState() { updateTitle(); InvalidateRect(hBar, nullptr, FALSE); InvalidateRect(hPath, nullptr, FALSE); InvalidateRect(hStat, nullptr, FALSE); }
static std::wstring statMsg;
static void status(const std::wstring& s) { statMsg = s; InvalidateRect(hStat, nullptr, FALSE); }
template<class F> static bool change(const std::wstring& what, F f) {      // every edit goes through here: undo on success, rollback on failure
    Snap s{ A.disk.img, A.cwd, A.dirty, what };
    try { f(); } catch (Err& e) { A.disk.img = s.img; A.disk.mount(); refresh(); errorBox(hMain, e.what()); return false; }
    if (A.disk.img == s.img) return true;
    undoS.push_back(std::move(s)); if (undoS.size() > 30) undoS.erase(undoS.begin()); redoS.clear(); A.dirty = true; return true;
}
static void swapUndo(std::vector<Snap>& from, std::vector<Snap>& to, const wchar_t* verb) {
    if (from.empty()) return; Snap s = std::move(from.back()); from.pop_back(); to.push_back({ A.disk.img, A.cwd, A.dirty, s.what }); A.disk.img = s.img; A.cwd = s.cwd; A.dirty = s.dirty; A.disk.note.clear(); A.disk.mount(); refresh(); status(std::wstring(verb) + s.what);
}
static bool needDisk() { if (!A.open) { status(L"Open or create a disk first."); MessageBeep(0); } return A.open; }
static bool needDos() { if (!needDisk()) return false; if (!A.disk.dos) { errorBox(hMain, "This disk has no GEMDOS file system, so it has no files to work with. Many games are like this.\n\nYou can still look at the boot sector and edit sectors."); return false; } return true; }

static bool one(DirEnt& e, bool file);
static std::vector<int> selection(bool withUp = false) { std::vector<int> r; int i = -1; while ((i = ListView_GetNextItem(hList, i, LVNI_SELECTED)) >= 0) { LVITEMW v{}; v.mask = LVIF_PARAM; v.iItem = i; SendMessageW(hList, LVM_GETITEMW, 0, (LPARAM)&v); if (v.lParam >= 0 || withUp) r.push_back((int)v.lParam); } return r; }
static std::vector<DirEnt> selected() { std::vector<DirEnt> r; for (int i : selection()) r.push_back(A.items[i]); return r; }
static std::wstring stDate(uint16_t d, uint16_t t) { if (!d) return L""; return wfmt(L"%04d-%02d-%02d %02d:%02d", 1980 + (d >> 9), d >> 5 & 15, d & 31, t >> 11, t >> 5 & 63); }
static void refresh(const std::string& sel) {
    SendMessageW(hList, WM_SETREDRAW, FALSE, 0); ListView_DeleteAllItems(hList); A.items.clear();
    if (A.open && A.disk.dos) {
        A.items = A.disk.list(curDir()); auto& v = A.items;
        std::stable_sort(v.begin(), v.end(), [](const DirEnt& a, const DirEnt& b) { if (a.isDir() != b.isDir()) return a.isDir(); int c = 0; switch (sortCol) { case 0: c = a.name.compare(b.name); break; case 1: c = a.size < b.size ? -1 : a.size > b.size; break; case 2: c = extOf(a.name).compare(extOf(b.name)); break; case 3: c = (a.date << 16 | a.time) < (b.date << 16 | b.time) ? -1 : (a.date << 16 | a.time) > (b.date << 16 | b.time); break; } return sortDown ? c > 0 : c < 0; });
        int row = 0; auto add = [&](const std::wstring& n, int img, LPARAM p) { LVITEMW i{}; i.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM; i.iItem = row++; i.pszText = (LPWSTR)n.c_str(); i.iImage = img; i.lParam = p; return (int)SendMessageW(hList, LVM_INSERTITEMW, 0, (LPARAM)&i); };
        auto col = [&](int r, int c, const std::wstring& s) { LVITEMW i{}; i.iSubItem = c; i.pszText = (LPWSTR)s.c_str(); SendMessageW(hList, LVM_SETITEMTEXTW, r, (LPARAM)&i); };
        if (!A.cwd.empty()) add(L"..", K_UP, -1);
        int focus = -1; for (size_t i = 0; i < v.size(); i++) { auto& e = v[i]; Kind k = e.isDir() ? K_FOLDER : kindFromName(e.name); int r = add(stW(e.name), k, i); if (!e.isDir()) col(r, 1, commas(e.size)); col(r, 2, kindLabel(e.name, k)); col(r, 3, stDate(e.date, e.time)); std::wstring a; if (e.attr & 1) a += L"R"; if (e.attr & 2) a += L"H"; if (e.attr & 4) a += L"S"; col(r, 4, a); if (e.name == sel) focus = r; }
        if (focus >= 0) { ListView_SetItemState(hList, focus, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED); ListView_EnsureVisible(hList, focus, FALSE); }
    }
    SendMessageW(hList, WM_SETREDRAW, TRUE, 0); InvalidateRect(hList, nullptr, TRUE); updateState(); loadPreview();
}
static void enterDir(const DirEnt& e) { if (e.cluster < 2) { errorBox(hMain, "This folder is damaged. Run Check Disk."); return; } A.cwd.push_back({ e.name, e.cluster }); statMsg.clear(); refresh(); if (ListView_GetItemCount(hList)) ListView_SetItemState(hList, 0, LVIS_FOCUSED, LVIS_FOCUSED); }
static void goUp() { if (A.cwd.empty()) return; std::string n = A.cwd.back().name; A.cwd.pop_back(); refresh(n); }

// ------------------------------------------------------------ open and save
static bool doSave(bool as);
static FloppyDisk onFloppy; static bool haveFloppy = false; static std::string floppyReport;      // the real disk the open one came from or was written to
static bool floppyChanged() { return A.open && haveFloppy && !onFloppy.changed(A.disk.img).empty(); }
static bool floppyBack();
static bool okToLose() {
    if (!A.open || !A.dirty) return true; if (floppyChanged() && A.path.empty()) { int q = ask(hMain, L"This disk has changes that are not on the floppy yet.\n\nWrite them to the floppy now?\n\nYes: write the changes to the floppy\nNo: forget the changes\nCancel: go back, for example to save it as a disk image", MB_ICONQUESTION | MB_YESNOCANCEL); return q == IDNO || (q == IDYES && floppyBack()); }
    int r = ask(hMain, L"Save the changes to " + A.title + L"?", MB_YESNOCANCEL | MB_ICONQUESTION); return r == IDNO || (r == IDYES && doSave(false)); }
static void setDisk(Disk d, const std::wstring& path, const std::wstring& title, bool dirty) { A.disk = std::move(d); A.open = true; A.dirty = dirty; A.path = path; A.title = title; A.backed = false; A.cwd.clear(); undoS.clear(); redoS.clear(); haveFloppy = false; sortCol = -1; statMsg = wide(A.disk.note); refresh(); }
static void cleanVirus() { if (change(L"cleaning the boot sector", [&] { A.disk.cleanBoot(); })) { refresh(); status(L"The boot sector is clean now. Save the disk."); } }
static void lookForVirus() { if (A.open && virusWindow(*winHost(hMain), A.disk, true)) cleanVirus(); }
static void openPath(const std::wstring& p) {
    try {
        Bytes f = readFile(p); std::string x = narrow(wext(p)), kind; Disk d; std::wstring title = baseName(p);
        if (isArchive(f, x, &kind) || x == "GZ") {
            std::vector<ArcItem> all; if (x == "GZ") { Packed k; if (!findPacked(f, k)) throw Err("This GZ file could not be unpacked."); all.push_back({ wSt(title.substr(0, title.size() - 3)), unpack(f, k) }); } else all = openArchive(f);
            std::vector<ArcItem> im; for (auto& i : all) if (!i.dir && looksLikeImage(i.data, extOf(i.name))) im.push_back(i);
            if (im.empty()) throw Err("There is no ST or MSA disk image in this archive.\n\nTo put its files on a disk, open or create the disk first and use Add.");
            int n = 0; if (im.size() > 1) { std::vector<std::wstring> v; for (auto& i : im) v.push_back(stW(i.name)); n = pickDlg(hMain, v); if (n < 0) return; }
            if (!okToLose()) return; d.load(im[n].data, extOf(im[n].name)); std::string nm = im[n].name; size_t s = nm.rfind('\\'); if (s != std::string::npos) nm = nm.substr(s + 1); if (d.note.empty()) d.note = "Opened from " + narrow(title) + ". Use Save to keep it as a disk image."; A.msa = extOf(nm) == "MSA"; setDisk(std::move(d), L"", stW(nm), false); lookForVirus(); return;
        }
        if (!okToLose()) return; d.load(f, x); bool native = x == "ST" || x == "MSA"; A.msa = f[0] == 0x0E && f[1] == 0x0F; setDisk(std::move(d), native ? p : L"", title, false); addRecent(p); lookForVirus();
    } catch (Err& e) { errorBox(hMain, e.what()); }
}
static bool doSave(bool as) {
    if (!A.open) return false; std::wstring p = A.path; bool msa = A.msa;
    if (as || p.empty()) { std::wstring n = p.empty() ? A.title : p; size_t s = n.find_last_of(L"\\/"), d = n.rfind(L'.'); if (d != std::wstring::npos && (s == std::wstring::npos || d > s)) n.resize(d); int f = msa ? 2 : 1; if (!saveDlg(hMain, L"Save disk image", L"ST disk image (*.st)\0*.st\0MSA packed disk image (*.msa)\0*.msa\0", n, &f, f == 2 ? L"msa" : L"st")) return false; std::wstring x = wext(n); if (x != L"ST" && x != L"MSA") n += f == 2 ? L".msa" : L".st"; msa = wext(n) == L"MSA"; p = n; }
    try {
        Bytes b = msa ? A.disk.saveMSA() : A.disk.saveST();
        if (S.bak && !A.backed && p == A.path && GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) CopyFileW(p.c_str(), (p + L".bak").c_str(), TRUE);
        writeFile(p, b); A.backed = true; A.path = p; A.msa = msa; A.title = baseName(p); A.dirty = false; for (auto& s : undoS) s.dirty = true; for (auto& s : redoS) s.dirty = true; addRecent(p); updateState(); status(L"Saved " + A.title + L", " + commas(b.size()) + L" bytes"); return true;
    } catch (Err& e) { errorBox(hMain, e.what()); return false; }
}
static void batchConvert(bool msa) {
    std::vector<std::wstring> f; if (!openDlg(hMain, msa ? L"Convert to MSA" : L"Convert to ST", L"Disk images\0*.st;*.msa;*.dim;*.stx;*.zip\0All files\0*.*\0", f, true)) return; std::wstring rep; int ok = 0;
    for (auto& p : f) try {
        Bytes b = readFile(p); std::vector<ArcItem> v; if (isArchive(b, "")) { for (auto& i : openArchive(b)) if (!i.dir && looksLikeImage(i.data, extOf(i.name))) v.push_back(i); if (v.empty()) throw Err("no disk image inside"); } else v.push_back({ "", b });
        for (auto& i : v) { Disk d; d.load(i.data, i.name.empty() ? narrow(wext(p)) : extOf(i.name)); std::wstring dir = p.substr(0, p.size() - baseName(p).size()), n = i.name.empty() ? baseName(p) : baseName(stW(i.name)); size_t k = n.rfind(L'.'); if (k != std::wstring::npos) n.resize(k); std::wstring x = msa ? L".msa" : L".st", o = dir + n + x; for (int q = 2; GetFileAttributesW(o.c_str()) != INVALID_FILE_ATTRIBUTES; q++) o = dir + n + wfmt(L" (%d)", q) + x; writeFile(o, msa ? d.saveMSA() : d.saveST()); rep += baseName(p) + L"  ->  " + baseName(o) + (d.note.empty() ? L"" : L"\r\n      " + wide(d.note)) + L"\r\n"; ok++; }
    } catch (Err& e) { rep += baseName(p) + L"  -  not converted: " + wide(e.what()) + L"\r\n"; }
    reportDlg(hMain, wfmt(L"%d disk image(s) written", ok), rep + L"\r\nNew files are next to the originals. Nothing was overwritten.", false);
}

static std::wstring runHidden(const std::wstring& cmd, DWORD& code) { SECURITY_ATTRIBUTES sa{ sizeof sa, nullptr, TRUE }; std::wstring log = tempDir(L"log") + L"\\out.txt"; HANDLE h = CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, nullptr); STARTUPINFOW si{ sizeof si }; si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = si.hStdError = h; PROCESS_INFORMATION pi; std::wstring c = cmd; code = 999; if (CreateProcessW(nullptr, &c[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) { if (WaitForSingleObject(pi.hProcess, 60000) == WAIT_TIMEOUT) TerminateProcess(pi.hProcess, 999); GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); } CloseHandle(h); std::wstring r; try { Bytes b = readFile(log); r = std::wstring(b.begin(), b.end()); } catch (Err&) {} return r; }
static bool findExe(std::wstring& p, const wchar_t* title) { if (!p.empty() && GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) return true; std::vector<std::wstring> f; if (!openDlg(hMain, title, L"Programs (*.exe)\0*.exe\0", f, false)) return false; p = f[0]; saveSettings(); return true; }
static Bytes upx(const Bytes& b, bool pack) { std::wstring f = tempDir(L"upx") + L"\\WORK.PRG"; writeFile(f, b); DWORD c; std::wstring log = runHidden(L"\"" + S.upx + L"\" " + (pack ? L"--best " : L"-d ") + L"\"" + f + L"\"", c); Bytes r = readFile(f); if (c || r == b) { size_t p = log.find(L"WORK.PRG: "); std::wstring why = p == std::wstring::npos ? L"" : log.substr(p + 10, log.find_first_of(L"\r\n", p) - p - 10); throw Err("UPX could not do this" + (why.empty() ? std::string(".") : ": " + narrow(why))); } return r; }

// ------------------------------------------------------------ adding files
struct Adder { int policy = 0, added = 0, renamed = 0, skipped = 0; bool stop = false; std::string last; int pack = -1, crunched = 0, failed = 0, pic = 0, pics = 0; bool more = false; /* pic: 0 not asked yet, 1 convert, 2 as they are */ long long saved = 0; std::string why; };
static std::string stName(const std::wstring& w, bool& changed) { std::string s = wSt(w), c = cleanName(s); changed = c != upper(s); return c; }
static bool isPrgName(const std::string& n) { std::string x = extOf(n); return x == "PRG" || x == "TOS" || x == "TTP" || x == "APP" || x == "GTP"; }
static bool maybeCrunch(Adder& a, const std::string& n, const Bytes& b, Bytes& out) {      // false: the user cancelled
    out = b; std::string why; if (!isPrgName(n) || be16((b.size() > 28 ? b : Bytes(2)).data()) != 0x601A) return true; bool can = canCrunch(b, why); if (!can && why == "already crunched") return true;
    if (a.pack < 0) { if (S.packAsk && !packDlg(hMain, L"You are adding " + stW(n) + L". How should it and any other programs in this batch be added?")) return false; a.pack = S.pack; if (a.pack == 2 && !findExe(S.upx, L"Where is upx.exe?")) return false; }
    if (!a.pack) return true; HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    try { if (!can) throw Err(why); Bytes r = a.pack == 2 ? upx(b, true) : crunchProgram(b); if (r.size() < b.size()) { a.crunched++; a.saved += b.size() - r.size(); out.swap(r); } else throw Err("it does not get any smaller"); } catch (Err& e) { a.failed++; a.why += narrow(stW(n)) + ": " + e.what() + "\r\n"; }
    SetCursor(old); return true;
}
static void addData(Adder& a, unsigned dir, const std::wstring& name, const Bytes& raw, uint16_t d, uint16_t t) {
    if (a.stop) return; bool ch; std::string n = stName(name, ch); DirEnt e;
    if (A.disk.find(dir, n, e)) {
        if (ch || e.isDir()) n = uniqueName(A.disk, dir, n);        // two long names that shorten to the same thing
        else { int p = a.policy; if (!p) { bool all; p = conflictDlg(hMain, stW(n), all); if (all && p != IDCANCEL) a.policy = p; } if (p == IDCANCEL) { a.stop = true; return; } if (p == IDIGNORE) { a.skipped++; return; } if (p == IDNO) n = uniqueName(A.disk, dir, n); }
    }
    Bytes b; if (!maybeCrunch(a, n, raw, b)) { a.stop = true; return; }
    A.disk.write(dir, n, b, d, t); a.added++; a.renamed += ch; a.last = n;
}
static unsigned addDir(Adder& a, unsigned dir, const std::wstring& name) { bool ch; std::string n = stName(name, ch); DirEnt e; uint16_t d, t; nowSt(d, t); if (A.disk.find(dir, n, e)) { if (e.isDir() && !ch) return e.cluster; n = uniqueName(A.disk, dir, n); } a.renamed += ch; a.last = n; return A.disk.mkdir(dir, n, d, t); }
static void addPath(Adder& a, unsigned dir, const std::wstring& p, int depth = 0) {
    if (a.stop) return; WIN32_FILE_ATTRIBUTE_DATA i; if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &i)) throw Err("Could not open " + narrow(baseName(p)) + ".");
    if (i.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth > 12) throw Err("The folders are nested too deeply."); unsigned c = addDir(a, dir, baseName(p)); std::string me = a.last; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((p + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; std::vector<std::wstring> v; do if (lstrcmpW(f.cFileName, L".") && lstrcmpW(f.cFileName, L"..")) v.push_back(f.cFileName); while (FindNextFileW(h, &f)); FindClose(h); for (auto& n : v) addPath(a, c, p + L"\\" + n, depth + 1); a.last = me; return; }
    if (isPcPicture(p)) {
        int how = a.pic ? a.pic : S.picAdd; std::string x; Bytes o; std::wstring n = baseName(p); HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
        if (how == 1) { if (fileToSt(p, x, o)) { n.resize(n.rfind(L'.')); for (auto& c : n) if (c == L'.') c = L'_'; n += L"." + wide(x); } else how = 3; }
        if (!how) { how = askPicture(hMain, p, a.more, x, o); if (how < 3) a.pic = how; if (how == 1) n = stW(x); } SetCursor(old); if (!how) { a.stop = true; return; }
        if (how == 1) { uint16_t d, t; toDos(i.ftLastWriteTime, d, t); int was = a.added; addData(a, dir, n, o, d, t); a.pics += a.added - was; return; } if (how == 3) { a.failed++; a.why += narrow(baseName(p)) + ": could not be read as a picture\r\n"; }
    }
    if (i.nFileSizeHigh || i.nFileSizeLow > A.disk.totalBytes() * 4) throw Err(narrow(baseName(p)) + " is much bigger than the whole disk."); uint16_t d, t; toDos(i.ftLastWriteTime, d, t); addData(a, dir, baseName(p), readFile(p), d, t);
}
static void addArc(Adder& a, unsigned dir, const std::vector<ArcItem>& v) {
    uint16_t d, t; nowSt(d, t); std::map<std::string, unsigned> dirs;
    std::string top; for (auto& i : v) { unsigned c = dir; std::string rest = i.name, so; size_t p; while ((p = rest.find('\\')) != std::string::npos || (i.dir && !rest.empty())) { std::string part = p == std::string::npos ? rest : rest.substr(0, p); rest = p == std::string::npos ? "" : rest.substr(p + 1); so += part + "\\"; auto k = dirs.find(so); if (k == dirs.end()) k = dirs.emplace(so, addDir(a, c, stW(part))).first, top = c == dir ? a.last : top; c = k->second; } if (!i.dir) addData(a, c, stW(rest), i.data, i.date ? i.date : d, i.date ? i.time : t); if (c == dir && !i.dir) top = a.last; if (a.stop) break; } a.last = top;
}
static void finishAdd(Adder& a) { refresh(a.last); std::wstring s = wfmt(L"Added %d file(s)", a.added); if (a.renamed) s += wfmt(L". %d name(s) were changed to fit 8.3", a.renamed); if (a.skipped) s += wfmt(L". %d skipped", a.skipped); if (a.crunched) s += wfmt(L". Crunched %d, saving ", a.crunched) + commas((unsigned long)a.saved) + L" bytes"; if (a.pics) s += wfmt(L". Converted %d picture(s)", a.pics); status(s); if (a.failed) reportDlg(hMain, L"Added as they are", L"These were added as they are:\r\n\r\n" + wide(a.why), false); }
static void addPicture(bool clip) { if (!needDos()) return; std::string n; Bytes b; if (!pictureDlg(hMain, L"", clip, n, b)) return; Adder a; uint16_t d, t; nowSt(d, t); if (change(L"adding a picture", [&] { addData(a, curDir(), stW(n), b, d, t); })) finishAdd(a); }
static void addPaths(const std::vector<std::wstring>& v, unsigned dir) {
    if (!needDos()) return; Adder a;
    a.more = v.size() > 1 || (GetFileAttributesW(v[0].c_str()) & FILE_ATTRIBUTE_DIRECTORY);
    bool arc = false; std::vector<ArcItem> items; if (v.size() == 1 && !(GetFileAttributesW(v[0].c_str()) & FILE_ATTRIBUTE_DIRECTORY)) try { Bytes b = readFile(v[0]); std::string k; if (isArchive(b, "", &k)) { int r = ask(hMain, baseName(v[0]) + L" is a " + wide(k) + L".\n\nUnpack its files onto the disk?\n\nYes: unpack it.   No: copy the archive itself.", MB_YESNOCANCEL | MB_ICONQUESTION); if (r == IDCANCEL) return; if (r == IDYES) { items = openArchive(b); arc = true; } } } catch (Err& e) { errorBox(hMain, e.what()); return; }
    if (change(L"adding files", [&] { if (arc) addArc(a, dir, items); else for (auto& p : v) addPath(a, dir, p); })) finishAdd(a);
}

// ------------------------------------------------------------ getting files out
static std::wstring winName(const std::string& n) { std::wstring w = stW(n); for (auto& c : w) if (c < 32 || wcschr(L"<>:\"/\\|?*", c)) c = L'_'; std::string b = n.substr(0, n.find('.')); for (auto r : { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "LPT1", "LPT2" }) if (b == r) w = L"_" + w; if (!w.empty() && w.back() == L'.') w.back() = L'_'; return w; }
struct Out { int files = 0, bad = 0, policy = 0; std::wstring errs; bool stop = false; };
static void extractOne(Out& o, const DirEnt& e, const std::wstring& dir, bool prompt, int depth = 0) {
    if (o.stop || depth > 16) return; std::wstring p = dir + L"\\" + winName(e.name);
    if (e.isDir()) { CreateDirectoryW(p.c_str(), nullptr); if (e.cluster >= 2) for (auto& x : A.disk.list(e.cluster)) extractOne(o, x, p, prompt, depth + 1); return; }
    if (prompt && GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES && o.policy != 1) { int r = ask(hMain, p + L"\n\nalready exists. Replace it, and any others like it?", MB_YESNOCANCEL | MB_ICONQUESTION); if (r == IDCANCEL) { o.stop = true; return; } if (r == IDNO) return; o.policy = 1; }
    try { writeFile(p, A.disk.read(e)); o.files++; if (e.date) { FILETIME l, f; if (DosDateTimeToFileTime(e.date, e.time, &l) && LocalFileTimeToFileTime(&l, &f)) { HANDLE h = CreateFileW(p.c_str(), FILE_WRITE_ATTRIBUTES, 0, nullptr, OPEN_EXISTING, 0, nullptr); if (h != INVALID_HANDLE_VALUE) { SetFileTime(h, nullptr, nullptr, &f); CloseHandle(h); } } } } catch (Err& x) { o.bad++; o.errs += wide(x.what()) + L"\r\n"; }
}
static void extract(const std::vector<DirEnt>& v, const wchar_t* title) { if (v.empty()) { status(L"Select some files first."); return; } std::wstring d; if (!folderDlg(hMain, title, d)) return; Out o; for (auto& e : v) extractOne(o, e, d, true); status(wfmt(L"Extracted %d file(s) to ", o.files) + d); if (o.bad) reportDlg(hMain, L"Some files could not be read", o.errs, false); }
static IDataObject* dataObject(const std::vector<DirEnt>& v) {
    std::wstring d = tempDir(L"copy"); Out o; for (auto& e : v) extractOne(o, e, d, false); if (o.bad) { errorBox(hMain, narrow(o.errs)); return nullptr; }
    PIDLIST_ABSOLUTE pd = nullptr; IShellFolder* f = nullptr; IDataObject* r = nullptr; std::vector<PITEMID_CHILD> ch;
    if (SUCCEEDED(SHParseDisplayName(d.c_str(), nullptr, &pd, 0, nullptr)) && SUCCEEDED(SHBindToObject(nullptr, pd, nullptr, IID_IShellFolder, (void**)&f))) { for (auto& e : v) { PIDLIST_RELATIVE q; std::wstring n = winName(e.name); if (SUCCEEDED(f->ParseDisplayName(hMain, nullptr, &n[0], nullptr, &q, nullptr))) ch.push_back((PITEMID_CHILD)q); } if (!ch.empty()) f->GetUIObjectOf(hMain, (UINT)ch.size(), (PCUITEMID_CHILD_ARRAY)ch.data(), IID_IDataObject, nullptr, (void**)&r); }
    for (auto q : ch) CoTaskMemFree(q); if (f) f->Release(); if (pd) CoTaskMemFree(pd); return r;
}
static std::vector<std::wstring> dropNames(HDROP h); static int rowAt(POINT p); static void onDrop(std::vector<std::wstring> v, POINT p);
struct DropTgt : IDropTarget {      // lives as long as the program
    bool ok = false; int lit = -1; STDMETHODIMP QueryInterface(REFIID i, void** p) override { if (i == IID_IUnknown || i == IID_IDropTarget) { *p = this; return S_OK; } *p = nullptr; return E_NOINTERFACE; } STDMETHODIMP_(ULONG) AddRef() override { return 1; } STDMETHODIMP_(ULONG) Release() override { return 1; } virtual ~DropTgt() {}
    void light(int r) { if (r == lit) return; if (lit >= 0) ListView_SetItemState(hList, lit, 0, LVIS_DROPHILITED); lit = r; if (r >= 0) ListView_SetItemState(hList, r, LVIS_DROPHILITED, LVIS_DROPHILITED); }
    STDMETHODIMP DragEnter(IDataObject* d, DWORD, POINTL p, DWORD* e) override { FORMATETC f{ CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; ok = d->QueryGetData(&f) == S_OK && IsWindowEnabled(hMain); return DragOver(0, p, e); }
    STDMETHODIMP DragOver(DWORD, POINTL p, DWORD* e) override { int r = ok && A.open ? rowAt({ p.x, p.y }) : -1; light(r); *e = ok && (!dragging || r >= 0) ? DROPEFFECT_COPY : DROPEFFECT_NONE; return S_OK; }
    STDMETHODIMP DragLeave() override { light(-1); return S_OK; }
    STDMETHODIMP Drop(IDataObject* d, DWORD, POINTL p, DWORD* e) override { light(-1); *e = DROPEFFECT_NONE; FORMATETC f{ CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; STGMEDIUM m; if (!ok || FAILED(d->GetData(&f, &m))) return S_OK; auto v = dropNames((HDROP)m.hGlobal); ReleaseStgMedium(&m); *e = DROPEFFECT_COPY; if (dragging) onDrop(v, { p.x, p.y }); else PostMessageW(hMain, WM_APP + 3, 0, (LPARAM) new std::pair<std::vector<std::wstring>, POINT>(v, { p.x, p.y })); return S_OK; }
};
static DropTgt dropTgt;
struct DropSrc : IDropSource {
    LONG n = 1; STDMETHODIMP QueryInterface(REFIID i, void** p) override { if (i == IID_IUnknown || i == IID_IDropSource) { *p = this; AddRef(); return S_OK; } *p = nullptr; return E_NOINTERFACE; } STDMETHODIMP_(ULONG) AddRef() override { return ++n; } STDMETHODIMP_(ULONG) Release() override { LONG k = --n; if (!k) delete this; return k; } virtual ~DropSrc() {}
    STDMETHODIMP QueryContinueDrag(BOOL esc, DWORD k) override { return esc ? DRAGDROP_S_CANCEL : k & MK_LBUTTON ? S_OK : DRAGDROP_S_DROP; } STDMETHODIMP GiveFeedback(DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }
};
static void startDrag() { auto v = selected(); if (v.empty()) return; IDataObject* d = dataObject(v); if (!d) return; DropSrc* s = new DropSrc; DWORD e; dragging = true; DoDragDrop(d, s, DROPEFFECT_COPY, &e); dragging = false; s->Release(); d->Release(); }
static void doCopy() { auto v = selected(); if (v.empty()) return; if (IDataObject* d = dataObject(v)) { OleSetClipboard(d); d->Release(); status(wfmt(L"Copied %d item(s). Paste them in Windows or in another ST Disk Manager.", (int)v.size())); } }
static void pastePicture(); 
static void doPaste() {
    if (!needDos()) return; std::vector<std::wstring> v; if (!IsClipboardFormatAvailable(CF_HDROP)) { if (IsClipboardFormatAvailable(CF_BITMAP)) pastePicture(); else status(L"There are no files on the clipboard."); return; }
    if (OpenClipboard(hMain)) { if (HDROP h = (HDROP)GetClipboardData(CF_HDROP)) for (UINT i = 0, n = DragQueryFileW(h, ~0u, nullptr, 0); i < n; i++) { std::wstring s(DragQueryFileW(h, i, nullptr, 0) + 1, 0); s.resize(DragQueryFileW(h, i, &s[0], (UINT)s.size())); v.push_back(s); } CloseClipboard(); } if (!v.empty()) addPaths(v, curDir());
}
static std::vector<std::wstring> dropNames(HDROP h) { std::vector<std::wstring> v; for (UINT i = 0, n = DragQueryFileW(h, ~0u, nullptr, 0); i < n; i++) { std::wstring s(DragQueryFileW(h, i, nullptr, 0) + 1, 0); s.resize(DragQueryFileW(h, i, &s[0], (UINT)s.size())); v.push_back(s); } return v; }
static int rowAt(POINT p) { if (WindowFromPoint(p) != hList) return -1; ScreenToClient(hList, &p); LVHITTESTINFO t{}; t.pt = p; int row = ListView_HitTest(hList, &t); if (row < 0) return -1; LVITEMW i{}; i.mask = LVIF_PARAM; i.iItem = row; SendMessageW(hList, LVM_GETITEMW, 0, (LPARAM)&i); return i.lParam < 0 || A.items[i.lParam].isDir() ? row : -1; }   // only folders count
static void onDrop(std::vector<std::wstring> v, POINT p) {
    if (v.empty()) return; int row = A.open ? rowAt(p) : -1; unsigned dir = curDir(); bool onFolder = false; std::string into;
    if (row >= 0 && A.open) { LVITEMW i{}; i.mask = LVIF_PARAM; i.iItem = row; SendMessageW(hList, LVM_GETITEMW, 0, (LPARAM)&i); if (i.lParam < 0 && !A.cwd.empty()) { dir = A.cwd.size() > 1 ? A.cwd[A.cwd.size() - 2].cluster : 0; onFolder = true; into = here(""); into.pop_back(); into.resize(into.rfind('\\') + 1); } else if (i.lParam >= 0 && A.items[i.lParam].isDir()) { dir = A.items[i.lParam].cluster; onFolder = true; into = here(A.items[i.lParam].name) + "\\"; } }
    if (dragging) { if (!onFolder) return; auto s = selected(); int follow = 0; if (change(L"moving files", [&] { for (auto& e : s) if (!(e.isDir() && e.cluster == dir)) A.disk.move(e, dir); for (auto& e : s) if (!(e.isDir() && e.cluster == dir)) follow += menuFollow(A.disk, here(e.name), into + e.name); })) { refresh(); status(follow ? L"Moved. The boot menu on this disk starts it from its new place." : L"Moved."); } return; }
    SetForegroundWindow(hMain); std::wstring x = wext(v[0]); bool image = v.size() == 1 && (x == L"ST" || x == L"MSA" || x == L"STX" || x == L"DIM");
    if (v.size() == 1 && (x == L"ZIP" || x == L"LZH" || x == L"LHA" || x == L"GZ")) { if (!A.open) image = true; else try { Bytes b = readFile(v[0]); if (isArchive(b, "")) for (auto& i : openArchive(b)) { std::string e = extOf(i.name); if (e == "ST" || e == "MSA" || e == "STX") image = true; } } catch (Err&) {} }
    if (image) openPath(v[0]); else if (!A.open) errorBox(hMain, "Open or create a disk first, then drop files on it."); else addPaths(v, dir);
}

// ------------------------------------------------------------ commands on files
static bool one(DirEnt& e, bool file = true) { auto v = selected(); if (v.size() != 1 || (file && v[0].isDir())) { status(file ? L"Select one file first." : L"Select one item first."); MessageBeep(0); return false; } e = v[0]; return true; }
static void replaceFile(const DirEnt& e, const Bytes& b, const std::wstring& what) { uint16_t d, t; nowSt(d, t); if (change(what, [&] { A.disk.write(curDir(), e.name, b, d, t, e.attr); })) refresh(e.name); }
static void doView() {
    if (!needDos()) return; DirEnt e; if (!one(e)) return;
    try {
        Bytes b = A.disk.read(e); std::wstring n = stW(e.name); Pic p = loadPicture(b, extOf(e.name)); if (p.ok()) { pictureWin(hMain, n + L" - " + wide(p.info), p); return; }
        if (b.size() && isProgram(b)) { std::wstring t = stW(programListing(b, 200000)); editTextWin(hMain, n + L" - 68000 code", b, true, &t); return; }
        if (looksText(b)) editTextWin(hMain, n, b, true); else editHexWin(hMain, n, b, true);
    } catch (Err& x) { errorBox(hMain, x.what()); }
}
static void doEdit(bool hex) {
    if (!needDos()) return; DirEnt e; if (!one(e)) return;
    try { Bytes b = A.disk.read(e), o = b; bool r = !hex && looksText(b) ? editTextWin(hMain, stW(e.name) + L" - Edit text", b, false) : editHexWin(hMain, stW(e.name) + L" - Edit hex", b, false); if (r && b != o) { replaceFile(e, b, L"editing " + stW(e.name)); status(L"Changed " + stW(e.name) + L". Use Save to write the disk image."); } } catch (Err& x) { errorBox(hMain, x.what()); }
}
static void doDelete() { if (!needDos()) return; auto v = selected(); if (v.empty()) return; bool f = false; for (auto& e : v) f |= e.isDir(); std::wstring m = v.size() == 1 ? L"Delete " + stW(v[0].name) : wfmt(L"Delete these %d items", (int)v.size()); if (f) m += L" and everything inside"; if (ask(hMain, m + L"?", MB_YESNO | MB_ICONQUESTION) != IDYES) return; if (change(L"deleting", [&] { for (auto& e : v) A.disk.remove(e); })) { refresh(); status(L"Deleted. Use Undo to get it back."); } }
static void doRename() { int i = ListView_GetNextItem(hList, -1, LVNI_SELECTED); if (i >= 0) { SetFocus(hList); SendMessageW(hList, LVM_EDITLABELW, i, 0); } }
static void doMkdir(bool text) { if (!needDos()) return; std::wstring n = text ? L"README.TXT" : L"NEWDIR"; if (!inputDlg(hMain, text ? L"New text file" : L"New folder", L"Name (8 letters, a dot, 3 letters):", n, 12)) return; std::string s = upper(wSt(n)); uint16_t d, t; nowSt(d, t); DirEnt e; if (text && A.disk.find(curDir(), s, e)) { errorBox(hMain, s + " already exists."); return; } if (change(text ? L"new file" : L"new folder", [&] { if (text) A.disk.write(curDir(), s, Bytes(), d, t); else A.disk.mkdir(curDir(), s, d, t); })) { refresh(s); if (text) doEdit(false); } }
static void doAttr() { if (!needDos()) return; auto v = selected(); if (v.empty()) return; static const int bit[] = { 1, 2, 4 }; int s[3]; for (int i = 0; i < 3; i++) { int n = 0; for (auto& e : v) n += (e.attr & bit[i]) != 0; s[i] = !n ? 0 : n == (int)v.size() ? 1 : 2; } if (!attrDlg(hMain, s)) return; if (change(L"attributes", [&] { for (auto& e : v) { int a = e.attr; for (int i = 0; i < 3; i++) if (s[i] == 1) a |= bit[i]; else if (!s[i]) a &= ~bit[i]; A.disk.setAttr(e, a); } })) refresh(v[0].name); }
static void crunchOne(int how, bool pack) {
    if (!needDos()) return; DirEnt e; if (!one(e)) return; if (how == 2 && !findExe(S.upx, L"Where is upx.exe?")) return;
    try { Bytes b = A.disk.read(e), r; SetCursor(LoadCursor(nullptr, IDC_WAIT)); if (extOf(e.name) == "ACC" && pack) throw Err("Desk accessories cannot be crunched."); r = how == 2 ? upx(b, pack) : pack ? crunchProgram(b) : uncrunchProgram(b); replaceFile(e, r, pack ? L"crunching" : L"uncrunching"); status(stW(e.name) + L": " + commas(b.size()) + L" -> " + commas(r.size()) + L" bytes"); } catch (Err& x) { errorBox(hMain, x.what()); }
}
static void crunchSel(int how) {      // every selected program, as one undo step
    if (!needDos()) return; std::vector<DirEnt> v; for (auto& e : selected()) if (!e.isDir() && isPrgName(e.name)) v.push_back(e);
    if (v.empty()) { errorBox(hMain, "Select a program first. PRG, TOS, TTP, APP and GTP files can be crunched."); return; } if (how == 2 && !findExe(S.upx, L"Where is upx.exe?")) return;
    int ok = 0; unsigned long was = 0, now = 0; std::string bad; HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    bool done = change(L"crunching", [&] { for (auto& e : v) try { Bytes b = A.disk.read(e), o; std::string why; if (!canCrunch(b, why)) throw Err("It cannot be crunched: " + why + "."); o = how == 2 ? upx(b, true) : crunchProgram(b); if (o.size() >= b.size()) throw Err("It does not get any smaller."); A.disk.write(curDir(), e.name, o, e.date, e.time, e.attr); ok++; was += b.size(); now += o.size(); } catch (Err& x) { bad += e.name + ": " + x.what() + "\r\n"; } });
    SetCursor(old); if (!done) return; if (ok) { refresh(v[0].name); status((v.size() == 1 ? stW(v[0].name) : wfmt(L"Crunched %d program(s)", ok)) + L": " + commas(was) + L" -> " + commas(now) + L" bytes"); }
    if (!bad.empty()) { if (v.size() == 1) errorBox(hMain, bad); else reportDlg(hMain, L"Not crunched", stW(bad), false); }
}
static void doDisasm() { if (!needDos()) return; DirEnt e; if (!one(e)) return; try { Bytes b = A.disk.read(e); std::wstring t = stW(b.size() && isProgram(b) ? programListing(b, 200000) : listing68k(b.data(), b.size(), 0, 200000)); editTextWin(hMain, stW(e.name) + L" - 68000 code", b, true, &t); } catch (Err& x) { errorBox(hMain, x.what()); } }
static void doPackData() {      // Pack-Ice, for the data files of programs that know it
    if (!needDos()) return; std::vector<DirEnt> v; for (auto& e : selected()) if (!e.isDir()) v.push_back(e); if (v.empty()) { errorBox(hMain, "Select one or more files first."); return; }
    if (ask(hMain, L"Pack " + (v.size() == 1 ? stW(v[0].name) : wfmt(L"these %d files", (int)v.size())) + L" as Pack-Ice?\n\nOnly programs that know Pack-Ice can use a packed file. Unpack makes it normal again. For programs, use Crunch.", MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return;
    int ok = 0; unsigned long was = 0, now = 0; std::string bad; HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    bool done = change(L"packing data", [&] { for (auto& e : v) try { Bytes b = A.disk.read(e), o; Packed k; if (b.size() > 28 && be16(&b[0]) == 0x601A) throw Err("This is a program. Use Crunch."); if (findPacked(b, k) || isArchive(b, "")) throw Err("It is packed already."); o = packData(b); A.disk.write(curDir(), e.name, o, e.date, e.time, e.attr); ok++; was += b.size(); now += o.size(); } catch (Err& x) { bad += e.name + ": " + x.what() + "\r\n"; } });
    SetCursor(old); if (!done) return; if (ok) { refresh(v[0].name); status((v.size() == 1 ? stW(v[0].name) : wfmt(L"Packed %d file(s)", ok)) + L": " + commas(was) + L" -> " + commas(now) + L" bytes"); } if (!bad.empty()) { if (v.size() == 1) errorBox(hMain, bad); else reportDlg(hMain, L"Not packed", stW(bad), false); }
}
static void doZip() {
    if (!needDos()) return; auto v = selected(); if (v.empty()) { errorBox(hMain, "Select the files and folders for the ZIP first."); return; } std::string made; bool ok = false; Disk d = A.disk; try { ok = zipWindow(*winHost(hMain), d, curDir(), v, made); } catch (Err& x) { errorBox(hMain, x.what()); return; }
    if (!ok) return; if (d.img != A.disk.img) { change(L"making a ZIP", [&] { A.disk.img = d.img; A.disk.mount(); }); refresh(made); status(stW(made) + L" is on the disk."); } else status(L"Saved " + wide(made));
}
static void doBootMenu() { if (!needDos()) return; Disk d = A.disk; try { if (!bootMenuMaker(*winHost(hMain), d)) return; } catch (Err& x) { errorBox(hMain, x.what()); return; } A.cwd.clear(); if (change(L"the boot menu", [&] { A.disk.img = d.img; A.disk.mount(); })) { refresh("AUTO"); status(L"The boot menu is on the disk. Save the disk, or press Test to try it."); } }
static void doUnpack() {
    if (!needDos()) return; DirEnt e; if (!one(e)) return;
    try {
        Bytes b = A.disk.read(e); std::string k;
        if (isArchive(b, "", &k)) { auto v = openArchive(b); std::string dn = e.name.substr(0, e.name.find('.')); int r = ask(hMain, stW(e.name) + wfmt(L" holds %d item(s).\n\nUnpack into a new folder?\n\nYes: into the folder %ls.   No: right here.", (int)v.size(), stW(dn).c_str()), MB_YESNOCANCEL | MB_ICONQUESTION); if (r == IDCANCEL) return; Adder a; if (change(L"unpacking " + stW(e.name), [&] { unsigned d = curDir(); uint16_t dt, tm; nowSt(dt, tm); if (r == IDYES) { dn = uniqueName(A.disk, d, dn); d = A.disk.mkdir(d, dn, dt, tm); } addArc(a, d, v); if (r == IDYES) a.last = dn; })) finishAdd(a); return; }
        if (isCrunched(b)) { crunchOne(1, false); return; }
        Packed p; if (findPacked(b, p)) {
            Bytes o = unpack(b, p); bool prg = isProgram(o); std::wstring m = stW(e.name) + L"\nPacked with " + wide(p.name) + L"\n" + commas(b.size()) + L" -> " + commas(o.size()) + L" bytes\n\n";
            if (p.offset && !prg) { m += L"This is a self-unpacking program. What is inside is not a complete program file, so it will be saved next to it as raw data."; if (ask(hMain, m, MB_OKCANCEL | MB_ICONINFORMATION) != IDOK) return; std::string n = uniqueName(A.disk, curDir(), e.name.substr(0, e.name.find('.')) + ".BIN"); uint16_t d, t; nowSt(d, t); if (change(L"unpacking", [&] { A.disk.write(curDir(), n, o, d, t); })) refresh(n); return; }
            int r = ask(hMain, m + L"Replace the packed file?\n\nYes: replace it.   No: keep both.", MB_YESNOCANCEL | MB_ICONQUESTION); if (r == IDCANCEL) return; uint16_t d, t; nowSt(d, t); std::string n = r == IDYES ? e.name : uniqueName(A.disk, curDir(), e.name); if (change(L"unpacking", [&] { A.disk.write(curDir(), n, o, d, t); })) { refresh(n); status(stW(n) + L" unpacked, " + commas(o.size()) + L" bytes"); } return;
        }
        std::string h = packerHint(b); if (h == "UPX") { crunchOne(2, false); return; }
        errorBox(hMain, h.empty() ? e.name + " is not packed in a way this program knows.\n\nIt unpacks ZIP, LZH, Pack-Ice, JAM, Rob Northen, PowerPacker, UPX and others." : e.name + " looks like it is packed with " + h + ", which cannot be unpacked here.");
    } catch (Err& x) { errorBox(hMain, x.what()); }
}
static void pastePicture() { addPicture(true); }
static void doSavePng() { DirEnt e; if (!needDos() || !one(e)) return; try { if (Sound w = loadSound(A.disk.read(e), extOf(e.name)); w.ok()) { std::wstring f = winName(e.name.substr(0, e.name.find('.'))) + L".wav"; if (saveDlg(hMain, L"Save as WAV", L"WAV sound (*.wav)\0*.wav\0", f, nullptr, L"wav")) { writeFile(f, makeWav(w)); status(L"Saved " + f); } return; } Pic p = loadPicture(A.disk.read(e), extOf(e.name)); if (!p.ok()) { errorBox(hMain, e.name + " is not a picture or sound this program can read."); return; } std::wstring f = winName(e.name.substr(0, e.name.find('.'))) + L".png"; if (saveDlg(hMain, L"Save as PNG", L"PNG picture (*.png)\0*.png\0", f, nullptr, L"png")) { if (savePng(p, f)) status(L"Saved " + f); else errorBox(hMain, "The PNG could not be written."); } } catch (Err& x) { errorBox(hMain, x.what()); } }
static void doAutorun() {
    if (!needDos()) return; DirEnt e; if (!one(e)) return; std::string x = extOf(e.name); if (x != "PRG" && x != "TOS" && x != "APP" && x != "TTP" && x != "GTP") { errorBox(hMain, "Select a program (PRG, TOS or APP) first."); return; }
    int r = autorunDlg(hMain, stW(e.name), x == "APP" || x == "GTP"); if (!r) return; uint16_t d, t; nowSt(d, t);
    try {
        Bytes b = A.disk.read(e);
        if (r == 1) { std::string n = e.name.substr(0, e.name.find('.')) + ".PRG"; if (change(L"start at boot", [&] { DirEnt a; unsigned c = A.disk.find(0, "AUTO", a) && a.isDir() ? a.cluster : A.disk.mkdir(0, "AUTO", d, t); A.disk.write(c, n, b, d, t); })) { refresh(e.name); status(L"Copied to AUTO\\" + stW(n) + L". The ST runs it when it starts."); } return; }
        std::string path = "A:\\"; for (auto& p : A.cwd) path += p.name + "\\"; path += e.name;
        std::string z = "#Z " + std::string(x == "TOS" || x == "TTP" ? "00 " : "01 ") + path + "@ \r\n", inf; DirEnt o; bool had = A.disk.find(0, "DESKTOP.INF", o);
        if (had) { Bytes q = A.disk.read(o); std::string s(q.begin(), q.end()), l; for (size_t i = 0; i <= s.size(); i++) if (i == s.size() || s[i] == '\n') { if (!l.empty() && l.back() == '\r') l.pop_back(); if (l.rfind("#Z", 0) && (!l.empty() || i < s.size())) inf += l + (l == "\x1A" ? "" : "\r\n"); l.clear(); } else l += s[i]; }
        else inf = "#a000000\r\n#b000000\r\n#c7770007000600070055200505552220770557075055507703111103\r\n#d                                             \r\n#E 98 01 \r\n#W 00 00 02 06 26 0C 00 @\r\n#W 00 00 02 08 26 0C 00 @\r\n#W 00 00 02 0A 26 0C 00 @\r\n#W 00 00 02 0D 26 0C 00 @\r\n#M 00 00 00 FF A FLOPPY DISK@ @ \r\n#M 01 00 00 FF B FLOPPY DISK@ @ \r\n#T 00 03 02 FF   TRASH@ @ \r\n#F FF 04   @ *.*@ \r\n#D FF 01   @ *.*@ \r\n#G 03 FF   *.APP@ @ \r\n#G 03 FF   *.PRG@ @ \r\n#P 03 FF   *.TTP@ @ \r\n#F 03 04   *.TOS@ @ \r\n";
        inf = z + inf; if (change(L"start at boot", [&] { A.disk.write(0, "DESKTOP.INF", Bytes(inf.begin(), inf.end()), d, t); })) { refresh(e.name); status(L"DESKTOP.INF now starts " + stW(path) + L" on TOS 1.04 or newer."); }
    } catch (Err& q) { errorBox(hMain, q.what()); }
}

// ------------------------------------------------------------ disk commands
static void doCheck() {
    if (!needDisk()) return; auto show = [&](bool rep) { CheckReport r = A.disk.check(); std::wstring s; for (auto& l : r.lines) s += stW(l) + L"\r\n"; s += r.problems ? wfmt(L"\r\n%d problem(s) found.", r.problems) : L"\r\nNo problems found."; if (r.repairable) s += L"\r\n\r\nRepair frees the lost clusters and makes both FAT copies match. It does not change any file. Undo reverses it."; else if (r.crossLinked) s += L"\r\n\r\nFiles that share clusters need sorting out by hand: extract them, delete them and add the good one back."; return reportDlg(hMain, L"Check disk - " + A.title, s, rep && r.repairable); };
    if (show(true) && change(L"repairing the disk", [&] { A.disk.repair(); })) { refresh(); show(false); }
}
static void doProps() {
    if (!needDisk()) return; Disk& d = A.disk; int files = 0, dirs = 0; d.walk(0, "", [&](const std::string&, const DirEnt& e) { e.isDir() ? dirs++ : files++; });
    std::wstring s = L"File:\t\t" + (A.path.empty() ? A.title + L" (not saved yet)" : A.path) + L"\r\n" + wfmt(L"Layout:\t\t%d tracks, %d side(s), %d sectors\r\nSize:\t\t%ls bytes\r\nBoot sector:\t%ls\r\n", d.geo.tracks, d.geo.sides, d.geo.spt, commas(d.img.size()).c_str(), d.bootExecutable() ? L"bootable" : L"not bootable");
    if (d.dos) s += L"Label:\t\t" + (d.label().empty() ? L"(none)" : stW(d.label())) + wfmt(L"\r\nFiles:\t\t%d, in %d folder(s)\r\nFree:\t\t%ls of %ls bytes\r\nCluster:\t\t%u bytes\r\nMain folder:\t%u entries at most", files, dirs, commas(d.freeBytes()).c_str(), commas(d.totalBytes()).c_str(), d.clusterBytes(), d.rootEnts); else s += L"\r\nNo GEMDOS file system. The disk loads its data straight from sectors, or it is not formatted.";
    try { s += L"\r\n\r\nAs .MSA:\t\t" + commas(d.saveMSA().size()) + L" bytes"; } catch (Err&) {} if (!d.note.empty()) s += L"\r\n\r\n" + wide(d.note); reportDlg(hMain, L"Disk information", s, false);
}
static void doRebuild(int i) { if (!needDos() || i < 0 || i >= NFORMATS) return; std::wstring w = A.disk.bootExecutable() ? L"\n\nThis disk has its own boot code, which will not be copied. A game that starts from it may not work on the new disk." : L""; if (ask(hMain, L"Copy all files onto a new disk of this size?\n\n" + std::wstring(FORMATS[i].name) + L"\n\nThe files end up in one piece each. The original image file is not touched; the new disk is saved under a name you choose." + w, MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return; try { Disk d = A.disk.rebuild(FORMATS[i].g); if (!okToLose()) return; std::wstring t = A.title; size_t k = t.rfind(L'.'); t.insert(k == std::wstring::npos ? t.size() : k, L"_new"); setDisk(std::move(d), L"", t, true); status(L"All files were copied to the new disk. Use Save to name it."); } catch (Err& e) { errorBox(hMain, e.what()); } }
static void doTest() {
    if (!needDisk()) return; std::wstring& exe = S.useSteem ? S.steem : S.hatari;
    if (S.hatari.empty() && S.steem.empty()) { if (!settingsDlg(hMain)) return; } if (!findExe(S.useSteem ? S.steem : S.hatari, S.useSteem ? L"Where is STEEM?" : L"Where is hatari.exe?")) return;
    try { std::wstring f = tempDir(L"test") + L"\\TEST.ST"; writeFile(f, A.disk.saveST()); std::wstring c = L"\"" + exe + L"\" " + (S.useSteem ? L"" : L"--disk-a ") + L"\"" + f + L"\"", dir = exe.substr(0, exe.size() - baseName(exe).size()); STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi; if (!CreateProcessW(nullptr, &c[0], nullptr, nullptr, FALSE, 0, nullptr, dir.empty() ? nullptr : dir.c_str(), &si, &pi)) throw Err("The emulator would not start. Check Tools, Settings."); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); status(L"Started " + baseName(exe) + L" with a copy of the disk. Nothing the emulator writes comes back here."); } catch (Err& e) { errorBox(hMain, e.what()); }
}
static const wchar_t* KEYS =
    L"Getting files in and out\r\n"
    L"  Drag files or folders from Windows onto the list to add them.\r\n  Drag files out of the list to copy them to Windows.\r\n  Ctrl+C and Ctrl+V work with Windows and between two ST Disk Managers.\r\n  Drag onto a folder in the list to move files into it.\r\n  Names are changed to 8.3 capitals. Long names that clash get _1, _2...\r\n  ZIP and LZH files can be unpacked straight onto the disk.\r\n  Drop a PC picture (JPG, PNG...) to turn it into an ST picture.\r\n  Right-click the list to choose if it asks each time.\r\n\r\n"
    L"Disk images\r\n  Opens .ST, .MSA, .DIM and .STX, also inside ZIP. Saves .ST and .MSA.\r\n  Nothing is written until you press Save. The first Save keeps a .bak copy.\r\n  Undo goes back 30 steps.\r\n  Programs can be crunched as you add them. Right-click for the choice.\r\n  Right-click programs on the disk to crunch them too; you can select several.\r\n  Drop an image on the program or its window to open it.\r\n\r\n"
    L"More tools\r\n  Disk, Boot menu maker makes a menu that starts the games on the disk,\r\n  with a live preview. Open it again later to change the menu.\r\n  Disk, Check for viruses looks at the boot sector. It is also checked when\r\n  you open a disk.\r\n  Floppy, Read many floppies saves one disk after the other.\r\n\r\n"
    L"Keys\r\n  Enter\tOpen a folder, or view a file\r\n  Backspace\tGo up a folder\r\n  F2\tRename\r\n  F3\tView\r\n  F4\tEdit (text or hex)\r\n  F5\tTest in the emulator\r\n  F6, Ctrl+U\tUnpack\r\n  F7\tNew folder\r\n  Ctrl+E\tExtract the selected files\r\n  Ctrl+Shift+E\tExtract all files\r\n  Ins\tAdd files\r\n  Shift+Ins\tAdd a folder\r\n  Ctrl+D\tDisassemble\r\n  Alt+Enter\tAttributes\r\n  Del\tDelete\r\n  Ctrl+Z, Ctrl+Y\tUndo, redo\r\n  Ctrl+B\tBoot sector\r\n  Ctrl+M\tBoot menu maker\r\n  Ctrl+P\tConvert picture to ST format\r\n\r\n"
    L"In the hex and text editors\r\n  Ctrl+F finds, F3 finds the next one, Ctrl+S saves, Esc closes.\r\n  In hex, Tab switches between numbers and letters. Start a search with $ for hex, like $4E 75.";

// ------------------------------------------------------------ preview pane
static int tab() { return TabCtrl_GetCurSel(hTabs); }
static void showPreview() {
    int t = tab(); bool pic = P.valid && P.pic.ok() && t == 0; ShowWindow(hPic, pic ? SW_SHOW : SW_HIDE); ShowWindow(hHex, !pic && P.valid && t == 1 ? SW_SHOW : SW_HIDE); ShowWindow(hText, !pic && !(P.valid && t) ? SW_SHOW : SW_HIDE); ShowWindow(hCode, P.valid && t == 2 ? SW_SHOW : SW_HIDE); ShowWindow(hPlay, P.valid && P.snd.ok() ? SW_SHOW : SW_HIDE);
    if (pic) { InvalidateRect(hPic, nullptr, FALSE); return; } if (P.valid && t == 1) { setHexData(hHex, P.data); return; }
    std::wstring s; const Bytes& b = P.data;
    if (!P.valid) { if (!A.open) s = L"Open a disk, or drop one here.\r\n\r\n.ST, .MSA, .DIM and .STX images all open, also inside a ZIP."; else if (!A.disk.dos) s = L"This disk has no files that TOS can see. Many games load straight from sectors.\r\n\r\nBoot shows its boot code. Edit sectors in the Disk menu shows the raw data."; else s = L"Select a file to see it here."; }
    else if (t == 2) { if (isProgram(b)) s = stW(programListing(b, 3000)); else s = stW(listing68k(b.data(), std::min<size_t>(b.size(), 32768), 0, 3000)); }
    else if (P.snd.ok()) s = wide(P.snd.info) + L"\r\n\r\nPress Play to hear it."; else if (b.size() && isProgram(b)) { std::string h = packerHint(b); Packed k; s = stW(programInfo(b)) + L"\r\n"; if (isCrunched(b)) s += L"Crunched with ST Disk Manager, " + commas(uncrunchProgram(b).size()) + L" bytes when unpacked. Unpack restores it.\r\n"; else if (findPacked(b, k)) s += L"Packed with " + wide(k.name) + L". Unpack opens it.\r\n"; else if (!h.empty()) s += L"Packed with " + stW(h) + (h == "UPX" ? L". Unpack opens it with UPX.\r\n" : L".\r\n"); s += L"\r\nText found inside:\r\n\r\n"; std::string run; int n = 0; for (size_t i = 28; i <= b.size() && n < 400; i++) { uint8_t c = i < b.size() ? b[i] : 0; if (c >= 32 && c < 127) run += c; else { int l = 0; for (char q : run) l += isalpha((uint8_t)q) || q == ' '; if (run.size() >= 6 && l * 10 >= (int)run.size() * 7) { s += stW(run) + L"\r\n"; n++; } run.clear(); } } }
    else if (std::string k; isArchive(b, "", &k)) { s = wide(k) + L"\r\n\r\n"; try { for (auto& i : openArchive(b)) s += stW(i.name) + (i.dir ? L"\\" : L"   " + commas(i.data.size())) + L"\r\n"; } catch (Err& e) { s += wide(e.what()); } }
    else if (looksText(b)) s = textForView(b, 65536); else { Packed k; if (findPacked(b, k)) s = L"Packed with " + wide(k.name) + L", " + commas(k.rawSize) + L" bytes when unpacked.\r\n\r\nPress Unpack to unpack it."; else { std::string h = packerHint(b); s = h.empty() ? L"Data file. The Hex tab shows what is in it." : L"Packed with " + stW(h) + L"."; } }
    SetWindowTextW(P.valid && t == 2 ? hCode : hText, s.c_str());
}
static void loadPreview() {
    if (P.bmp) DeleteObject(P.bmp); PlaySoundW(nullptr, nullptr, 0); P.valid = false; P.bmp = nullptr; P.pic = Pic(); P.snd = Sound(); P.data.clear(); P.head.clear(); P.info.clear();
    auto v = A.open ? selected() : std::vector<DirEnt>();
    if (v.size() == 1) {
        DirEnt& e = v[0]; P.e = e; P.head = stW(e.name); P.kind = e.isDir() ? K_FOLDER : kindFromName(e.name);
        if (e.isDir()) { int n = 0; uint32_t z = 0; if (e.cluster >= 2) A.disk.walk(e.cluster, "", [&](const std::string&, const DirEnt& x) { if (!x.isDir()) { n++; z += x.size; } }); P.info = wfmt(L"Folder with %d file(s), ", n) + commas(z) + L" bytes"; }
        else try { P.data = A.disk.read(e); P.valid = true; P.pic = loadPicture(P.data, extOf(e.name)); if (P.pic.ok()) { P.bmp = picBitmap(P.pic); P.kind = K_PIC; } else P.snd = loadSound(P.data, extOf(e.name)); if (P.snd.ok()) P.kind = K_SOUND; P.info = commas(e.size) + L" bytes   " + (P.pic.ok() ? wide(P.pic.info) : std::wstring(kindLabel(e.name, P.kind))); } catch (Err& x) { P.info = wide(x.what()); }
    } else if (v.size() > 1) { uint32_t z = 0; for (auto& e : v) z += e.size; P.head = wfmt(L"%d items selected", (int)v.size()); P.info = commas(z) + L" bytes"; P.kind = K_DATA; }
    else if (A.open) { P.head = A.disk.dos && !A.disk.label().empty() ? stW(A.disk.label()) : A.title; P.info = wfmt(L"%d tracks, %d side(s), %d sectors%ls", A.disk.geo.tracks, A.disk.geo.sides, A.disk.geo.spt, A.disk.bootExecutable() ? L", bootable" : L""); P.kind = K_UP; }
    InvalidateRect(hPrev, nullptr, TRUE); showPreview(); InvalidateRect(hBar, nullptr, FALSE); InvalidateRect(hStat, nullptr, FALSE);
}
static Bytes playing;
static LRESULT CALLBACK prevProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_SIZE: { int W = LOWORD(l), H = HIWORD(l), y = sc(54); MoveWindow(hTabs, sc(8), y, W - sc(16), sc(25), TRUE); MoveWindow(hPlay, W - sc(78), sc(13), sc(68), sc(26), TRUE); y += sc(25); for (HWND c : { hText, hCode, hHex, hPic }) MoveWindow(c, 0, y, W, H - y, TRUE); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_NOTIFY: if (((NMHDR*)l)->code == TCN_SELCHANGE) showPreview(); return 0;
    case WM_COMMAND: if ((HWND)l == hPlay && P.snd.ok()) { PlaySoundW(nullptr, nullptr, 0); playing = makeWav(P.snd); PlaySoundW((LPCWSTR)playing.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT); } return 0;
    case WM_CTLCOLORSTATIC: if ((HWND)l == hText || (HWND)l == hCode) { SetBkColor((HDC)w, GetSysColor(COLOR_WINDOW)); return (LRESULT)GetSysColorBrush(COLOR_WINDOW); } break;
    case WM_DRAWITEM: { auto* i = (DRAWITEMSTRUCT*)l; if (i->hwndItem == hPic) { RECT r = i->rcItem; InflateRect(&r, -1, -1); paintPic(i->hDC, r, P.pic, P.bmp, RGB(24, 26, 30), false); } return TRUE; }
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r); r.bottom = sc(79); FillRect(dc, &r, GetSysColorBrush(COLOR_BTNFACE)); if (!P.head.empty()) { { Graphics g(dc); drawArt(g, P.kind == K_UP ? A_DISK : artFor(P.kind), sc(9), sc(9), sc(34)); } SetBkMode(dc, TRANSPARENT); HGDIOBJ o = SelectObject(dc, boldFont); SetTextColor(dc, RGB(28, 36, 44)); RECT t{ sc(52), sc(7), r.right - (P.snd.ok() ? sc(84) : sc(6)), sc(30) }; DrawTextW(dc, P.head.c_str(), -1, &t, DT_SINGLELINE | DT_END_ELLIPSIS | DT_VCENTER | DT_NOPREFIX); SelectObject(dc, uiFont); SetTextColor(dc, RGB(85, 96, 108)); t.top = sc(29); t.bottom = sc(48); DrawTextW(dc, P.info.c_str(), -1, &t, DT_SINGLELINE | DT_END_ELLIPSIS | DT_VCENTER | DT_NOPREFIX); SelectObject(dc, o); }
        EndPaint(h, &ps); return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}

// ------------------------------------------------------------ toolbar
struct Btn { Art a; const wchar_t* t; int id; int need; bool gap; const wchar_t* hint; };   // need: 0 none, 1 disk, 2 files, 3 one file, 4 selection
static const Btn BTN[] = {
    { A_NEW, L"New", CM_NEW, 0, false, L"Create an empty disk" }, { A_OPEN, L"Open", CM_OPEN, 0, false, L"Open an ST, MSA, DIM or STX disk image" }, { A_SAVE, L"Save", CM_SAVE, 1, false, L"Save the disk image" }, { A_FLOPPY, L"Floppy", CM_FLOPPY, 0, false, L"Read or write a real floppy with a Greaseweazle" },
    { A_ADD, L"Add", CM_ADD, 2, true, L"Copy files from Windows onto the disk" }, { A_ADDDIR, L"Add folder", CM_ADDFOLDER, 2, false, L"Copy a whole folder from Windows onto the disk" }, { A_EXTRACT, L"Extract", CM_EXTRACT, 4, false, L"Copy the selected files to Windows" }, { A_FOLDER, L"New folder", CM_NEWFOLDER, 2, false, L"Make an empty folder on the disk" }, { A_DELETE, L"Delete", CM_DELETE, 4, false, L"Delete the selected files" },
    { A_VIEW, L"View", CM_VIEW, 3, true, L"Look at the file in its own window" }, { A_EDIT, L"Edit", CM_EDIT, 3, false, L"Change the file as text or hex" }, { A_UNPACK, L"Unpack", CM_UNPACK, 3, false, L"Unpack a crunched file or an archive" }, { A_PICTURE, L"Picture", CM_PICTURE, 2, false, L"Convert a PC picture to ST format and put it on the disk" },
    { A_BOOT, L"Boot", CM_BOOT, 1, true, L"Look at the boot sector, or add a boot message" }, { A_MENU, L"Boot menu", CM_BOOTMENU, 2, false, L"Make a menu that starts the games on this disk" }, { A_CHECK, L"Check", CM_CHECK, 1, false, L"Look for errors on the disk" }, { A_TEST, L"Test", CM_TEST, 1, false, L"Start the disk in Hatari or STEEM" },
};
static int hot = -1, down = -1;
static RECT btnRect(int i) { RECT c; GetClientRect(hBar, &c); int n = sizeof BTN / sizeof *BTN, gaps = 3 * sc(13), w = std::min((int)(c.right - sc(12) - gaps) / n, sc(66)), x = sc(6); for (int k = 0; k <= i; k++) { if (BTN[k].gap) x += sc(13); if (k < i) x += w; } return { x, sc(4), x + w, c.bottom - sc(5) }; }
static bool btnOn(const Btn& b) { if (!b.need) return true; if (!A.open) return false; if (b.need == 1) return true; if (!A.disk.dos) return false; if (b.need == 2) return true; auto v = selected(); return b.need == 4 ? !v.empty() : v.size() == 1 && !v[0].isDir(); }
static void floppyMenu() { HMENU b = GetMenu(hMain); RECT r{}; for (int i = 0; i < (int)(sizeof BTN / sizeof *BTN); i++) if (BTN[i].id == CM_FLOPPY) r = btnRect(i); MapWindowPoints(hBar, nullptr, (POINT*)&r, 2); for (int i = 0; i < GetMenuItemCount(b); i++) if (HMENU q = GetSubMenu(b, i); q && GetMenuItemID(q, 0) == CM_FL_READ) TrackPopupMenu(q, 0, r.left, r.bottom, 0, hMain, nullptr); }
static LRESULT CALLBACK barProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    int n = sizeof BTN / sizeof *BTN; auto hit = [&] { POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; for (int i = 0; i < n; i++) { RECT r = btnRect(i); if (PtInRect(&r, p)) return i; } return -1; };
    switch (m) {
    case WM_ERASEBKGND: return 1; case WM_SIZE: InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_MOUSEMOVE: { int k = hit(); if (k != hot) { hot = k; if (k >= 0) status(BTN[k].hint); else status(L""); InvalidateRect(h, nullptr, FALSE); TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); } return 0; }
    case WM_MOUSELEAVE: hot = -1; status(L""); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: down = hit(); if (down >= 0 && !btnOn(BTN[down])) down = -1; SetCapture(h); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: { int d = down; down = -1; ReleaseCapture(); InvalidateRect(h, nullptr, FALSE); if (d >= 0 && d == hit()) PostMessageW(hMain, WM_COMMAND, BTN[d].id, 0); return 0; }
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC wd = BeginPaint(h, &ps); RECT c; GetClientRect(h, &c); HDC dc = CreateCompatibleDC(wd); HBITMAP bm = CreateCompatibleBitmap(wd, c.right, c.bottom); HGDIOBJ ob = SelectObject(dc, bm), of = SelectObject(dc, smallFont); SetBkMode(dc, TRANSPARENT);
        { Graphics g(dc); LinearGradientBrush bg(Point(0, 0), Point(0, c.bottom), Color(252, 253, 253), Color(232, 238, 235)); g.FillRectangle(&bg, 0, 0, (INT)c.right, (INT)c.bottom); SolidBrush ln(Color(38, 120, 86)); g.FillRectangle(&ln, 0, (INT)c.bottom - sc(2), (INT)c.right, sc(2)); g.SetSmoothingMode(SmoothingModeAntiAlias);
          for (int i = 0; i < n; i++) { RECT r = btnRect(i); bool on = btnOn(BTN[i]); if (BTN[i].gap) { Pen p(Color(200, 210, 206)); g.DrawLine(&p, (INT)r.left - sc(7), (INT)r.top + sc(5), (INT)r.left - sc(7), (INT)r.bottom - sc(5)); } if (on && (i == hot || i == down)) { SolidBrush b(i == down ? Color(255, 190, 220, 206) : Color(255, 216, 236, 226)); Pen p(Color(120, 175, 150)); Rect q(r.left + 1, r.top, r.right - r.left - 3, r.bottom - r.top - 1); g.FillRectangle(&b, q); g.DrawRectangle(&p, q); } int s = std::min<int>(sc(34), r.right - r.left - sc(4)); drawArt(g, BTN[i].a, r.left + (r.right - r.left - s) / 2.f, r.top + sc(4) + (i == down ? 1 : 0), s, on); if (BTN[i].id == CM_FLOPPY) { float x = r.right - sc(12), y = r.top + sc(8); PointF t[] = { { x, y }, { x + sc(7), y }, { x + sc(7) / 2.f, y + sc(4) } }; SolidBrush k(Color(70, 80, 90)); g.FillPolygon(&k, t, 3); } } }
        for (int i = 0; i < n; i++) { RECT r = btnRect(i); r.top = r.bottom - sc(19); SetTextColor(dc, btnOn(BTN[i]) ? RGB(28, 36, 44) : RGB(150, 158, 165)); DrawTextW(dc, BTN[i].t, -1, &r, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX); }
        BitBlt(wd, 0, 0, c.right, c.bottom, dc, 0, 0, SRCCOPY); SelectObject(dc, of); SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc); EndPaint(h, &ps); return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}
static LRESULT CALLBACK stripProc(HWND h, UINT m, WPARAM w, LPARAM l) {     // folder line above the list, and the status line
    if (m == WM_ERASEBKGND) return 1; if (m == WM_LBUTTONUP && h == hPath) { goUp(); return 0; }
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC wd = BeginPaint(h, &ps); RECT c; GetClientRect(h, &c); HDC dc = CreateCompatibleDC(wd); HBITMAP bm = CreateCompatibleBitmap(wd, c.right, c.bottom); HGDIOBJ ob = SelectObject(dc, bm), of = SelectObject(dc, uiFont); FillRect(dc, &c, GetSysColorBrush(COLOR_BTNFACE)); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(50, 60, 70)); RECT t = c; t.left += sc(8);
        if (h == hPath) { if (A.open) { bool up = !A.cwd.empty(); { Graphics g(dc); drawArt(g, up ? A_UP : A_DISK, sc(7), sc(5), sc(18)); } t.left = sc(31); std::wstring s = A.disk.dos ? L"A:\\" : L"No file system"; for (auto& p : A.cwd) s += stW(p.name) + L"\\"; SelectObject(dc, boldFont); DrawTextW(dc, s.c_str(), -1, &t, DT_SINGLELINE | DT_VCENTER | DT_PATH_ELLIPSIS | DT_NOPREFIX); } }
        else {
            int bw = sc(150); if (A.open && A.disk.dos) { uint32_t tot = A.disk.totalBytes(), fr = A.disk.freeBytes(); std::wstring s = commas(fr) + L" bytes free"; RECT q = c; q.right -= bw + sc(18); DrawTextW(dc, s.c_str(), -1, &q, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX); RECT b{ c.right - bw - sc(10), sc(7), c.right - sc(10), c.bottom - sc(7) }; HBRUSH e = CreateSolidBrush(RGB(205, 213, 209)), u = CreateSolidBrush(tot && fr * 10ull < tot ? RGB(217, 69, 47) : RGB(38, 140, 96)); FillRect(dc, &b, e); if (tot) b.right = b.left + (LONG)((b.right - b.left) * (double)(tot - fr) / tot); FillRect(dc, &b, u); DeleteObject(e); DeleteObject(u); t.right -= bw + sc(170); }
            std::wstring s = statMsg; if (s.empty() && A.open && A.disk.dos) { auto v = selected(); uint32_t z = 0; for (auto& e : v) z += e.size; s = v.empty() ? wfmt(L"%d item(s)", (int)A.items.size()) : wfmt(L"%d selected, ", (int)v.size()) + commas(z) + L" bytes"; } if (s.empty() && !A.open) s = L"Drop a disk image here to open it"; DrawTextW(dc, s.c_str(), -1, &t, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        }
        BitBlt(wd, 0, 0, c.right, c.bottom, dc, 0, 0, SRCCOPY); SelectObject(dc, of); SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc); EndPaint(h, &ps); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// ------------------------------------------------------------ main window
static void layout() { RECT c; GetClientRect(hMain, &c); int tb = sc(68), ph = sc(28), sh = sc(25), W = c.right, H = c.bottom - sh; if (!S.split) S.split = W * 55 / 100; int x = std::clamp(S.split, sc(260), std::max(sc(260), W - sc(240))), g = sc(5); HDWP d = BeginDeferWindowPos(5); auto mv = [&](HWND h, int a, int b, int w, int t) { d = DeferWindowPos(d, h, nullptr, a, b, std::max(0, w), std::max(0, t), SWP_NOZORDER); }; mv(hBar, 0, 0, W, tb); mv(hPath, 0, tb, x, ph); mv(hList, 0, tb + ph, x, H - tb - ph); mv(hPrev, x + g, tb, W - x - g, H - tb); mv(hStat, 0, H, W, sh); EndDeferWindowPos(d); }
static std::string floppyTime() { SYSTEMTIME t; GetLocalTime(&t); char b[40]; snprintf(b, sizeof b, "%04d-%02d-%02d %02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute); return b; }
static std::wstring few(const std::vector<std::string>& f) { std::wstring s; for (size_t i = 0; i < f.size() && i < 10; i++) s += L"\n  " + stW(f[i]); if (f.size() > 10) s += wfmt(L"\n  and %d more", (int)f.size() - 10); return s; }
static std::vector<std::string> filesOn(const std::vector<int>& tracks) { std::vector<uint8_t> v((size_t)A.disk.geo.tracks * A.disk.geo.sides * A.disk.geo.spt, 0); for (int t : tracks) for (int k = 0; k < A.disk.geo.spt; k++) v[t * A.disk.geo.spt + k] = 1; return filesUsing(A.disk, v); }
static void floppyRead() {
    if (!okToLose()) return; FloppyJob j; j.kind = FloppyJob::READ; if (!floppyRun(hMain, j)) return; floppyReport = j.report(floppyTime()); if (!j.ok) { if (!j.error.empty()) errorBox(hMain, j.error); else status(L"Reading was stopped."); return; }
    Disk d; try { d.load(j.disk.img, "ST"); } catch (Err& e) { errorBox(hMain, e.what()); return; } d.geo = j.disk.geo; std::string l = d.dos ? d.label() : ""; for (char& c : l) if ((unsigned char)c < 32 || strchr("./\\:*?\"<>|", c)) c = '_'; A.msa = false; bool same = d.img == j.disk.img; setDisk(std::move(d), L"", (l.empty() ? L"Floppy" : stW(l)) + L".st", false); onFloppy = j.disk; haveFloppy = same; int bad = onFloppy.badSectors(), kept = 0; for (auto k : onFloppy.kept) kept += k;
    if (!bad) { status(L"The floppy was read. Save keeps it as a disk image on your PC."); MessageBeep(MB_OK); lookForVirus(); return; }
    std::vector<uint8_t> b; for (auto g : onFloppy.good) b.push_back(!g); auto f = filesUsing(A.disk, b); if (!f.empty()) { floppyReport += "\nDamaged:\n"; for (auto& x : f) floppyReport += "  " + narrow(stW(x)) + "\n"; } status(wfmt(L"%d sector(s) could not be read.", bad));
    ask(hMain, wfmt(L"%d sector(s) of this floppy could not be read correctly.", bad) + (kept ? wfmt(L" %d had a wrong checksum, and what was read has been kept.", kept) : L"") + (bad > kept ? wfmt(L" %d could not be read at all and are filled with zeros.", bad - kept) : L"") + (f.empty() ? L"\n\nNo files use them." : L"\n\nDamaged:" + few(f)) + L"\n\nCleaning the drive's heads, or another drive, may help. Floppy > Report on the last read or write says more about each one.", MB_OK | MB_ICONWARNING);
}
static bool floppyWrote(FloppyJob& j) {
    floppyReport = j.report(floppyTime()); if (j.ok) {
        if (haveFloppy && j.kind == FloppyJob::UPDATE) { auto f = filesOn(onFloppy.changed(A.disk.img)); if (!f.empty()) { floppyReport += "\nFiles with parts on the tracks that were written:\n"; for (auto& x : f) floppyReport += "  " + narrow(stW(x)) + "\n"; } for (int t : onFloppy.changed(A.disk.img)) for (int k = 0; k < onFloppy.geo.spt; k++) onFloppy.good[t * onFloppy.geo.spt + k] = 1; if (!j.also.empty()) onFloppy.hard.clear(); }
        else { onFloppy = FloppyDisk(); onFloppy.good.assign((size_t)j.geo.tracks * j.geo.sides * j.geo.spt, 1); } onFloppy.img = A.disk.img; onFloppy.geo = j.geo; haveFloppy = A.disk.img.size() == j.image.size(); if (A.path.empty()) { A.dirty = false; updateState(); } InvalidateRect(hBar, nullptr, FALSE);
        if (j.weak.empty()) { status(L"Written to the floppy and checked."); MessageBeep(MB_OK); return true; }
        auto f = filesOn(j.weak); status(L"Written, but parts are hard to read."); ask(hMain, wfmt(L"The disk was written, but %d track(s) are hard to read back. This drive manages, but a real Atari may give a read error.", (int)j.weak.size()) + (f.empty() ? L"" : L"\n\nFiles on them:" + few(f)) + L"\n\nWrite the disk to another floppy" + (j.geo.spt < 18 ? L": a double density one, without the second hole." : L"."), MB_OK | MB_ICONWARNING); return true;
    }
    if (j.touched) haveFloppy = false; std::wstring e = wide(j.error); if (e.empty()) e = L"Writing was stopped."; if (j.otherDisk) e += L"\n\nPut the right disk back in. To replace the contents of this one, use Floppy > Write this disk to a floppy."; if (j.touched) e += L"\n\nThe floppy is now only partly written. Your disk is still safe here: write it again, or save it as a disk image."; status(L""); if (!j.error.empty() || j.touched) ask(hMain, e, MB_OK | MB_ICONWARNING); return false;
}
static bool floppyFits(const Geometry& g) { std::string why; if (floppyCanWrite(g, why)) return true; errorBox(hMain, why + "\n\nDisk > Copy to a new disk size makes a copy that fits."); return false; }
static void floppyWrite() {
    if (!needDisk() || !floppyFits(A.disk.geo)) return; std::string l = A.disk.dos ? A.disk.label() : ""; int spt = A.disk.geo.spt;
    if (ask(hMain, L"Write " + (l.empty() ? A.title : L"\"" + stW(l) + L"\"") + L" to the floppy in the drive?\n\nEverything on that floppy will be replaced." + (spt >= 18 ? L"\n\nIt has to be a high density (HD) floppy." : L" Use a double density (DD) floppy.") + (spt == 11 ? L"\n\n11 sectors a track is unreliable on real floppies." : L"") + (A.disk.geo.tracks > 82 ? L"\n\nThis disk has more than 82 tracks, which many drives cannot reach." : L""), MB_ICONWARNING | MB_OKCANCEL | MB_DEFBUTTON2) != IDOK) return;
    FloppyJob j; j.kind = FloppyJob::WRITE; j.image = A.disk.img; j.geo = A.disk.geo; j.tracks = j.geo.tracks; j.sides = j.geo.sides; if (floppyRun(hMain, j)) floppyWrote(j);
}
static bool floppyBack() {
    if (!floppyChanged()) { status(!A.open || !haveFloppy ? L"This disk was not read from a floppy. Use Write this disk to a floppy." : L"The floppy already has everything."); return A.open && haveFloppy; }
    if (onFloppy.badSectors() && ask(hMain, L"Parts of this floppy could not be read. Writing to it could make them impossible to rescue later.\n\nIt is safer to write this disk to another floppy.\n\nWrite the changes to the damaged floppy anyway?", MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) != IDYES) return false;
    FloppyJob j; auto c = onFloppy.changed(A.disk.img); for (int t : onFloppy.hard) if (std::find(c.begin(), c.end(), t) == c.end()) j.also.push_back(t);
    if (!j.also.empty()) { int q = ask(hMain, wfmt(L"%d other track(s) on this floppy were hard to read. A real Atari may give a read error there.\n\nWrite them again too, to refresh them?", (int)j.also.size()), MB_ICONQUESTION | MB_YESNOCANCEL); if (q == IDCANCEL) return false; if (q == IDNO) j.also.clear(); }
    j.kind = FloppyJob::UPDATE; j.disk = onFloppy; j.image = A.disk.img; j.geo = onFloppy.geo; j.tracks = j.geo.tracks; j.sides = j.geo.sides; return floppyRun(hMain, j) && floppyWrote(j);
}
static void initMenu(HMENU m) {
    bool dos = A.open && A.disk.dos; auto v = dos ? selected() : std::vector<DirEnt>(); bool file = v.size() == 1 && !v[0].isDir(); auto en = [&](int id, bool on) { EnableMenuItem(m, id, on ? MF_ENABLED : MF_GRAYED); };
    for (int i : { CM_SAVE, CM_SAVEAS, CM_BOOT, CM_CHECK, CM_SECTORS, CM_PROPS, CM_TEST }) en(i, A.open); en(CM_FL_WRITE, A.open); en(CM_FL_UPDATE, floppyChanged()); en(CM_FL_REPORT, !floppyReport.empty()); for (int i : { CM_ADD, CM_ADDFOLDER, CM_EXTRACTALL, CM_NEWFOLDER, CM_NEWTEXT, CM_LABEL, CM_UNDEL, CM_PICTURE, CM_PASTEPIC, CM_PASTE, CM_SELALL }) en(i, dos); for (int i : { CM_EXTRACT, CM_DELETE, CM_COPY, CM_ATTR }) en(i, !v.empty()); en(CM_RENAME, v.size() == 1); for (int i : { CM_VIEW, CM_EDIT, CM_EDITHEX, CM_UNPACK, CM_UPXUNPACK, CM_AUTORUN, CM_DISASM }) en(i, file); for (int i : { CM_PACKDATA, CM_MAKEZIP }) en(i, !v.empty()); en(CM_BOOTMENU, dos); en(CM_VIRUS, A.open); en(CM_SAVEPNG, file && (P.pic.ok() || P.snd.ok())); bool prg = false; for (auto& e : v) prg |= !e.isDir() && isPrgName(e.name); en(CM_CRUNCH, prg); en(CM_UPXPACK, prg);
    for (int i = 0, n = GetMenuItemCount(m); i < n; i++) if (HMENU q = GetSubMenu(m, i); q && GetMenuItemID(q, 0) == CM_CRUNCH) EnableMenuItem(m, i, MF_BYPOSITION | (prg ? MF_ENABLED : MF_GRAYED));
    int now = S.packAsk ? CM_PK_ASK : S.pack == 1 ? CM_PK_BUILTIN : S.pack == 2 ? CM_PK_UPX : CM_PK_NEVER; for (int i = CM_PK_ASK; i <= CM_PK_NEVER; i++) CheckMenuItem(m, i, i == now ? MF_CHECKED : MF_UNCHECKED); for (int i = 0; i < 3; i++) CheckMenuItem(m, CM_PI_ASK + i, i == S.picAdd ? MF_CHECKED : MF_UNCHECKED);
    if (GetMenuState(m, CM_UNDO, MF_BYCOMMAND) != (UINT)-1) { ModifyMenuW(m, CM_UNDO, MF_BYCOMMAND | MF_STRING | (undoS.empty() ? MF_GRAYED : 0), CM_UNDO, ((undoS.empty() ? std::wstring(L"&Undo") : L"&Undo " + undoS.back().what) + L"\tCtrl+Z").c_str()); ModifyMenuW(m, CM_REDO, MF_BYCOMMAND | MF_STRING | (redoS.empty() ? MF_GRAYED : 0), CM_REDO, ((redoS.empty() ? std::wstring(L"&Redo") : L"&Redo " + redoS.back().what) + L"\tCtrl+Y").c_str()); }
}
static void command(int id) {
    if (id >= CM_RECENT0 && id < CM_RECENT0 + (int)S.recent.size()) { openPath(std::wstring(S.recent[id - CM_RECENT0])); return; } if (id >= CM_RESIZE0 && id < CM_RESIZE0 + NFORMATS) { doRebuild(id - CM_RESIZE0); return; }
    std::vector<std::wstring> f; std::wstring s;
    switch (id) {
    case CM_NEW: { Geometry g; std::string l; if (newDlg(hMain, g, l) && okToLose()) try { Disk d = Disk::format(g, ""); if (!l.empty()) { uint16_t a, b; nowSt(a, b); d.setLabel(l, a, b); } A.msa = false; setDisk(std::move(d), L"", L"NewDisk.st", true); status(L"New disk. Drop files on it, then press Save."); } catch (Err& e) { errorBox(hMain, e.what()); } break; }
    case CM_OPEN: if (openDlg(hMain, L"Open disk image", L"Atari ST disk images\0*.st;*.msa;*.dim;*.stx;*.zip;*.lzh;*.gz\0All files\0*.*\0", f, false)) openPath(f[0]); break;
    case CM_SAVE: doSave(false); break; case CM_SAVEAS: doSave(true); break; case CM_EXIT: SendMessageW(hMain, WM_CLOSE, 0, 0); break; case CM_TOMSA: batchConvert(true); break; case CM_TOST: batchConvert(false); break;
    case CM_ADD: if (needDos() && openDlg(hMain, L"Add files to the disk", L"All files\0*.*\0", f, true)) addPaths(f, curDir()); break; case CM_ADDFOLDER: if (needDos() && folderDlg(hMain, L"Add a folder to the disk", s)) addPaths({ s }, curDir()); break;
    case CM_EXTRACT: if (needDos()) extract(selected(), L"Extract the selected files to"); break; case CM_EXTRACTALL: if (needDos()) extract(A.disk.list(0), L"Extract all files to"); break;
    case CM_NEWFOLDER: doMkdir(false); break; case CM_NEWTEXT: doMkdir(true); break; case CM_DELETE: doDelete(); break; case CM_RENAME: doRename(); break; case CM_ATTR: doAttr(); break;
    case CM_UNDO: swapUndo(undoS, redoS, L"Undid "); break; case CM_REDO: swapUndo(redoS, undoS, L"Redid "); break; case CM_COPY: doCopy(); break; case CM_PASTE: doPaste(); break;
    case CM_SELALL: ListView_SetItemState(hList, -1, LVIS_SELECTED, LVIS_SELECTED); if (!A.cwd.empty()) ListView_SetItemState(hList, 0, 0, LVIS_SELECTED); break; case CM_UP: goUp(); break;
    case CM_ENTER: { auto v = selection(true); if (v.size() == 1) { if (v[0] < 0) goUp(); else if (A.items[v[0]].isDir()) enterDir(DirEnt(A.items[v[0]])); else doView(); } break; }
    case CM_VIEW: doView(); break; case CM_EDIT: doEdit(false); break; case CM_EDITHEX: doEdit(true); break; case CM_UNPACK: doUnpack(); break; case CM_CRUNCH: crunchSel(1); break; case CM_UPXPACK: crunchSel(2); break; case CM_DISASM: doDisasm(); break; case CM_UPXUNPACK: crunchOne(2, false); break; case CM_PK_ASK: S.packAsk = true; saveSettings(); status(L"It will ask when you add programs."); break; case CM_PK_NEVER: S.packAsk = false; S.pack = 0; saveSettings(); status(L"Programs are added as they are."); break; case CM_PK_BUILTIN: S.packAsk = false; S.pack = 1; saveSettings(); status(L"Programs are crunched with the built-in packer when you add them."); break;
    case CM_PK_UPX: if (findExe(S.upx, L"Where is upx.exe?")) { S.packAsk = false; S.pack = 2; saveSettings(); status(L"Programs are crunched with UPX when you add them."); } break; case CM_PICTURE: addPicture(false); break; case CM_PASTEPIC: pastePicture(); break; case CM_PI_ASK: case CM_PI_ALWAYS: case CM_PI_NEVER: S.picAdd = id - CM_PI_ASK; saveSettings(); status(S.picAdd == 1 ? L"Pictures are converted to ST format when you add them." : S.picAdd ? L"Pictures are added as they are." : L"It will ask when you add pictures."); break; case CM_SAVEPNG: doSavePng(); break;
    case CM_BOOT: if (needDisk()) { Disk d = A.disk; if (bootDlg(hMain, d)) { change(L"boot sector", [&] { A.disk.img = d.img; }); refresh(); } } break;
    case CM_CHECK: doCheck(); break; case CM_VIRUS: if (needDisk() && virusWindow(*winHost(hMain), A.disk, false)) cleanVirus(); break; case CM_BOOTMENU: doBootMenu(); break; case CM_PACKDATA: doPackData(); break; case CM_MAKEZIP: doZip(); break; case CM_FL_MANY: manyFloppies(*winHost(hMain)); break; case CM_FL_READ: floppyRead(); break; case CM_FL_UPDATE: floppyBack(); break; case CM_FL_WRITE: floppyWrite(); break; case CM_FL_SETUP: floppySetup(hMain); break; case CM_FL_REPORT: { std::wstring t; for (wchar_t c : wide(floppyReport)) { if (c == L'\n') t += L'\r'; t += c; } if (!t.empty()) reportDlg(hMain, L"Floppy report", t, false); break; } case CM_FLOPPY: floppyMenu(); break; case CM_PROPS: doProps(); break; case CM_AUTORUN: doAutorun(); break;
    case CM_LABEL: if (needDos()) { s = stW(A.disk.label()); if (inputDlg(hMain, L"Disk label", L"Label (up to 11 letters, empty for none):", s, 11)) { uint16_t d, t; nowSt(d, t); if (change(L"disk label", [&] { A.disk.setLabel(wSt(s), d, t); })) refresh(); } } break;
    case CM_SECTORS: if (needDisk()) { Bytes b = A.disk.img; if (editHexWin(hMain, A.title + L" - Edit sectors", b, false, A.disk.geo.spt, A.disk.geo.sides) && b != A.disk.img) { change(L"editing sectors", [&] { A.disk.img = b; A.disk.note.clear(); A.disk.mount(); }); A.cwd.clear(); refresh(); } } break;
    case CM_UNDEL: if (needDos()) { Disk d = A.disk; if (undeleteDlg(hMain, d, curDir())) { change(L"undeleting", [&] { A.disk.img = d.img; }); refresh(); } } break;
    case CM_TEST: doTest(); break; case CM_SETTINGS: settingsDlg(hMain); break; case CM_ABOUT: aboutDlg(hMain); break; case CM_KEYS: reportDlg(hMain, L"Tips and keys", KEYS, false); break;
    }
}
static LRESULT CALLBACK mainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static bool sizing = false, pend = false;
    switch (m) {
    case WM_CREATE: {
        hMain = h; auto mk = [&](const wchar_t* c, DWORD s, HWND p, DWORD ex = 0) { return CreateWindowExW(ex, c, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | s, 0, 0, 10, 10, p, nullptr, hInst, nullptr); };
        hBar = mk(L"STBar", 0, h); hPath = mk(L"STStrip", 0, h); hStat = mk(L"STStrip", 0, h); hList = mk(WC_LISTVIEWW, LVS_REPORT | LVS_SHOWSELALWAYS | LVS_EDITLABELS | WS_TABSTOP, h); SendMessageW(hList, WM_SETFONT, (WPARAM)uiFont, 0); ListView_SetExtendedListViewStyle(hList, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        int is = sc(20); imgs = ImageList_Create(is, is, ILC_COLOR32, 8, 1); for (int k = 0; k < 8; k++) { Bitmap b(is, is, PixelFormat32bppARGB); { Graphics g(&b); g.Clear(Color(0, 0, 0, 0)); drawArt(g, artFor((Kind)k), 1, 1, is - 2); } HBITMAP hb; b.GetHBITMAP(Color(0, 0, 0, 0), &hb); ImageList_Add(imgs, hb, nullptr); DeleteObject(hb); } ListView_SetImageList(hList, imgs, LVSIL_SMALL);
        static const struct { const wchar_t* n; int w, f; } co[] = { { L"Name", 150, LVCFMT_LEFT }, { L"Size", 74, LVCFMT_RIGHT }, { L"Type", 150, LVCFMT_LEFT }, { L"Date", 118, LVCFMT_LEFT }, { L"Attr", 42, LVCFMT_LEFT } }; for (int i = 0; i < 5; i++) { LVCOLUMNW c{}; c.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT; c.pszText = (LPWSTR)co[i].n; c.cx = sc(co[i].w); c.fmt = co[i].f; SendMessageW(hList, LVM_INSERTCOLUMNW, i, (LPARAM)&c); }
        hPrev = mk(L"STPreview", WS_CLIPCHILDREN, h); hTabs = mk(WC_TABCONTROLW, 0, hPrev); SendMessageW(hTabs, WM_SETFONT, (WPARAM)uiFont, 0); int i = 0; for (auto t : { L"Preview", L"Hex", L"68000 code" }) { TCITEMW c{}; c.mask = TCIF_TEXT; c.pszText = (LPWSTR)t; SendMessageW(hTabs, TCM_INSERTITEMW, i++, (LPARAM)&c); }
        hText = mk(L"EDIT", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | ES_NOHIDESEL, hPrev, WS_EX_CLIENTEDGE); SendMessageW(hText, WM_SETFONT, (WPARAM)monoFont, 0); SendMessageW(hText, EM_SETLIMITTEXT, 0x7FFFFFFE, 0); SendMessageW(hText, EM_SETMARGINS, EC_LEFTMARGIN, sc(6)); hCode = mk(L"EDIT", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL | ES_NOHIDESEL, hPrev, WS_EX_CLIENTEDGE); SendMessageW(hCode, WM_SETFONT, (WPARAM)monoFont, 0); SendMessageW(hCode, EM_SETLIMITTEXT, 0x7FFFFFFE, 0); SendMessageW(hCode, EM_SETMARGINS, EC_LEFTMARGIN, sc(6)); hHex = mk(L"STHexView", WS_VSCROLL, hPrev, WS_EX_CLIENTEDGE); hPic = mk(L"STATIC", SS_OWNERDRAW, hPrev); hPlay = mk(L"BUTTON", 0, hPrev); SetWindowTextW(hPlay, L"Play"); SendMessageW(hPlay, WM_SETFONT, (WPARAM)uiFont, 0);
        RegisterDragDrop(h, &dropTgt);
        HMENU z = GetSubMenu(GetSubMenu(GetMenu(h), 3), 9); if (z) { DeleteMenu(z, 0, MF_BYPOSITION); for (int k = 0; k < NFORMATS; k++) AppendMenuW(z, MF_STRING, CM_RESIZE0 + k, FORMATS[k].name); } recentMenu(); refresh(); return 0;
    }
    case WM_SIZE: if (w != SIZE_MINIMIZED) layout(); return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize = { sc(700), sc(440) }; return 0;
    case WM_SETFOCUS: SetFocus(hList); return 0; case WM_APP + 3: { std::unique_ptr<std::pair<std::vector<std::wstring>, POINT>> p((std::pair<std::vector<std::wstring>, POINT>*)l); if (IsWindowEnabled(h)) onDrop(p->first, p->second); return 0; }
    case WM_SETCURSOR: if ((HWND)w == h && LOWORD(l) == HTCLIENT) { SetCursor(LoadCursor(nullptr, IDC_SIZEWE)); return TRUE; } break;
    case WM_LBUTTONDOWN: sizing = true; SetCapture(h); return 0; case WM_MOUSEMOVE: if (sizing) { S.split = GET_X_LPARAM(l); layout(); } return 0; case WM_LBUTTONUP: if (sizing) { sizing = false; ReleaseCapture(); } return 0;
    case WM_INITMENUPOPUP: if (!HIWORD(l)) initMenu((HMENU)w); return 0;
    case WM_COMMAND: if (LOWORD(w) >= 2000) { if (LOWORD(w) != CM_ENTER) statMsg.clear(); command(LOWORD(w)); InvalidateRect(hStat, nullptr, FALSE); return 0; } break;
    case WM_APP: pend = false; loadPreview(); return 0;
    case WM_APP + 1: { std::wstring* p = (std::wstring*)l; openPath(*p); delete p; return 0; }
    case WM_APP + 2: { // finished renaming in the list
        std::unique_ptr<std::wstring> t((std::wstring*)l); if (w >= A.items.size()) return 0; DirEnt e = A.items[w]; std::string n = upper(wSt(*t)); int follow = 0; if (n != e.name && change(L"renaming " + stW(e.name), [&] { A.disk.rename(curDir(), e, n); follow = menuFollow(A.disk, here(e.name), here(n)); })) { refresh(n); if (follow) status(L"The boot menu on this disk starts it by its new name now."); } return 0; }
    case WM_NOTIFY: {
        NMHDR* n = (NMHDR*)l; if (n->hwndFrom != hList) break;
        switch (n->code) {
        case LVN_ITEMCHANGED: { auto* c = (NMLISTVIEW*)l; if ((c->uChanged & LVIF_STATE) && ((c->uNewState ^ c->uOldState) & LVIS_SELECTED) && !pend) { pend = true; statMsg.clear(); PostMessageW(h, WM_APP, 0, 0); } return 0; }
        case NM_DBLCLK: command(CM_ENTER); return 0; case LVN_BEGINDRAG: startDrag(); return 0;
        case LVN_COLUMNCLICK: { int c = ((NMLISTVIEW*)l)->iSubItem; if (c > 3) return 0; if (sortCol == c && sortDown) sortCol = -1, sortDown = false; else if (sortCol == c) sortDown = true; else sortCol = c, sortDown = false; auto v = selected(); refresh(v.empty() ? "" : v[0].name); return 0; }
        case LVN_BEGINLABELEDITW: { if (((NMLVDISPINFOW*)l)->item.lParam < 0) return TRUE; HWND e = (HWND)SendMessageW(hList, LVM_GETEDITCONTROL, 0, 0); SendMessageW(e, EM_SETLIMITTEXT, 12, 0); return FALSE; }
        case LVN_ENDLABELEDITW: { auto* d = (NMLVDISPINFOW*)l; if (d->item.pszText && d->item.lParam >= 0) PostMessageW(h, WM_APP + 2, d->item.lParam, (LPARAM) new std::wstring(d->item.pszText)); return FALSE; }
        case NM_RCLICK: { if (!A.open || !A.disk.dos) return 0; HMENU c = LoadMenuW(hInst, MAKEINTRESOURCEW(IDR_CTX)); POINT p; GetCursorPos(&p); loadPreview(); TrackPopupMenu(GetSubMenu(c, 0), TPM_RIGHTBUTTON, p.x, p.y, 0, h, nullptr); DestroyMenu(c); return 0; }
        }
        break;
    }
    case WM_QUERYENDSESSION: return okToLose();
    case WM_CLOSE: if (!okToLose()) return 0; { WINDOWPLACEMENT p{ sizeof p }; GetWindowPlacement(h, &p); iniSet(L"Window", wfmt(L"%d %d %d %d %d", p.rcNormalPosition.left, p.rcNormalPosition.top, p.rcNormalPosition.right, p.rcNormalPosition.bottom, p.showCmd == SW_SHOWMAXIMIZED)); saveSettings(); } OleFlushClipboard(); DestroyWindow(h); return 0;
    case WM_DESTROY: RevokeDragDrop(h); PlaySoundW(nullptr, nullptr, 0); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void cleanTemp() { // folders left by earlier runs that are no longer running
    wchar_t p[MAX_PATH]; GetTempPathW(MAX_PATH, p); std::wstring d = std::wstring(p) + L"STDiskManager\\"; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; SYSTEMTIME st; FILETIME now; GetSystemTime(&st); SystemTimeToFileTime(&st, &now); std::vector<std::wstring> del;
    do { DWORD id = _wtoi(f.cFileName); ULONGLONG a = (ULONGLONG)now.dwHighDateTime << 32 | now.dwLowDateTime, b = (ULONGLONG)f.ftLastWriteTime.dwHighDateTime << 32 | f.ftLastWriteTime.dwLowDateTime; if (id && std::to_wstring(id) == f.cFileName && a > b + 864000000000ULL) { HANDLE q = OpenProcess(SYNCHRONIZE, FALSE, id); if (q) CloseHandle(q); else del.push_back(d + f.cFileName); } } while (FindNextFileW(h, &f)); FindClose(h);
    for (auto& s : del) { std::wstring z = s; z.push_back(0); SHFILEOPSTRUCTW o{}; o.wFunc = FO_DELETE; o.pFrom = z.c_str(); o.fFlags = FOF_NO_UI; SHFileOperationW(&o); }
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int show) {
    hInst = inst; OleInitialize(nullptr); GdiplusStartupInput gi; ULONG_PTR tok; GdiplusStartup(&tok, &gi, nullptr); INITCOMMONCONTROLSEX ic{ sizeof ic, ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES }; InitCommonControlsEx(&ic);
    HDC dc = GetDC(nullptr); dpi = GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(nullptr, dc); auto font = [](int pt, int wt, const wchar_t* n, int pf = 0) { return CreateFontW(-MulDiv(pt, dpi, 72), 0, 0, 0, wt, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, pf, n); }; uiFont = font(9, 400, L"Segoe UI"); smallFont = uiFont; boldFont = font(11, 600, L"Segoe UI"); monoFont = font(10, 400, L"Consolas", FIXED_PITCH | FF_MODERN); { // Consolas is missing on some systems
        HDC d = GetDC(nullptr); HGDIOBJ o = SelectObject(d, monoFont); TEXTMETRICW t; GetTextMetricsW(d, &t); SelectObject(d, o); ReleaseDC(nullptr, d); if (t.tmPitchAndFamily & TMPF_FIXED_PITCH) { DeleteObject(monoFont); monoFont = font(9, 400, L"Courier New", FIXED_PITCH | FF_MODERN); } }
    loadSettings(); cleanTemp(); registerControls(); WNDCLASSEXW c{ sizeof c }; c.hInstance = inst; c.hCursor = LoadCursor(nullptr, IDC_ARROW); c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP)); c.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    c.style = CS_DBLCLKS; c.lpfnWndProc = barProc; c.lpszClassName = L"STBar"; RegisterClassExW(&c); c.lpfnWndProc = stripProc; c.lpszClassName = L"STStrip"; RegisterClassExW(&c); c.lpfnWndProc = prevProc; c.lpszClassName = L"STPreview"; RegisterClassExW(&c); c.style = 0; c.lpfnWndProc = mainProc; c.lpszClassName = L"STDiskManager"; c.lpszMenuName = MAKEINTRESOURCEW(IDR_MENU); RegisterClassExW(&c);
    HWND h = CreateWindowExW(0, L"STDiskManager", APP, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, sc(1080), sc(700), nullptr, nullptr, inst, nullptr); int a, b, r, t, z = 0; std::wstring wp = iniGet(L"Window"); if (swscanf(wp.c_str(), L"%d %d %d %d %d", &a, &b, &r, &t, &z) == 5 && r - a > 300 && t - b > 200) { RECT q{ a, b, r, t }; if (MonitorFromRect(&q, MONITOR_DEFAULTTONULL)) { WINDOWPLACEMENT p{ sizeof p }; p.rcNormalPosition = q; p.showCmd = z ? SW_SHOWMAXIMIZED : show; SetWindowPlacement(h, &p); } }
    ShowWindow(h, z ? SW_SHOWMAXIMIZED : show); UpdateWindow(h); int ac; LPWSTR* av = CommandLineToArgvW(GetCommandLineW(), &ac); if (ac > 1) { wchar_t full[2048]; GetFullPathNameW(av[1], 2048, full, nullptr); PostMessageW(h, WM_APP + 1, 0, (LPARAM) new std::wstring(full)); } LocalFree(av);
    hAcc = LoadAcceleratorsW(inst, MAKEINTRESOURCEW(IDR_ACCEL)); MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        bool ed = false; if (m.message == WM_KEYDOWN) { wchar_t k[16]; GetClassNameW(m.hwnd, k, 16); if (!lstrcmpiW(k, L"Edit")) { bool ct = GetKeyState(VK_CONTROL) < 0; ed = (ct && strchr("ACVXZY", (int)m.wParam & 255)) || m.wParam == VK_DELETE || m.wParam == VK_INSERT || m.wParam == VK_BACK || m.wParam == VK_RETURN; if ((m.hwnd == hText || m.hwnd == hCode) && ct && m.wParam == 'A') { SendMessageW(m.hwnd, EM_SETSEL, 0, -1); continue; } } if (m.wParam == VK_TAB && (m.hwnd == hList || GetParent(m.hwnd) == hPrev)) { SetFocus(m.hwnd == hList ? (IsWindowVisible(hHex) ? hHex : IsWindowVisible(hCode) ? hCode : hText) : hList); continue; } }
        if (!ed && TranslateAcceleratorW(h, hAcc, &m)) continue; TranslateMessage(&m); DispatchMessageW(&m);
    }
    GdiplusShutdown(tok); OleUninitialize(); return 0;
}
