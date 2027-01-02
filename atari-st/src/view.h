/* The preview pane - by TjLaZer 2026 */
#ifndef VIEW_H
#define VIEW_H
#include "disk.h"
#include "pic.h"
enum { V_NONE, V_TEXT, V_PIC, V_SND, V_INFO, V_BIN };
typedef struct { int kind, tab, disk, edit, asc, nib, changed, rows, cols, per, type; u8 *buf; u32 n, code, top[3], cur; char name[16], head[80]; Ent e; int has; Pic pic; Snd snd; } View;
extern View V;
void v_clear(void); int v_load(const Ent *e); int v_mem(u8 *b, u32 n, const char *name); void v_disk(void); void v_info(const char *name); int v_ok(int tab);
void v_add(const char *f, ...);                         /* a line for the information text */
void v_draw(int x, int y, int w, int h); int v_scroll(int lines); int v_to(u32 off); u32 v_len(void); u32 v_page(void); void v_line(int i);
int filetype(const char *name, const u8 *f, u32 n);     /* an S_ icon, by the name alone when f is 0 */
void v_full(void); void v_play(void);                   /* pictures on the whole screen, samples */
int v_key(int key); void v_click(int mx, int my, int x, int y); int v_flush(void);      /* hex editing */
#endif
