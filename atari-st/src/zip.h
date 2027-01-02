/* Making Pack-Ice files and ZIPs - by TjLaZer 2026 */
#ifndef ZIP_H
#define ZIP_H
#include "os.h"
u8 *ice_pack(const u8 *f, u32 n, u32 *size);            /* Pack-Ice 2.4, or 0. Free the result */
int zip_begin(int h); int zip_add(const char *name, const u8 *d, u32 n, u16 date, u16 time, int folder); int zip_end(void);      /* h: a file made with f_create. folder: name ends in / */
extern u32 zip_size; extern int zip_count;
#endif
