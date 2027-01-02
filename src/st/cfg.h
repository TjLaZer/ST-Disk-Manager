/* What the boot menu shows. Shared by the menu itself and ST Disk Manager - by TjLaZer 2026 */
#define MITEMS 30
#define MMAGIC "STDM-BOOT-MENU-3"   /* 1 and 2 were shorter: see OCfg */
#define TEXTN 1000
#define LABELN 35
enum { K_BG, K_BG2, K_TITLE, K_TITLE2, K_SUB, K_ITEM, K_SEL, K_BAR, K_SCROLL, K_SHADOW, NCOL };
#define MHEAD char magic[16]; u8 preview, bg, cols, secs, tfont, tstyle, teff, tsize, ifont, istyle, ieff, isize, left, sel, pic, n, speed, letters, alt, all, theme, nband; u16 col[NCOL], band[16]; char title[42], sub[42], foot[42];
typedef struct { MHEAD u8 tsmooth, ismooth, blob, scr; /* scr: the size of the scroller, 0 normal 1 small 2 large, and its letters * 16: 0 ST 1 serif 2 comic 3 round */ struct { char label[LABELN + 1], path[62]; } it[MITEMS]; char text[TEXTN + 2]; } MCfg;
typedef struct { MHEAD char old[4][64]; struct { char label[30], path[62]; } it[MITEMS]; char text[TEXTN + 2]; } OCfg;
/* smooth letters, made by ST Disk Manager and put behind the program when blob is set: the title as a picture, and the letters for the games.
   All in 4 shades: each row is the words of plane 0 and then those of plane 1. A title row is 20 + 20 words */
typedef struct { u16 id, lines, th, tw[2], fh, foff, sh, soff, pad; } Blob; /* lines 0: no title, fh 0: no letters; foff: 95 offsets, 96 widths, the rows. sh, soff: the same for a small scroller */
/* bg: 0 plain 1 bands 2 moving bands 3 stars 4 frame. fonts: 0 small 1 ST 2 serif 3 comic 4 round. styles: 0 normal 1 bold 2 slanted 3 techno 4 hollow 5 striped
   effects: 0 none 1 shadow 2 outline 3 two colors 4 two colors and shadow. sizes: 0 normal 1 wide 2 large 3 small. sel: 0 bar 1 frame 2 arrows. all: the menu lists what is on the disk itself */
/* spacing, in the spare bytes behind the texts, as pixels more or less than normal: above the title, title to small text, bottom line to scroller,
   and in one byte pixels between the games and, * 16, pairs of pixels below the scroller. Normal is 5, 4, 4, 3 and 1 */
#define SP_TOP(c) ((c)->title[41])
#define SP_SUB(c) ((c)->sub[41])
#define SP_FOOT(c) ((c)->foot[41])
#define SP_LAST(c) ((c)->text[TEXTN + 1])
typedef struct { const char *name; u8 bg, alt, nband; u16 col[NCOL], band[16]; } Theme;
#define NTHEME 12
static const Theme TH[NTHEME] = { /* the themes of AtrUtil's boot menu, and Space.      back  back2 title title2 sub  item  sel   bar   scroll shadow */
    { "Blue", 0, 0, 0, { 0x002, 0x002, 0x467, 0x346, 0x356, 0x357, 0x002, 0x357, 0x467, 0x000 } },
    { "Green screen", 0, 0, 0, { 0x010, 0x010, 0x474, 0x252, 0x252, 0x363, 0x010, 0x252, 0x474, 0x000 } },
    { "Black and white", 0, 0, 0, { 0x000, 0x000, 0x777, 0x444, 0x666, 0x777, 0x000, 0x777, 0x777, 0x222 } },
    { "Silver", 1, 0, 13, { 0x666, 0x444, 0x001, 0x224, 0x112, 0x001, 0x777, 0x224, 0x001, 0x777 }, { 0x555, 0x666, 0x666, 0x555, 0x555, 0x666, 0x666, 0x777, 0x666, 0x666, 0x555, 0x555, 0x444 } },
    { "Sunset", 1, 0, 10, { 0x201, 0x430, 0x772, 0x641, 0x775, 0x765, 0x201, 0x747, 0x776, 0x000 }, { 0x201, 0x201, 0x202, 0x200, 0x311, 0x210, 0x310, 0x320, 0x430, 0x431 } },
    { "Rainbow", 2, 0, 14, { 0x020, 0x202, 0x573, 0x752, 0x673, 0x676, 0x000, 0x573, 0x763, 0x000 }, { 0x020, 0x120, 0x110, 0x210, 0x200, 0x201, 0x202, 0x102, 0x103, 0x003, 0x013, 0x012, 0x021, 0x020 } },
    { "Amber", 0, 0, 0, { 0x100, 0x100, 0x763, 0x530, 0x530, 0x640, 0x100, 0x530, 0x763, 0x000 } },
    { "Paper", 0, 0, 0, { 0x666, 0x666, 0x400, 0x003, 0x222, 0x000, 0x666, 0x000, 0x003, 0x444 } },
    { "Space", 3, 0, 0, { 0x001, 0x001, 0x577, 0x427, 0x536, 0x567, 0x001, 0x457, 0x757, 0x000 } },
    { "Ocean", 1, 0, 8, { 0x134, 0x002, 0x676, 0x365, 0x467, 0x677, 0x002, 0x577, 0x677, 0x000 }, { 0x134, 0x023, 0x012, 0x013, 0x124, 0x013, 0x003, 0x002 } },
    { "Fire", 1, 0, 9, { 0x000, 0x420, 0x773, 0x740, 0x765, 0x775, 0x000, 0x777, 0x776, 0x000 }, { 0x000, 0x000, 0x000, 0x100, 0x200, 0x200, 0x210, 0x310, 0x420 } },
    { "Neon", 1, 0, 8, { 0x102, 0x200, 0x667, 0x745, 0x757, 0x757, 0x102, 0x757, 0x777, 0x000 }, { 0x102, 0x103, 0x202, 0x302, 0x313, 0x312, 0x311, 0x100 } } };
/* the chosen game: a theme has a color for it that goes with the bar. With a frame or arrow it is like those, until another color is chosen */
#define SELCOL(c) ((c)->sel && (c)->col[K_SEL] == TH[(c)->theme].col[K_SEL] ? (c)->col[K_BAR] : (c)->col[K_SEL])
