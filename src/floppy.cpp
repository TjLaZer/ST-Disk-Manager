// Real floppy disks through a Greaseweazle USB adapter - by TjLaZer 2026
// The USB protocol and the flux timing follow Keir Fraser's public domain Greaseweazle tools.
#include "floppy.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <cstdlib>
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#endif

// ------------------------------------------------------------ the serial port
struct Port {
#ifdef _WIN32
    HANDLE h = INVALID_HANDLE_VALUE;
    explicit Port(const std::string& p) {
        h = CreateFileA(("\\\\.\\" + p).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) { DWORD e = GetLastError(); throw Err(e == ERROR_ACCESS_DENIED || e == ERROR_SHARING_VIOLATION ? "The Greaseweazle on " + p + " is in use by another program. Close that program and try again." : "Could not open " + p + ". Unplug the Greaseweazle, plug it back in and try again."); }
        baud(10000); baud(9600); COMMTIMEOUTS t{ MAXDWORD, MAXDWORD, 100, 0, 5000 }; SetCommTimeouts(h, &t); PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    }
    void baud(DWORD b) { DCB d{}; d.DCBlength = sizeof d; GetCommState(h, &d); d.BaudRate = b; d.ByteSize = 8; d.Parity = NOPARITY; d.StopBits = ONESTOPBIT; d.fBinary = TRUE; d.fParity = d.fOutX = d.fInX = d.fNull = d.fAbortOnError = d.fOutxCtsFlow = d.fOutxDsrFlow = d.fDsrSensitivity = d.fErrorChar = FALSE; d.fDtrControl = DTR_CONTROL_ENABLE; d.fRtsControl = RTS_CONTROL_ENABLE; SetCommState(h, &d); }
    ~Port() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
    int some(uint8_t* b, int n) { DWORD r = 0; if (!ReadFile(h, b, n, &r, nullptr)) return -1; return (int)r; }
    int put(const uint8_t* b, int n) { DWORD r = 0; if (!WriteFile(h, b, n, &r, nullptr)) return -1; return (int)r; }
#else
    int f = -1;
    explicit Port(const std::string& p) {
        f = ::open(p.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
        if (f < 0) throw Err(errno == EBUSY ? "The Greaseweazle is in use by another program. Close that program and try again." : errno == EACCES ? "There is no permission to use " + p + "." : "Could not open " + p + ". Unplug the Greaseweazle, plug it back in and try again.");
#ifdef TIOCEXCL
        ioctl(f, TIOCEXCL);
#endif
        struct termios t; if (!tcgetattr(f, &t)) { cfmakeraw(&t); t.c_cflag |= CLOCAL | CREAD; t.c_cc[VMIN] = 0; t.c_cc[VTIME] = 0; cfsetspeed(&t, B9600); tcsetattr(f, TCSANOW, &t); }
        baud(10000); baud(9600); tcflush(f, TCIOFLUSH);
    }
    void baud(unsigned long b) {
#ifdef __APPLE__
        ioctl(f, 0x80085402UL /* IOSSIOSPEED */, &b);
#endif
        (void)b;
    }
    ~Port() { if (f >= 0) { tcflush(f, TCIOFLUSH); ::close(f); } }
    int some(uint8_t* b, int n) { struct pollfd p{ f, POLLIN, 0 }; int r = poll(&p, 1, 100); if (r < 0) return errno == EINTR ? 0 : -1; if (!r) return 0; ssize_t k = ::read(f, b, n); if (k > 0) return (int)k; if (k < 0 && (errno == EAGAIN || errno == EINTR)) return 0; return -1; }
    int put(const uint8_t* b, int n) { struct pollfd p{ f, POLLOUT, 0 }; int r = poll(&p, 1, 5000); if (r <= 0) return r < 0 && errno == EINTR ? 0 : -1; ssize_t k = ::write(f, b, n); if (k < 0) return errno == EAGAIN || errno == EINTR ? 0 : -1; return (int)k; }
#endif
    Port(const Port&) = delete; Port& operator=(const Port&) = delete;
};

std::vector<FloppyPort> floppyPorts() {
    std::vector<FloppyPort> v;
#ifdef _WIN32
    HKEY k; std::vector<std::string> live; char n[256], d[256];
    if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &k)) { for (DWORD i = 0;; i++) { DWORD a = sizeof n, b = sizeof d - 1, t; if (RegEnumValueA(k, i, n, &a, nullptr, &t, (BYTE*)d, &b)) break; d[b] = 0; if (t == REG_SZ) live.push_back(d); } RegCloseKey(k); }
    std::vector<std::string> ours;
    for (const char* id : { "VID_1209&PID_4D69", "VID_1209&PID_0001" }) {
        std::string base = std::string("SYSTEM\\CurrentControlSet\\Enum\\USB\\") + id; if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, base.c_str(), 0, KEY_READ, &k)) continue;
        for (DWORD i = 0;; i++) { DWORD a = sizeof n; if (RegEnumKeyExA(k, i, n, &a, nullptr, nullptr, nullptr, nullptr)) break; HKEY q; if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, (base + "\\" + n + "\\Device Parameters").c_str(), 0, KEY_READ, &q)) continue; DWORD b = sizeof d - 1, t; if (!RegQueryValueExA(q, "PortName", nullptr, &t, (BYTE*)d, &b)) { d[b] = 0; ours.push_back(d); } RegCloseKey(q); }
        RegCloseKey(k);
    }
    for (auto& p : live) { bool us = std::find(ours.begin(), ours.end(), p) != ours.end(); v.push_back({ p, p + (us ? " (Greaseweazle)" : ""), us }); }
