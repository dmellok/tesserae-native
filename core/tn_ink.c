/* Luma to inks. Free of LVGL so a driver or a test can use it alone. */
#include "tn.h"

uint8_t tn_ink_level(uint8_t luma, int inks)
{
    if (inks <= 2) return luma >= 128 ? 1 : 0;
    /* Nearest of 0, 85, 170, 255. */
    return (uint8_t)((luma * 3 + 127) / 255);
}

void tn_ink4_pack_row(const uint8_t *luma, uint8_t *out, int w)
{
    for (int x = 0; x < w; x += 4) {
        uint8_t b = 0;
        for (int i = 0; i < 4; i++) b = (uint8_t)((b << 2) | tn_ink_level(luma[x + i], 4));
        *out++ = b;
    }
}

void tn_ink2_pack_row(const uint8_t *luma, uint8_t *out, int w)
{
    for (int x = 0; x < w; x += 8) {
        uint8_t b = 0;
        for (int i = 0; i < 8; i++) b = (uint8_t)((b << 1) | (x + i < w ? tn_ink_level(luma[x + i], 2) : 1));
        *out++ = b;
    }
}
