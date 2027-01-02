// Boot menus for the ST: the settings, making and reading the menu program, and its preview - by TjLaZer 2026
// The menu is the same program that the version for the ST itself makes, so either one can change a menu made by the other.
#pragma once
#include "disk.h"
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
#include "st/cfg.h"
struct BootMenu {
    MCfg c; Bytes pic; /* 32 bytes of colors and a screen, as in MENU.PIC */ bool desktop = false, own = false; /* own: not exactly the theme */
    BootMenu(); std::string note;                       // something the user should know about the letters
    bool load(const Disk& d);                           // the menu that is on this disk, or a new one with the games on it: false
    void save(Disk& d, uint16_t date, uint16_t time);   // writes AUTO\MENU.PRG or MENU.PRG
    Bytes program();
    void theme(int t); void bands(); void background(int bg); bool sameTheme() const;
    void games(const std::vector<std::string>& paths);  // keeps the order and the names of those that stay. More than MITEMS are left out
    void fill(const Disk& d);                           // for a menu that lists the files itself: what it will show
    void sort(int how, const Disk& d);                  // 1 A to Z, 2 Z to A, 3 as on the disk
    void name(int i, std::string s);                    // empty: made from the file name
    void move(int from, int to);
    Bytes file() const; void fromFile(const Bytes& b, const Disk& d);      // a .MNU file: all but the games, for other disks
    void begin(const MCfg* other = nullptr);            // starts the preview, see st/stview.h
};
bool runsOnSt(const std::string& name);                 // PRG TOS TTP APP
std::vector<std::string> programsOn(const Disk& d), picturesOn(const Disk& d);      // full paths, without the AUTO folder and the menu
bool findPath(const Disk& d, const std::string& path, DirEnt& e);
Bytes pictureTo8(const std::vector<uint32_t>& rgb);     // 320 x 200 to MENU.PIC
int menuFollow(Disk& d, const std::string& from, const std::string& to);    // a program or folder has a new name or place; how many lines of the menu changed
int mixColor(int a, int b, int k, int n);
