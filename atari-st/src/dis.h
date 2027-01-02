/* 68000 disassembler with Atari ST names - by TjLaZer 2026 */
#ifndef DIS_H
#define DIS_H
#include "os.h"
typedef struct { int pushed, flow; } DisState;          /* start with { -1, 1 } */
u32 dis_line(const u8 *p, u32 n, u32 a, char *out, DisState *st, int hex);      /* one line at offset a; returns where the next starts. hex: show the words too */
#endif
