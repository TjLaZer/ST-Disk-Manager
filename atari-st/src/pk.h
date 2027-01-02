/* Crunched files and archives - by TjLaZer 2026 */
#ifndef PK_H
#define PK_H
#include "os.h"
const char *pk_find(const u8 *f, u32 n, u32 *at, u32 *raw);         /* the packer's name, or 0; also looks inside programs */
int pk_unpack(const u8 *f, u32 n, u32 at, u8 *out, u32 raw);
const char *pk_hint(const u8 *f, u32 n);                            /* recognised, but not unpacked here */
int pk_mine(const u8 *f, u32 n, u32 *size); int pk_restore(const u8 *f, u32 n, u8 *out);        /* programs crunched by ST Disk Manager */
u8 *pk_crunch(const u8 *f, u32 n, u32 *size);                       /* a whole crunched program, or 0 */
typedef struct { char name[80]; int dir, method; u32 at, packed, size, crc; u16 date, time; } Arc;       /* name with \ between folders */
int arc_is(const u8 *f, u32 n); int arc_next(const u8 *f, u32 n, u32 *pos, Arc *a);               /* 1 got one, 0 the end, -1 damaged. Start with *pos = 0 */
int arc_get(const u8 *f, const Arc *a, u8 *out);
#endif
