// Dialogs, editors and viewers - by TjLaZer 2026
#include "gui.h"
#include "disasm.h"
#include "floppy.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <wincodec.h>
using namespace Gdiplus;

static std::wstring getText(HWND h, int id) { HWND c = id ? GetDlgItem(h, id) : h; int n = GetWindowTextLengthW(c); std::wstring s(n + 1, 0); s.resize(GetWindowTextW(c, &s[0], n + 1)); return s; }
static void setText(HWND h, int id, const std::wstring& s) { if (id) SetDlgItemTextW(h, id, s.c_str()); else SetWindowTextW(h, s.c_str()); }
static int comboSel(HWND h, int id) { return (int)SendDlgItemMessageW(h, id, CB_GETCURSEL, 0, 0); }
static void comboAdd(HWND h, int id, const wchar_t* s) { SendDlgItemMessageW(h, id, CB_ADDSTRING, 0, (LPARAM)s); }
static void comboSet(HWND h, int id, int i) { SendDlgItemMessageW(h, id, CB_SETCURSEL, i, 0); }
static bool checked(HWND h, int id) { return IsDlgButtonChecked(h, id) == BST_CHECKED; }
template<class T> T* self(HWND h, UINT m, LPARAM l) { if (m == WM_INITDIALOG) SetWindowLongPtrW(h, DWLP_USER, l); return (T*)GetWindowLongPtrW(h, DWLP_USER); }
static INT_PTR run(HWND h, int id, DLGPROC p, void* param) { return DialogBoxParamW(hInst, MAKEINTRESOURCEW(id), h, p, (LPARAM)param); }

// ------------------------------------------------------------ new disk
const FormatDef FORMATS[] = {
    { L"720 KB - double sided, 9 sectors, 80 tracks", { 80, 2, 9 }, L"The standard double-sided disk." },
    { L"360 KB - single sided, 9 sectors, 80 tracks", { 80, 1, 9 }, L"The standard single-sided disk (SF354 drive)." },
    { L"400 KB - single sided, 10 sectors, 80 tracks", { 80, 1, 10 }, L"Works on real drives." },
    { L"800 KB - double sided, 10 sectors, 80 tracks", { 80, 2, 10 }, L"Works on real drives and is the usual choice for more room." },
    { L"820 KB - double sided, 10 sectors, 82 tracks", { 82, 2, 10 }, L"Works on most real drives." },
    { L"880 KB - double sided, 11 sectors, 80 tracks", { 80, 2, 11 }, L"Fine in emulators and Goteks. Unreliable on real floppies." },
    { L"902 KB - double sided, 11 sectors, 82 tracks", { 82, 2, 11 }, L"Fine in emulators and Goteks. Unreliable on real floppies." },
    { L"1.44 MB - high density, 18 sectors, 80 tracks", { 80, 2, 18 }, L"Needs a TT, a Falcon or an ST with an HD drive." },
};
const int NFORMATS = sizeof FORMATS / sizeof *FORMATS;
struct NewD { Geometry* g; std::string* label; };
static INT_PTR CALLBACK newProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    NewD* d = self<NewD>(h, m, l); static int last = 0;
    if (m == WM_INITDIALOG) { for (int i = 0; i < NFORMATS; i++) comboAdd(h, IDC_A, FORMATS[i].name); comboSet(h, IDC_A, last); setText(h, IDC_C, FORMATS[last].note); SendDlgItemMessageW(h, IDC_B, EM_SETLIMITTEXT, 11, 0); return TRUE; }
    if (m == WM_COMMAND) switch (LOWORD(w)) {
    case IDC_A: if (HIWORD(w) == CBN_SELCHANGE) setText(h, IDC_C, FORMATS[comboSel(h, IDC_A)].note); break;
    case IDOK: last = comboSel(h, IDC_A); *d->g = FORMATS[last].g; *d->label = wSt(getText(h, IDC_B)); EndDialog(h, 1); break;
    case IDCANCEL: EndDialog(h, 0);
    }
    return FALSE;
}
bool newDlg(HWND h, Geometry& g, std::string& label) { NewD d{ &g, &label }; return run(h, IDD_NEW, newProc, &d) == 1; }

// ------------------------------------------------------------ one line of text
struct InD { std::wstring title, prompt; std::wstring* text; int limit; };
static INT_PTR CALLBACK inProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    InD* d = self<InD>(h, m, l);
    if (m == WM_INITDIALOG) { SetWindowTextW(h, d->title.c_str()); setText(h, IDC_A, d->prompt); setText(h, IDC_B, *d->text); SendDlgItemMessageW(h, IDC_B, EM_SETLIMITTEXT, d->limit, 0); SendDlgItemMessageW(h, IDC_B, EM_SETSEL, 0, -1); return TRUE; }
    if (m == WM_COMMAND) { if (LOWORD(w) == IDOK) { *d->text = getText(h, IDC_B); EndDialog(h, 1); } if (LOWORD(w) == IDCANCEL) EndDialog(h, 0); }
    return FALSE;
}
bool inputDlg(HWND h, const std::wstring& t, const std::wstring& p, std::wstring& s, int lim) { InD d{ t, p, &s, lim }; return run(h, IDD_INPUT, inProc, &d) == 1; }

// ------------------------------------------------------------ boot message
struct Col { const wchar_t* n; int c; };
static const Col COLS[] = { { L"White", 0x777 }, { L"Black", 0x000 }, { L"Red", 0x700 }, { L"Green", 0x070 }, { L"Blue", 0x007 }, { L"Dark blue", 0x003 }, { L"Yellow", 0x770 }, { L"Orange", 0x740 }, { L"Cyan", 0x077 }, { L"Magenta", 0x707 }, { L"Grey", 0x444 }, { L"Dark green", 0x030 } };
static bool applyMsg(HWND h, Disk& d) {
    int bg = -1, fg = -1; if (checked(h, IDC_E)) { fg = COLS[comboSel(h, IDC_F)].c; bg = COLS[comboSel(h, IDC_G)].c; }
    std::wstring t = getText(h, IDC_A); d.setBootMessage(wSt(t), checked(h, IDC_C), checked(h, IDC_D), bg, fg); return true;
}
static INT_PTR CALLBACK msgProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Disk* d = self<Disk>(h, m, l);
    auto room = [&] { Disk t; t.img = d->bootSector(); try { applyMsg(h, t); setText(h, IDC_B, L"It fits."); EnableWindow(GetDlgItem(h, IDOK), GetWindowTextLengthW(GetDlgItem(h, IDC_A)) > 0); } catch (Err& e) { setText(h, IDC_B, wide(e.what())); EnableWindow(GetDlgItem(h, IDOK), FALSE); } };
    if (m == WM_INITDIALOG) {
        SendDlgItemMessageW(h, IDC_A, WM_SETFONT, (WPARAM)monoFont, 0); CheckDlgButton(h, IDC_C, 1); CheckDlgButton(h, IDC_D, 1);
        for (auto& c : COLS) { comboAdd(h, IDC_F, c.n); comboAdd(h, IDC_G, c.n); } comboSet(h, IDC_F, 0); comboSet(h, IDC_G, 5); room(); return TRUE;
    }
    if (m == WM_COMMAND) {
        if (LOWORD(w) == IDCANCEL) EndDialog(h, 0);
        else if (LOWORD(w) == IDOK) { try { applyMsg(h, *d); EndDialog(h, 1); } catch (Err& e) { errorBox(h, e.what()); } }
        else if (GetDlgItem(h, IDC_G)) room();
    }
    return FALSE;
}

// ------------------------------------------------------------ boot sector
struct BootD { Disk* d; bool changed; };
static INT_PTR CALLBACK bootProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    BootD* b = self<BootD>(h, m, l);
    auto show = [&] {
        Disk& d = *b->d; const uint8_t* p = d.img.data(); bool x = d.bootExecutable();
        std::wstring s = x ? L"Bootable: the ST runs this boot sector's code when it starts." : L"Not bootable: the ST ignores any code in this boot sector.";
        s += wfmt(L"   Checksum $%04X (a bootable disk has $1234).\n", d.bootSum());
        s += wfmt(L"%u bytes a sector, %u sectors a cluster, %u FATs of %u sectors, %u main folder entries, %u sectors in all,\n%u sectors a track, %u sides, media $%02X, serial number $%02X%02X%02X", le16(p + 11), p[13], p[16], le16(p + 22), le16(p + 17), le16(p + 19), le16(p + 24), le16(p + 26), p[21], p[8], p[9], p[10]);
        setText(h, IDC_A, s);
        unsigned start = 0x1E; if (p[0] == 0x60) { start = p[1] ? 2 + (int8_t)p[1] : 2 + le16(p + 2); if (!p[1]) start = 2 + be16(p + 2); if (start < 2 || start > 500 || (start & 1)) start = 0x1E; }
        std::string t = (p[0] == 0x60 ? listing68k(p, 2 + (p[1] ? 0 : 2), 0, 1) : fmt("000000  %02X%02X (no branch, so not started by TOS)\r\n", p[0], p[1])) + "\r\n" + listing68k(p + start, 512 - start, start, 400);
        setText(h, IDC_B, stW(t)); setText(h, IDC_D, x ? L"Make not bootable" : L"Make bootable");
    };
    auto edit = [&](auto f) { try { f(); b->changed = true; show(); } catch (Err& e) { errorBox(h, e.what()); } };
    if (m == WM_INITDIALOG) { SendDlgItemMessageW(h, IDC_B, WM_SETFONT, (WPARAM)monoFont, 0); show(); SetFocus(GetDlgItem(h, IDCANCEL)); return FALSE; }
    if (m == WM_CTLCOLORSTATIC && GetDlgCtrlID((HWND)l) == IDC_B) { SetBkColor((HDC)w, GetSysColor(COLOR_WINDOW)); return (INT_PTR)GetSysColorBrush(COLOR_WINDOW); }
    if (m == WM_COMMAND) switch (LOWORD(w)) {
    case IDC_C: {
        bool code = b->d->bootExecutable();
        if (code && ask(h, L"This disk already has boot code. Many games need theirs to start.\n\nReplace it with a message?", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES) break;
        if (run(h, IDD_BOOTMSG, msgProc, b->d) == 1) { b->changed = true; show(); }
        break;
    }
    case IDC_D: edit([&] { b->d->setBootExecutable(!b->d->bootExecutable()); }); break;
    case IDC_E: if (ask(h, L"Remove the code from this boot sector? The disk's size details are kept.\n\nMany games will not start without their boot code.", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) == IDYES) edit([&] { b->d->cleanBoot(); }); break;
    case IDC_F: { std::wstring f = L"BOOT.BIN"; if (saveDlg(h, L"Save boot sector", L"Boot sector (*.bin)\0*.bin\0All files\0*.*\0", f, nullptr, L"bin")) try { writeFile(f, b->d->bootSector()); } catch (Err& e) { errorBox(h, e.what()); } break; }
    case IDC_G: { std::vector<std::wstring> f; if (openDlg(h, L"Load boot sector", L"Boot sectors (*.bin;*.img;*.st)\0*.bin;*.img;*.st\0All files\0*.*\0", f, false)) edit([&] { b->d->importBoot(readFile(f[0])); }); break; }
    case IDOK: case IDCANCEL: EndDialog(h, 0);
    }
    return FALSE;
}
bool bootDlg(HWND h, Disk& d) { BootD b{ &d, false }; run(h, IDD_BOOT, bootProc, &b); return b.changed; }

