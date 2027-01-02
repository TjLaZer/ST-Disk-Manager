/* AES, VDI, dialogs and list boxes - by TjLaZer 2026 */
#ifndef GEM_H
#define GEM_H
#include "os.h"
s32 tos(int trap, const char *f, ...);                  /* 1 GEMDOS, 13 BIOS, 14 XBIOS; f: w word, l long or pointer */
void superexec(void (*f)(void)); void forcemch(void); extern int mchdev; void Tos_exit(int) __attribute__((noreturn)); extern u8 *basepage; int cookie(const char *name, u32 *v);
typedef struct { s16 next, head, tail; u16 type, flags, state; const void *spec; s16 x, y, w, h; } Obj;
typedef struct { s16 x, y, w, h; } R4;
typedef struct { void *p; s16 w, h, ww, std, planes, r[3]; } Mfdb;
extern s16 ain[16], aout[10]; extern const void *aad[8]; int aes(int op, int nin, int nout, int nad);
extern s16 vct[12], vin[140], vpt[140], vout[140], vpo[140]; void vdi(int op, int sub, int npt, int nin);
extern int scrw, scrh, pens, planes, cw, ch, hbox, mono, sx, sy, apid, aesver; extern R4 desk; /* cw, ch: the system font; sx, sy: how icons are scaled */
extern int fw, fh, tw, th;                              /* the list font and the small one */
int gem_init(void); void gem_exit(void); void setpens(void);
void mouse(int on); void busy(int on); void upd(int on);
enum { WHITE, BLACK, RED, GREEN, BLUE, CYAN, YELLOW, ORANGE, LIGHT, MID, PINK, LIME, SKY, PALE, TAN, DARK };
void clip(const R4 *r); void fill(int x, int y, int w, int h, int c); void frame(int x, int y, int w, int h, int c); void line(int x, int y, int x2, int y2, int c); void txt(int x, int y, const char *s, int c, int tiny); void raised(int x, int y, int w, int h, int down);
void mask(const void *bits, int wb, int sxx, int syy, int w, int h, int x, int y, int pen); int pen(int c); void blit(const void *b, int ww, int w, int h, int np, int x, int y);
void small(int n, int x, int y);
int inter(R4 *a, const R4 *b);
/* dialogs, in characters */
void dbegin(int w, int h, const char *title); int dtext(int x, int y, const char *f, ...); int dbut(int x, int y, int w, const char *s, int kind); int dedit(int x, int y, const char *label, char *buf, int len, char valid); int drun(int edit); int dsel(int i); void dset(int i, int on);
enum { B_OK = 1, B_PLAIN, B_RADIO, B_CHECK = 20 };       /* B_RADIO + group */
int msg(const char *title, const char *buttons, const char *f, ...);        /* buttons: "OK|Cancel"; returns 1.. ; the first is the default, Esc is the last */
int say(const char *f, ...); int err(void); int ask(const char *title, const char *yes, const char *f, ...);
typedef struct { void (*item)(int i, char *o, int *icon); int n, top, cur, multi; u8 *sel; void (*swap)(int a, int b); const char *keys; } List; /* keys: a letter for each button */  /* swap: lines can be dragged, and buttons 2 and 3 move one up and down */      /* sel: a byte each */
int listbox(const char *title, const char *sub, List *l, const char *buttons, int width, int (*dbl)(int i));        /* returns the button; dbl: 1 list changed, 2 act as the first button */
typedef struct { const char *name; const char *const *opt; int n, pick, first; } Opt; /* a row of choices */
int textbox(const char *title, const char *sub, char *b, int max, Opt *op, int nop);  /* types a long text, 1 = OK */
int fsel(const char *title, char *path, char *name);    /* 1 when chosen */
/* scroll bars */
#define SBW (fw < 8 ? 9 : 14)
void sbar(int x, int y, int h, u32 pos, u32 page, u32 total); int sbar_hit(int y, int h, u32 *pos, u32 page, u32 total, u32 step, int my); void sb_thumb(int h, u32 pos, u32 page, u32 total, int *ty, int *th_);
typedef struct { int what, mx, my, but, shift, key, clicks; s16 msg[8]; } Ev; enum { E_KEY = 1, E_BUT = 2, E_MSG = 4, E_TIME = 8 };
void event(Ev *e, int timer, int msgs); void mstate(int *x, int *y, int *b, int *k); void waitup(void);
#endif
