// What the shared windows need from Windows or the Mac. Sizes count in pixels of a 96 dpi screen, text is UTF-8 - by TjLaZer 2026
#pragma once
#include "disk.h"
#include <functional>
#include <memory>
struct FloppyJob;
struct Ui {                                                 // a window made in code
    typedef std::function<void()> Fn; typedef std::function<void(int, int)> Fn2; typedef std::vector<std::string> Strs;
    int page = -1;                                          // what is made now only shows on this page; -1: always
    virtual ~Ui() {}
    virtual int tabs(int x, int y, int w, int h, const Strs& names, Fn changed) = 0; virtual void show(int page) = 0;
    virtual int label(int x, int y, int w, const std::string& s, int lines = 1) = 0;
    virtual int edit(int x, int y, int w, const std::string& s, int limit, Fn changed) = 0;
    virtual int memo(int x, int y, int w, int h, const std::string& s, int limit, Fn changed) = 0;
    virtual int combo(int x, int y, int w, const Strs& items, int sel, Fn changed) = 0;
    virtual int check(int x, int y, int w, const std::string& s, bool on, Fn changed) = 0;
    virtual int button(int x, int y, int w, const std::string& s, Fn pressed, bool main = false) = 0;      // main: also with Enter
    virtual int list(int x, int y, int w, int h, bool many, Fn changed, Fn opened, Fn2 moved) = 0;         // moved: lines can be dragged
    virtual int slider(int x, int y, int w, int lo, int hi, int v, Fn changed) = 0;
    virtual int canvas(int x, int y, int w, int h, Fn2 click) = 0;
    virtual void items(int id, const Strs& s, int sel) = 0; virtual std::vector<int> sels(int id) = 0;
    virtual std::string text(int id) = 0; virtual void setText(int id, const std::string& s) = 0;
    virtual int sel(int id) = 0; virtual void setSel(int id, int n) = 0;                                   // combo, list, check (0 or 1), tabs, slider
    virtual void enable(int id, bool on) = 0;
    virtual void paint(int id, int w, int h, const std::vector<uint32_t>& px) = 0;                         // fills the canvas, 0x00RRGGBB
    virtual void every(int ms, Fn f) = 0;
    virtual int run(int focus = -1) = 0; virtual void end(int result) = 0; Fn closing;                     // run gives 0 for Esc and the close box, unless closing is set: that decides then
};
struct Host {
    virtual ~Host() {}
    virtual std::unique_ptr<Ui> window(const std::string& title, int w, int h) = 0; virtual int screenWidth() = 0;
    virtual int message(const std::string& s, const Ui::Strs& buttons) = 0;                                // which button; the last one for Esc
    virtual bool folder(const std::string& title, std::string& out) = 0;
    virtual bool picture(std::vector<uint32_t>& rgb) = 0;                                                  // asks for a picture file: 320 x 200
    virtual bool saveAs(const std::string& title, std::string& name, const char* ext) = 0;
    virtual bool openFile(const std::string& title, const char* ext, Bytes& data) = 0;                     // false: cancelled
    virtual bool exists(const std::string& path) = 0; virtual void write(const std::string& path, const Bytes& b, bool add = false) = 0; virtual std::string join(const std::string& dir, const std::string& name) = 0;
    virtual bool floppy(FloppyJob& j) = 0;
    virtual void report(const std::string& title, const std::string& text) = 0;
    virtual void now(uint16_t& d, uint16_t& t) = 0;
};
std::string stToU8(const std::string& st); std::string u8ToSt(const std::string& u);
// extras.cpp: the same on Windows and the Mac
bool bootMenuMaker(Host& h, Disk& d);                       // true if the disk was changed
int virusLook(const Disk& d, std::string& name, std::string& why);                                         // VR_... of st/stcode.h
bool virusWindow(Host& h, const Disk& d, bool opening);     // true: clean the boot sector. opening: only speaks up when it is bad
void manyFloppies(Host& h);
bool zipWindow(Host& h, Disk& d, unsigned dir, const std::vector<DirEnt>& v, std::string& made);           // made: its name on the disk, or the path of the file
Bytes zipOf(const Disk& d, const std::vector<DirEnt>& v);
Bytes packData(const Bytes& b);                             // as Pack-Ice