// ------------------------------------------------------------ report, undelete, pick, attributes
struct RepD { std::wstring title, text; bool repair; };
static INT_PTR CALLBACK repProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    RepD* d = self<RepD>(h, m, l);
    if (m == WM_INITDIALOG) { SetWindowTextW(h, d->title.c_str()); setText(h, IDC_A, d->text); ShowWindow(GetDlgItem(h, IDC_B), d->repair ? SW_SHOW : SW_HIDE); SetFocus(GetDlgItem(h, IDCANCEL)); return FALSE; }
    if (m == WM_CTLCOLORSTATIC && GetDlgCtrlID((HWND)l) == IDC_A) { SetBkColor((HDC)w, GetSysColor(COLOR_WINDOW)); return (INT_PTR)GetSysColorBrush(COLOR_WINDOW); }
    if (m == WM_COMMAND) { if (LOWORD(w) == IDC_B) EndDialog(h, 1); if (LOWORD(w) == IDCANCEL || LOWORD(w) == IDOK) EndDialog(h, 0); }
    return FALSE;
}
bool reportDlg(HWND h, const std::wstring& t, const std::wstring& s, bool r) { RepD d{ t, s, r }; return run(h, IDD_REPORT, repProc, &d) == 1; }

struct UndD { Disk* d; unsigned dir; bool changed; std::vector<DirEnt> list; };
static INT_PTR CALLBACK undProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    UndD* d = self<UndD>(h, m, l);
    auto fill = [&] {
        d->list = d->d->listDeleted(d->dir); SendDlgItemMessageW(h, IDC_A, LB_RESETCONTENT, 0, 0);
        for (auto& e : d->list) SendDlgItemMessageW(h, IDC_A, LB_ADDSTRING, 0, (LPARAM)(stW(e.name) + L"\t" + commas(e.size) + L" bytes").c_str());
        if (d->list.empty()) SendDlgItemMessageW(h, IDC_A, LB_ADDSTRING, 0, (LPARAM)L"No deleted files were found here.");
        EnableWindow(GetDlgItem(h, IDC_C), !d->list.empty());
    };
    if (m == WM_INITDIALOG) { int t = 80; SendDlgItemMessageW(h, IDC_A, LB_SETTABSTOPS, 1, (LPARAM)&t); SendDlgItemMessageW(h, IDC_B, EM_SETLIMITTEXT, 1, 0); fill(); return TRUE; }
    if (m == WM_COMMAND) {
        if (LOWORD(w) == IDC_C) {
            int i = (int)SendDlgItemMessageW(h, IDC_A, LB_GETCURSEL, 0, 0); std::string c = wSt(getText(h, IDC_B));
            if (i < 0 || i >= (int)d->list.size() || c.empty()) { errorBox(h, "Pick a file and type its first letter."); return TRUE; }
            try { d->d->undelete(d->dir, d->list[i], upper(c)[0]); d->changed = true; std::wstring ok = L"Recovered " + stW(upper(c).substr(0, 1) + d->list[i].name.substr(1)) + L"."; fill(); if (d->list.empty()) SendDlgItemMessageW(h, IDC_A, LB_RESETCONTENT, 0, 0); SendDlgItemMessageW(h, IDC_A, LB_ADDSTRING, 0, (LPARAM)ok.c_str()); setText(h, IDC_B, L""); SetFocus(GetDlgItem(h, d->list.empty() ? IDCANCEL : IDC_A)); } catch (Err& e) { errorBox(h, e.what()); }
        }
        if (LOWORD(w) == IDCANCEL) EndDialog(h, 0);
    }
    return FALSE;
}
bool undeleteDlg(HWND h, Disk& d, unsigned dir) { UndD u{ &d, dir, false, {} }; run(h, IDD_UNDEL, undProc, &u); return u.changed; }

static INT_PTR CALLBACK pickProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* v = self<const std::vector<std::wstring>>(h, m, l);
    if (m == WM_INITDIALOG) { for (auto& s : *v) SendDlgItemMessageW(h, IDC_A, LB_ADDSTRING, 0, (LPARAM)s.c_str()); SendDlgItemMessageW(h, IDC_A, LB_SETCURSEL, 0, 0); return TRUE; }
    if (m == WM_COMMAND) { if (LOWORD(w) == IDOK || (LOWORD(w) == IDC_A && HIWORD(w) == LBN_DBLCLK)) EndDialog(h, SendDlgItemMessageW(h, IDC_A, LB_GETCURSEL, 0, 0) + 1); else if (LOWORD(w) == IDCANCEL) EndDialog(h, 0); }
    return FALSE;
}
int pickDlg(HWND h, const std::vector<std::wstring>& v) { return (int)run(h, IDD_PICK, pickProc, (void*)&v) - 1; }

static INT_PTR CALLBACK attrProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    int* s = self<int>(h, m, l); static const int id[] = { IDC_A, IDC_B, IDC_C };
    if (m == WM_INITDIALOG) { for (int i = 0; i < 3; i++) { if (s[i] != 2) SendDlgItemMessageW(h, id[i], BM_SETSTYLE, BS_AUTOCHECKBOX, 1); CheckDlgButton(h, id[i], s[i]); } return TRUE; }
    if (m == WM_COMMAND) { if (LOWORD(w) == IDOK) { for (int i = 0; i < 3; i++) s[i] = IsDlgButtonChecked(h, id[i]); EndDialog(h, 1); } if (LOWORD(w) == IDCANCEL) EndDialog(h, 0); }
    return FALSE;
}
bool attrDlg(HWND h, int s[3]) { return run(h, IDD_ATTR, attrProc, s) == 1; }

static INT_PTR CALLBACK aboutProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_INITDIALOG) { SendDlgItemMessageW(h, IDC_B, WM_SETFONT, (WPARAM)boldFont, 0); return TRUE; }
    if (m == WM_DRAWITEM) { auto* d = (DRAWITEMSTRUCT*)l; int s = std::min(d->rcItem.right, d->rcItem.bottom); HICON i = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, s, s, 0); FillRect(d->hDC, &d->rcItem, GetSysColorBrush(COLOR_BTNFACE)); DrawIconEx(d->hDC, 0, 0, i, s, s, 0, 0, DI_NORMAL); DestroyIcon(i); return TRUE; }
    if (m == WM_COMMAND && (LOWORD(w) == IDCANCEL || LOWORD(w) == IDOK)) EndDialog(h, 0);
    return FALSE;
}
void aboutDlg(HWND h) { run(h, IDD_ABOUT, aboutProc, nullptr); }

struct AutoD { std::wstring name; bool gem; };
static INT_PTR CALLBACK autoProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    AutoD* d = self<AutoD>(h, m, l);
    if (m == WM_INITDIALOG) { setText(h, IDC_A, L"Program: " + d->name); CheckRadioButton(h, IDC_B, IDC_C, d->gem ? IDC_C : IDC_B); return TRUE; }
    if (m == WM_COMMAND) { if (LOWORD(w) == IDOK) EndDialog(h, checked(h, IDC_B) ? 1 : 2); if (LOWORD(w) == IDCANCEL) EndDialog(h, 0); }
    return FALSE;
}
int autorunDlg(HWND h, const std::wstring& n, bool gem) { AutoD d{ n, gem }; return (int)run(h, IDD_AUTORUN, autoProc, &d); }

struct ConD { std::wstring name; bool all; };
static INT_PTR CALLBACK conProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    ConD* d = self<ConD>(h, m, l);
    if (m == WM_INITDIALOG) { setText(h, IDC_A, d->name + L" is already in this folder."); return TRUE; }
    if (m == WM_COMMAND) switch (LOWORD(w)) { case IDYES: case IDNO: case IDIGNORE: case IDCANCEL: d->all = checked(h, IDC_B); EndDialog(h, LOWORD(w)); }
    return FALSE;
}
int conflictDlg(HWND h, const std::wstring& n, bool& all) { ConD d{ n, false }; int r = (int)run(h, IDD_CONFLICT, conProc, &d); all = d.all; return r; }

static INT_PTR CALLBACK packProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* t = self<const std::wstring>(h, m, l);
    if (m == WM_INITDIALOG) { setText(h, IDC_A, *t); CheckRadioButton(h, IDC_B, IDC_D, IDC_B + S.pack); CheckDlgButton(h, IDC_E, !S.packAsk); SetFocus(GetDlgItem(h, IDC_B + S.pack)); return FALSE; }
    if (m == WM_COMMAND) { if (LOWORD(w) == IDOK) { S.pack = checked(h, IDC_D) ? 2 : checked(h, IDC_C) ? 1 : 0; S.packAsk = !checked(h, IDC_E); saveSettings(); EndDialog(h, 1); } if (LOWORD(w) == IDCANCEL) EndDialog(h, 0); }
    return FALSE;
}
bool packDlg(HWND h, const std::wstring& t) { return run(h, IDD_PACK, packProc, (void*)&t) == 1; }

