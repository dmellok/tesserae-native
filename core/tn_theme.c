/* Themes: every colour a component uses comes from here. */
#include <string.h>

#include "tn_internal.h"

static lv_color_t grey(uint8_t v) { return lv_color_make(v, v, v); }

void tn_theme_pick(tn_theme_t *t, const char *name, tn_glass_t glass)
{
    memset(t, 0, sizeof *t);
    if (glass != TN_GLASS_LCD) {
        /* Paper. The four inks are 0, 85, 170 and 255, and only those are named
         * here, so nothing but the soft edge of a letter lands between two inks.
         * With two inks the greys are not used: muted text is ink, a track is a
         * line. */
        bool four = glass == TN_GLASS_INK4;
        t->ink = true;
        t->motion = false;
        t->page = grey(255);
        t->card = grey(255);
        t->card_down = grey(255);
        t->text = grey(0);
        t->muted = four ? grey(85) : grey(0);
        t->line = four ? grey(170) : grey(0);
        t->accent = grey(0);
        t->on_accent = grey(255);
        t->border = 2;
        t->border_color = grey(0);
        if (glass == TN_GLASS_INK6) {
            /* Six inks. The page is still white and its text black; what has
             * a colour of its own (an accent, a palette, a box's fill) keeps
             * it. Left to itself the accent is the paper's red. */
            t->colour = true;
            t->accent = lv_color_make(255, 0, 0);
        }
        return;
    }
    t->motion = true;
    if (name && strcmp(name, "light") == 0) {
        t->page = lv_color_hex(0xEFEFE7); /* a warm white that survives RGB565 without a tint */
        t->card = lv_color_hex(0xFFFFFF);
        t->card_down = lv_color_hex(0xF7F7EF);
        t->text = lv_color_hex(0x17181A);
        t->muted = lv_color_hex(0x74787F);
        t->line = lv_color_hex(0xE7E7DE);
        t->accent = lv_color_hex(0xE4572E);
        t->on_accent = lv_color_hex(0xFFFFFF);
        t->shadow = 24;
        t->shadow_opa = 20;
        return;
    }
    /* dark, the default on a lit glass */
    t->page = lv_color_hex(0x0C0D0F);
    t->card = lv_color_hex(0x191B1F);
    t->card_down = lv_color_hex(0x22252A);
    t->text = lv_color_hex(0xF4F5F6);
    t->muted = lv_color_hex(0x8D929B);
    t->line = lv_color_hex(0x2B2E34);
    t->accent = lv_color_hex(0xFFB24A);
    t->on_accent = lv_color_hex(0x1A1205);
    t->border = 1;
    t->border_color = lv_color_hex(0x24272C);
}

void tn_theme_look(tn_theme_t *t, tn_look_t look, int32_t short_side)
{
    t->look = look;
    t->unit = short_side / 240 > 0 ? short_side / 240 : 1;
    if (look != TN_LOOK_OS7) return;
    /* One-bit by nature: ink and paper. The ink is the theme's text and the
     * paper its card, so a palette still tints it. */
    const lv_color_t ink = t->text, paper = t->card;
    t->page = paper; /* under the desktop's pattern */
    t->card_down = paper;
    t->muted = ink;
    t->line = ink;
    t->accent = ink;
    t->on_accent = paper;
    t->border = t->unit;
    t->border_color = ink;
    t->shadow = 0;
}

/* Studio. A quiet base, coloured readings and distinct action surfaces.
 * Keep paper on its native inks. A user palette owns its colours entirely. */
void tn_studio_base(tn_theme_t *t, bool light)
{
    if (t->ink) return;
    t->studio_tones = true;
    t->page       = lv_color_hex(light ? 0xE7E8EA : 0x0C0D10);
    t->card       = lv_color_hex(light ? 0xFFFFFF : 0x1D2025);
    t->card_down  = lv_color_hex(light ? 0xDADCDF : 0x31353D);
    t->text       = lv_color_hex(light ? 0x13161C : 0xFAFAFC);
    t->muted      = lv_color_hex(light ? 0x4F5764 : 0xADB2BF);
    t->line       = lv_color_hex(light ? 0xDEE0E4 : 0x393E46);
    t->accent     = lv_color_hex(light ? 0x006650 : 0x00DE9D);
    t->on_accent  = tn_color_on(t->accent);
    t->border = 0;
    t->shadow = 0;
}

void tn_studio_card(tn_theme_t *t, const char *type)
{
    if (!t->studio_tones) return;
    const bool light = t->card.green > 160;
    /* Keep surfaces neutral. Warmth belongs to the light controls. */
    if (!strcmp(type, "light") && !t->accent_set) {
        t->accent = lv_color_hex(light ? 0xB65200 : 0xFFAA24);
        t->on_accent = tn_color_on(t->accent);
    }
}
