/* The ST's own floppy drives - by TjLaZer 2026 */
#ifndef FD_H
#define FD_H
#include "os.h"
enum { F_TODO, F_BUSY, F_GOOD, F_HARD, F_BAD, F_SKIP };
extern void (*fd_show)(int track, int side, int state); extern char fd_rep[3000]; extern int fd_bad, fd_hard, fd_hd;
int fd_drives(void);                                    /* how many */
int fd_stop(void);                                      /* Esc pressed */
int fd_probe(int dev, int *t, int *s, int *spt);        /* what is in the drive */
int fd_read(int dev, int t, int s, int spt);            /* into a new disk; 0, or -1 */
int fd_format(int dev, int t, int s, int spt);          /* only the tracks, no file system */
int fd_write(int dev, int format, int changed);         /* D to the floppy; changed: only the tracks that changed */
#endif