static INT_PTR CALLBACK setProc(HWND h, UINT m, WPARAM w, LPARAM) {
    if (m == WM_INITDIALOG) { setText(h, IDC_A, S.hatari); setText(h, IDC_C, S.steem); setText(h, IDC_E, S.upx); CheckRadioButton(h, IDC_G, IDC_H, S.useSteem ? IDC_H : IDC_G); CheckDlgButton(h, IDC_I, S.bak); return TRUE; }
    if (m == WM_COMMAND) switch (LOWORD(w)) {
    case IDC_B: case IDC_D: case IDC_F: { std::vector<std::wstring> f; if (openDlg(h, L"Find the program", L"Programs (*.exe)\0*.exe\0", f, false)) { setText(h, LOWORD(w) - 1, f[0]); if (LOWORD(w) != IDC_F) CheckRadioButton(h, IDC_G, IDC_H, LOWORD(w) == IDC_D ? IDC_H : IDC_G); } break; }
    case IDOK: S.hatari = getText(h, IDC_A); S.steem = getText(h, IDC_C); S.upx = getText(h, IDC_E); S.useSteem = checked(h, IDC_H); S.bak = checked(h, IDC_I); saveSettings(); EndDialog(h, 1); break;
    case IDCANCEL: EndDialog(h, 0);
    }
    return FALSE;
}
bool settingsDlg(HWND h) { return run(h, IDD_SETTINGS, setProc, nullptr) == 1; }

// ------------------------------------------------------------ hex view control
#define HXM_READONLY (WM_USER + 1)
#define HXM_GOTO (WM_USER + 2)
#define HXM_GET (WM_USER + 3)        // Bytes*
#define HXM_POS (WM_USER + 4)
#define HXN_MOVED 1
struct Hex { Bytes d, orig; int cur = 0, top = 0, cw = 8, ch = 16; bool ascii = false, low = false, ro = true; };
static void hexScroll(HWND h, Hex* x) {
    RECT r; GetClientRect(h, &r); SCROLLINFO s{ sizeof s, SIF_ALL }; int rows = std::max(1L, r.bottom / x->ch), lines = ((int)x->d.size() + 15) / 16;
    x->top = std::clamp(x->top, 0, std::max(0, lines - rows)); s.nMax = std::max(0, lines - 1); s.nPage = rows; s.nPos = x->top; SetScrollInfo(h, SB_VERT, &s, TRUE); InvalidateRect(h, nullptr, FALSE);
}
static void hexMove(HWND h, Hex* x, int p) {
    if (x->d.empty()) return;
    x->cur = std::clamp(p, 0, (int)x->d.size() - 1); x->low = false; RECT r; GetClientRect(h, &r); int rows = std::max(1L, r.bottom / x->ch), ln = x->cur / 16;
    if (ln < x->top) x->top = ln; if (ln >= x->top + rows) x->top = ln - rows + 1;
    hexScroll(h, x); SendMessageW(GetParent(h), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(h), HXN_MOVED), (LPARAM)h);
}
static LRESULT CALLBACK hexProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Hex* x = (Hex*)GetWindowLongPtrW(h, 0); RECT r;
    switch (m) {
    case WM_NCCREATE: x = new Hex; SetWindowLongPtrW(h, 0, (LONG_PTR)x); break;
    case WM_NCDESTROY: delete x; break;
    case WM_CREATE: { HDC dc = GetDC(h); HGDIOBJ o = SelectObject(dc, monoFont); TEXTMETRICW t; GetTextMetricsW(dc, &t); x->cw = t.tmAveCharWidth; x->ch = t.tmHeight + sc(2); SelectObject(dc, o); ReleaseDC(h, dc); return 0; }
    case HXM_READONLY: x->ro = w; return 0;
    case HXM_GOTO: hexMove(h, x, (int)w); return 0;
    case HXM_POS: return x->cur;
    case HXM_GET: *(Bytes*)l = x->d; return 0;
    case WM_SIZE: hexScroll(h, x); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_GETDLGCODE: return DLGC_WANTARROWS | DLGC_WANTCHARS | (x->ro ? 0 : DLGC_WANTTAB);
    case WM_SETFOCUS: case WM_KILLFOCUS: InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_VSCROLL: { SCROLLINFO s{ sizeof s, SIF_ALL }; GetScrollInfo(h, SB_VERT, &s); int p = x->top; switch (LOWORD(w)) { case SB_LINEUP: p--; break; case SB_LINEDOWN: p++; break; case SB_PAGEUP: p -= s.nPage; break; case SB_PAGEDOWN: p += s.nPage; break; case SB_THUMBTRACK: p = s.nTrackPos; break; case SB_TOP: p = 0; break; case SB_BOTTOM: p = s.nMax; } x->top = p; hexScroll(h, x); return 0; }
    case WM_MOUSEWHEEL: x->top -= GET_WHEEL_DELTA_WPARAM(w) * 3 / WHEEL_DELTA; hexScroll(h, x); return 0;
    case WM_LBUTTONDOWN: {
        SetFocus(h); int col = (GET_X_LPARAM(l) - sc(4)) / x->cw, ln = x->top + GET_Y_LPARAM(l) / x->ch; int hc = col - 8, ac = col - 58, b = -1;
        if (hc >= 0 && hc < 49) { if (hc > 24) hc--; b = std::min(15, hc / 3); x->ascii = false; } else if (ac >= 0 && ac < 16) { b = ac; x->ascii = true; }
        if (b >= 0) hexMove(h, x, ln * 16 + b); return 0;
    }
    case WM_KEYDOWN: {
        GetClientRect(h, &r); int pg = std::max(1L, r.bottom / x->ch - 1) * 16; bool c = GetKeyState(VK_CONTROL) < 0;
        switch (w) { case VK_LEFT: hexMove(h, x, x->cur - 1); break; case VK_RIGHT: hexMove(h, x, x->cur + 1); break; case VK_UP: if (x->cur >= 16) hexMove(h, x, x->cur - 16); break; case VK_DOWN: if (x->cur + 16 < (int)x->d.size()) hexMove(h, x, x->cur + 16); break; case VK_PRIOR: hexMove(h, x, x->cur - pg); break; case VK_NEXT: hexMove(h, x, x->cur + pg); break; case VK_HOME: hexMove(h, x, c ? 0 : x->cur & ~15); break; case VK_END: hexMove(h, x, c ? (int)x->d.size() - 1 : x->cur | 15); break; case VK_TAB: x->ascii = !x->ascii; InvalidateRect(h, nullptr, FALSE); }
        return 0;
    }
    case WM_CHAR: {
        if (x->ro || x->d.empty() || w < 32) return 0;
        if (x->ascii) { std::string s = wSt(std::wstring(1, (wchar_t)w)); x->d[x->cur] = s[0]; hexMove(h, x, x->cur + 1); return 0; }
        int v = w >= '0' && w <= '9' ? w - '0' : (w | 32) >= 'a' && (w | 32) <= 'f' ? (w | 32) - 'a' + 10 : -1; if (v < 0) { MessageBeep(0); return 0; }
        uint8_t& b = x->d[x->cur]; if (x->low) { b = (b & 0xF0) | v; hexMove(h, x, x->cur + 1); } else { b = (b & 0x0F) | v << 4; x->low = true; InvalidateRect(h, nullptr, FALSE); }
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC wdc = BeginPaint(h, &ps); GetClientRect(h, &r); HDC dc = CreateCompatibleDC(wdc); HBITMAP bm = CreateCompatibleBitmap(wdc, r.right, r.bottom); HGDIOBJ ob = SelectObject(dc, bm), of = SelectObject(dc, monoFont);
        FillRect(dc, &r, GetSysColorBrush(COLOR_WINDOW)); SetBkMode(dc, TRANSPARENT); int X = sc(4); bool foc = GetFocus() == h;
        for (int ln = x->top, y = 0; y < r.bottom && ln * 16 < (int)x->d.size(); ln++, y += x->ch) {
            if (!x->ro && (ln & 31) == 0 && ln) { HPEN p = CreatePen(PS_SOLID, 1, RGB(210, 215, 220)); HGDIOBJ o = SelectObject(dc, p); MoveToEx(dc, 0, y, nullptr); LineTo(dc, r.right, y); SelectObject(dc, o); DeleteObject(p); }
            wchar_t t[16]; wsprintfW(t, L"%06X", ln * 16); SetTextColor(dc, RGB(120, 130, 140)); TextOutW(dc, X, y, t, 6);
            for (int i = 0; i < 16 && ln * 16 + i < (int)x->d.size(); i++) {
                int o = ln * 16 + i; uint8_t b = x->d[o]; bool ch = o < (int)x->orig.size() && x->orig[o] != b, cur = o == x->cur && !x->ro;
                int hx = X + (8 + i * 3 + (i > 7)) * x->cw, ax = X + (58 + i) * x->cw;
                if (cur) { RECT q{ hx - 1, y, hx + x->cw * 2 + 1, y + x->ch }, z{ ax, y, ax + x->cw, y + x->ch }; HBRUSH on = CreateSolidBrush(RGB(38, 120, 86)), off = CreateSolidBrush(RGB(200, 225, 213)); FillRect(dc, &q, !x->ascii && foc ? on : off); FillRect(dc, &z, x->ascii && foc ? on : off); DeleteObject(on); DeleteObject(off); }
                wsprintfW(t, L"%02X", b); COLORREF n = ch ? RGB(200, 40, 20) : b ? RGB(30, 40, 50) : RGB(170, 178, 186);
                SetTextColor(dc, cur && !x->ascii && foc ? RGB(255, 255, 255) : n); TextOutW(dc, hx, y, t, 2);
                std::wstring c = b < 32 || b == 127 ? L"." : stW(std::string(1, (char)b)); SetTextColor(dc, cur && x->ascii && foc ? RGB(255, 255, 255) : b < 32 ? RGB(170, 178, 186) : n); TextOutW(dc, ax, y, c.c_str(), (int)c.size());
            }
        }
        BitBlt(wdc, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY); SelectObject(dc, of); SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc); EndPaint(h, &ps); return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}
