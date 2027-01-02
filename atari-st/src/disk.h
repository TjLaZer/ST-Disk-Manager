/* Disk images and the GEMDOS file system on them - by TjLaZer 2026 */
#ifndef DISK_H
#define DISK_H
#include "os.h"
typedef struct { char name[14]; u8 attr; u8 pad; u16 time, date, clus; u32 size, pos; } Ent;       /* pos: where the 32-byte entry is */
#define isdir(e) ((e)->attr & 0x10)
#define MAXTRK 172
typedef struct {
    int open, tracks, sides, spt; u32 nsec; u8 *ram; int tmp, alt;           /* in memory, or in a work file when it does not fit */
    int dos, guessed, dirty; char note[200]; u8 tdirty[MAXTRK];         /* tracks changed since the floppy was read or written */
    u16 spc, res, nfats, rootents, spf, nclus, rootsec, datasec; u32 clusbytes, freeclus;
} Disk;
extern Disk D; extern char workfile[130];
void d_close(void);
int d_new(int tracks, int sides, int spt); int d_format(const char *label);
int d_load(const char *file); int d_save(const char *file, int msa);                                /* .ST, .MSA, .DIM and .STX by content */
int d_sread(u32 s, int n, void *b); int d_swrite(u32 s, int n, const void *b);
void d_mount(void); int d_swap(Disk *o, u16 *of); extern int d_alt;        /* of: 4100 words */
int d_list(int dir, Ent *e, int max, int deleted); int d_find(int dir, const char *name, Ent *e);
typedef s32 (*Src)(void *ctx, u8 *b, s32 n);
s32 d_read(const Ent *e, u32 off, void *b, s32 n); int d_write(int dir, const char *name, Src src, void *ctx, u32 size, u16 date, u16 time, int attr);
int d_mkdir(int dir, const char *name, u16 date, u16 time); int d_remove(const Ent *e); int d_rename(int dir, const Ent *e, const char *name); int d_move(const Ent *e, int to); int d_attr(const Ent *e, int a); int d_undelete(int dir, const Ent *e, int first);
void d_label(char *o); int d_setlabel(const char *s); int d_parent(int dir);
u32 d_free(void); u32 d_total(void);
int d_check(void (*line)(const char *), int fix);                                                    /* returns problems found */
unsigned d_bootsum(const u8 *b); int d_bootexec(int on); int d_bootclean(void); int d_bootmsg(const char *t, int clear, int wait);
int nameok(const char *n); void cleanname(const char *in, char *o); int uniquename(int dir, char *n); void upcase(char *s); const char *extof(const char *n);
s32 srcmem(void *ctx, u8 *b, s32 n);        /* ctx: u8 ** */
#endif
