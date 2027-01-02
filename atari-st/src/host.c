/* the same calls on Linux, for the tests */
#include "os.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
int f_open(const char *n, int m) { return open(n, m); } int f_create(const char *n) { return open(n, O_RDWR | O_CREAT | O_TRUNC, 0644); } void f_close(int h) { close(h); } s32 f_read(int h, void *b, s32 n) { return read(h, b, n); } s32 f_write(int h, const void *b, s32 n) { return write(h, b, n); } s32 f_seek(int h, s32 p, int w) { return lseek(h, p, w); } int f_delete(const char *n) { return unlink(n); } int f_rename(const char *a, const char *b) { return rename(a, b); }
u32 hostmem = 4000000; void *m_get(u32 n) { return malloc(n); } void m_free(void *p) { free(p); } u32 m_avail(void) { return hostmem; } void now(u16 *d, u16 *t) { *d = 0x5D9F; *t = 0x9000; }