void setHexData(HWND h, const Bytes& b) { Hex* x = (Hex*)GetWindowLongPtrW(h, 0); x->d = x->orig = b; x->cur = x->top = 0; x->low = false; hexScroll(h, x); }

// ------------------------------------------------------------ editor windows
struct EdW { HWND owner, body, go, find, save, info; Bytes* data; bool hex, ro, saved; int spt, sides; std::vector<HWND> bar; std::string eol; const std::wstring* fixed; std::wstring orig; };
static Bytes parseFind(const std::wstring& t) {      // $41 42 43 or plain text
    std::string s = wSt(t); Bytes r;
    if (!s.empty() && s[0] == '$') { int n = 0, v = 0; for (char c : s.substr(1)) { int k = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; if (k < 0) continue; v = v << 4 | k; if (++n == 2) { r.push_back(v); n = v = 0; } } return r; }
    return Bytes(s.begin(), s.end());
}
static void edInfo(EdW* e) {
    if (!e->hex) return;
    int p = (int)SendMessageW(e->body, HXM_POS, 0, 0); std::wstring s = wfmt(L"Offset $%X (%d)", p, p);
    if (e->spt) { int n = p / 512; s += wfmt(L"     Sector %d: track %d, side %d, sector %d", n, n / (e->spt * e->sides), n / e->spt % e->sides, n % e->spt + 1); }
    SetWindowTextW(e->info, s.c_str());
}
static std::wstring edText(HWND h) { return getText(h, 0); }
static void edFind(EdW* e) {
    std::wstring t = edText(e->find); if (t.empty()) { SetFocus(e->find); return; }
    if (e->hex) {
        Bytes f = parseFind(t), d; if (f.empty()) return; SendMessageW(e->body, HXM_GET, 0, (LPARAM)&d); size_t p = SendMessageW(e->body, HXM_POS, 0, 0) + 1; bool txt = t[0] != '$';
        auto eq = [&](uint8_t a, uint8_t b) { return a == b || (txt && toupper(a) == toupper(b)); };
        auto it = p < d.size() ? std::search(d.begin() + p, d.end(), f.begin(), f.end(), eq) : d.end(); if (it == d.end()) it = std::search(d.begin(), d.end(), f.begin(), f.end(), eq);
        if (it == d.end()) MessageBeep(MB_ICONINFORMATION); else { SendMessageW(e->body, HXM_GOTO, it - d.begin(), 0); SetFocus(e->body); }
    } else {
        std::wstring b = edText(e->body); auto low = [](std::wstring s) { if (!s.empty()) CharLowerBuffW(&s[0], (DWORD)s.size()); return s; }; b = low(b); t = low(t); DWORD a, z; SendMessageW(e->body, EM_GETSEL, (WPARAM)&a, (LPARAM)&z);
        size_t p = b.find(t, z); if (p == std::wstring::npos) p = b.find(t); if (p == std::wstring::npos) { MessageBeep(MB_ICONINFORMATION); return; }
        SetFocus(e->body); SendMessageW(e->body, EM_SETSEL, p, p + t.size()); SendMessageW(e->body, EM_SCROLLCARET, 0, 0);
    }
}
static bool edDirty(EdW* e) { if (e->ro) return false; if (e->hex) { Bytes d; SendMessageW(e->body, HXM_GET, 0, (LPARAM)&d); return d != *e->data; } return edText(e->body) != e->orig; }
static void edSave(HWND h, EdW* e) {
    if (e->hex) SendMessageW(e->body, HXM_GET, 0, (LPARAM)e->data);
    else { std::string s = wSt(edText(e->body)), o; for (char c : s) if (c == '\n') o += e->eol; else if (c != '\r') o += c; e->data->assign(o.begin(), o.end()); }
    e->saved = true; EnableWindow(e->owner, TRUE); DestroyWindow(h);
}
static LRESULT CALLBACK edProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    EdW* e = (EdW*)GetWindowLongPtrW(h, GWLP_USERDATA);
    switch (m) {
    case WM_CREATE: {
        e = (EdW*)((CREATESTRUCTW*)l)->lpCreateParams; SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)e);
        auto mk = [&](const wchar_t* c, const wchar_t* t, DWORD s, int id) { HWND x = CreateWindowExW(!lstrcmpW(c, L"EDIT") ? WS_EX_CLIENTEDGE : 0, c, t, WS_CHILD | WS_VISIBLE | s, 0, 0, 10, 10, h, (HMENU)(INT_PTR)id, hInst, nullptr); SendMessageW(x, WM_SETFONT, (WPARAM)uiFont, 0); return x; };
        if (e->hex) { e->body = CreateWindowExW(WS_EX_CLIENTEDGE, L"STHexView", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP, 0, 0, 10, 10, h, (HMENU)50, hInst, nullptr); setHexData(e->body, *e->data); SendMessageW(e->body, HXM_READONLY, e->ro, 0); }
        else {
            e->body = mk(L"EDIT", L"", ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_NOHIDESEL | WS_VSCROLL | WS_HSCROLL | (e->ro ? ES_READONLY : ES_WANTRETURN), 50); SendMessageW(e->body, WM_SETFONT, (WPARAM)monoFont, 0); SendMessageW(e->body, EM_SETLIMITTEXT, 0x7FFFFFFE, 0); int tab = 32; SendMessageW(e->body, EM_SETTABSTOPS, 1, (LPARAM)&tab);
            if (e->fixed) SetWindowTextW(e->body, e->fixed->c_str());
            else { std::string s(e->data->begin(), e->data->end()), o; e->eol = s.find("\r\n") != std::string::npos ? "\r\n" : s.find('\n') != std::string::npos ? "\n" : s.find('\r') != std::string::npos ? "\r" : "\r\n"; for (size_t i = 0; i < s.size(); i++) { if (s[i] == '\r') { o += "\r\n"; if (i + 1 < s.size() && s[i + 1] == '\n') i++; } else if (s[i] == '\n') o += "\r\n"; else o += s[i]; } SetWindowTextW(e->body, stW(o).c_str()); }
            e->orig = edText(e->body);
        }
        e->go = nullptr; if (e->hex) { e->bar.push_back(mk(L"STATIC", e->spt ? L"Sector:" : L"Offset $:", SS_CENTERIMAGE | SS_RIGHT, 0)); e->go = mk(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, 51); e->bar.push_back(e->go); e->bar.push_back(mk(L"BUTTON", L"Go", WS_TABSTOP, 52)); }
        e->bar.push_back(mk(L"STATIC", e->hex ? L"Find text or $hex:" : L"Find:", SS_CENTERIMAGE | SS_RIGHT, 0)); e->find = mk(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, 53); e->bar.push_back(e->find); e->bar.push_back(mk(L"BUTTON", L"Next", WS_TABSTOP, 54));
        e->save = mk(L"BUTTON", e->ro ? L"Close" : e->spt ? L"Apply" : L"Save", WS_TABSTOP, 55); e->info = mk(L"STATIC", L"", SS_CENTERIMAGE, 0); edInfo(e); return 0;
    }
    case WM_SIZE: {
        int W = LOWORD(l), H = HIWORD(l), y = sc(6), x = sc(6), bh = sc(24); for (HWND c : e->bar) { wchar_t k[16]; GetClassNameW(c, k, 16); int cw = !lstrcmpiW(k, L"Static") ? sc(e->hex && c == e->bar[0] ? 58 : e->hex ? 108 : 34) : !lstrcmpiW(k, L"Button") ? sc(48) : sc(c == e->go ? 70 : 150); MoveWindow(c, x, y, cw, bh, TRUE); x += cw + sc(5); }
        MoveWindow(e->save, W - sc(76), y, sc(70), bh, TRUE); int ih = e->hex ? sc(22) : 0; MoveWindow(e->body, 0, y * 2 + bh, W, H - y * 2 - bh - ih, TRUE); MoveWindow(e->info, sc(8), H - ih, W, ih, TRUE); return 0;
    }
    case WM_SETFOCUS: SetFocus(e->body); return 0;
    case WM_CTLCOLORSTATIC: if ((HWND)l == e->body) { SetBkColor((HDC)w, GetSysColor(COLOR_WINDOW)); return (LRESULT)GetSysColorBrush(COLOR_WINDOW); } break;
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case 50: if (e->hex) edInfo(e); return 0;
        case 52: { std::wstring t = edText(e->go); if (!t.empty()) { if (t[0] == L'$') t.erase(0, 1); long v = wcstol(t.c_str(), nullptr, e->spt ? 10 : 16); SendMessageW(e->body, HXM_GOTO, e->spt ? v * 512 : v, 0); SetFocus(e->body); } return 0; }
        case 54: edFind(e); return 0;
        case 55: if (e->ro) SendMessageW(h, WM_CLOSE, 0, 0); else edSave(h, e); return 0;
        }
        break;
    case WM_CLOSE:
        if (edDirty(e)) { int a = ask(h, L"Keep your changes?", MB_YESNOCANCEL | MB_ICONQUESTION); if (a == IDCANCEL) return 0; if (a == IDYES) { edSave(h, e); return 0; } }
        EnableWindow(e->owner, TRUE); DestroyWindow(h); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static HWND popup(HWND owner, const wchar_t* cls, const std::wstring& title, int w, int ht, void* p) {
    RECT r; GetWindowRect(owner, &r); RECT wa; MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &mi); wa = mi.rcWork;
    w = std::min<int>(w, wa.right - wa.left); ht = std::min<int>(ht, wa.bottom - wa.top); int x = std::clamp<int>((r.left + r.right - w) / 2, wa.left, wa.right - w), y = std::clamp<int>((r.top + r.bottom - ht) / 2, wa.top, wa.bottom - ht);
    HWND h = CreateWindowExW(0, cls, title.c_str(), WS_OVERLAPPEDWINDOW & ~WS_MINIMIZEBOX, x, y, w, ht, owner, nullptr, hInst, p); EnableWindow(owner, FALSE); ShowWindow(h, SW_SHOW); return h;
}
static void pump(HWND h, EdW* e) {
    MSG m; while (IsWindow(h)) {
        BOOL g = GetMessageW(&m, nullptr, 0, 0); if (g <= 0) { if (!g) PostQuitMessage((int)m.wParam); break; }
        if (m.message == WM_KEYDOWN && e) {
            bool c = GetKeyState(VK_CONTROL) < 0;
            if (c && m.wParam == 'S' && !e->ro) { SendMessageW(h, WM_COMMAND, 55, 0); continue; }
            if (c && m.wParam == 'F') { SetFocus(e->find); SendMessageW(e->find, EM_SETSEL, 0, -1); continue; }
            if (c && m.wParam == 'A' && (m.hwnd == e->find || (!e->hex && m.hwnd == e->body))) { SendMessageW(m.hwnd, EM_SETSEL, 0, -1); continue; }
            if (m.wParam == VK_F3) { edFind(e); continue; }
            if (m.wParam == VK_ESCAPE) { SendMessageW(h, WM_CLOSE, 0, 0); continue; }
            if (m.wParam == VK_RETURN && m.hwnd == e->find) { edFind(e); continue; }
            if (m.wParam == VK_RETURN && m.hwnd == e->go) { SendMessageW(h, WM_COMMAND, 52, 0); continue; }
        }
        TranslateMessage(&m); DispatchMessageW(&m);
    }
}
static bool editor(HWND h, const std::wstring& t, EdW& e) { e.owner = h; e.saved = false; HWND w = popup(h, L"STEditor", t, sc(e.hex ? 760 : 820), sc(600), &e); SetFocus(e.body); pump(w, &e); SetActiveWindow(h); return e.saved; }
bool editTextWin(HWND h, const std::wstring& t, Bytes& d, bool ro, const std::wstring* fixed) { EdW e{}; e.data = &d; e.ro = ro; e.fixed = fixed; return editor(h, t, e); }
bool editHexWin(HWND h, const std::wstring& t, Bytes& d, bool ro, int spt, int sides) { EdW e{}; e.data = &d; e.hex = true; e.ro = ro; e.spt = spt; e.sides = sides; return editor(h, t, e); }

