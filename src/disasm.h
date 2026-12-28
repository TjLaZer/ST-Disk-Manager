// 68000 disassembler with Atari ST annotations - by TjLaZer 2026
#pragma once
#include "disk.h"
struct Insn { unsigned len = 2; std::string text; int64_t target = -1; bool isCall = false; };
Insn disasm68k(const uint8_t* p, size_t avail, uint32_t pc);
// whole listing: address, words, instruction, TOS call names
std::string listing68k(const uint8_t* p, size_t n, uint32_t base, size_t maxLines);