#else
#ifdef __APPLE__
    const char* pre = "cu.usbmodem";
#else
    const char* pre = "ttyACM"; if (const char* t = getenv("STDM_FLOPPY")) v.push_back({ t, "Test device", true });
#endif
    if (DIR* d = opendir("/dev")) { while (dirent* e = readdir(d)) if (!strncmp(e->d_name, pre, strlen(pre))) { std::string s = e->d_name; bool us = s.find("GW") != std::string::npos; v.push_back({ "/dev/" + s, s + (us ? " (Greaseweazle)" : ""), us }); } closedir(d); }
#endif
    std::sort(v.begin(), v.end(), [](const FloppyPort& a, const FloppyPort& b) { return a.sure != b.sure ? a.sure : a.path < b.path; }); return v;
}

// ------------------------------------------------------------ track format
static uint16_t crc16(const uint8_t* p, size_t n, uint16_t c = 0xFFFF) { while (n--) { c ^= *p++ << 8; for (int i = 0; i < 8; i++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1; } return c; }

std::vector<FluxSector> decodeTrack(const std::vector<uint32_t>& flux, double freq, double speed, bool hd, bool careful, double* worst) {      // speed corrects for a drive that does not turn at exactly 300 rpm
    double centre = (hd ? 1e-6 : 2e-6), clock = centre, t = 0, per = careful ? .01 : .05, pha = careful ? .1 : .6; std::vector<uint8_t> bits; bits.reserve(flux.size() * 4);      // bit 1: this pulse was rough
    for (uint32_t x : flux) {
        t += x / freq * speed; if (t < clock / 2) continue; int z = 0;
        for (;;) { t -= clock; if (t < clock / 2) break; if (++z < 4000) bits.push_back(0); } bits.push_back(std::fabs(t) > clock * .33 ? 3 : 1);
        if (worst) *worst = std::max(*worst, std::fabs(t) / clock); double nt = t * (1 - pha); if (z <= 3) clock += t * per; else clock += (centre - clock) * per; clock = std::min(std::max(clock, centre * .9), centre * 1.1); t = nt;
    }
    std::vector<FluxSector> v; uint64_t w = 0; auto byteAt = [&](size_t p) { int b = 0; for (int i = 0; i < 8; i++) b = b << 1 | (bits[p + i * 2 + 1] & 1); return (uint8_t)b; };
    FluxSector id{}; size_t idEnd = 0; bool have = false;
    for (size_t i = 0; i < bits.size(); i++) {
        w = (w << 1 | (bits[i] & 1)) & 0xFFFFFFFFFFFFull; if (w != 0x448944894489ull) continue; size_t p = i + 1; if (p + 16 > bits.size()) break; uint8_t m = byteAt(p); uint8_t h[8] = { 0xA1, 0xA1, 0xA1, m };
        if (m == 0xFE) { if (p + 7 * 16 > bits.size()) break; uint8_t b[10]; memcpy(b, h, 4); for (int k = 0; k < 6; k++) b[4 + k] = byteAt(p + 16 * (k + 1)); have = !crc16(b, 10); id = { b[4], b[5], b[6], b[7], false, {}, 0, !have }; v.push_back(id); idEnd = p + 7 * 16; }
        else if (m >= 0xF8 && m <= 0xFB && have && p - idEnd < 1100) { size_t n = 128u << (id.n & 7); have = false; if (p + (n + 3) * 16 > bits.size()) break; Bytes b(n + 6); memcpy(&b[0], h, 4); for (size_t k = 0; k < n + 2; k++) b[4 + k] = byteAt(p + 16 * (k + 1)); id.good = !crc16(b.data(), b.size()); id.data.assign(b.begin() + 4, b.end() - 2); for (size_t k = p; k < p + (n + 3) * 16; k++) id.rough += bits[k] >> 1; v.back() = id; }
    }
    return v;
}

struct Layout { int rate, gap3, cskew, hskew; };        // kbit/s, bytes, sectors
static Layout layoutFor(int spt, int sides) {
    if (spt <= 9) return { 250, 84, sides == 1 ? 2 : 4, sides == 1 ? 0 : 2 }; if (spt == 10) return { 250, 30, 0, 0 }; if (spt == 11) return { 261, 3, 0, 0 };
    return { 500, spt <= 18 ? 108 : spt <= 20 ? 40 : 12, 0, 0 };
}
bool floppyCanWrite(const Geometry& g, std::string& why) {
    if (g.tracks < 1 || g.tracks > 84 || g.sides < 1 || g.sides > 2) { why = "This disk has " + std::to_string(g.tracks) + " tracks, and a real drive can only reach about 82."; return false; }
    if (!((g.spt >= 8 && g.spt <= 11) || (g.spt >= 18 && g.spt <= 21))) { why = "This disk has " + std::to_string(g.spt) + " sectors a track. Only 8 to 11 (double density) and 18 to 21 (high density) fit on a real floppy."; return false; } return true;
}
std::vector<uint32_t> encodeTrack(const uint8_t* sec, int spt, int sides, int cyl, int head, double ticksPerRev) {
    Layout l = layoutFor(spt, sides); struct Cell { uint8_t b; bool sync; }; std::vector<Cell> t; auto put = [&](int n, uint8_t b, bool s = false) { while (n-- > 0) t.push_back({ b, s }); };
    put(80, 0x4E); std::vector<int> map(spt, 0); int first = (cyl * l.cskew + head * l.hskew) % spt; for (int i = 0; i < spt; i++) map[(first + i) % spt] = i;
    for (int s : map) {
        uint8_t h[10] = { 0xA1, 0xA1, 0xA1, 0xFE, (uint8_t)cyl, (uint8_t)head, (uint8_t)(s + 1), 2 }; wbe16(h + 8, crc16(h, 8)); put(12, 0); put(3, 0xA1, true); for (int i = 3; i < 10; i++) put(1, h[i]);
        put(22, 0x4E); put(12, 0); put(3, 0xA1, true); Bytes d(516 + 0); d[0] = d[1] = d[2] = 0xA1; d[3] = 0xFB; memcpy(&d[4], sec + s * 512, 512); uint16_t c = crc16(d.data(), d.size()); for (size_t i = 3; i < d.size(); i++) put(1, d[i]); put(1, c >> 8); put(1, c & 255); put(l.gap3, 0x4E);
    }
    put(l.rate * 200 / 8 - (int)t.size(), 0x4E);
    std::vector<uint8_t> bits; bits.reserve(t.size() * 18); bool last = false;
    for (auto& c : t) { if (c.sync) { for (int i = 15; i >= 0; i--) bits.push_back(0x4489 >> i & 1); last = true; } else for (int i = 7; i >= 0; i--) { bool b = c.b >> i & 1; bits.push_back(!b && !last); bits.push_back(b); last = b; } }
    // the write ends at the index hole; 10% more gap covers a drive that turns slowly
    size_t full = bits.size(), pos = full - 4; bits.resize(pos); for (size_t r = full / 320; r; r--) for (int i = 0; i < 32; i++) bits.push_back(bits[pos - 32 + i]);
    std::vector<uint32_t> f; double per = ticksPerRev / full, a = 0, rem = 0; for (uint8_t b : bits) { a += per; if (b) { double y = a + rem; uint32_t v = (uint32_t)std::lround(y); rem = y - v; f.push_back(v); a = 0; } } if (a > 0) f.push_back((uint32_t)std::lround(a + rem)); return f;
}

// ------------------------------------------------------------ the device
struct AckErr : Err { int code; AckErr(int c, const std::string& s) : Err(s), code(c) {} };
struct Device {
    Port p; const std::atomic<bool>& stop; double freq = 72e6; int fwMajor = 0, fwMinor = 0, model = 0, sub = 0; bool on = false; int unit = 0;
    Device(const std::string& path, const std::atomic<bool>& s) : p(path), stop(s) {
        Bytes r; for (int tries = 0;; tries++) try { send({ 0, 3, 0 }, 1500); r = get(32, 1500); break; } catch (Err&) { if (tries) throw; uint8_t junk[512]; while (p.some(junk, sizeof junk) > 0) {} }
        fwMajor = r[0]; fwMinor = r[1]; model = r[8] ? r[8] : 1; sub = r[9];
        if (!r[2]) throw Err("The Greaseweazle is in firmware update mode. Unplug it, plug it back in and try again.");
        if (fwMajor * 256 + fwMinor < 31 && fwMajor < 1) throw Err("The Greaseweazle's firmware is too old (" + std::to_string(fwMajor) + "." + std::to_string(fwMinor) + "). Update it with the Greaseweazle tools first: gw update");
        freq = le32(&r[4]); if (freq < 1e6 || freq > 1e9) throw Err("The device did not answer like a Greaseweazle.");
    }
    ~Device() { try { release(); } catch (...) {} }
    std::string name() const { std::string m = model == 1 ? "F1" : model == 4 ? sub == 2 ? "V4.1" : "V4" : model == 7 ? "F7" : model == 8 ? "AT32F4" : "model " + std::to_string(model); return "Greaseweazle " + m + ", firmware " + std::to_string(fwMajor) + "." + std::to_string(fwMinor); }
    Bytes get(size_t n, int ms = 5000) { Bytes b(n); size_t k = 0; auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms); while (k < n) { int r = p.some(&b[k], (int)(n - k)); if (r < 0) throw Err("The Greaseweazle was unplugged."); k += r; if (!r && std::chrono::steady_clock::now() > end) throw Err("The Greaseweazle stopped answering. Unplug it, plug it back in and try again."); } return b; }
    void putAll(const Bytes& b) { size_t k = 0; auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20); while (k < b.size()) { int r = p.put(&b[k], (int)std::min<size_t>(b.size() - k, 16384)); if (r < 0) throw Err("The Greaseweazle was unplugged."); k += r; if (std::chrono::steady_clock::now() > end) throw Err("The Greaseweazle stopped answering. Unplug it, plug it back in and try again."); } }
    void send(const Bytes& c, int ms = 5000) {
        putAll(c); Bytes r = get(2, ms); if (r[0] != c[0]) throw Err("The device did not answer like a Greaseweazle.");
        static const char* const E[] = { "", "The Greaseweazle does not know a command. Its firmware may be too old.", "There is no disk in the drive, or the drive is not turning.\n\nIf there is a disk in it, check the drive's power and choose the other drive in Floppy > Drive setup.", "The drive does not respond: its heads never reached track 0.\n\nCheck its power and cable, and choose the right drive in Floppy > Drive setup.", "USB was too slow while reading. Plug the Greaseweazle straight into the computer, without a hub.", "USB was too slow while writing. Plug the Greaseweazle straight into the computer, without a hub.", "The disk is write protected. Slide the tab so that the hole is closed, then try again.", "No drive was selected.", "No cable type was set.", "This Greaseweazle does not have that drive.", "", "The drive cannot reach that track." };
        if (r[1]) throw AckErr(r[1], r[1] < sizeof E / sizeof *E && *E[r[1]] ? E[r[1]] : "The Greaseweazle reported error " + std::to_string(r[1]) + ".");
    }
    void select(int d) { send({ 14, 3, (uint8_t)(d < 2 ? 1 : 2) }); unit = d < 2 ? d : d - 2; send({ 12, 3, (uint8_t)unit }); on = true; send({ 6, 4, (uint8_t)unit, 1 }); }
    void release() { if (!on) return; on = false; send({ 6, 4, (uint8_t)unit, 0 }); send({ 13, 2 }); }
    void seek(int c, int h) { send({ 2, 3, (uint8_t)c }); send({ 3, 3, (uint8_t)h }); }
    void read(std::vector<uint32_t>& flux, std::vector<uint32_t>& index, uint32_t limit = 0, int pulses = 3) {
        for (int tries = 0;; tries++) try {
            Bytes c = { 7, 8, 0, 0, 0, 0, (uint8_t)pulses, 0 }; wle32(&c[2], limit); send(c); Bytes d; uint8_t b[16384]; auto last = std::chrono::steady_clock::now();
            while (d.empty() || d.back()) { int r = p.some(b, sizeof b); if (r < 0) throw Err("The Greaseweazle was unplugged."); if (r) { d.insert(d.end(), b, b + r); last = std::chrono::steady_clock::now(); } else if (std::chrono::steady_clock::now() - last > std::chrono::seconds(5)) throw Err("The Greaseweazle stopped answering. Unplug it, plug it back in and try again."); if (d.size() > 16000000) throw Err("The Greaseweazle sent too much data."); }
            send({ 9, 2 }); flux.clear(); index.clear(); double ticks = 0, since = 0; size_t i = 0, e = d.size() - 1; auto n28 = [&] { if (i + 4 > e) { i = e; return 0u; } uint32_t v = (d[i] & 254) >> 1 | (d[i + 1] & 254u) << 6 | (d[i + 2] & 254u) << 13 | (d[i + 3] & 254u) << 20; i += 4; return v; };
            while (i < e) { int x = d[i++]; if (x == 255) { if (i >= e) break; int o = d[i++]; uint32_t v = n28(); if (o == 1) { index.push_back((uint32_t)(since + ticks + v)); since = -(ticks + v); } else if (o == 2) ticks += v; else throw Err("The Greaseweazle sent data this program does not understand."); } else { uint32_t v = x; if (x >= 250) { if (i >= e) break; v = 250 + (x - 250) * 255 + d[i++] - 1; } ticks += v; flux.push_back((uint32_t)ticks); since += ticks; ticks = 0; } }
            return;
        } catch (AckErr& x) { if (x.code != 4 || tries >= 5) throw; }
    }
    void erase(double rev) { Bytes c(6); c[0] = 17; c[1] = 6; wle32(&c[2], (uint32_t)(rev * 1.1)); send(c); get(1); send({ 9, 2 }); }
    void write(const std::vector<uint32_t>& f, std::atomic<bool>& touched) {
        Bytes d; auto n28 = [&](uint32_t x) { d.push_back(1 | x << 1); d.push_back(1 | x >> 6); d.push_back(1 | x >> 13); d.push_back(1 | x >> 20); }; uint32_t nfa = (uint32_t)std::lround(150e-6 * freq), dummy = (uint32_t)std::lround(100e-6 * freq);
        auto one = [&](uint32_t v) { if (!v) return; if (v < 250) d.push_back(v); else if (v > nfa) { d.push_back(255); d.push_back(2); n28(v); d.push_back(255); d.push_back(3); n28((uint32_t)std::lround(1.25e-6 * freq)); } else { uint32_t h = (v - 250) / 255; if (h < 5) { d.push_back(250 + h); d.push_back(1 + (v - 250) % 255); } else { d.push_back(255); d.push_back(2); n28(v - 249); d.push_back(249); } } };
        for (uint32_t v : f) one(v); one(dummy); d.push_back(0);
        for (int tries = 0;; tries++) try { send({ 8, 4, 1, 1 }); touched = true; putAll(d); get(1); send({ 9, 2 }); return; } catch (AckErr& x) { if (x.code != 5 || tries >= 5) throw; }
    }
};

