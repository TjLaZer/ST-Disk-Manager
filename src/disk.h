// ST Disk Manager - disk image + GEMDOS FAT12 engine (portable, no Windows code)
// by TjLaZer 2026
#pragma once
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

typedef std::vector<uint8_t> Bytes;
struct Err : std::runtime_error { using std::runtime_error::runtime_error; };

inline unsigned le16(const uint8_t* p) { return p[0] | p[1] << 8; }
inline unsigned be16(const uint8_t* p) { return p[0] << 8 | p[1]; }
inline uint32_t le32(const uint8_t* p) { return le16(p) | (uint32_t)le16(p + 2) << 16; }
inline uint32_t be32(const uint8_t* p) { return (uint32_t)be16(p) << 16 | be16(p + 2); }
inline void wle16(uint8_t* p, unsigned v) { p[0] = v; p[1] = v >> 8; }
inline void wbe16(uint8_t* p, unsigned v) { p[0] = v >> 8; p[1] = v; }
inline void wle32(uint8_t* p, uint32_t v) { wle16(p, v); wle16(p + 2, v >> 16); }
inline void wbe32(uint8_t* p, uint32_t v) { wbe16(p, v >> 16); wbe16(p + 2, v); }

struct Geometry { int tracks = 80, sides = 2, spt = 9; };

struct DirEnt {
    std::string name;       // "NAME.EXT", Atari ST character set
    uint8_t attr = 0;       // 1 read-only, 2 hidden, 4 system, 8 label, 16 folder, 32 archive
    uint16_t time = 0, date = 0;
    unsigned cluster = 0;
    uint32_t size = 0;
    uint32_t pos = 0;       // byte offset of the 32-byte entry in the image
    bool isDir() const { return attr & 0x10; }
};

struct CheckReport {
    std::vector<std::string> lines;
    int problems = 0;
    int lostClusters = 0;
    bool fatsDiffer = false, crossLinked = false, repairable = false;
};

class Disk {
public:
    Bytes img;              // raw sectors, in logical order
    Geometry geo;
    bool dos = false;       // has a readable GEMDOS file system
    bool guessed = false;   // BPB was unusable, layout worked out from the FAT
    std::string note;       // anything the user should know about the loaded image

    // ---- containers ----
    void load(const Bytes& file, const std::string& extUpper);
    Bytes saveST() const { return img; }
    Bytes saveMSA() const;
    static Disk format(Geometry g, const std::string& label);

    // ---- file system ----
    void mount();
    std::vector<DirEnt> list(unsigned dirCluster) const;
    std::vector<DirEnt> listDeleted(unsigned dirCluster) const;
    Bytes read(const DirEnt& e) const;
    bool find(unsigned dir, const std::string& name, DirEnt& out) const;
    void write(unsigned dir, const std::string& name, const Bytes& data, uint16_t date, uint16_t time, uint8_t attr = 0);
    unsigned mkdir(unsigned dir, const std::string& name, uint16_t date, uint16_t time);
    void remove(const DirEnt& e);               // folders are removed with their contents
    void rename(unsigned dir, const DirEnt& e, const std::string& newName);
    void move(const DirEnt& e, unsigned toDir);
    void setAttr(const DirEnt& e, uint8_t attr);
    void undelete(unsigned dir, const DirEnt& e, char first);
    std::string label() const;
    void setLabel(const std::string& s, uint16_t date, uint16_t time);
    uint32_t freeBytes() const;
    uint32_t totalBytes() const { return dos ? nclus * spc * 512u : 0; }
    unsigned clusterBytes() const { return spc * 512u; }
    CheckReport check() const;
    void repair();
    Disk rebuild(Geometry g) const;             // copy every file onto a freshly formatted disk
    void walk(unsigned dir, const std::string& path, const std::function<void(const std::string&, const DirEnt&)>& f, int depth = 0) const;

    // ---- boot sector ----
    unsigned bootSum() const;
    bool bootExecutable() const { return img.size() >= 512 && bootSum() == 0x1234; }
    void setBootExecutable(bool on);
    void setBootMessage(const std::string& text, bool clear, bool wait, int bgColour, int textColour);
    void cleanBoot();
    Bytes bootSector() const { return Bytes(img.begin(), img.begin() + 512); }
    void importBoot(const Bytes& b);            // keeps this disk's own BPB

    // FAT layout
    unsigned spc = 2, res = 1, nfats = 2, rootEnts = 112, spf = 5, nclus = 0;
    unsigned fatSec(int n) const { return res + n * spf; }
    unsigned rootSec() const { return res + nfats * spf; }
    unsigned dataSec() const { return rootSec() + (rootEnts * 32 + 511) / 512; }
    unsigned getFat(unsigned c) const;

private:
    void setFat(unsigned c, unsigned v);
    std::vector<unsigned> chain(unsigned c, bool strict = false) const;
    uint32_t clusPos(unsigned c) const { return (dataSec() + (c - 2) * spc) * 512u; }
    std::vector<uint32_t> dirSlots(unsigned dir) const;
    uint32_t newSlot(unsigned dir);
    std::vector<unsigned> alloc(unsigned n);
    void freeChain(unsigned c);
    void needDos() const { if (!dos) throw Err("This disk has no GEMDOS file system."); }
    bool tryLayout();
    void loadMSA(const Bytes& f);
    void loadSTX(const Bytes& f);
};

Geometry guessGeometry(size_t bytes);
bool looksLikeImage(const Bytes& f, const std::string& extUpper);
std::string cleanName(const std::string& stName);           // force to a legal 8.3 name
bool validName(const std::string& stName);
std::string uniqueName(const Disk& d, unsigned dir, const std::string& name);
std::u32string stToUnicode(const std::string& s);
std::string unicodeToSt(const std::u32string& s);           // unknown characters become '_'
std::string upper(std::string s);
std::string extOf(const std::string& name);
std::string fmt(const char* f, ...);
