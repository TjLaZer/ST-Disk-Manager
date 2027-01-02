/* small C library - by TjLaZer 2026 */
#include "os.h"
char errmsg[200]; int (*progress)(const char *, int, int);
size_t strlen(const char *s) { const char *p = s; while (*p) p++; return p - s; }
char *strcpy(char *d, const char *s) { char *o = d; while ((*d++ = *s++)) ; return o; }
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return (u8)*a - (u8)*b; }
char *strchr(const char *s, int c) { for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return 0; } }
char *strrchr(const char *s, int c) { char *r = 0; for (;; s++) { if (*s == (char)c) r = (char *)s; if (!*s) return r; } }
int vsf(char *o, const char *f, va_list a) {
    char *s = o, b[14];
    for (; *f; f++) {
        if (*f != '%') { *o++ = *f; continue; } f++;
        int left = 0, zero = 0, w = 0, pr = -1, n, neg = 0; const char *p = b; u32 v;
        if (*f == '-') left = 1, f++; if (*f == '0') zero = 1, f++; if (*f == '*') w = va_arg(a, int), f++; while (*f >= '0' && *f <= '9') w = w * 10 + *f++ - '0';
        if (*f == '.') { f++; if (*f == '*') pr = va_arg(a, int), f++; else { pr = 0; while (*f >= '0' && *f <= '9') pr = pr * 10 + *f++ - '0'; } }
        if (*f == 'l') f++;
        if (*f == '%') { *o++ = '%'; continue; }
        if (*f == 'c') { b[0] = va_arg(a, int); b[1] = 0; n = 1; }
        else if (*f == 's') { p = va_arg(a, const char *); n = strlen(p); if (pr >= 0 && n > pr) n = pr; }
        else { char *q = b + 13; int hex = *f == 'x' || *f == 'X'; v = va_arg(a, u32); if (*f == 'd' && (s32)v < 0) neg = 1, v = -v; *q = 0;
            do { int d; if (hex) d = v & 15, v >>= 4; else { u32 t = v / 10; d = v - t * 10; v = t; } *--q = d < 10 ? '0' + d : (*f == 'X' ? 'A' : 'a') + d - 10; } while (v); if (neg && !zero) *--q = '-'; p = q; n = b + 13 - q; }
        if (neg && zero) { *o++ = '-'; w--; }
        if (!left) while (w > n) *o++ = zero ? '0' : ' ', w--; w -= n; while (n--) *o++ = *p++; while (w-- > 0) *o++ = ' ';
    }
    *o = 0; return o - s;
}
int sf(char *o, const char *f, ...) { va_list a; va_start(a, f); int n = vsf(o, f, a); va_end(a); return n; }
int fail(const char *f, ...) { va_list a; va_start(a, f); vsf(errmsg, f, a); va_end(a); return -1; }
