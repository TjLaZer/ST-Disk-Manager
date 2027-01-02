// The windows of hostui.h on Windows - by TjLaZer 2026
#include "gui.h"
#include "hostui.h"
#include "floppy.h"
#include <algorithm>
namespace {
struct Ctl { HWND w = nullptr; int kind = 0, page = -1; Ui::Fn a, b; Ui::Fn2 c; int pw = 0, ph = 0; std::vector<uint32_t> px; };       // kind: 0 label 1 edit 2 combo 3 check 4 button 5 list 6 canvas 7 tabs 8 slider
struct WinUi : Ui {
    HWND h, owner; std::vector<Ctl> v; int shown = 0, result = 0, mainId = -1; bool done = false, quiet = false; Fn tick; UINT dragMsg = 0; int dragFrom = -1;
    static INT_PTR CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { WinUi* u = (WinUi*)GetWindowLongPtrW(h, DWLP_USER); return u ? u->msg(m, w, l) : FALSE; }
    WinUi(HWND o, const std::string& title, int w, int ht) : owner(o) {
        struct { DLGTEMPLATE t; WORD z[3]; } T{}; T.t.style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME; h = CreateDialogIndirectParamW(hInst, &T.t, o, proc, 0); SetWindowLongPtrW(h, DWLP_USER, (LONG_PTR)this); SetWindowTextW(h, wide(title).c_str());
        RECT r{ 0, 0, sc(w), sc(ht) }, q, a; AdjustWindowRect(&r, GetWindowLongW(h, GWL_STYLE), FALSE); GetWindowRect(o, &q); MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromWindow(o, MONITOR_DEFAULTTONEAREST), &mi); a = mi.rcWork; int cx = r.right - r.left, cy = r.bottom - r.top;
        SetWindowPos(h, nullptr, std::max<int>(a.left, std::min<int>((q.left + q.right - cx) / 2, a.right - cx)), std::max<int>(a.top, std::min<int>((q.top + q.bottom - cy) / 2, a.bottom - cy)), cx, cy, SWP_NOZORDER);
    }
    ~WinUi() { SetWindowLongPtrW(h, DWLP_USER, 0); DestroyWindow(h); }
    int add(int kind, const wchar_t* cls, const std::wstring& s, DWORD st, DWORD ex, int x, int y, int w, int ht, Fn a = nullptr) {
        Ctl c; c.kind = kind; c.page = page; c.a = a; c.w = CreateWindowExW(ex, cls, s.c_str(), WS_CHILD | (page < 0 || page == shown ? WS_VISIBLE : 0) | st, sc(x), sc(y), sc(w), sc(ht), h, (HMENU)(INT_PTR)(100 + v.size()), hInst, nullptr); SendMessageW(c.w, WM_SETFONT, (WPARAM)uiFont, 0); v.push_back(std::move(c)); return (int)v.size() - 1;
    }
    int tabs(int x, int y, int w, int ht, const Strs& n, Fn f) override { (void)ht; int i = add(7, WC_TABCONTROLW, L"", WS_TABSTOP | WS_CLIPSIBLINGS | TCS_FIXEDWIDTH, 0, x, y, w, 25, f); SendMessageW(v[i].w, TCM_SETITEMSIZE, 0, MAKELPARAM(sc(w - 6) / (int)n.size(), sc(22))); for (size_t k = 0; k < n.size(); k++) { std::wstring s = wide(n[k]); TCITEMW t{}; t.mask = TCIF_TEXT; t.pszText = &s[0]; SendMessageW(v[i].w, TCM_INSERTITEMW, k, (LPARAM)&t); } return i; }
    void show(int p) override { shown = p; for (auto& c : v) if (c.page >= 0) ShowWindow(c.w, c.page == p ? SW_SHOW : SW_HIDE); }
    int label(int x, int y, int w, const std::string& s, int lines) override { return add(0, L"STATIC", wide(s), SS_NOPREFIX | (lines > 1 ? 0 : SS_LEFTNOWORDWRAP), 0, x, y, w, lines * 16 + 1); }
    int edit(int x, int y, int w, const std::string& s, int lim, Fn f) override { quiet = true; int i = add(1, L"EDIT", wide(s), WS_TABSTOP | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, x, y, w, 23, f); SendMessageW(v[i].w, EM_SETLIMITTEXT, lim, 0); quiet = false; return i; }
    int memo(int x, int y, int w, int ht, const std::string& s, int lim, Fn f) override { quiet = true; int i = add(1, L"EDIT", wide(s), WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL, WS_EX_CLIENTEDGE, x, y, w, ht, f); SendMessageW(v[i].w, EM_SETLIMITTEXT, lim, 0); quiet = false; return i; }
    int combo(int x, int y, int w, const Strs& n, int s, Fn f) override { int i = add(2, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, x, y, w, 300, f); items(i, n, s); return i; }
    int check(int x, int y, int w, const std::string& s, bool on, Fn f) override { int i = add(3, L"BUTTON", wide(s), WS_TABSTOP | BS_AUTOCHECKBOX, 0, x, y, w, 20, f); setSel(i, on); return i; }
    int button(int x, int y, int w, const std::string& s, Fn f, bool m) override { int i = add(4, L"BUTTON", wide(s), WS_TABSTOP | (m ? BS_DEFPUSHBUTTON : 0), 0, x, y, w, 27, f); if (m) { mainId = i; SendMessageW(h, DM_SETDEFID, 100 + i, 0); } return i; }
    int list(int x, int y, int w, int ht, bool many, Fn f, Fn open, Fn2 mv) override { int i = add(5, L"LISTBOX", L"", WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | LBS_USETABSTOPS | (many ? LBS_EXTENDEDSEL : 0), WS_EX_CLIENTEDGE, x, y, w, ht, f); v[i].b = open; v[i].c = mv; int stop = 11; SendMessageW(v[i].w, LB_SETTABSTOPS, 1, (LPARAM)&stop); if (mv) { MakeDragList(v[i].w); dragMsg = RegisterWindowMessageW(DRAGLISTMSGSTRING); } return i; }
    int slider(int x, int y, int w, int lo, int hi, int val, Fn f) override { int i = add(8, TRACKBAR_CLASSW, L"", WS_TABSTOP | TBS_HORZ | TBS_NOTICKS, 0, x, y, w, 26, f); SendMessageW(v[i].w, TBM_SETRANGE, TRUE, MAKELPARAM(lo, hi)); SendMessageW(v[i].w, TBM_SETPAGESIZE, 0, 4); SendMessageW(v[i].w, TBM_SETPOS, TRUE, val); return i; }
    int canvas(int x, int y, int w, int ht, Fn2 f) override { int i = add(6, L"STATIC", L"", SS_OWNERDRAW | SS_NOTIFY, 0, x, y, w, ht); v[i].c = f; return i; }
    void items(int i, const Strs& n, int s) override { HWND w = v[i].w; bool c = v[i].kind == 2; int top = c ? 0 : (int)SendMessageW(w, LB_GETTOPINDEX, 0, 0); SendMessageW(w, WM_SETREDRAW, FALSE, 0); SendMessageW(w, c ? CB_RESETCONTENT : LB_RESETCONTENT, 0, 0); for (auto& t : n) SendMessageW(w, c ? CB_ADDSTRING : LB_ADDSTRING, 0, (LPARAM)wide(t).c_str()); if (!c) SendMessageW(w, LB_SETTOPINDEX, top, 0); SendMessageW(w, WM_SETREDRAW, TRUE, 0); InvalidateRect(w, nullptr, TRUE); setSel(i, s); }
    std::vector<int> sels(int i) override { std::vector<int> r((size_t)std::max<LRESULT>(0, SendMessageW(v[i].w, LB_GETSELCOUNT, 0, 0))); if (!r.empty()) SendMessageW(v[i].w, LB_GETSELITEMS, r.size(), (LPARAM)r.data()); return r; }
    std::string text(int i) override { int n = GetWindowTextLengthW(v[i].w); std::wstring s(n + 1, 0); GetWindowTextW(v[i].w, &s[0], n + 1); s.resize(n); return narrow(s); }
    void setText(int i, const std::string& s) override { if (text(i) == s) return; quiet = true; SetWindowTextW(v[i].w, wide(s).c_str()); quiet = false; }
    int sel(int i) override { HWND w = v[i].w; int k = v[i].kind; return (int)SendMessageW(w, k == 2 ? CB_GETCURSEL : k == 3 ? BM_GETCHECK : k == 7 ? TCM_GETCURSEL : k == 8 ? TBM_GETPOS : LB_GETCURSEL, 0, 0); }
    void setSel(int i, int n) override { HWND w = v[i].w; int k = v[i].kind; if (k == 8) { SendMessageW(w, TBM_SETPOS, TRUE, n); return; } if (k == 5 && GetWindowLongW(w, GWL_STYLE) & LBS_EXTENDEDSEL) { SendMessageW(w, LB_SETSEL, FALSE, -1); if (n >= 0) SendMessageW(w, LB_SETSEL, TRUE, n); return; } SendMessageW(w, k == 2 ? CB_SETCURSEL : k == 3 ? BM_SETCHECK : k == 7 ? TCM_SETCURSEL : LB_SETCURSEL, n, 0); }
    void enable(int i, bool on) override { EnableWindow(v[i].w, on); }
    void paint(int i, int w, int ht, const std::vector<uint32_t>& px) override { Ctl& c = v[i]; c.pw = w; c.ph = ht; c.px = px; InvalidateRect(c.w, nullptr, FALSE); }
    void every(int ms, Fn f) override { tick = f; SetTimer(h, 1, ms, nullptr); }
    void end(int r) override { result = r; done = true; PostMessageW(h, WM_NULL, 0, 0); }
    int run(int focus) override {
        bool was = EnableWindow(owner, FALSE); ShowWindow(h, SW_SHOW); if (focus >= 0) { SetFocus(v[focus].w); if (v[focus].kind == 1) SendMessageW(v[focus].w, EM_SETSEL, 0, -1); } else SendMessageW(h, WM_NEXTDLGCTL, 0, 0);
        MSG m; while (!done) { BOOL g = GetMessageW(&m, nullptr, 0, 0); if (g <= 0) { if (!g) PostQuitMessage((int)m.wParam); break; } if (!IsDialogMessageW(h, &m)) { TranslateMessage(&m); DispatchMessageW(&m); } } KillTimer(h, 1); if (!was) EnableWindow(owner, TRUE); SetForegroundWindow(owner); ShowWindow(h, SW_HIDE); return result;
    }
    INT_PTR msg(UINT m, WPARAM w, LPARAM l) {
        if (dragMsg && m == dragMsg) {
            auto* d = (DRAGLISTINFO*)l; int id = -1; for (size_t i = 0; i < v.size(); i++) if (v[i].w == d->hWnd) id = (int)i; if (id < 0) return FALSE; LRESULT r = 0; int at = LBItemFromPt(d->hWnd, d->ptCursor, TRUE);
            auto mark = [&](int n) { SendMessageW(d->hWnd, LB_SETCURSEL, n, 0); };        // the chosen line shows where it will go
            switch (d->uNotification) { case DL_BEGINDRAG: dragFrom = at; r = at >= 0; break; case DL_DRAGGING: if (at >= 0) mark(at); r = at >= 0 ? DL_MOVECURSOR : DL_STOPCURSOR; break; case DL_CANCELDRAG: mark(dragFrom); break; case DL_DROPPED: if (at >= 0 && dragFrom >= 0 && at != dragFrom) v[id].c(dragFrom, at); else mark(dragFrom); break; }
            SetWindowLongPtrW(h, DWLP_MSGRESULT, r); return TRUE;
        }
        switch (m) {
        case WM_HSCROLL: for (auto& c : v) if (c.w == (HWND)l && c.kind == 8 && c.a) { Fn f = c.a; f(); break; } return TRUE;
        case WM_TIMER: if (tick && !done) tick(); return TRUE;
        case WM_NOTIFY: { auto* n = (NMHDR*)l; size_t i = n->idFrom - 100; if (n->code == TCN_SELCHANGE && i < v.size() && v[i].a) v[i].a(); return TRUE; }
        case WM_DRAWITEM: { auto* d = (DRAWITEMSTRUCT*)l; size_t i = d->CtlID - 100; if (i >= v.size() || v[i].px.empty()) return TRUE; Ctl& c = v[i]; BITMAPINFO b{}; b.bmiHeader.biSize = sizeof b.bmiHeader; b.bmiHeader.biWidth = c.pw; b.bmiHeader.biHeight = -c.ph; b.bmiHeader.biPlanes = 1; b.bmiHeader.biBitCount = 32; RECT r = d->rcItem; bool whole = r.right % c.pw == 0; SetStretchBltMode(d->hDC, whole ? COLORONCOLOR : HALFTONE); SetBrushOrgEx(d->hDC, 0, 0, nullptr); StretchDIBits(d->hDC, 0, 0, r.right, r.bottom, 0, 0, c.pw, c.ph, c.px.data(), &b, DIB_RGB_COLORS, SRCCOPY); return TRUE; }
        case WM_COMMAND: {
            int id = LOWORD(w), code = HIWORD(w); if (id == IDCANCEL) { if (closing) closing(); else end(0); return TRUE; } if (id == IDOK) { if (mainId >= 0 && v[mainId].a) v[mainId].a(); return TRUE; } size_t i = id - 100; if (i >= v.size() || quiet) return TRUE; Ctl& c = v[i]; Fn f;
            if (c.kind == 6 && code == STN_CLICKED && c.c) { POINT p; GetCursorPos(&p); ScreenToClient(c.w, &p); RECT r; GetClientRect(c.w, &r); Fn2 g = c.c; if (c.pw) g(std::clamp<int>(p.x * c.pw / std::max(1L, r.right), 0, c.pw - 1), std::clamp<int>(p.y * c.ph / std::max(1L, r.bottom), 0, c.ph - 1)); return TRUE; }
            if ((c.kind == 1 && code == EN_CHANGE) || (c.kind == 2 && code == CBN_SELCHANGE) || ((c.kind == 3 || c.kind == 4) && code == BN_CLICKED) || (c.kind == 5 && code == LBN_SELCHANGE)) f = c.a; else if (c.kind == 5 && code == LBN_DBLCLK) f = c.b; if (f) f(); return TRUE;
        }
        }
        return FALSE;
    }
};
struct WinHost : Host {
    HWND h; WinHost(HWND w) : h(w) {}
    HWND top() { HWND p = GetLastActivePopup(h); return p ? p : h; }
    std::unique_ptr<Ui> window(const std::string& t, int w, int ht) override { return std::make_unique<WinUi>(top(), t, w, ht); }
    int screenWidth() override { MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi); return MulDiv(mi.rcWork.right - mi.rcWork.left, 96, dpi); }
    int message(const std::string& s, const Ui::Strs& b) override {
        if (b.size() < 2) { MessageBoxW(top(), wide(s).c_str(), L"ST Disk Manager", MB_OK | MB_ICONINFORMATION); return 0; }
        HDC dc = GetDC(h); HGDIOBJ o = SelectObject(dc, uiFont); RECT r{ 0, 0, sc(400), 0 }; DrawTextW(dc, wide(s).c_str(), -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX); std::vector<int> bw; int all = 0; for (auto& t : b) { SIZE z; std::wstring q = wide(t); GetTextExtentPoint32W(dc, q.c_str(), (int)q.size(), &z); bw.push_back(std::max(84, MulDiv(z.cx, 96, dpi) + 26)); all += bw.back() + 8; } SelectObject(dc, o); ReleaseDC(h, dc);
        int ht = MulDiv(r.bottom, 96, dpi), W = std::max(430, all + 30); auto u = window("ST Disk Manager", W, ht + 76); u->label(16, 16, W - 30, s, ht / 16 + 1); int x = W - 8 - all; for (size_t i = 0; i < b.size(); i++) { u->button(x, ht + 36, bw[i], b[i], [&, i, p = u.get()] { p->end((int)i + 1); }, !i); x += bw[i] + 8; } int q = u->run(1); return q ? q - 1 : (int)b.size() - 1;
    }
    bool folder(const std::string& t, std::string& out) override { std::wstring p; if (!folderDlg(top(), wide(t).c_str(), p)) return false; out = narrow(p); return true; }
    bool picture(std::vector<uint32_t>& rgb) override { return pickPicture320(top(), rgb); }
    bool saveAs(const std::string& t, std::string& name, const char* ext) override { std::wstring p = wide(name), x = wide(ext), f = L"*." + x + std::wstring(1, 0) + L"*." + x + std::wstring(1, 0); if (!saveDlg(top(), wide(t).c_str(), f.c_str(), p, nullptr, x.c_str())) return false; name = narrow(p); return true; }
    bool openFile(const std::string& t, const char* ext, Bytes& b) override { std::wstring x = wide(ext), z(1, 0), f = L"*." + x + z + L"*." + x + z + L"All files" + z + L"*.*" + z; std::vector<std::wstring> v; if (!openDlg(top(), wide(t).c_str(), f.c_str(), v, false)) return false; b = readFile(v[0]); return true; }
    bool exists(const std::string& p) override { return GetFileAttributesW(wide(p).c_str()) != INVALID_FILE_ATTRIBUTES; }
    void write(const std::string& p, const Bytes& b, bool add) override { Bytes o; if (add && exists(p)) o = readFile(wide(p)); o.insert(o.end(), b.begin(), b.end()); writeFile(wide(p), o); }
    std::string join(const std::string& d, const std::string& n) override { return d + (!d.empty() && d.back() == '\\' ? "" : "\\") + n; }
    bool floppy(FloppyJob& j) override { return floppyRun(top(), j); }
    void report(const std::string& t, const std::string& s) override { std::wstring w; for (wchar_t c : wide(s)) { if (c == L'\n') w += L'\r'; w += c; } reportDlg(top(), wide(t), w, false); }
    void now(uint16_t& d, uint16_t& t) override { nowSt(d, t); }
};
}
std::unique_ptr<Host> winHost(HWND h) { return std::make_unique<WinHost>(h); }