// ------------------------------------------------------------ pictures
HBITMAP picBitmap(const Pic& p) {
    BITMAPINFO b{}; b.bmiHeader = { sizeof(BITMAPINFOHEADER), p.w, -p.h, 1, 32, BI_RGB, 0, 0, 0, 0, 0 }; void* bits = nullptr;
    HBITMAP h = CreateDIBSection(nullptr, &b, DIB_RGB_COLORS, &bits, nullptr, 0); if (h) memcpy(bits, p.rgb.data(), p.rgb.size() * 4); return h;
}
void paintPic(HDC dc, RECT r, const Pic& p, HBITMAP bmp, COLORREF bg, bool whole) {
    HBRUSH b = CreateSolidBrush(bg); if (!p.ok() || !bmp) { FillRect(dc, &r, b); DeleteObject(b); return; }
    double W = r.right - r.left, H = r.bottom - r.top, pw = p.w * p.ax, ph = p.h * p.ay, s = std::min(W / pw, H / ph); if (whole && s >= 1) s = std::floor(s); 
    int w = std::max(1, (int)(pw * s)), h = std::max(1, (int)(ph * s)), x = r.left + (int)(W - w) / 2, y = r.top + (int)(H - h) / 2;
    ExcludeClipRect(dc, x, y, x + w, y + h); FillRect(dc, &r, b); DeleteObject(b); SelectClipRgn(dc, nullptr);
    // area-averaged, so dithered screens keep their real brightness at any size
    Pic o; o.w = w; o.h = h; o.rgb.resize((size_t)w * h); struct Span { int a, b; float fa, fb; };
    auto spans = [](int n, int src) { std::vector<Span> v(n); double k = (double)src / n; for (int i = 0; i < n; i++) { double p = i * k, q = std::min<double>(src, (i + 1) * k); int a = (int)p, b = std::min(src - 1, (int)std::ceil(q) - 1); v[i] = { a, std::max(a, b), (float)(std::min<double>(a + 1, q) - p), (float)(q - std::max(a, b)) }; } return v; };
    auto X = spans(w, p.w), Y = spans(h, p.h);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        float t[3] = {}, n = 0; for (int v = Y[j].a; v <= Y[j].b; v++) { float fy = v == Y[j].a ? Y[j].fa : v == Y[j].b ? Y[j].fb : 1; for (int u = X[i].a; u <= X[i].b; u++) { float f = fy * (u == X[i].a ? X[i].fa : u == X[i].b ? X[i].fb : 1); uint32_t c = p.rgb[(size_t)v * p.w + u]; t[0] += (c >> 16 & 255) * f; t[1] += (c >> 8 & 255) * f; t[2] += (c & 255) * f; n += f; } }
        o.rgb[(size_t)j * w + i] = (uint32_t)(t[0] / n + .5f) << 16 | (uint32_t)(t[1] / n + .5f) << 8 | (uint32_t)(t[2] / n + .5f);
    }
    HBITMAP sb = picBitmap(o); HDC m = CreateCompatibleDC(dc); HGDIOBJ ob = SelectObject(m, sb); BitBlt(dc, x, y, w, h, m, 0, 0, SRCCOPY); SelectObject(m, ob); DeleteDC(m); DeleteObject(sb);
}
struct PicW { HWND owner; const Pic* p; HBITMAP b; };
static LRESULT CALLBACK pvProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    PicW* e = (PicW*)GetWindowLongPtrW(h, GWLP_USERDATA);
    switch (m) {
    case WM_CREATE: SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams); return 0;
    case WM_ERASEBKGND: return 1; case WM_SIZE: InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r); paintPic(dc, r, *e->p, e->b, RGB(24, 26, 30), true); EndPaint(h, &ps); return 0; }
    case WM_KEYDOWN: if (w != VK_ESCAPE && w != VK_RETURN && w != VK_SPACE) return 0; [[fallthrough]];
    case WM_LBUTTONUP: case WM_CLOSE: EnableWindow(e->owner, TRUE); DestroyWindow(h); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
