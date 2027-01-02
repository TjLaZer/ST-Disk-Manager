/* the live preview of the boot menu, see stview.c */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define STV_BLOB 90000
void stv_begin(const void *cfg, const void *blob, uint32_t bn, const uint16_t *pic);     /* an MCfg, the letters and the picture (16 colors and a screen), in this computer's byte order */
void stv_reset(void); void stv_tick(int frames); void stv_rgb(uint32_t *out);                                  /* 320 x 200, 0x00RRGGBB */
int stv_item(int x, int y); void stv_select(int i); void stv_step(int d);                /* the chosen game */
int stv_fits(int i); int stv_color(int x, int y); int stv_used(int k);                                        /* which of the menu's colors is there */
uint8_t *stmake_blob(const void *cfg, uint32_t *size, const char **note); void stmake_swap(uint8_t *b, uint32_t n); const uint8_t *stmake_menu(uint32_t *size, uint32_t *at);
#ifdef __cplusplus
}
#endif
