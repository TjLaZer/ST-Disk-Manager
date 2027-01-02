/* Boot sector viruses, by what they say and what they do - by TjLaZer 2026
   Names and texts are from the virus list in the Ultimate Virus Killer book by Richard Karsmakers. */
#include "virus.h"
static const struct { const char *t, *n; } KN[] = { { "VIRUS HAT WIEDER ZUGESCHLAGEN", "C'T Virus" }, { "MAULWURF", "Maulwurf Virus" }, { "OLI-VIRUS", "OLI Virus" }, { "KOBOLD#2", "Kobold #2 Virus" }, { "I LOVE JADRANKA", "Kobold #2 Virus B" }, { "GREEN GOBLINS STRIKE", "Goblin Virus" }, { "AIDS?", "Gauweiler Virus" }, { "GIFT FROM OLD NICK", "Evil Virus" }, { "THE PIRATE TRAP", "P.M.S. Virus" }, { "GREETINGS TO ACA", "Anti-ACA Virus" }, { "YOU'VE GOT A VIRUS", "Chopin Virus" }, { "I WANT A COOKIE", "Cookie Monster Virus" }, { "JUMPER STRIKES AGAIN", "Grim Reaper Virus" }, { "DJA VIRUSET", "DJA Virus" }, { "FLYING CHIMP", "Flying Chimp Virus" }, { "RECHNER HAT AIDS", "Reset Virus" }, { "MEGAGURU", "Megaguru Virus" }, { "VIRUS BREAKER BY ZOCH", "Zoch Virus" }, { "APOKALYPSE", "Beilstein Virus" }, { "NIGHTMARE OF BROOKLYN", "Darkness Virus" }, { "LUCKY LADY", "Lucky Lady Virus" }, { "VIENS DE VOUS NIQUER", "Anaconda Virus" }, { "AKO-PADS", "Anaconda Virus B" }, { "KILLED BY S.C.PASHLEY", "Pashley Virus" }, { "VACCIN-GILLUS", "Vaccin-Gillus Virus" }, { "KEIN VIRUS IM BOOTSECTOR", "G-DATA or Wolf anti-virus, which copies itself" } };
static int find(const u8 *b, const char *t) { int n = strlen(t); for (int i = 0; i + n <= 512; i++) { int k = 0; while (k < n) { int c = b[i + k]; if (c >= 'a' && c <= 'z') c -= 32; if (c != t[k]) break; k++; } if (k == n) return 1; } return 0; }
static int longat(const u8 *b, u32 v) { for (int i = 0; i < 510; i += 2) if (be32(b + i) == v) return 1; return 0; }
/* does the code store something at a low system address? Looks for MOVE to an absolute address, and LEA followed by a store */
static int stores(const u8 *b, u32 a) {
    for (int i = 0; i < 508; i += 2) { unsigned op = be16(b + i), m = op >> 3 & 7, r = op & 7; int sz = op >> 12, x;
        if (sz == 1 || sz == 2 || sz == 3) { int d = op >> 6 & 0x3F; if (d != 7 && d != 15) continue; x = m < 5 ? 0 : m == 5 || m == 6 ? 2 : r == 0 || r == 2 || r == 3 ? 2 : r == 1 ? 4 : r == 4 ? sz == 2 ? 4 : 2 : -1; if (x < 0 || i + 2 + x + 4 > 512) continue; const u8 *q = b + i + 2 + x; if (d == 7 ? be16(q) == a : be32(q) == a) return 1; }
        else if ((op & 0xF1FF) == 0x41F8 || (op & 0xF1FF) == 0x41F9) { if ((op & 1 ? be32(b + i + 2) : be16(b + i + 2)) != a) continue; int an = op >> 9 & 7; for (int k = i + 4; k < i + 44 && k < 510; k += 2) { unsigned o = be16(b + k); if (o >> 12 == 2 && (o >> 9 & 7) == (unsigned)an && ((o >> 6 & 7) == 2 || (o >> 6 & 7) == 3)) return 1; } } } return 0;
}
static int trapw(const u8 *b, int fn, int trap) { /* move.w #fn,-(sp) with the trap soon after */ for (int i = 0; i < 508; i += 2) if (be16(b + i) == 0x3F3C && be16(b + i + 2) == (unsigned)fn) for (int k = i + 4; k < i + 14 && k < 512; k += 2) if (be16(b + k) == (unsigned)(0x4E40 | trap)) return 1; return 0; }
int vir_scan(const u8 *b, const char **name, char *why) {
    unsigned s = 0; for (int i = 0; i < 512; i += 2) s += be16(b + i); int ex = (s & 0xFFFF) == 0x1234, pts = 0, n = 0; *name = 0; why[0] = 0;
#define HIT(p, t) do { pts += p; n += sf(why + n, "- %s\n", t); } while (0)
    for (unsigned i = 0; i < sizeof KN / sizeof *KN; i++) if (find(b, KN[i].t)) { *name = KN[i].n; break; }
    int pi = longat(b, 0x31415926), rv = stores(b, 0x426) || stores(b, 0x42A), ur = longat(b, 0x12123456), bp = stores(b, 0x472), rw = stores(b, 0x476), mc = stores(b, 0x47E), wr = trapw(b, 9, 14), rb = 0, tr = stores(b, 0x84) || stores(b, 0xB4) || stores(b, 0xB8), ck = 0;
    for (int i = 0; i < 510; i += 2) { if (be16(b + i) == 0x1234 && i > 2) ck = 1; if (i < 500 && be16(b + i) == 0x3F3C && (be16(b + i + 2) == 1 || be16(b + i + 2) == 3) && trapw(b, 4, 13)) rb = 1; }
    if (bp || rw || mc) HIT(3, "It hooks into disk access."); if (wr || rb) HIT(4, "It can write to disks."); if (pi || rv) HIT(3, "It survives a reset."); if (ur) HIT(3, "It hides from a reset in memory."); if (tr) HIT(2, "It hooks into the system calls."); if (ck) HIT(2, "It can make boot sectors start.");
    if (*name) return VR_KNOWN; if (pts >= 7) { if (pi && bp) *name = "Ghost Virus, or one made from it"; else if (ur && !pi) *name = 0; return VR_LIKE; } if (pts >= 4) return VR_ODD; return ex ? VR_BOOT : VR_NONE;
}
