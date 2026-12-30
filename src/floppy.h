// Real floppy disks through a Greaseweazle USB adapter - by TjLaZer 2026
#pragma once
#include "disk.h"
#include <atomic>

struct FloppyPort { std::string path, name; bool sure; };      // sure: it says it is a Greaseweazle
std::vector<FloppyPort> floppyPorts();
extern const char* const FLOPPY_DRIVES[6];

// what is known to be on the floppy
struct FloppyDisk {
    Bytes img; Geometry geo; std::vector<uint8_t> good;         // one flag per sector
    std::vector<int> hard;                                      // tracks (cylinder * sides + side) that could be read, but not at the first try
    std::vector<uint8_t> kept;                                  // bad sectors whose data was read, with a wrong checksum
    int badSectors() const { int n = 0; for (auto g : good) n += !g; return n; }
    std::vector<int> changed(const Bytes& now) const;           // tracks that differ
};
std::vector<std::string> filesUsing(const Disk& d, const std::vector<uint8_t>& sectors);       // names of files with one of the flagged sectors

// One read or write. The window fills in the first part, calls run() on its own thread and watches the rest.
struct FloppyJob {
    enum { TODO, BUSY, GOOD, PARTLY, BAD, SKIP }; enum Kind { READ, WRITE, UPDATE, TEST } kind = READ;       // UPDATE writes only the tracks that differ
    std::string port; int drive = 0;                            // port empty: find it
    FloppyDisk disk;                                            // READ: the result. UPDATE: what the floppy held before
    Bytes image; Geometry geo; std::vector<int> also;           // what to write, and tracks to refresh as well
    std::atomic<uint8_t> state[86][2]; std::atomic<int> cyl{ -1 }, head{ 0 }, tracks{ 80 }, sides{ 2 }; std::atomic<bool> stop{ false }, done{ false }, touched{ false };
    // valid once done is set
    std::string error, device, log; std::vector<int> weak; double rpm = 0; bool ok = false, otherDisk = false;      // weak: written, but hard to read back
    FloppyJob() { for (auto& c : state) for (auto& s : c) s = TODO; }
    void run();
    std::string report(const std::string& when) const;
};
bool floppyCanWrite(const Geometry& g, std::string& why);

// the track format, also used by the tests
struct FluxSector { int c, h, r, n; bool good; Bytes data; int rough; bool idBad; };      // no data: only the header was found. rough: pulses far from where they belong
std::vector<FluxSector> decodeTrack(const std::vector<uint32_t>& flux, double freq, double speed, bool hd, bool careful, double* worst = nullptr);
std::vector<uint32_t> encodeTrack(const uint8_t* sectors, int spt, int sides, int cyl, int head, double ticksPerRev);
