// Shared between the main window and the dialogs - by TjLaZer 2026
#pragma once
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define WINVER 0x0601
#define _WIN32_WINNT 0x0601
#define STRICT_TYPED_ITEMIDS
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <objidl.h>
#include <gdiplus.h>
#include <map>
#include <memory>
#include "disk.h"
#include "media.h"
#include "resource.h"

struct Settings { std::wstring hatari, steem, upx; bool useSteem = false, bak = true; int pack = 0; bool packAsk = true; /* pack: 0 none, 1 built-in, 2 UPX */ std::string flPort; int flDrive = -1; /* -1: not chosen yet */ int picAdd = 0; /* PC pictures: 0 ask, 1 convert, 2 as they are */ int picRes = 0, picFit = 0, picDit = 1, picFmt = 0; bool picSte = false; std::vector<std::wstring> recent; int split = 0; WINDOWPLACEMENT wp{}; };
extern Settings S;
extern HINSTANCE hInst;
extern int dpi;
extern HFONT uiFont, monoFont, boldFont, smallFont;
inline int sc(int v) { return MulDiv(v, dpi, 96); }
void saveSettings();

std::wstring wide(const std::string& utf8);
std::string narrow(const std::wstring& w);              // to UTF-8
std::wstring stW(const std::string& st);                // Atari characters to Windows
std::string wSt(const std::wstring& w);
std::wstring wfmt(const wchar_t* f, ...);
std::wstring commas(unsigned long v);
Bytes readFile(const std::wstring& path);
void writeFile(const std::wstring& path, const Bytes& b);
void nowSt(uint16_t& date, uint16_t& time);
void errorBox(HWND h, const std::string& msg);
int ask(HWND h, const std::wstring& msg, UINT flags);
bool openDlg(HWND h, const wchar_t* title, const wchar_t* filter, std::vector<std::wstring>& out, bool multi);
bool saveDlg(HWND h, const wchar_t* title, const wchar_t* filter, std::wstring& path, int* filterIdx, const wchar_t* defExt);
bool folderDlg(HWND h, const wchar_t* title, std::wstring& out);

// what a file is
enum Kind { K_UP, K_FOLDER, K_PROG, K_PIC, K_TEXT, K_SOUND, K_ARC, K_DATA };
Kind kindFromName(const std::string& name);
const wchar_t* kindLabel(const std::string& name, Kind k);
bool looksText(const Bytes& b);
std::wstring textForView(const Bytes& b, size_t limit);
std::string programInfo(const Bytes& b);
std::string programListing(const Bytes& b, size_t lines);

// dialogs.cpp
void registerControls();
bool newDlg(HWND h, Geometry& g, std::string& label);
struct FormatDef { const wchar_t* name; Geometry g; const wchar_t* note; };
extern const FormatDef FORMATS[]; extern const int NFORMATS;
bool inputDlg(HWND h, const std::wstring& title, const std::wstring& prompt, std::wstring& text, int limit);
bool bootDlg(HWND h, Disk& d);                          // true if the disk was changed
bool reportDlg(HWND h, const std::wstring& title, const std::wstring& text, bool repair);
bool undeleteDlg(HWND h, Disk& d, unsigned dir);
bool pictureDlg(HWND h, const std::wstring& file, bool fromClipboard, std::string& name, Bytes& data);
bool isPcPicture(const std::wstring& path);              // by its name
bool fileToSt(const std::wstring& path, std::string& ext, Bytes& data);     // converts with the settings used last; false if unreadable
int askPicture(HWND h, const std::wstring& path, bool more, std::string& name, Bytes& data);  // for a picture being added: 0 cancel, 1 converted, 2 as it is, 3 unreadable
bool settingsDlg(HWND h);
struct FloppyJob;
bool floppyRun(HWND h, FloppyJob& j);                   // true once it has run
bool floppySetup(HWND h);
int pickDlg(HWND h, const std::vector<std::wstring>& items);
bool attrDlg(HWND h, int st[3]);
void aboutDlg(HWND h);
int autorunDlg(HWND h, const std::wstring& name, bool gem);  // 0 cancel, 1 AUTO, 2 DESKTOP.INF
bool packDlg(HWND h, const std::wstring& text);              // sets S.pack and S.packAsk
int conflictDlg(HWND h, const std::wstring& name, bool& all);
bool editTextWin(HWND h, const std::wstring& title, Bytes& data, bool readOnly, const std::wstring* fixedText = nullptr);
bool editHexWin(HWND h, const std::wstring& title, Bytes& data, bool readOnly, int sectorsPerTrack = 0, int sides = 0);
void pictureWin(HWND h, const std::wstring& title, const Pic& p);
void setHexData(HWND hex, const Bytes& b);
HBITMAP picBitmap(const Pic& p);
void paintPic(HDC dc, RECT r, const Pic& p, HBITMAP bmp, COLORREF bg, bool whole);
bool pickPicture320(HWND h, std::vector<uint32_t>& rgb);    // asks for a picture and makes it 320 x 200
std::unique_ptr<Gdiplus::Bitmap> clipboardPicture(HWND h);
bool savePng(const Pic& p, const std::wstring& path);

// winui.cpp
struct Host; std::unique_ptr<Host> winHost(HWND h);

// art.cpp
enum Art { A_NEW, A_OPEN, A_SAVE, A_ADD, A_EXTRACT, A_FOLDER, A_DELETE, A_VIEW, A_EDIT, A_UNPACK, A_PICTURE, A_BOOT, A_CHECK, A_TEST, A_FILEPROG, A_FILEPIC, A_FILETEXT, A_FILESOUND, A_FILEARC, A_FILEDATA, A_UP, A_DISK, A_ADDDIR, A_FLOPPY, A_MENU };
void drawArt(Gdiplus::Graphics& g, Art a, float x, float y, float size, bool enabled = true);
Art artFor(Kind k);
