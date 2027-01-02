#include "pack.h"
#include "st/stcode.h"
#include <algorithm>
#include <cstring>
#include <ancient/ancient.hpp>
#include "miniz.h"
extern "C" {
#include "lhasa.h"
}
static const size_t LIMIT = 16u << 20;

static bool lhaHead(const Bytes& f) { return f.size() > 22 && f[2] == '-' && f[3] == 'l' && (f[4] == 'h' || f[4] == 'z') && f[6] == '-'; }
bool isArchive(const Bytes& f, const std::string&, std::string* kind) {
    const char* k = nullptr;
    if (f.size() > 22 && !memcmp(&f[0], "PK\3\4", 4)) k = "ZIP archive";
    else if (lhaHead(f)) k = "LHA/LZH archive";
    if (k && kind) *kind = k;
    return k;
}
static std::string fixPath(std::string s) {
    std::string r, part; s += '/';
    for (char c : s) if (c == '/' || c == '\\' || (unsigned char)c == 0xFF) { if (!part.empty() && part != "." && part != "..") r += (r.empty() ? "" : "\\") + part; part.clear(); } else part += c;
    return r;
}
struct MemIn { const Bytes* f; size_t p; };
static int memRead(void* h, void* b, size_t n) { MemIn* m = (MemIn*)h; n = std::min(n, m->f->size() - m->p); if (n) memcpy(b, m->f->data() + m->p, n); m->p += n; return (int)n; }
static int memSkip(void* h, size_t n) { MemIn* m = (MemIn*)h; if (n > m->f->size() - m->p) return 0; m->p += n; return 1; }

std::vector<ArcItem> openArchive(const Bytes& f) {
    std::vector<ArcItem> r; size_t total = 0;
    if (f.size() > 22 && !memcmp(&f[0], "PK\3\4", 4)) {
        mz_zip_archive z{}; if (!mz_zip_reader_init_mem(&z, f.data(), f.size(), 0)) throw Err("The ZIP file is damaged.");
        std::string fail;
        for (unsigned i = 0; i < mz_zip_reader_get_num_files(&z) && fail.empty(); i++) {
            mz_zip_archive_file_stat s; if (!mz_zip_reader_file_stat(&z, i, &s)) { fail = "The ZIP file is damaged."; break; }
            ArcItem a; a.name = fixPath(s.m_filename); a.dir = mz_zip_reader_is_file_a_directory(&z, i); if (a.name.empty()) continue;
            if (!a.dir) {
                if (s.m_is_encrypted) { fail = "This ZIP file is password protected."; break; }
                if (s.m_method != 0 && s.m_method != 8) { fail = a.name + " uses an old ZIP method (shrink, reduce or implode) that is not supported. Unpack it on the ST with STZip instead."; break; }
                if ((total += s.m_uncomp_size) > LIMIT * 4) { fail = "This archive is too big to be for the ST."; break; }
                a.data.resize(s.m_uncomp_size);
                if (a.data.size() && !mz_zip_reader_extract_to_mem(&z, i, a.data.data(), a.data.size(), 0)) { fail = a.name + " is damaged inside the ZIP file."; break; }
            }
            r.push_back(std::move(a));
        }
        mz_zip_reader_end(&z); if (!fail.empty()) throw Err(fail);
    } else if (lhaHead(f)) {
        MemIn m{ &f, 0 }; LHAInputStreamType t{ memRead, memSkip, nullptr };
        LHAInputStream* s = lha_input_stream_new(&t, &m); LHAReader* rd = lha_reader_new(s); std::string fail;
        lha_reader_set_dir_policy(rd, LHA_READER_DIR_PLAIN);
        while (LHAFileHeader* h = lha_reader_next_file(rd)) {
            ArcItem a; a.name = fixPath(std::string(h->path ? h->path : "") + "/" + (h->filename ? h->filename : "")); a.dir = !strcmp(h->compress_method, LHA_COMPRESS_TYPE_DIR);
            if (a.name.empty()) continue;
            if (!a.dir) {
                if ((total += h->length) > LIMIT * 4) { fail = "This archive is too big to be for the ST."; break; }
                uint8_t b[4096]; size_t n; while ((n = lha_reader_read(rd, b, sizeof b))) a.data.insert(a.data.end(), b, b + n);
                if (a.data.size() != h->length) { fail = a.name + " is damaged, or uses an unknown packing method."; break; }
            }
            r.push_back(std::move(a));
        }
        lha_reader_free(rd); lha_input_stream_free(s); if (!fail.empty()) throw Err(fail);
    } else throw Err("This archive type is not supported.");
    if (r.empty()) throw Err("The archive is empty or damaged.");
    return r;
}