void pictureWin(HWND h, const std::wstring& t, const Pic& p) {
    PicW e{ h, &p, picBitmap(p) }; double pw = p.w * p.ax, ph = p.h * p.ay; int s = std::max(1, (int)std::min(1000 / pw, 700 / ph)); RECT r{ 0, 0, std::min(1000, (int)pw * s), std::min(700, (int)ph * s) }; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    HWND w = popup(h, L"STPicture", t, r.right - r.left, r.bottom - r.top, &e); pump(w, nullptr); SetActiveWindow(h); DeleteObject(e.b);
}
static bool pngClsid(CLSID& c) { UINT n = 0, s = 0; GetImageEncodersSize(&n, &s); if (!s) return false; Bytes b(s); auto* i = (ImageCodecInfo*)b.data(); GetImageEncoders(n, s, i); for (UINT k = 0; k < n; k++) if (!lstrcmpW(i[k].MimeType, L"image/png")) { c = i[k].Clsid; return true; } return false; }
bool savePng(const Pic& p, const std::wstring& path) { Bitmap b(p.w, p.h * p.ay, PixelFormat32bppRGB); BitmapData d; Rect r(0, 0, p.w, p.h * p.ay); if (b.LockBits(&r, ImageLockModeWrite, PixelFormat32bppRGB, &d) != Ok) return false; for (int y = 0; y < p.h * p.ay; y++) memcpy((uint8_t*)d.Scan0 + y * d.Stride, &p.rgb[(size_t)(y / p.ay) * p.w], p.w * 4); b.UnlockBits(&d); CLSID c; return pngClsid(c) && b.Save(path.c_str(), &c, nullptr) == Ok; }
std::unique_ptr<Bitmap> clipboardPicture(HWND h) {
    std::unique_ptr<Bitmap> r; if (!OpenClipboard(h)) return r;
    if (HBITMAP b = (HBITMAP)GetClipboardData(CF_BITMAP)) { Bitmap t(b, nullptr); if (t.GetLastStatus() == Ok) r.reset(t.Clone(0, 0, t.GetWidth(), t.GetHeight(), PixelFormat32bppRGB)); }
    CloseClipboard(); return r;
}
struct FileDrop : IDropTarget {      // hands the first dropped file to the window as WM_APP + 5
    HWND h; bool ok = false; FORMATETC f{ CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; FileDrop(HWND w) : h(w) {} virtual ~FileDrop() {}
    STDMETHODIMP QueryInterface(REFIID i, void** p) override { if (i == IID_IUnknown || i == IID_IDropTarget) { *p = this; return S_OK; } *p = nullptr; return E_NOINTERFACE; } STDMETHODIMP_(ULONG) AddRef() override { return 1; } STDMETHODIMP_(ULONG) Release() override { return 1; }
    STDMETHODIMP DragEnter(IDataObject* d, DWORD k, POINTL p, DWORD* e) override { ok = d->QueryGetData(&f) == S_OK && IsWindowEnabled(h); return DragOver(k, p, e); } STDMETHODIMP DragOver(DWORD, POINTL, DWORD* e) override { *e = ok ? DROPEFFECT_COPY : DROPEFFECT_NONE; return S_OK; } STDMETHODIMP DragLeave() override { return S_OK; }
    STDMETHODIMP Drop(IDataObject* d, DWORD, POINTL, DWORD* e) override { *e = DROPEFFECT_NONE; STGMEDIUM m; if (!ok || FAILED(d->GetData(&f, &m))) return S_OK; HDROP q = (HDROP)m.hGlobal; auto* s = new std::wstring(DragQueryFileW(q, 0, nullptr, 0) + 1, 0); s->resize(DragQueryFileW(q, 0, &(*s)[0], (UINT)s->size())); ReleaseStgMedium(&m); *e = DROPEFFECT_COPY; PostMessageW(h, WM_APP + 5, 0, (LPARAM)s); return S_OK; }
};
static const wchar_t PICFILTER[] = L"Pictures\0*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff;*.webp;*.heic;*.pi1;*.pi2;*.pi3;*.pc1;*.pc2;*.pc3;*.neo;*.iff;*.spu;*.spc;*.tny;*.img\0All files\0*.*\0";
struct PicD { std::wstring file; bool clip; std::string* name; Bytes* data; std::unique_ptr<Bitmap> src; RectF crop{ 0, 0, 1, 1 }; bool drag = false; PointF a; StPic st; Pic view; HBITMAP bmp = nullptr; HWND h; std::unique_ptr<FileDrop> drop; bool asking = false, more = false; };
static RectF srcRect(PicD* d, RECT r) { float W = r.right, H = r.bottom, w = d->src->GetWidth(), h = d->src->GetHeight(), s = std::min(W / w, H / h); return RectF((W - w * s) / 2, (H - h * s) / 2, w * s, h * s); }
static std::vector<uint32_t> screenFrom(Bitmap& src, RectF crop, int res, int fit) {
    int w = res ? 640 : 320, ht = res == 2 ? 400 : 200; float iw = src.GetWidth(), ih = src.GetHeight(), cx = crop.X * iw, cy = crop.Y * ih, cw = std::max(1.f, crop.Width * iw), ch = std::max(1.f, crop.Height * ih);
    float lw = 320, lh = 200; RectF dst(0, 0, lw, lh);
    if (fit == 0) { float s = std::min(lw / cw, lh / ch); dst = RectF((lw - cw * s) / 2, (lh - ch * s) / 2, cw * s, ch * s); }
    if (fit == 1) { float s = std::max(lw / cw, lh / ch), vw = lw / s, vh = lh / s; cx += (cw - vw) / 2; cy += (ch - vh) / 2; cw = vw; ch = vh; }
    dst.X *= w / lw; dst.Width *= w / lw; dst.Y *= ht / lh; dst.Height *= ht / lh;
    Bitmap b(w, ht, PixelFormat32bppRGB); { Graphics g(&b); g.Clear(Color(0, 0, 0)); g.SetInterpolationMode(iw <= w && ih <= ht && cw * 2 <= w ? InterpolationModeNearestNeighbor : InterpolationModeHighQualityBicubic); g.SetPixelOffsetMode(PixelOffsetModeHalf); ImageAttributes at; at.SetWrapMode(WrapModeTileFlipXY); g.DrawImage(&src, dst, cx, cy, cw, ch, UnitPixel, &at); }
    std::vector<uint32_t> px(w * ht); BitmapData bd; Rect r(0, 0, w, ht); b.LockBits(&r, ImageLockModeRead, PixelFormat32bppRGB, &bd); for (int y = 0; y < ht; y++) memcpy(&px[y * w], (uint8_t*)bd.Scan0 + y * bd.Stride, w * 4); b.UnlockBits(&bd); for (auto& c : px) c &= 0xFFFFFF;
    return px;
}
static StPic stFrom(Bitmap& src, RectF crop, const ConvertOpts& o, int fit) { return convertToSt(screenFrom(src, crop, o.res, fit), o); }
static void picConvert(PicD* d) {
    HWND h = d->h; EnableWindow(GetDlgItem(h, IDOK), d->src != nullptr); if (!d->src) return;
    ConvertOpts o; o.res = comboSel(h, IDC_C); o.dither = comboSel(h, IDC_E); o.ste = checked(h, IDC_F); o.bright = (int)SendDlgItemMessageW(h, IDC_G, TBM_GETPOS, 0, 0) - 50; o.contrast = (int)SendDlgItemMessageW(h, IDC_H, TBM_GETPOS, 0, 0) - 50;
    d->st = stFrom(*d->src, d->crop, o, comboSel(h, IDC_D)); d->view = renderSt(d->st.screen.data(), d->st.pal, o.res, ""); if (d->bmp) DeleteObject(d->bmp); d->bmp = picBitmap(d->view); InvalidateRect(GetDlgItem(h, IDC_B), nullptr, FALSE);
}
static std::string picExtOf(int f, int r) { return f == 2 ? "NEO" : (f ? "PC" : "PI") + std::to_string(r + 1); }
static Bytes picSave(const StPic& p, int f) { return f == 2 ? saveNeo(p) : f ? saveDegasPacked(p) : saveDegas(p); }
static std::string picExt(HWND h) { return picExtOf(comboSel(h, IDC_I), comboSel(h, IDC_C)); }
static std::unique_ptr<Bitmap> onWhite(Bitmap& t) { std::unique_ptr<Bitmap> b(new Bitmap(t.GetWidth(), t.GetHeight(), PixelFormat32bppRGB)); Graphics g(b.get()); g.Clear(Color(255, 255, 255)); g.DrawImage(&t, 0, 0, t.GetWidth(), t.GetHeight()); return b; }
static void turn(Bitmap& t, const Bytes& b) {       // phone photos (JPG) say which way up they are
    static const RotateFlipType T[] = { RotateNoneFlipX, Rotate180FlipNone, Rotate180FlipX, Rotate90FlipX, Rotate90FlipNone, Rotate270FlipX, Rotate270FlipNone };
    for (size_t p = 2; p + 4 < b.size() && b[0] == 0xFF && b[1] == 0xD8 && b[p] == 0xFF && b[p + 1] != 0xDA; p += 2 + be16(&b[p + 2])) {
        if (b[p + 1] != 0xE1 || p + 18 > b.size() || memcmp(&b[p + 4], "Exif\0", 6)) continue; size_t q = p + 10; bool le = b[q] == 'I'; auto w = [&](size_t o) { return o + 2 > b.size() ? 0u : le ? b[o] | b[o + 1] << 8 : (unsigned)be16(&b[o]); };
        size_t d = q + (le ? w(q + 4) | (size_t)w(q + 6) << 16 : (size_t)w(q + 4) << 16 | w(q + 6)); if (d >= b.size()) return; unsigned n = w(d); for (unsigned i = 0; i < n && i < 200; i++) if (w(d + 2 + i * 12) == 0x112) { unsigned o = w(d + 10 + i * 12); if (o >= 2 && o <= 8) t.RotateFlip(T[o - 2]); return; } return;
    }
}
static std::unique_ptr<Bitmap> wicPicture(const std::wstring& f) {      // WEBP and HEIC, where Windows has the codec
    std::unique_ptr<Bitmap> r; IWICImagingFactory* k = nullptr; IWICBitmapDecoder* d = nullptr; IWICBitmapFrameDecode* fr = nullptr; IWICFormatConverter* c = nullptr; UINT w = 0, h = 0;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void**)&k)) && SUCCEEDED(k->CreateDecoderFromFilename(f.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) && SUCCEEDED(d->GetFrame(0, &fr)) && SUCCEEDED(k->CreateFormatConverter(&c)) && SUCCEEDED(c->Initialize(fr, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) && SUCCEEDED(c->GetSize(&w, &h)) && w && h && (uint64_t)w * h < 120000000) {
        Bitmap t(w, h, PixelFormat32bppARGB); BitmapData bd; Rect q(0, 0, w, h); if (t.LockBits(&q, ImageLockModeWrite, PixelFormat32bppARGB, &bd) == Ok) { bool ok = SUCCEEDED(c->CopyPixels(nullptr, bd.Stride, bd.Stride * h, (BYTE*)bd.Scan0)); t.UnlockBits(&bd); if (ok) r = onWhite(t); } }
    if (c) c->Release(); if (fr) fr->Release(); if (d) d->Release(); if (k) k->Release(); return r;
}
static std::unique_ptr<Bitmap> readPicture(const std::wstring& f) {     // ST pictures work as a source too
    std::unique_ptr<Bitmap> b; Bytes by = readFile(f); std::string x = extOf(upper(narrow(f))); Pic p = loadPicture(by, x);
    if (p.ok()) { b.reset(new Bitmap(p.w, p.h * p.ay, PixelFormat32bppRGB)); BitmapData bd; Rect r(0, 0, p.w, p.h * p.ay); b->LockBits(&r, ImageLockModeWrite, PixelFormat32bppRGB, &bd); for (int y = 0; y < p.h * p.ay; y++) memcpy((uint8_t*)bd.Scan0 + y * bd.Stride, &p.rgb[(size_t)(y / p.ay) * p.w], p.w * 4); b->UnlockBits(&bd); return b; }
    { Bitmap t(f.c_str()); if (t.GetLastStatus() == Ok && t.GetWidth()) { auto o = onWhite(t); turn(*o, by); return o; } } return wicPicture(f);
}
static void picTake(PicD* d, std::unique_ptr<Bitmap>& b, const std::wstring& f) {
    d->src = std::move(b); d->crop = RectF(0, 0, 1, 1); size_t s = f.find_last_of(L"\\/"); std::string n = cleanName(wSt(s == std::wstring::npos ? f : f.substr(s + 1))); setText(d->h, IDC_J, stW(n.substr(0, n.find('.')))); InvalidateRect(GetDlgItem(d->h, IDC_A), nullptr, FALSE); picConvert(d);
}
static void picLoad(PicD* d, const std::wstring& f) {
    std::unique_ptr<Bitmap> b; try { b = readPicture(f); } catch (Err& e) { errorBox(d->h, e.what()); return; }
    if (!b) { errorBox(d->h, "This picture could not be read. PNG, JPG, BMP, GIF, TIFF and Atari ST pictures work."); return; }
    picTake(d, b, f); if (d->asking) setText(d->h, 0, L"Convert picture to ST format - " + f.substr(f.find_last_of(L"\\/") + 1));
}
bool isPcPicture(const std::wstring& p) { std::string x = extOf(upper(narrow(p))); for (auto k : { "JPG", "JPEG", "JPE", "JFIF", "PNG", "BMP", "GIF", "TIF", "TIFF", "WEBP", "HEIC", "HEIF" }) if (x == k) return true; return false; }
bool fileToSt(const std::wstring& f, std::string& ext, Bytes& out) { auto b = readPicture(f); if (!b) return false; ConvertOpts o; o.res = S.picRes; o.dither = S.picDit; o.ste = S.picSte; out = picSave(stFrom(*b, RectF(0, 0, 1, 1), o, S.picFit), S.picFmt); ext = picExtOf(S.picFmt, S.picRes); return true; }
static void picCombos(HWND h, int res, int fit, int form) {
    for (auto s : { L"Low: 320 x 200, 16 colors", L"Medium: 640 x 200, 4 colors", L"High: 640 x 400, mono" }) comboAdd(h, res, s); for (auto s : { L"Fit all of it", L"Fill the screen", L"Stretch" }) comboAdd(h, fit, s); for (auto s : { L"Degas", L"Degas packed", L"NEOchrome" }) comboAdd(h, form, s); comboSet(h, res, S.picRes); comboSet(h, fit, S.picFit); comboSet(h, form, S.picFmt);
}
static LRESULT CALLBACK cropProc(HWND c, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR ref) {
    PicD* d = (PicD*)ref; RECT r; GetClientRect(c, &r);
    if (d->src) {
        RectF q = srcRect(d, r); auto pt = [&] { return PointF(std::clamp((GET_X_LPARAM(l) - q.X) / q.Width, 0.f, 1.f), std::clamp((GET_Y_LPARAM(l) - q.Y) / q.Height, 0.f, 1.f)); };
        if (m == WM_SETCURSOR) { SetCursor(LoadCursor(nullptr, IDC_CROSS)); return TRUE; }
        if (m == WM_LBUTTONDOWN) { d->drag = true; d->a = pt(); SetCapture(c); return 0; }
        if ((m == WM_MOUSEMOVE || m == WM_LBUTTONUP) && d->drag) { PointF b = pt(); RectF n(std::min(d->a.X, b.X), std::min(d->a.Y, b.Y), std::fabs(d->a.X - b.X), std::fabs(d->a.Y - b.Y)); bool big = n.Width > .02f && n.Height > .02f; if (big) d->crop = n; InvalidateRect(c, nullptr, FALSE); if (m == WM_LBUTTONUP) { d->drag = false; ReleaseCapture(); if (big) picConvert(d); } return 0; }
        if (m == WM_RBUTTONUP) { d->crop = RectF(0, 0, 1, 1); InvalidateRect(c, nullptr, FALSE); picConvert(d); return 0; }
    }
    return DefSubclassProc(c, m, w, l);
}
static INT_PTR CALLBACK picProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    PicD* d = self<PicD>(h, m, l);
    switch (m) {
    case WM_INITDIALOG: {
        d->h = h; d->drop.reset(new FileDrop(h)); RegisterDragDrop(h, d->drop.get()); picCombos(h, IDC_C, IDC_D, IDC_I); for (auto s : { L"None", L"Smooth (Floyd-Steinberg)", L"Pattern" }) comboAdd(h, IDC_E, s); comboSet(h, IDC_E, S.picDit); CheckDlgButton(h, IDC_F, S.picSte); EnableWindow(GetDlgItem(h, IDC_F), S.picRes != 2);
        for (int i : { IDC_G, IDC_H }) { SendDlgItemMessageW(h, i, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100)); SendDlgItemMessageW(h, i, TBM_SETPOS, TRUE, 50); } SendDlgItemMessageW(h, IDC_J, EM_SETLIMITTEXT, 8, 0); setText(h, IDC_J, L"PICTURE"); setText(h, IDC_K, wide("." + picExt(h))); SetWindowSubclass(GetDlgItem(h, IDC_A), cropProc, 1, (DWORD_PTR)d);
        if (d->clip) d->src = clipboardPicture(h);
        if (d->asking) {
            setText(h, 0, L"Convert picture to ST format - " + d->file.substr(d->file.find_last_of(L"\\/") + 1)); for (int i : { IDC_L, IDC_M }) ShowWindow(GetDlgItem(h, i), SW_HIDE); for (int i : { IDC_N, IDC_O }) ShowWindow(GetDlgItem(h, i), SW_SHOW);
            if (d->more) { ShowWindow(GetDlgItem(h, IDC_P), SW_SHOW); } std::unique_ptr<Bitmap> b = std::move(d->src); picTake(d, b, d->file); SetFocus(GetDlgItem(h, IDOK)); return FALSE;
        }
        if (!d->file.empty()) picLoad(d, d->file); else picConvert(d);
        return TRUE;
    }
    case WM_DRAWITEM: {
        auto* i = (DRAWITEMSTRUCT*)l; RECT r = i->rcItem; if (i->CtlID == IDC_B) { paintPic(i->hDC, r, d->view, d->bmp, RGB(24, 26, 30), false); return TRUE; }
        Bitmap buf(r.right, r.bottom); { Graphics g(&buf); g.Clear(Color(24, 26, 30)); if (d->src) { RectF q = srcRect(d, r); g.SetInterpolationMode(InterpolationModeBilinear); g.DrawImage(d->src.get(), q); if (d->crop.Width < 1 || d->crop.Height < 1) { RectF k(q.X + d->crop.X * q.Width, q.Y + d->crop.Y * q.Height, d->crop.Width * q.Width, d->crop.Height * q.Height); Region rg(q); rg.Exclude(k); SolidBrush s(Color(140, 0, 0, 0)); g.FillRegion(&s, &rg); Pen p(Color(255, 210, 63), 1.5f); g.DrawRectangle(&p, k.X, k.Y, k.Width - 1, k.Height - 1); } } else { Font f(i->hDC, uiFont); SolidBrush s(Color(170, 178, 186)); StringFormat c; c.SetAlignment(StringAlignmentCenter); c.SetLineAlignment(StringAlignmentCenter); g.DrawString(L"Drop a picture here, or load or paste one", -1, &f, RectF(0, 0, r.right, r.bottom), &c, &s); } }
        Graphics o(i->hDC); o.DrawImage(&buf, 0, 0); return TRUE;
    }
    case WM_APP + 5: { std::unique_ptr<std::wstring> f((std::wstring*)l); SetForegroundWindow(h); if (!f->empty()) picLoad(d, *f); return TRUE; }
    case WM_HSCROLL: SetTimer(h, 1, 120, nullptr); return TRUE;
    case WM_TIMER: KillTimer(h, 1); picConvert(d); return TRUE;
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDC_C: case IDC_D: case IDC_E: case IDC_I: if (HIWORD(w) == CBN_SELCHANGE) { EnableWindow(GetDlgItem(h, IDC_F), comboSel(h, IDC_C) != 2); setText(h, IDC_K, wide("." + picExt(h))); if (LOWORD(w) != IDC_I) picConvert(d); } break;
        case IDC_F: picConvert(d); break;
        case IDC_L: { std::vector<std::wstring> f; if (openDlg(h, L"Load picture", PICFILTER, f, false)) picLoad(d, f[0]); break; }
        case IDC_M: { auto b = clipboardPicture(h); if (!b) { errorBox(h, "There is no picture on the clipboard."); break; } d->src = std::move(b); d->crop = RectF(0, 0, 1, 1); InvalidateRect(GetDlgItem(h, IDC_A), nullptr, FALSE); picConvert(d); break; }
        case IDOK: { std::string n = upper(wSt(getText(h, IDC_J))) + "." + picExt(h); if (!validName(n)) { errorBox(h, "Type a name of 1 to 8 letters or numbers."); break; } int f = comboSel(h, IDC_I); *d->data = picSave(d->st, f); *d->name = n; S.picRes = comboSel(h, IDC_C); S.picFit = comboSel(h, IDC_D); S.picDit = comboSel(h, IDC_E); S.picFmt = f; S.picSte = checked(h, IDC_F); if (d->asking && checked(h, IDC_N)) S.picAdd = 1; saveSettings(); EndDialog(h, 1); break; }
        case IDC_O: if (checked(h, IDC_N)) { S.picAdd = 2; saveSettings(); } EndDialog(h, 2); break;
        case IDCANCEL: EndDialog(h, 0);
        }
        break;
    case WM_DESTROY: RevokeDragDrop(h);
    }
    return FALSE;
}
bool pictureDlg(HWND h, const std::wstring& file, bool clip, std::string& name, Bytes& data) { PicD d; d.file = file; d.clip = clip; d.name = &name; d.data = &data; bool r = run(h, IDD_PIC, picProc, &d) == 1; if (d.bmp) DeleteObject(d.bmp); return r; }
int askPicture(HWND h, const std::wstring& f, bool more, std::string& name, Bytes& data) {
    PicD d; d.src = readPicture(f); if (!d.src) return 3; d.file = f; d.clip = false; d.name = &name; d.data = &data; d.asking = true; d.more = more; int r = (int)run(h, IDD_PIC, picProc, &d); if (d.bmp) DeleteObject(d.bmp); return r < 0 ? 0 : r;
}
bool pickPicture320(HWND h, std::vector<uint32_t>& rgb) {
    std::vector<std::wstring> f; if (!openDlg(h, L"Choose a picture", PICFILTER, f, false)) return false; try { auto b = readPicture(f[0]); if (!b) throw Err("This picture could not be read. PNG, JPG, BMP, GIF, TIFF and Atari ST pictures work."); rgb = screenFrom(*b, RectF(0, 0, 1, 1), 0, 1); return true; } catch (Err& e) { errorBox(h, e.what()); return false; }
}