struct Stopped {};
static void check(FloppyJob& j) { if (j.stop) throw Stopped(); }
static std::string say(const char* f, ...) { char b[300]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return b; }
const char* const FLOPPY_DRIVES[6] = { "A:  PC drive, on the end of the cable (after the twist)", "B:  PC drive, on the middle connector", "DS0:  Shugart or Atari drive, unit 0", "DS1:  Shugart or Atari drive, unit 1", "DS2:  Shugart or Atari drive, unit 2", "DS3:  Shugart or Atari drive, unit 3" };

std::vector<int> FloppyDisk::changed(const Bytes& now) const { size_t t = geo.spt * 512u; std::vector<int> v; for (int k = 0; k < geo.tracks * geo.sides; k++) if (now.size() != img.size() || memcmp(&img[k * t], &now[k * t], t)) v.push_back(k); return v; }
std::vector<std::string> filesUsing(const Disk& d, const std::vector<uint8_t>& sec) {
    std::vector<std::string> v; if (!d.dos) return v; for (unsigned s = 0; s < d.dataSec() && s < sec.size(); s++) if (sec[s]) { v.push_back(s ? "The disk's list of files" : "The boot sector"); if (s) break; }
    d.walk(0, "", [&](const std::string& path, const DirEnt& e) { unsigned c = e.cluster; for (unsigned n = 0; c >= 2 && c < d.nclus + 2 && n <= d.nclus; n++) { for (unsigned k = 0; k < d.spc; k++) { size_t s = d.dataSec() + (size_t)(c - 2) * d.spc + k; if (s < sec.size() && sec[s]) { v.push_back(path); return; } } c = d.getFat(c); } }); return v;
}

