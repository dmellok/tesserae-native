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
