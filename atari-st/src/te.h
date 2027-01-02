/* The text editor - by TjLaZer 2026 */
#ifndef TE_H
#define TE_H
#include "os.h"
typedef struct { int on, changed, left, rows, cols; u8 *b; u32 n, max, cur, top; char name[16], find[32]; u8 *clip; u32 clipn; int lines; u32 mark; } Te; /* mark: the other end of the selection, or NOMARK; lines: the clip is a whole line */
#define NOMARK 0xFFFFFFFFu
extern Te T_;
int te_open(const u8 *b, u32 n, const char *name); void te_close(void);
void te_draw(int x, int y, int w, int h); int te_row(void);        /* the cursor's row */
int te_key(int key, int shift);         /* 0 not used, 1 only the cursor row changed, 2 everything */
int te_click(int mx, int my, int sel); /* 1 when the text scrolled */ int te_to(u32 o); void te_where(int *line, int *col); int te_find(void);
#endif