struct Work { Device& d; FloppyJob& j; double rev = 0; double speed() const { return .2 * d.freq / rev; } };
static void turn(Work& w) { std::vector<uint32_t> f, ix; w.d.seek(0, 0); w.d.read(f, ix); if (ix.size() < 3) throw Err("The drive's speed could not be measured."); w.rev = (ix[1] + (double)ix[2]) / 2; w.j.rpm = 60 * w.d.freq / w.rev; if (w.j.rpm < 250 || w.j.rpm > 400) throw Err(say("The drive turns at %.0f rpm. Atari ST disks need a 3.5 inch drive, which turns at 300.", w.j.rpm)); }
// why a sector would not read
struct Trouble {
    int heads = 0, headBad = 0, size = 0, rough = 1 << 30; std::vector<std::pair<Bytes, int>> seen;
    void add(const FluxSector& s) { if (s.idBad) { headBad++; return; } heads++; if (s.n != 2) size = 128 << (s.n & 7); if (s.data.empty() || s.good) return; rough = std::min(rough, s.rough); for (auto& x : seen) if (x.first == s.data) { x.second++; return; } if (seen.size() < 40) seen.push_back({ s.data, 1 }); }
    const std::pair<Bytes, int>* best() const { const std::pair<Bytes, int>* b = nullptr; for (auto& x : seen) if (x.first.size() == 512 && (!b || x.second > b->second)) b = &x; return b; }
    std::string text() const {
        if (size) return say("is %d bytes long instead of 512, probably copy protection", size); if (!heads) return headBad ? "its header is damaged" : "not found at all"; if (seen.empty()) return "its header is there, but no data after it";
        int n = 0; for (auto& x : seen) n += x.second; std::string s = say("read %d times, always with a wrong checksum. ", n);
        if (seen.size() == 1 && n > 2) s += rough ? say("The data is the same every time, with %d rough pulses", rough) : "The data is the same every time and the signal is clean, so it was probably written like this (copy protection, or a bad copy)";
        else { auto* b = best(); int d = 0; if (b) for (auto& x : seen) if (&x != b && x.first.size() == 512) { int k = 0; for (int i = 0; i < 512; i++) k += x.first[i] != b->first[i]; if (!d || k < d) d = k; } s += say("The data changes from read to read, by %d byte(s) or more, with %d rough pulses: the disk is damaged or weak here", d, rough); }
        return s;
    }
};
// collects a track's sectors over several tries; returns how many are still missing
static int readTrack(Work& w, int c, int h, int spt, bool hd, std::vector<Bytes>& got, int tries, int& used, double& worst, std::vector<Trouble>* why = nullptr, int more = 0) {      // more: tries when only a sector or two is missing
    int left = spt; got.assign(spt, Bytes()); std::vector<uint32_t> f, ix; w.d.seek(c, h);
    for (int k = 0; (k < tries || (left <= 2 && k < more)) && left; k++) {
        used = k + 1; check(w.j); if (k && k % 3 == 0) { w.d.seek(c < 74 ? c + 8 : c - 8, h); w.d.seek(c, h); }     // step away and back: re-centres the heads
        w.d.read(f, ix, (uint32_t)(w.rev * (k ? 3.2 : 1.2)), k ? 5 : 3); worst = 0;
        for (int careful = 0; careful < 2 && left; careful++) for (auto& s : decodeTrack(f, w.d.freq, w.speed(), hd, careful, careful ? nullptr : &worst)) { if (why && !careful && s.c == c && s.r >= 1 && s.r <= spt) (*why)[s.r - 1].add(s); if (s.good && s.n == 2 && s.c == c && s.r >= 1 && s.r <= spt && got[s.r - 1].empty()) { got[s.r - 1] = s.data; left--; } }
        if (k >= 1 && left == spt) break;       // nothing at all here: more tries will not help
    }
    return left;
}
static void doRead(Work& w) {
    FloppyJob& j = w.j; std::vector<uint32_t> f, ix; bool hd = false; int spt = 0; Bytes boot; j.state[0][0] = FloppyJob::BUSY; j.cyl = 0;
    // the first track tells the format
    for (int k = 0; k < 8 && boot.empty(); k++) { check(j); if (k == 4) w.d.seek(8, 0); w.d.seek(0, 0); w.d.read(f, ix); hd = k & 1; spt = 0; for (auto& s : decodeTrack(f, w.d.freq, w.speed(), hd, k & 2)) if (s.n == 2 && s.c == 0 && s.r >= 1 && s.r <= 21) { spt = std::max(spt, s.r); if (s.good && s.r == 1) boot = s.data; } }
    if (boot.empty()) throw Err("No Atari ST sectors were found on this disk.\n\nIt may be blank, an Amiga disk, or a game with its own copy-protected format.");
    int tracks = 80, sides = 2; bool known = false; int b = le16(&boot[24]), s = le16(&boot[26]), n = le16(&boot[19]);
    if (((b >= 8 && b <= 11) || (b >= 18 && b <= 21)) && b >= spt && (s == 1 || s == 2) && n && n % (b * s) == 0 && n / (b * s) >= 35 && n / (b * s) <= 84) { spt = b; sides = s; tracks = n / (b * s); known = true; }
    if (spt < 8) spt = hd ? 18 : 9; if (!known) { w.d.seek(0, 1); w.d.read(f, ix); sides = 1; for (auto& x : decodeTrack(f, w.d.freq, w.speed(), hd, false)) if (x.good && x.c == 0 && x.h == 1) sides = 2; }
    int bads = 0; FloppyDisk& o = j.disk; o = FloppyDisk(); auto size = [&] { o.geo = { tracks, sides, spt }; j.tracks = tracks; o.img.resize((size_t)tracks * sides * spt * 512); o.good.resize((size_t)tracks * sides * spt); o.kept.resize(o.good.size()); }; j.sides = sides; size();
    for (int c = 0; c < (known ? tracks : 84); c++) for (int h = 0; h < sides; h++) {
        check(j); if (c >= tracks) {        // the disk does not say how long it is, so look
            w.d.seek(c, h); w.d.read(f, ix); bool more = false; for (auto& x : decodeTrack(f, w.d.freq, w.speed(), hd, false)) more |= x.good && x.c == c; if (!more) { if (!h) return; continue; } tracks = c + 1; size(); }
        j.cyl = c; j.head = h; j.state[c][h] = FloppyJob::BUSY; std::vector<Bytes> got; std::vector<Trouble> why(spt); int used = 0; double worst = 0; int left = readTrack(w, c, h, spt, hd, got, 9, used, worst, &why, bads < 8 ? 24 : 9); bads += left > 0; size_t at = (size_t)(c * sides + h) * spt; std::string miss, more;
        for (int r = 0; r < spt; r++) if (!got[r].empty()) { memcpy(&o.img[(at + r) * 512], got[r].data(), 512); o.good[at + r] = 1; } else { if (left < spt) more += say("                   sector %d: ", r + 1) + why[r].text() + "\n"; if (auto* b = why[r].best()) { memcpy(&o.img[(at + r) * 512], b->first.data(), 512); o.kept[at + r] = 1; } miss += (miss.empty() ? "" : ", ") + std::to_string(r + 1); }
        if (left) j.log += say("Track %2d side %d  %s\n", c, h, left == spt ? "nothing could be read" : ("not read: sector " + miss).c_str()) + more; else if (used > 1) { o.hard.push_back(c * sides + h); j.log += say("Track %2d side %d  read on try %d              worst %2.0f%%\n", c, h, used, 100 * worst); }
        j.state[c][h] = !left ? FloppyJob::GOOD : left == spt ? FloppyJob::BAD : FloppyJob::PARTLY;
    }
}
// 2: reads back cleanly the first time, 1: only with effort, 0: wrong
static int checkTrack(Work& w, int c, int h, int spt, const uint8_t* src) {
    std::vector<uint32_t> f, ix; double worst = 0;
    for (int k = 0; k < 2; k++) {        // a drive that is less exact than this one has to manage too, so once through has to be enough
        w.d.read(f, ix, (uint32_t)(w.rev * 1.2), 3); int n = 0, same = 0; std::vector<char> seen(spt, 0); worst = 0;
        for (auto& s : decodeTrack(f, w.d.freq, w.speed(), spt > 11, false, &worst)) if (s.good && s.c == c && s.h == h && s.r >= 1 && s.r <= spt && !seen[s.r - 1]) { seen[s.r - 1] = 1; n++; same += s.data.size() == 512 && !memcmp(s.data.data(), src + (s.r - 1) * 512, 512); }
        if (n == spt) { if (same < n) break; w.j.log += say("Track %2d side %d  written, reads clean      worst %2.0f%%\n", c, h, 100 * worst); return 2; }
    }
    bool was = w.j.stop; w.j.stop = false; std::vector<Bytes> got; int used = 0, left = 0; try { left = readTrack(w, c, h, spt, spt > 11, got, 3, used, worst); } catch (...) { if (was) w.j.stop = true; throw; } if (was) w.j.stop = true;      // never leave a track unchecked
    bool ok = !left; for (int r = 0; r < spt && ok; r++) ok = !memcmp(got[r].data(), src + r * 512, 512); w.j.log += say("Track %2d side %d  written, %s  worst %2.0f%%, %d of %d sectors\n", c, h, ok ? "WEAK: hard to read" : "WRONG             ", 100 * worst, spt - left, spt); return ok;
}
static void writeTrack(Work& w, int c, int h, int spt, int sides, const uint8_t* src) {
    FloppyJob& j = w.j; auto f = encodeTrack(src, spt, sides, c, h, w.rev); j.cyl = c; j.head = h; j.state[c][h] = FloppyJob::BUSY;
    for (int k = 0; k < 4; k++) { check(j); w.d.seek(c, h); if (k) w.d.erase(w.rev); w.d.write(f, j.touched); int q = checkTrack(w, c, h, spt, src); if (q == 2) { j.state[c][h] = FloppyJob::GOOD; return; } if (q == 1 && k == 3) { j.weak.push_back(c * sides + h); j.state[c][h] = FloppyJob::PARTLY; return; } }
    j.state[c][h] = FloppyJob::BAD; throw Err(say("Track %d, side %d could not be written: it read back wrong four times.\n\nThe disk is probably worn out, or it is %s", c, h, spt > 11 ? "not a high density disk. Try another disk." : "a high density disk (two holes), which does not hold ST disks reliably. Try another disk."));
}
static void doWrite(Work& w) {
    FloppyJob& j = w.j; std::string why; if (!floppyCanWrite(j.geo, why)) throw Err(why); int spt = j.geo.spt, sides = j.geo.sides; size_t z = spt * 512u; j.tracks = j.geo.tracks; j.sides = sides; j.image.resize(j.geo.tracks * sides * z); std::vector<int> v;
    if (j.kind == FloppyJob::WRITE) for (int t = 0; t < j.geo.tracks * sides; t++) v.push_back(t);
    else {
        if (j.disk.img.size() != j.image.size()) throw Err("The disk has changed size since it was read. Use Floppy > Write this disk to a floppy."); v = j.disk.changed(j.image); v.insert(v.end(), j.also.begin(), j.also.end()); std::sort(v.begin(), v.end()); v.erase(std::unique(v.begin(), v.end()), v.end());
        std::vector<char> in(j.geo.tracks * sides, 0); for (int t : v) in[t] = 1; for (size_t t = 0; t < in.size(); t++) if (!in[t]) j.state[t / sides][t % sides] = FloppyJob::SKIP;
        std::vector<int> look = v; if (look.empty()) return; if (look[0]) look.insert(look.begin(), 0);
        for (int t : look) {        // is it still the same disk? Looked at before anything is written
            int c = t / sides, h = t % sides, used = 0, seen = 0, had = 0; double x = 0; j.cyl = c; j.head = h; j.state[c][h] = FloppyJob::BUSY; std::vector<Bytes> got; readTrack(w, c, h, spt, spt > 11, got, 4, used, x);
            for (int r = 0; r < spt; r++) { bool g = j.disk.good[t * spt + r]; had += g; if (!g || got[r].empty()) continue; seen++; if (memcmp(got[r].data(), &j.disk.img[t * z + r * 512], 512)) j.otherDisk = true; }
            if (had && !seen) j.otherDisk = true; j.state[c][h] = in[t] ? FloppyJob::TODO : FloppyJob::SKIP; if (j.otherDisk) throw Err("The disk in the drive is not the one that was read, or it was changed since. Nothing was written.");
        }
    }
    for (int t : v) writeTrack(w, t / sides, t % sides, spt, sides, &j.image[t * z]);
}
void FloppyJob::run() {
    try {
        std::vector<std::string> v; if (!port.empty()) v.push_back(port); else { auto a = floppyPorts(); for (auto& p : a) if (p.sure) v.push_back(p.path);
#ifndef _WIN32
            if (v.empty()) for (auto& p : a) v.push_back(p.path);       // the Mac may not show its name
#endif
        }
        if (v.empty()) throw Err("No Greaseweazle was found.\n\nPlug it into a USB port and try again. If it is plugged in, choose its port in Floppy > Drive setup.");
        std::unique_ptr<Device> d; std::string last; for (auto& p : v) try { d.reset(new Device(p, stop)); break; } catch (Err& e) { last = e.what(); } if (!d) throw Err(last);
        device = d->name(); d->select(drive); Work w{ *d, *this }; turn(w); if (kind == READ) doRead(w); else if (kind != TEST) doWrite(w); ok = true;
    } catch (Stopped&) { error = ""; } catch (std::exception& e) { error = e.what(); }
    for (auto& c : state) for (auto& s : c) if (s == BUSY) s = TODO;
    done = true;
}
std::string FloppyJob::report(const std::string& when) const {
    int n[6] = {}; for (int c = 0; c < tracks; c++) for (int h = 0; h < sides; h++) n[state[c][h]]++; const Geometry& g = kind == READ ? disk.geo : geo;
    std::string s = std::string(kind == READ ? "Read a floppy" : kind == WRITE ? "Wrote a whole floppy" : "Wrote changes to a floppy") + ", " + when + "\n" + (device.empty() ? "" : device + "\n") + "Drive " + FLOPPY_DRIVES[drive] + "\n" + say("Speed %.1f rpm (should be close to 300)\n", rpm) + say("Disk: %d tracks, %d side(s), %d sectors a track\n", g.tracks, g.sides, g.spt) + (ok ? "Finished\n" : error.empty() ? "Stopped before the end\n" : "Did not finish: " + error + "\n");
    s += say("Tracks good: %d, %s: %d, bad: %d, not touched: %d\n\n", n[GOOD], kind == READ ? "partly read" : "hard to read", n[PARTLY], n[BAD], n[SKIP] + n[TODO]); return s + (log.empty() ? kind == READ && ok ? "Every track read at the first try.\n" : "" : "\"Worst\" is how far a pulse was from where it belongs. Over 33% is risky.\n\n" + log);
}
