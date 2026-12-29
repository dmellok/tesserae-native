/* After the host build, from the project root:
 * cc -DLV_CONF_INCLUDE_SIMPLE -Icore -Ithird_party -Ithird_party/lvgl tests/font_reload.c \
 *    build/libtn.a build/liblvgl.a -lm -o build/font-reload && build/font-reload
 */
#include "tn_internal.h"
#include <stdio.h>

static uint32_t now;
static uint32_t tick(void) { return now; }

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    (void)area;
    (void)pixels;
    lv_display_flush_ready(display);
}

static bool active(const tn_t *tn, const lv_font_t *font)
{
    for (int i = 0; i < tn->font_count; i++)
        if (tn->fonts[i].font == font) return true;
    return false;
}

int main(void)
{
    static uint16_t pixels[480 * 320];
    static const char scene[] =
        "{\"scene\":0,\"icons\":\"regular\",\"pages\":[{\"root\":{\"type\":\"box\","
        "\"children\":[{\"type\":\"icon\",\"icon\":\"info\",\"size\":31}]}}]}";
    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *display = lv_display_create(480, 320);
    lv_display_set_buffers(display, pixels, NULL, sizeof pixels, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, flush);
    tn_t *tn = tn_create(display, TN_GLASS_LCD, NULL);
    char err[128];
    if (!tn_load(tn, scene, err, sizeof err)) return 1;
    const lv_font_t *regular = tn_icon_font(tn, 31);
    const lv_font_t *bold = regular->fallback;
    if (!active(tn, regular) || !active(tn, bold)) return 1;

    for (int i = 0; i < 3; i++) {
        const lv_font_t *figures = tn_font_text(tn, "regular", 24, true);
        if (figures == tn_font_named(tn, "regular", 24)) return 1;
        const uint16_t width = lv_font_get_glyph_width(figures, '0', 0);
        for (int c = '1'; c <= '9'; c++)
            if (!width || lv_font_get_glyph_width(figures, c, 0) != width) return 1;
        /* Give the cleanup timer a genuinely unused size to collect. */
        tn_icon_font(tn, 48);
        if (!tn_load(tn, scene, err, sizeof err)) return 1;
        if (!active(tn, regular) || regular->fallback != bold || !active(tn, bold)) {
            fprintf(stderr, "Reload %d left an icon face outside the active pool\n", i + 1);
            return 1;
        }
        if (!tn->spare_font_count) return 1;
        for (int step = 0; step < 300; step++) { now += 8; lv_timer_handler(); }
        if (tn->spare_font_count) return 1;
    }
    tn_destroy(tn);
    return 0;
}
