/* ST Disk Manager for the Atari ST - basics - by TjLaZer 2026 */
#ifndef OS_H
#define OS_H
#include <stdarg.h>
#include <stddef.h>
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef signed char s8; typedef short s16; typedef int s32;
#define MIN(a,b) ((a)<(b)?(a):(b))
#define ABS(a) ((a)<0?-(a):(a))
#define MAX(a,b) ((a)>(b)?(a):(b))
void *memcpy(void *, const void *, size_t); void *memset(void *, int, size_t); void *memmove(void *, const void *, size_t); int memcmp(const void *, const void *, size_t);
size_t strlen(const char *); char *strcpy(char *, const char *); char *strcat(char *, const char *); int strcmp(const char *, const char *); char *strchr(const char *, int); char *strrchr(const char *, int);
int sf(char *o, const char *f, ...); int vsf(char *o, const char *f, va_list a);      /* %d %u %s %c %x %X %l, with width, 0 and - */
/* files: a handle, or < 0. Everything else returns bytes done or < 0 */
int f_open(const char *n, int mode); int f_create(const char *n); void f_close(int h); s32 f_read(int h, void *b, s32 n); s32 f_write(int h, const void *b, s32 n); s32 f_seek(int h, s32 p, int how); int f_delete(const char *n);
int f_stamp(int h, u16 *time, u16 *date, int set);
void *m_get(u32 n); void m_free(void *p); u32 m_avail(void);
void now(u16 *date, u16 *time);
static inline unsigned be16(const u8 *p) { return p[0] << 8 | p[1]; }
static inline unsigned le16(const u8 *p) { return p[0] | p[1] << 8; }
static inline u32 be32(const u8 *p) { return (u32)be16(p) << 16 | be16(p + 2); }
static inline u32 le32(const u8 *p) { return le16(p) | (u32)le16(p + 2) << 16; }
static inline void wbe16(u8 *p, unsigned v) { p[0] = v >> 8; p[1] = v; }
static inline void wle16(u8 *p, unsigned v) { p[0] = v; p[1] = v >> 8; }
static inline void wbe32(u8 *p, u32 v) { wbe16(p, v >> 16); wbe16(p + 2, v); }
static inline void wle32(u8 *p, u32 v) { wle16(p, v); wle16(p + 2, v >> 16); }
/* the last error, for the user */
extern char errmsg[200]; int fail(const char *f, ...);                  /* sets it, returns -1 */
/* progress: return nonzero to stop */
extern int (*progress)(const char *what, int done, int of);
#endif