static bool tryAt(const Bytes& f, size_t o, bool loose, Packed& out) {
    size_t n = f.size() - o; const uint8_t* p = f.data() + o;
    if (n < 16 || !(loose ? ancient::Decompressor::detect(p, n) : ancient::Decompressor::scan(p, n))) return false;
    try {
        ancient::Decompressor d(p, n, o == 0, true); auto raw = d.decompress(true);
        if (raw.empty() || raw.size() > LIMIT) return false;
        out = { d.getName(), o, raw.size() }; return true;
    } catch (std::exception&) { return false; }
}
bool findPacked(const Bytes& f, Packed& out) {
    if (f.size() < 16 || f.size() > LIMIT) return false;
    bool prg = f[0] == 0x60 && f[1] == 0x1A;
    if (!prg) return tryAt(f, 0, true, out);
    uint32_t raw; if (int at = st_upxfind(f.data(), (uint32_t)f.size(), &raw)) { out = { "UPX", (size_t)at, raw }; return true; }
    for (size_t o = 28; o + 32 < f.size() && o < 8192; o += 2) {        // depacker stubs are short
        const uint8_t* p = &f[o];
        bool magic = !memcmp(p, "ICE!", 4) || !memcmp(p, "Ice!", 4) || !memcmp(p, "LSD!", 4) || !memcmp(p, "TMM!", 4) || !memcmp(p, "TSM!", 4) || !memcmp(p, "SHE!", 4) || !memcmp(p, "RNC\1", 4) || !memcmp(p, "RNC\2", 4) || !memcmp(p, "TPWM", 4) || !memcmp(p, "PP20", 4);
        if (magic && tryAt(f, o, false, out)) return true;
    }
    return false;
}
Bytes unpack(const Bytes& f, const Packed& p) {
    if (p.name == "UPX") { Bytes o(p.rawSize + 64); if (st_upx(f.data(), (uint32_t)f.size(), (int)p.offset, o.data(), (uint32_t)p.rawSize)) throw Err("The packed program is damaged, or it uses a kind of UPX packing that is not known here."); o.resize(p.rawSize); return o; }
    try {
        ancient::Decompressor d(f.data() + p.offset, f.size() - p.offset, p.offset == 0, true); auto r = d.decompress(true);
        return Bytes(r.begin(), r.end());
    } catch (std::exception&) { throw Err("The crunched data is damaged."); }
}
std::string packerHint(const Bytes& f) {
    auto has = [&](const char* m, size_t range) { size_t n = strlen(m); range = std::min(range, f.size()); return std::search(f.begin(), f.begin() + range, m, m + n) != f.begin() + range; };
    if (f.size() < 32) return "";
    if (has("UPX!", 4096)) return "UPX";
    if (!memcmp(&f[0], "ATM5", 4) || !memcmp(&f[0], "ATOM", 4) || has("ATM5", 2048)) return "Atomik";
    if (!memcmp(&f[0], "AU5!", 4) || has("AU5!", 2048)) return "Automation 5";
    if (!memcmp(&f[0], "SP20", 4) || !memcmp(&f[0], "SPv3", 4)) return "Speedpacker";
    if (!memcmp(&f[0], "FIRE", 4)) return "Firepack";
    if (f.size() > 8 && f[2] == 0x60 && f[3] == 0xEA) return "";
    return "";
}
