// Atari ST picture and sample formats - by TjLaZer 2026
#pragma once
#include "disk.h"
struct Pic {
    int w = 0, h = 0;                       // pixels
    int ax = 1, ay = 1;                     // pixel shape: medium resolution is 1 x 2
    std::vector<uint32_t> rgb;              // 0x00RRGGBB
    std::string info;
    bool ok() const { return w > 0 && !rgb.empty(); }
};
Pic loadPicture(const Bytes& f, const std::string& extUpper);

struct Sound { std::vector<int16_t> pcm; int channels = 1, rate = 12517; std::string info; bool ok() const { return !pcm.empty(); } };
Sound loadSound(const Bytes& f, const std::string& extUpper);
Sound rawSound(const Bytes& f, int rate, bool isSigned);
Bytes makeWav(const Sound& s);

// ---- PC picture to ST screen ----
struct StPic { int res = 0; uint16_t pal[16] = {}; Bytes screen; };
struct ConvertOpts { int res = 0; bool ste = false; int dither = 1; /* 0 none 1 Floyd-Steinberg 2 pattern */ int bright = 0, contrast = 0; };
// src is exactly the screen size: 320x200, 640x200 or 640x400
StPic convertToSt(const std::vector<uint32_t>& src, const ConvertOpts& o);
Pic renderSt(const uint8_t* screen, const uint16_t* pal, int res, const std::string& what);
Bytes saveDegas(const StPic& p);
Bytes saveDegasPacked(const StPic& p);
Bytes saveNeo(const StPic& p);
