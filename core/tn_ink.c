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

/* ---- six inks ---------------------------------------------------------------
 *
 * Each of red, green and blue is on or off for a pixel, by an 8 x 8 pattern:
 * a channel at 0 is never on and one at 255 always, so the six inks print
 * solid and a letter's edge stays where it is. On and off in three channels
 * make eight colours, and the paper has six: the two it lacks are woven from
 * the two inks either side of them, cyan from blue and green, magenta from
 * red and blue, by a second pattern. */
static const uint8_t BAYER8[8][8] = {
    {0, 32, 8, 40, 2, 34, 10, 42},  {48, 16, 56, 24, 50, 18, 58, 26}, {12, 44, 4, 36, 14, 46, 6, 38},
    {60, 28, 52, 20, 62, 30, 54, 22}, {3, 35, 11, 43, 1, 33, 9, 41},  {51, 19, 59, 27, 49, 17, 57, 25},
    {15, 47, 7, 39, 13, 45, 5, 37},  {63, 31, 55, 23, 61, 29, 53, 21},
};

uint8_t tn_ink6(uint8_t r, uint8_t g, uint8_t b, int x, int y)
{
    /* A threshold from 2 to 254: 0 is under every one, 255 over every one. */
    const int t = BAYER8[y & 7][x & 7] * 4 + 2;
    const int on = (r > t ? 4 : 0) | (g > t ? 2 : 0) | (b > t ? 1 : 0);
    const bool other = ((x >> 1) + (y >> 1)) & 1;   /* which of the two inks a woven colour takes here */
    switch (on) {
    case 0: return 0;                 /* black */
    case 7: return 1;                 /* white */
    case 6: return 2;                 /* red and green: yellow */
    case 4: return 3;                 /* red */
    case 1: return 4;                 /* blue */
    case 2: return 5;                 /* green */
    case 3: return other ? 4 : 5;     /* cyan: blue and green by turns */
    default: return other ? 3 : 4;    /* magenta: red and blue by turns */
    }
}

void tn_ink6_rgb(uint8_t ink, uint8_t out[3])
{
    static const uint8_t RGB[TN_INK6_COUNT][3] = {{0, 0, 0}, {255, 255, 255}, {255, 255, 0}, {255, 0, 0}, {0, 0, 255}, {0, 255, 0}};
    const uint8_t *c = RGB[ink < TN_INK6_COUNT ? ink : 1];
    out[0] = c[0]; out[1] = c[1]; out[2] = c[2];
}

uint8_t tn_ink6_wire(uint8_t ink)
{
    static const uint8_t WIRE[TN_INK6_COUNT] = {0x0, 0x1, 0x2, 0x3, 0x5, 0x6};
    return WIRE[ink < TN_INK6_COUNT ? ink : 1];
}

void tn_ink6_pack_row(const uint8_t *rgb565, uint8_t *out, int w, int y)
{
    for (int x = 0; x < w; x += 2) {
        uint8_t pair = 0;
        for (int i = 0; i < 2; i++) {
            const uint16_t p = (uint16_t)(rgb565[2 * (x + i)] | rgb565[2 * (x + i) + 1] << 8);
            /* Green at five bits like the other two: at its six a grey comes back with
             * its green a shade off, and the weave prints a stray coloured dot. */
            const uint8_t r = (uint8_t)(((p >> 11) & 31) * 255 / 31), g = (uint8_t)(((p >> 6) & 31) * 255 / 31), b = (uint8_t)((p & 31) * 255 / 31);
            pair = (uint8_t)((pair << 4) | tn_ink6_wire(tn_ink6(r, g, b, x + i, y)));
        }
        *out++ = pair;
    }
}