void registerControls() {
    WNDCLASSEXW c{ sizeof c }; c.hInstance = hInst; c.hCursor = LoadCursor(nullptr, IDC_ARROW); c.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP));
    c.style = CS_DBLCLKS; c.lpfnWndProc = hexProc; c.lpszClassName = L"STHexView"; c.cbWndExtra = sizeof(void*); RegisterClassExW(&c);
    c.cbWndExtra = 0; c.lpfnWndProc = edProc; c.lpszClassName = L"STEditor"; c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); RegisterClassExW(&c);
    c.lpfnWndProc = pvProc; c.lpszClassName = L"STPicture"; c.hbrBackground = nullptr; RegisterClassExW(&c);
}

// ------------------------------------------------------------ real floppies
static DWORD WINAPI floppyThread(void* p) { ((FloppyJob*)p)->run(); return 0; }
// the disk map: a square for each track, ten across, side 0 on the left
static void drawTracks(HDC wd, RECT r, FloppyJob& j) {
    int W = r.right, H = r.bottom, C = sc(19), x0 = sc(26), x1 = x0 + C * 10 + sc(44), top = sc(22); HDC dc = CreateCompatibleDC(wd); HBITMAP bm = CreateCompatibleBitmap(wd, W, H); HGDIOBJ ob = SelectObject(dc, bm), of = SelectObject(dc, uiFont); FillRect(dc, &r, GetSysColorBrush(COLOR_3DFACE)); SetBkMode(dc, TRANSPARENT);
    static const COLORREF K[] = { RGB(214, 219, 227), RGB(47, 111, 196), RGB(58, 158, 84), RGB(232, 163, 23), RGB(202, 52, 40), RGB(168, 178, 192) };
    for (int h = 0; h < j.sides; h++) {
        int x = h ? x1 : x0; RECT q{ x, 0, x + C * 10, sc(20) }; DrawTextW(dc, wfmt(L"Side %d", h).c_str(), -1, &q, DT_SINGLELINE);
        for (int c = 0; c < j.tracks; c++) { int st = std::min((int)j.state[c][h], 5); RECT b{ x + c % 10 * C, top + c / 10 * C, x + c % 10 * C + C - sc(2), top + c / 10 * C + C - sc(2) }; HBRUSH br = CreateSolidBrush(K[st]); FillRect(dc, &b, br); DeleteObject(br); if (st == FloppyJob::PARTLY || st == FloppyJob::BAD) { SetTextColor(dc, st == FloppyJob::BAD ? RGB(255, 255, 255) : 0); DrawTextW(dc, st == FloppyJob::BAD ? L"\x00d7" : L"!", -1, &b, DT_SINGLELINE | DT_CENTER | DT_VCENTER); SetTextColor(dc, GetSysColor(COLOR_BTNTEXT)); } }
        for (int k = 0; k * 10 < j.tracks; k++) { RECT b{ x - sc(26), top + k * C, x - sc(6), top + k * C + C - sc(2) }; DrawTextW(dc, std::to_wstring(k * 10).c_str(), -1, &b, DT_SINGLELINE | DT_RIGHT | DT_VCENTER); }
    }
    BitBlt(wd, 0, 0, W, H, dc, 0, 0, SRCCOPY); SelectObject(dc, of); SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc);
}
struct FlopD { FloppyJob* j; HANDLE th = nullptr; };
static INT_PTR CALLBACK flopProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* d = self<FlopD>(h, m, l);
    switch (m) {
    case WM_INITDIALOG: {
        int gw = sc(26 + 190 + 44 + 190 + 2), gh = sc(22 + 9 * 19), M = sc(14), W = gw + 2 * M, H = sc(40) + gh + sc(48); RECT r{ 0, 0, W, H }, o; AdjustWindowRect(&r, GetWindowLongW(h, GWL_STYLE), FALSE); GetWindowRect(GetParent(h), &o); int ww = r.right - r.left, hh = r.bottom - r.top; SetWindowPos(h, nullptr, (o.left + o.right - ww) / 2, std::max(0L, (o.top + o.bottom - hh) / 2), ww, hh, SWP_NOZORDER);
        auto mv = [&](int id, int x, int y, int cx, int cy) { MoveWindow(GetDlgItem(h, id), x, y, cx, cy, TRUE); }; mv(IDC_A, M, sc(12), gw, sc(20)); mv(IDC_B, M, sc(40), gw, gh); mv(IDC_C, M, H - sc(36), gw - sc(100), sc(20)); mv(IDCANCEL, W - M - sc(84), H - sc(40), sc(84), sc(27));
        setText(h, 0, d->j->kind == FloppyJob::READ ? L"Reading floppy" : L"Writing floppy"); setText(h, IDC_A, L"Starting the drive..."); SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED); d->th = CreateThread(nullptr, 0, floppyThread, d->j, 0, nullptr); if (!d->th) { EndDialog(h, 0); return TRUE; } SetTimer(h, 1, 100, nullptr); return TRUE;
    }
    case WM_DRAWITEM: { auto* i = (DRAWITEMSTRUCT*)l; drawTracks(i->hDC, i->rcItem, *d->j); return TRUE; }
    case WM_TIMER: {
        FloppyJob& j = *d->j; InvalidateRect(GetDlgItem(h, IDC_B), nullptr, FALSE); if (j.done) { KillTimer(h, 1); WaitForSingleObject(d->th, INFINITE); CloseHandle(d->th); d->th = nullptr; SetThreadExecutionState(ES_CONTINUOUS); EndDialog(h, 1); return TRUE; }
        int fin = 0; for (int c = 0; c < j.tracks; c++) for (int k = 0; k < j.sides; k++) { int s = j.state[c][k]; fin += s >= FloppyJob::GOOD && s <= FloppyJob::BAD; }
        std::wstring s = j.stop ? L"Stopping..." : j.cyl < 0 ? L"Starting the drive..." : (j.kind == FloppyJob::READ ? L"Reading" : j.kind == FloppyJob::UPDATE && !j.touched ? L"Making sure it is the same disk:" : L"Writing and checking") + wfmt(L" track %d, side %d", (int)j.cyl, (int)j.head), t = j.kind == FloppyJob::UPDATE ? L"Only the tracks that need it are written" : wfmt(L"%d of %d tracks", fin, j.tracks * j.sides);
        if (s != getText(h, IDC_A)) setText(h, IDC_A, s); if (t != getText(h, IDC_C)) setText(h, IDC_C, t); return TRUE;
    }
    case WM_COMMAND: if (LOWORD(w) == IDCANCEL && d->th && !d->j->stop) { if (d->j->touched && ask(h, L"Stop writing?\n\nThe floppy will be left half written, and may not be readable until you write it again.", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return TRUE; d->j->stop = true; if (IsWindow(h)) EnableWindow(GetDlgItem(h, IDCANCEL), FALSE); } return TRUE;
    }
    return FALSE;
}
bool floppyRun(HWND h, FloppyJob& j) { if (S.flDrive < 0 && !floppySetup(h)) return false; j.port = S.flPort; j.drive = S.flDrive; FlopD d{ &j }; return run(h, IDD_FLOPPY, flopProc, &d) == 1; }     // the setup comes up the first time
struct FlSet { std::vector<FloppyPort> ports; std::unique_ptr<FloppyJob> j; HANDLE th = nullptr; };
static INT_PTR CALLBACK flSetProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* d = self<FlSet>(h, m, l); auto port = [&] { int i = comboSel(h, IDC_B); return i < 1 ? std::string() : i <= (int)d->ports.size() ? d->ports[i - 1].path : S.flPort; };
    switch (m) {
    case WM_INITDIALOG: { for (auto s : FLOPPY_DRIVES) comboAdd(h, IDC_A, wide(s).c_str()); comboSet(h, IDC_A, std::max(0, S.flDrive)); d->ports = floppyPorts(); comboAdd(h, IDC_B, L"(find it automatically)"); int sel = 0; for (size_t i = 0; i < d->ports.size(); i++) { comboAdd(h, IDC_B, wide(d->ports[i].name).c_str()); if (d->ports[i].path == S.flPort) sel = (int)i + 1; } if (!sel && !S.flPort.empty()) { comboAdd(h, IDC_B, (wide(S.flPort) + L" (not connected)").c_str()); sel = (int)d->ports.size() + 1; } comboSet(h, IDC_B, sel); return TRUE; }
    case WM_TIMER: if (d->j && d->j->done) { KillTimer(h, 1); WaitForSingleObject(d->th, INFINITE); CloseHandle(d->th); d->th = nullptr; for (int i : { IDC_E, IDOK, IDCANCEL }) EnableWindow(GetDlgItem(h, i), TRUE); setText(h, IDC_D, L"Test only looks: put any disk in the drive first."); ask(h, (d->j->device.empty() ? L"" : wide(d->j->device) + L"\n\n") + (d->j->ok ? wfmt(L"The drive works, and there is a disk in it turning at %.0f rpm.", d->j->rpm) : wide(d->j->error)), MB_OK | (d->j->ok ? MB_ICONINFORMATION : MB_ICONWARNING)); } return TRUE;
    case WM_COMMAND: switch (LOWORD(w)) {
        case IDC_E: if (d->th) break; d->j.reset(new FloppyJob); d->j->kind = FloppyJob::TEST; d->j->port = port(); d->j->drive = comboSel(h, IDC_A); d->th = CreateThread(nullptr, 0, floppyThread, d->j.get(), 0, nullptr); if (!d->th) break; for (int i : { IDC_E, IDOK, IDCANCEL }) EnableWindow(GetDlgItem(h, i), FALSE); setText(h, IDC_D, L"Testing..."); SetTimer(h, 1, 100, nullptr); break;
        case IDOK: if (d->th) break; S.flPort = port(); S.flDrive = comboSel(h, IDC_A); saveSettings(); EndDialog(h, 1); break;
        case IDCANCEL: if (!d->th) EndDialog(h, 0);
        } return TRUE;
    }
    return FALSE;
}
bool floppySetup(HWND h) { FlSet d; return run(h, IDD_FLSETUP, flSetProc, &d) == 1; }
