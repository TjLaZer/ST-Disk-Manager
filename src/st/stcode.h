/* see stcode.c */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
const char *st_error(void);
uint8_t *ice_pack(const uint8_t *f, uint32_t n, uint32_t *size);                   /* Pack-Ice 2.4, or 0. free() the result */
int st_upxfind(const uint8_t *f, uint32_t n, uint32_t *raw);                       /* where the UPX header is, or 0 */
int st_upx(const uint8_t *f, uint32_t n, int at, uint8_t *out, uint32_t raw);      /* 0: unpacked */
enum { VR_NONE, VR_BOOT, VR_ODD, VR_LIKE, VR_KNOWN };
int vir_scan(const uint8_t *b, const char **name, char *why);                      /* b: the boot sector. why: 500 bytes */
#ifdef __cplusplus
}
#endif
