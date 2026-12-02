/* Luma to inks. Free of LVGL so a driver or a test can use it alone. */
#include "tn.h"

uint8_t tn_ink_level(uint8_t luma, int inks)
{
    if (inks <= 2) return luma >= 128 ? 1 : 0;
    /* Nearest of the glass's greys: 0, 85, 170, 255 for four; sixteen even
     * steps on a panel that prints them, where a soft shadow stays soft. */
    if (inks > 16) inks = 16;
    return (uint8_t)((luma * (inks - 1) + 127) / 255);
}

/* The same, with the remainder spread over a 4 x 4 pattern: between two of
 * sixteen greys a soft shadow would show its steps as bands, and this way it
 * does not. Black and white come out as themselves. */
uint8_t tn_ink_dither(uint8_t luma, int inks, int x, int y)
{
    static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    if (inks <= 2) return luma >= 128 ? 1 : 0;
    if (inks > 16) inks = 16;
    const int v = luma * (inks - 1);
    const int level = v / 255, rest = v % 255;
    return (uint8_t)(level + (rest * 16 > (BAYER[y & 3][x & 3] * 2 + 1) * 255 / 2));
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
