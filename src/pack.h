// Archives and crunched files - by TjLaZer 2026
#pragma once
#include "disk.h"
struct ArcItem { std::string name; Bytes data; bool dir = false; uint16_t date = 0, time = 0; };   // name uses '\\' and may contain folders
bool isArchive(const Bytes& f, const std::string& extUpper, std::string* kind = nullptr);
std::vector<ArcItem> openArchive(const Bytes& f);
struct Packed { std::string name; size_t offset = 0; size_t rawSize = 0; };
bool findPacked(const Bytes& f, Packed& out);           // also looks inside program files
Bytes unpack(const Bytes& f, const Packed& p);
std::string packerHint(const Bytes& f);                 // recognised, but cannot be unpacked here
