/* Boot sector viruses - by TjLaZer 2026 */
#ifndef VIRUS_H
#define VIRUS_H
#include "os.h"
enum { VR_NONE, VR_BOOT, VR_ODD, VR_LIKE, VR_KNOWN };     /* starts nothing, a harmless loader, suspicious, acts like a virus, a known one */
int vir_scan(const u8 *b, const char **name, char *why);   /* why: up to 400 characters, lines with \n */
#endif
