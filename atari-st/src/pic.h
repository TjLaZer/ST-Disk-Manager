/* Pictures and sound samples - by TjLaZer 2026 */
#ifndef PIC_H
#define PIC_H
#include "os.h"
typedef struct { int w, h, tall, planes, rb, kind, res; u8 *d; const u8 *xp; u16 st[16]; u8 pal[256][3]; char info[64]; } Pic;    /* tall: each line counts twice. kind: 0 planes, 1 Spectrum, 2 HAM. res: 0-2 an ST screen, or -1 */
int pic_load(const u8 *f, u32 n, const char *ext, Pic *p);        /* 1 loaded, 0 not a picture, -1 error. Free p->d afterwards; f must stay */
int pic_line(const Pic *p, int y, int x0, int step, int cnt, u8 *rgb);      /* x0 and step in 1/256 pixels */
void pic_idx(const Pic *p, int y, u8 *out); void pic_444(const Pic *p, int y, u16 *o);
typedef struct { const u8 *p; u32 n; int bits, sign, be, chans, rate; char info[64]; } Snd;
int snd_load(const u8 *f, u32 n, const char *ext, Snd *s); u32 snd_len(const Snd *s); int snd_at(const Snd *s, u32 i);           /* mono, -128..127 */
#endif
