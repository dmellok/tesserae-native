/* The instance: scene, values, pages, fonts. Components are in tn_components.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tn_internal.h"
#include "lvgl_private.h"   /* where a swipe began: the sheet comes down from the top edge only */

extern const unsigned char tn_font_regular[], tn_font_semibold[], tn_font_display[];
extern const unsigned char tn_font_outfit[], tn_font_pixel[], tn_font_pixel_bold[], tn_font_dot[], tn_font_condensed[], tn_font_chicago[];
extern const size_t tn_font_condensed_len, tn_font_chicago_len;
extern const size_t tn_font_regular_len, tn_font_semibold_len, tn_font_display_len;
extern const size_t tn_font_outfit_len, tn_font_pixel_len, tn_font_pixel_bold_len, tn_font_dot_len;

enum { FACE_REGULAR = 0, FACE_SEMIBOLD, FACE_DISPLAY, FACE_ICONS, FACE_OUTFIT, FACE_PIXEL, FACE_PIXEL_BOLD, FACE_DOT, FACE_CONDENSED, FACE_ICONS_REGULAR, FACE_CHICAGO };

/* ---- JSON helpers -------------------------------------------------------- */

const char *tn_str(const cJSON *node, const char *key, const char *fallback)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(node, key);
    return cJSON_IsString(v) && v->valuestring ? v->valuestring : fallback;
}

double tn_num(const cJSON *node, const char *key, double fallback)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(node, key);
    return cJSON_IsNumber(v) ? v->valuedouble : fallback;
}

bool tn_flag(const cJSON *node, const char *key, bool fallback)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(node, key);
    return cJSON_IsBool(v) ? cJSON_IsTrue(v) : fallback;
}

/* An opacity the scene gives in percent. Past 100 is all of it and below 0 none: 255, written as if it were a
   byte, would otherwise come to 650 and be cut down to an lv_opa_t, which C leaves undefined (a host drew it at
   about half). */
lv_opa_t tn_opa(const cJSON *node, const char *key, double fallback)
{
    const double pct = tn_num(node, key, fallback);
    if (!(pct > 0)) return LV_OPA_TRANSP;
    if (pct >= 100) return LV_OPA_COVER;
    return (lv_opa_t)(pct * 255 / 100);
}

/* Black or white, whichever reads on a colour. */
lv_color_t tn_color_on(lv_color_t c)
{
    /* By how light the eye finds it (green counts most, blue least). LVGL's own
     * brightness weighs blue heaviest, which put white on amber and black on violet. */
    const int light = (299 * c.red + 587 * c.green + 114 * c.blue) / 1000;
    return light > 150 ? lv_color_hex(0x15120C) : lv_color_white();
}

/* ---- corners that cut ------------------------------------------------------ */

/* LVGL draws each changed area from the topmost object that covers it, and
 * takes nothing in or under an object that cuts what it holds to its
 * corners, even when the area is clear of them: the screen, the page and
 * every card were then all drawn again for each frame of a scroll. Clear of
 * the corners the cut changes nothing, so there the object answers as if it
 * cut nothing (a plain object only; LVGL's own answer stands elsewhere). */
static void round_cut_cover(lv_event_t *e)
{
    lv_cover_check_info_t *info = lv_event_get_param(e);
    lv_obj_t *o = lv_event_get_current_target(e);
    if (info->res != LV_COVER_RES_MASKED || lv_obj_get_class(o) != &lv_obj_class) return;
    lv_area_t c;
    lv_obj_get_coords(o, &c);
    lv_area_increase(&c, lv_obj_get_style_transform_width(o, LV_PART_MAIN), lv_obj_get_style_transform_height(o, LV_PART_MAIN));
    if (!lv_area_is_in(info->area, &c, lv_obj_get_style_radius(o, LV_PART_MAIN))) return;
    const bool solid = lv_obj_get_style_bg_opa(o, LV_PART_MAIN) >= LV_OPA_MAX && lv_obj_get_style_opa(o, LV_PART_MAIN) >= LV_OPA_MAX &&
                       lv_obj_get_style_bg_grad_dir(o, LV_PART_MAIN) == LV_GRAD_DIR_NONE && !lv_obj_get_style_bg_grad(o, LV_PART_MAIN);
    info->res = solid ? LV_COVER_RES_COVER : LV_COVER_RES_NOT_COVER;
}

void tn_round_cut(lv_obj_t *o, bool on)
{
    lv_obj_set_style_clip_corner(o, on, 0);
    lv_obj_remove_event_cb(o, round_cut_cover);
    if (on) lv_obj_add_event_cb(o, round_cut_cover, LV_EVENT_COVER_CHECK, NULL);
}

/* ---- sizes and fonts ----------------------------------------------------- */

int32_t tn_px(const tn_t *tn, int32_t design)
{
    if (design == 0) return 0;
    int32_t v = (int32_t)(((int64_t)design * tn->scale_10k + (design > 0 ? 5000 : -5000)) / 10000);
    if (v == 0) v = design > 0 ? 1 : -1;
    return v;
}

/* Use the same outlines and give only the figures a fixed advance.
 * TinyTTF gets a separate cache entry so ordinary labels stay proportional. */
#define TABULAR 0x100
typedef struct {
    bool (*get)(const lv_font_t *, lv_font_glyph_dsc_t *, uint32_t, uint32_t);
    const void *(*bitmap)(lv_font_glyph_dsc_t *, lv_draw_buf_t *);
    int width;
} figures_t;

/* A six-ink dither scatters the antialiased edge of a small caption.
 * Snap coverage on this separate TinyTTF cache, leaving pictures alone. */
static const void *solid_glyph(lv_font_glyph_dsc_t *d, lv_draw_buf_t *buf)
{
    figures_t *f = d->resolved_font->user_data;
    const lv_draw_buf_t *mask = f->bitmap(d, buf);
    if (mask && mask->header.cf == LV_COLOR_FORMAT_A8) {
        for (uint32_t y = 0; y < mask->header.h; y++) {
            uint8_t *row = mask->data + y * mask->header.stride;
            for (uint32_t x = 0; x < mask->header.w; x++) row[x] = row[x] >= 108 ? 255 : 0;
        }
    }
    return mask;
}

static bool tabular_glyph(const lv_font_t *font, lv_font_glyph_dsc_t *d, uint32_t ch, uint32_t next)
{
    figures_t *f = font->user_data;
    if (!f->get(font, d, ch, next)) return false;
    if (ch >= '0' && ch <= '9') {
        d->ofs_x += (f->width - d->adv_w) / 2;
        d->adv_w = f->width;
    }
    return true;
}

static void font_destroy(lv_font_t *font)
{
    if (font->get_glyph_dsc == tabular_glyph) free(font->user_data);
    lv_tiny_ttf_destroy(font);
}

static const lv_font_t *font_get(tn_t *tn, int face, int32_t px)
{
    for (int i = 0; i < tn->font_count; i++)
        if (tn->fonts[i].face == face && tn->fonts[i].px == px) return tn->fonts[i].font;
    if (tn->font_count == TN_FONT_SLOTS) return LV_FONT_DEFAULT;
    /* One the last scene had: taken back, not made again. */
    for (int i = 0; i < tn->spare_font_count; i++) {
        if (tn->spare_fonts[i].face != face || tn->spare_fonts[i].px != px) continue;
        lv_font_t *kept = tn->spare_fonts[i].font;
        /* The fallback is a separate face, possibly still due to be freed.
         * Let the new scene claim it through font_get too. */
        kept->fallback = NULL;
        tn->spare_fonts[i] = tn->spare_fonts[--tn->spare_font_count];
        tn->fonts[tn->font_count].face = face;
        tn->fonts[tn->font_count].px = px;
        tn->fonts[tn->font_count].font = kept;
        tn->font_count++;
        return kept;
    }
    const int requested = face;
    face &= ~TABULAR;
    const unsigned char *data = tn_font_regular;
    size_t len = tn_font_regular_len;
    if (face == FACE_SEMIBOLD) { data = tn_font_semibold; len = tn_font_semibold_len; }
    if (face == FACE_DISPLAY) { data = tn_font_display; len = tn_font_display_len; }
    if (face == FACE_ICONS) { data = tn_icons_ttf; len = tn_icons_ttf_len; }
    if (face == FACE_ICONS_REGULAR) { data = tn_icons_regular_ttf; len = tn_icons_regular_ttf_len; }
    if (face == FACE_OUTFIT) { data = tn_font_outfit; len = tn_font_outfit_len; }
    if (face == FACE_PIXEL) { data = tn_font_pixel; len = tn_font_pixel_len; }
    if (face == FACE_PIXEL_BOLD) { data = tn_font_pixel_bold; len = tn_font_pixel_bold_len; }
    if (face == FACE_DOT) { data = tn_font_dot; len = tn_font_dot_len; }
    if (face == FACE_CONDENSED) { data = tn_font_condensed; len = tn_font_condensed_len; }
    if (face == FACE_CHICAGO) { data = tn_font_chicago; len = tn_font_chicago_len; }
    lv_font_t *font = lv_tiny_ttf_create_data_ex(data, len, px,
                                                 LV_FONT_KERNING_NONE, /* the faces carry no pair table (assets/fonts/build_fonts.sh) */
                                                 LV_TINY_TTF_CACHE_GLYPH_CNT);
    if (!font) return LV_FONT_DEFAULT;
    if (requested & TABULAR) {
        figures_t *f = calloc(1, sizeof *f);
        if (f) {
            f->get = font->get_glyph_dsc;
            for (int ch = '0'; ch <= '9'; ch++) {
                lv_font_glyph_dsc_t d;
                if (f->get(font, &d, ch, 0) && d.adv_w > f->width) f->width = d.adv_w;
            }
            font->user_data = f;
            font->get_glyph_dsc = tabular_glyph;
            if (tn->glass == TN_GLASS_INK6 || tn->glass == TN_GLASS_INK2) {
                f->bitmap = font->get_glyph_bitmap;
                font->get_glyph_bitmap = solid_glyph;
            }
        }
    }
    tn->fonts[tn->font_count].face = requested;
    tn->fonts[tn->font_count].px = px;
    tn->fonts[tn->font_count].font = font;
    tn->font_count++;
    return font;
}

static void fonts_spare_free_now(tn_t *tn)
{
    for (int i = 0; i < tn->spare_font_count; i++) font_destroy(tn->spare_fonts[i].font);
    tn->spare_font_count = 0;
}

static void fonts_spare_free(lv_timer_t *t)
{
    tn_t *tn = lv_timer_get_user_data(t);
    tn->spare_timer = NULL;
    fonts_spare_free_now(tn);
}

/* As a scene loads: its faces are set aside, to be taken back or freed. Not
 * while something that outlives a scene is up and may be written in them
 * (the keys of an entry, the lock, a ringing alarm): then they stay, as
 * they always did, and are set aside at a later load. */
static void fonts_set_aside(tn_t *tn)
{
    if (tn->keys || tn->lock || tn->ringing) return;
    if (tn->spare_timer) { lv_timer_delete(tn->spare_timer); tn->spare_timer = NULL; }
    fonts_spare_free_now(tn);   /* the last load's: a whole scene has gone by since */
    memcpy(tn->spare_fonts, tn->fonts, sizeof tn->fonts);
    tn->spare_font_count = tn->font_count;
    tn->font_count = 0;
}

/* Once the new scene is up and the old pages are gone: what it did not take
 * back is freed, a moment later, so nothing on its way out still draws in it. */
static void fonts_spare_later(tn_t *tn)
{
    if (!tn->spare_font_count || tn->spare_timer) return;
    tn->spare_timer = lv_timer_create(fonts_spare_free, 2000, tn);
    lv_timer_set_repeat_count(tn->spare_timer, 1);
}

const lv_font_t *tn_font(tn_t *tn, tn_type_t type)
{
    static const struct { int face; int px; } ROLES[TN_TYPE_COUNT] = {
        [TN_TYPE_CAPTION] = {FACE_REGULAR, 15}, [TN_TYPE_LABEL] = {FACE_SEMIBOLD, 13},
        [TN_TYPE_BODY] = {FACE_REGULAR, 19},    [TN_TYPE_STRONG] = {FACE_SEMIBOLD, 19},
        [TN_TYPE_TITLE] = {FACE_SEMIBOLD, 26},  [TN_TYPE_NUMBER] = {FACE_DISPLAY, 54},
        [TN_TYPE_HERO] = {FACE_DISPLAY, 108},
    };
    /* os7, as Mosaic sets it: Outfit bold for the figures, which reads far
     * better large than a pixel face; Pixelify Sans bold for titles and menus;
     * DotGothic16 for the small text. */
    static const struct { int face; int px; } OS7[TN_TYPE_COUNT] = {
        [TN_TYPE_CAPTION] = {FACE_DOT, 16},     [TN_TYPE_LABEL] = {FACE_PIXEL_BOLD, 16},
        [TN_TYPE_BODY] = {FACE_DOT, 16},        [TN_TYPE_STRONG] = {FACE_PIXEL_BOLD, 16},
        [TN_TYPE_TITLE] = {FACE_PIXEL_BOLD, 32}, [TN_TYPE_NUMBER] = {FACE_OUTFIT, 54},
        [TN_TYPE_HERO] = {FACE_OUTFIT, 108},
    };
    /* os7 for a reader who would sooner not have the pixel faces: the same
     * windows and menus, set in Outfit and the plain text face. */
    static const struct { int face; int px; } OS7_PLAIN[TN_TYPE_COUNT] = {
        [TN_TYPE_CAPTION] = {FACE_REGULAR, 14}, [TN_TYPE_LABEL] = {FACE_OUTFIT, 16},
        [TN_TYPE_BODY] = {FACE_REGULAR, 15},    [TN_TYPE_STRONG] = {FACE_SEMIBOLD, 15},
        [TN_TYPE_TITLE] = {FACE_OUTFIT, 28},    [TN_TYPE_NUMBER] = {FACE_OUTFIT, 54},
        [TN_TYPE_HERO] = {FACE_OUTFIT, 108},
    };
    if (tn->theme.look == TN_LOOK_OS7 && tn->theme.plain_type)
        return font_get(tn, OS7_PLAIN[type].face, tn_px(tn, OS7_PLAIN[type].px));
    if (tn->theme.look == TN_LOOK_OS7) {
        int32_t px = tn_px(tn, OS7[type].px);
        /* The two pixel faces are drawn on a grid of 16: off it their pixels
         * blur, and a glass of ink then cuts them to something else. */
        if (OS7[type].face != FACE_OUTFIT) px = px < 24 ? 16 : ((px + 8) / 16) * 16;
        return font_get(tn, OS7[type].face, px);
    }
    return font_get(tn, ROLES[type].face, tn_px(tn, ROLES[type].px));
}

/* A figure smaller than a role's: os7 sets every numeral in Outfit, where a
 * pixel face's 2 and 5 are hard to tell apart at this size. */
const lv_font_t *tn_font_figure(tn_t *tn, int32_t design_px)
{
    return font_get(tn, tn->theme.look == TN_LOOK_OS7 ? FACE_OUTFIT : FACE_SEMIBOLD, tn_px(tn, design_px));
}

/* The menu bar's clock is set a touch lighter than its titles. */
const lv_font_t *tn_font_menu_clock(tn_t *tn)
{
    if (tn->theme.plain_type) return font_get(tn, FACE_SEMIBOLD, tn_px(tn, 15));
    return font_get(tn, FACE_PIXEL, 16 * (tn_px(tn, 16) >= 24 ? (tn_px(tn, 16) + 8) / 16 : 1));
}

/* A face by the name a scene gives it, at any size. */
const lv_font_t *tn_font_text(tn_t *tn, const char *name, int32_t design_px, bool tabular)
{
    static const struct { const char *name; int face; } FACES[] = {
        {"regular", FACE_REGULAR}, {"semibold", FACE_SEMIBOLD}, {"display", FACE_DISPLAY}, {"outfit", FACE_OUTFIT},
        {"pixel", FACE_PIXEL}, {"pixel-bold", FACE_PIXEL_BOLD}, {"dot", FACE_DOT}, {"condensed", FACE_CONDENSED}, {"chicago", FACE_CHICAGO},
    };
    int face = FACE_REGULAR;
    for (size_t i = 0; i < sizeof FACES / sizeof *FACES; i++)
        if (name && strcmp(name, FACES[i].name) == 0) face = FACES[i].face;
    return font_get(tn, face | (tabular ? TABULAR : 0), tn_px(tn, design_px));
}

const lv_font_t *tn_font_named(tn_t *tn, const char *name, int32_t design_px)
{
    return tn_font_text(tn, name, design_px, false);
}

const lv_font_t *tn_icon_font(tn_t *tn, int32_t design_px)
{
    if (!tn->theme.fine_icons) return font_get(tn, FACE_ICONS, tn_px(tn, design_px));
    /* The regular face has a few of the icons; what it lacks it takes from the bold, which has them all. */
    lv_font_t *fine = (lv_font_t *)font_get(tn, FACE_ICONS_REGULAR, tn_px(tn, design_px));
    if (fine != LV_FONT_DEFAULT && !fine->fallback) fine->fallback = font_get(tn, FACE_ICONS, tn_px(tn, design_px));
    return fine;
}

bool tn_icon_utf8(const char *name, char *buf)
{
    if (!name) return false;
    size_t lo = 0, hi = tn_icons_count;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        int c = strcmp(name, tn_icons[mid].name);
        if (c == 0) {
            uint32_t cp = tn_icons[mid].cp; /* all in the BMP private use area: three bytes */
            buf[0] = (char)(0xE0 | (cp >> 12));
            buf[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
            buf[2] = (char)(0x80 | (cp & 0x3F));
            buf[3] = 0;
            return true;
        }
        if (c < 0) hi = mid; else lo = mid + 1;
    }
    return false;
}

/* ---- bindings ------------------------------------------------------------ */

static void binding_gone(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    lv_obj_t *obj = lv_event_get_target_obj(e);
    for (int i = tn->binding_count - 1; i >= 0; i--) {
        if (tn->bindings[i].obj != obj) continue;
        if (tn->bindings[i].state) {
            lv_anim_delete(tn->bindings[i].state, NULL);
            free(tn->bindings[i].state);
        }
        tn->bindings[i] = tn->bindings[--tn->binding_count];
    }
}

const cJSON *tn_value(const tn_t *tn, const char *key)
{
    if (!key || !tn->data) return NULL;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(tn->data, key);
    if (v || !strchr(key, '.')) return v;
    char path[96];
    snprintf(path, sizeof path, "%s", key);
    v = tn->data;
    for (char *part = path, *dot; part && v; part = dot ? dot + 1 : NULL) {
        dot = strchr(part, '.');
        if (dot) *dot = 0;
        if (cJSON_IsArray(v)) {
            char *end;
            const long at = strtol(part, &end, 10);
            v = *part && !*end ? cJSON_GetArrayItem(v, (int)at) : NULL;
        } else {
            v = cJSON_GetObjectItemCaseSensitive(v, part);
        }
    }
    return v;
}

tn_binding_t *tn_bind(tn_t *tn, const char *key, lv_obj_t *obj, tn_apply_fn apply, void *state)
{
    if (tn->binding_count == tn->binding_cap) {
        int cap = tn->binding_cap ? tn->binding_cap * 2 : 16;
        tn_binding_t *grown = realloc(tn->bindings, (size_t)cap * sizeof *grown);
        if (!grown) { free(state); return NULL; }
        tn->bindings = grown;
        tn->binding_cap = cap;
    }
    bool seen = false;
    for (int i = 0; i < tn->binding_count; i++) seen |= tn->bindings[i].obj == obj;
    if (!seen) lv_obj_add_event_cb(obj, binding_gone, LV_EVENT_DELETE, tn);
    tn_binding_t *b = &tn->bindings[tn->binding_count++];
    memset(b, 0, sizeof *b);
    snprintf(b->key, sizeof b->key, "%s", key ? key : "");
    b->obj = obj;
    b->apply = apply;
    b->state = state;
    if (apply) apply(tn, b, tn_value(tn, key), true);
    return b;
}

void tn_emit(tn_t *tn, const char *action, const char *value_json)
{
    if (action && tn->host.action) tn->host.action(action, value_json ? value_json : "null", tn->host.ctx);
}

static void retheme(lv_timer_t *timer)
{
    tn_t *tn = lv_timer_get_user_data(timer);
    lv_timer_delete(timer);
    tn->retheme_timer = NULL;
    tn_show_page(tn, tn->page, false);
}

/* The page built again in a moment: for something that changes how its parts
 * are built (a tile whose accent is a value), and not what they show. */
void tn_rebuild_soon(tn_t *tn)
{
    if (tn->retheme_timer) return;
    tn->retheme_timer = lv_timer_create(retheme, 1, tn);
    lv_timer_set_repeat_count(tn->retheme_timer, 1);
    lv_timer_set_auto_delete(tn->retheme_timer, false);
}

bool tn_hex(const char *s, lv_color_t *out)
{
    if (!s || *s++ != '#') return false;
    const size_t len = strlen(s);
    if ((len != 3 && len != 6) || strspn(s, "0123456789abcdefABCDEF") != len) return false;
    uint32_t rgb = (uint32_t)strtoul(s, NULL, 16);
    if (len == 3) rgb = ((rgb & 0xf00) << 8 | (rgb & 0xf0) << 4 | (rgb & 0xf)) * 17;
    *out = lv_color_hex(rgb);
    return true;
}

/* The colours a palette names, into the theme. */
static void take_palette(tn_t *tn, const cJSON *palette)
{
    if (!cJSON_IsObject(palette)) return;
    const struct { const char *key; lv_color_t *into; } COLOURS[] = {
        {"page", &tn->theme.page}, {"card", &tn->theme.card}, {"card_down", &tn->theme.card_down},
        {"text", &tn->theme.text}, {"muted", &tn->theme.muted}, {"line", &tn->theme.line},
        {"accent", &tn->theme.accent}, {"on_accent", &tn->theme.on_accent}, {"border", &tn->theme.border_color},
    };
    for (size_t i = 0; i < sizeof COLOURS / sizeof *COLOURS; i++) {
        const char *hex = tn_str(palette, COLOURS[i].key, NULL);
        tn_hex(hex, COLOURS[i].into);
    }
    if (!tn_str(palette, "border", NULL)) tn->theme.border_color = tn->theme.line;
}

/* ---- a page that follows a value ----------------------------------------------
 *
 * "page_bind" on the document: the glass turns to the page a value names, when
 * the value changes. As a key, the value is a page's id (or its number). As
 * {"bind": key, "pages": {"<value>": "<page id>", ..., "else": "<page id>"}}
 * the value is looked up: as it is written, then as "on" or "off", then under
 * "else". A value that names no page leaves the glass where it is, and a
 * finger may still turn the page afterwards. */
static int page_of(const tn_t *tn, const cJSON *v)
{
    const cJSON *list = cJSON_GetObjectItemCaseSensitive(tn->scene, "pages");
    if (cJSON_IsNumber(v)) return v->valuedouble >= 0 && v->valuedouble < cJSON_GetArraySize(list) ? (int)v->valuedouble : -1;
    if (!cJSON_IsString(v)) return -1;
    int index = 0;
    const cJSON *p;
    cJSON_ArrayForEach(p, list) {
        if (strcmp(tn_str(p, "id", ""), v->valuestring) == 0) return index;
        index++;
    }
    return -1;
}

static const char *page_bind_key(const tn_t *tn)
{
    const cJSON *spec = tn->scene ? cJSON_GetObjectItemCaseSensitive(tn->scene, "page_bind") : NULL;
    return cJSON_IsString(spec) ? spec->valuestring : tn_str(spec, "bind", NULL);
}

static int page_bound(const tn_t *tn, const cJSON *value)
{
    const cJSON *map = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(tn->scene, "page_bind"), "pages");
    if (!cJSON_IsObject(map)) return page_of(tn, value);
    char word[48] = "";
    if (cJSON_IsString(value)) snprintf(word, sizeof word, "%s", value->valuestring);
    else if (cJSON_IsNumber(value)) snprintf(word, sizeof word, "%g", value->valuedouble);
    else if (cJSON_IsBool(value)) snprintf(word, sizeof word, "%s", cJSON_IsTrue(value) ? "true" : "false");
    const cJSON *to = word[0] ? cJSON_GetObjectItemCaseSensitive(map, word) : NULL;
    if (!to) {
        const bool on = cJSON_IsTrue(value) || (cJSON_IsNumber(value) && value->valuedouble != 0) ||
                        (cJSON_IsString(value) && (strcmp(value->valuestring, "on") == 0 || strcmp(value->valuestring, "true") == 0));
        to = cJSON_GetObjectItemCaseSensitive(map, on ? "on" : "off");
    }
    if (!to) to = cJSON_GetObjectItemCaseSensitive(map, "else");
    return page_of(tn, to);
}

bool tn_set(tn_t *tn, const char *key, const char *value_json)
{
    cJSON *value = cJSON_Parse(value_json);
    if (!value || !key) { cJSON_Delete(value); return false; }
    if (!tn->data) tn->data = cJSON_CreateObject();
    cJSON *held = cJSON_GetObjectItemCaseSensitive(tn->data, key);
    if (held && cJSON_Compare(held, value, true)) { /* what the glass shows already */
        cJSON_Delete(value);
        return true;
    }
    if (tn->theme.motion && held && cJSON_IsArray(held)) tn_each_before(tn, key, value);
    if (held) cJSON_ReplaceItemInObjectCaseSensitive(tn->data, key, value);
    else cJSON_AddItemToObject(tn->data, key, value);
    /* "_touch_mark": the host's server turns the ring where the glass is
     * touched on or off (a screen being filmed). */
    if (strcmp(key, "_touch_mark") == 0) tn_touch_mark(tn, cJSON_IsTrue(value));
    const size_t key_len = strlen(key);
    for (int i = 0; i < tn->binding_count; i++) {
        tn_binding_t *b = &tn->bindings[i];
        if (!b->apply) continue;
        if (strcmp(b->key, key) == 0) b->apply(tn, b, value, false);
        else if (strncmp(b->key, key, key_len) == 0 && b->key[key_len] == '.') b->apply(tn, b, tn_value(tn, b->key), false);
    }
    /* A palette that arrives as a value re-themes the page: what is built from
     * the theme (bars, graphs, cards) is built again in the new colours. Parts
     * that name a colour of their own by "@key" fade to it without that. */
    const char *bound = tn->scene ? tn_str(tn->scene, "palette_bind", NULL) : NULL;
    if (bound && strcmp(bound, key) == 0 && (!tn->theme.ink || tn->theme.colour || tn->glass == TN_GLASS_INK16) && cJSON_IsObject(value)) {
        take_palette(tn, value);
        /* Not at once: the parts that follow a colour of their own are fading
         * to it, and the page is built again under them when they are there. */
        if (tn->retheme_timer) lv_timer_delete(tn->retheme_timer);
        tn->retheme_timer = lv_timer_create(retheme, tn->theme.motion ? 650 : 1, tn);
        lv_timer_set_repeat_count(tn->retheme_timer, 1);
        lv_timer_set_auto_delete(tn->retheme_timer, false);
    }
    const char *follows = page_bind_key(tn);
    if (follows && strcmp(follows, key) == 0) {
        const int to = page_bound(tn, value);
        if (to >= 0 && to != tn->page) tn_show_page(tn, to, true);
    }
    return true;
}

/* ---- pictures ------------------------------------------------------------- */

int tn_image_bytes_per_pixel(const tn_t *tn)
{
    return lv_display_get_color_format(tn->display) == LV_COLOR_FORMAT_L8 ? 1 : 2;
}

const lv_image_dsc_t *tn_image(const tn_t *tn, const char *key)
{
    const tn_image_t *newest = NULL;
    for (int i = 0; i < tn->image_count; i++) {
        const tn_image_t *slot = &tn->images[i];
        if (slot->px && strcmp(slot->key, key) == 0 && (!newest || slot->made > newest->made)) newest = slot;
    }
    return newest ? &newest->dsc : NULL;
}

const lv_image_dsc_t *tn_image_at(const tn_t *tn, const char *key, int32_t w, int32_t h)
{
    for (int i = 0; i < tn->image_count; i++) {
        const tn_image_t *slot = &tn->images[i];
        if (slot->px && (int32_t)slot->dsc.header.w == w && (int32_t)slot->dsc.header.h == h && strcmp(slot->key, key) == 0)
            return &slot->dsc;
    }
    return NULL;
}

/* A picture's pixels, freed: at once, or when the place that still draws them
 * under the picture that took their place has done fading. */
static void image_free(tn_t *tn, uint8_t *px)
{
    if (!px) return;
    for (int i = 0; i < TN_LEAVING; i++)
        if (tn->leaving[i].px == px) {
            tn->leaving[i].let_go = true;
            return;
        }
    free(px);
}

static void image_let_go(tn_t *tn, tn_image_t *slot)
{
    image_free(tn, slot->px);
    memset(slot, 0, sizeof *slot);
}

static void leaving_tick(lv_timer_t *timer)
{
    tn_t *tn = lv_timer_get_user_data(timer);
    const uint32_t now = lv_tick_get();
    bool any = false;
    for (int i = 0; i < TN_LEAVING; i++) {
        if (!tn->leaving[i].px) continue;
        if ((int32_t)(now - tn->leaving[i].until) < 0) {
            any = true;
            continue;
        }
        if (tn->leaving[i].let_go) free(tn->leaving[i].px);
        memset(&tn->leaving[i], 0, sizeof tn->leaving[i]);
    }
    if (!any) lv_timer_pause(timer);
}

bool tn_image_keep(tn_t *tn, const void *px, uint32_t ms)
{
    if (!px) return false;
    int at = -1;
    for (int i = 0; i < TN_LEAVING && at < 0; i++)
        if (tn->leaving[i].px == px) at = i;
    for (int i = 0; i < TN_LEAVING && at < 0; i++)
        if (!tn->leaving[i].px) at = i;
    if (at < 0) return false;
    if (!tn->leaving[at].px) {
        tn->leaving[at].px = (uint8_t *)(uintptr_t)px;
        tn->leaving[at].let_go = false;
    }
    tn->leaving[at].until = lv_tick_get() + ms;
    if (!tn->leaving_timer) tn->leaving_timer = lv_timer_create(leaving_tick, 100, tn);
    else lv_timer_resume(tn->leaving_timer);
    return tn->leaving_timer != NULL;
}

const lv_image_dsc_t *tn_image_before(const tn_t *tn, const lv_image_dsc_t *dsc)
{
    if (dsc && dsc == tn->was_for) return tn->was.data ? &tn->was : NULL;
    return dsc;
}

/* A key's picture at one size is kept apart from the same key at another: the
 * cover in a tile and the cover on the page it opens were one picture, and
 * whichever came last was shown in both places, the larger one's middle in
 * the small tile (11 Dec 2026). */
bool tn_take_image(tn_t *tn, const char *key, int32_t w, int32_t h, uint8_t *px)
{
    if (!key || w <= 0 || h <= 0 || !px) { free(px); return false; }
    tn_image_t *slot = NULL;
    for (int i = 0; i < tn->image_count && !slot; i++) {
        tn_image_t *s = &tn->images[i];
        if (s->px && (int32_t)s->dsc.header.w == w && (int32_t)s->dsc.header.h == h && strcmp(s->key, key) == 0) slot = s;
    }
    for (int i = 0; i < tn->image_count && !slot; i++)
        if (!tn->images[i].px) slot = &tn->images[i];
    if (!slot && tn->image_count < TN_IMAGE_SLOTS) slot = &tn->images[tn->image_count++];
    /* Every place is full: one that nothing asked for or shows gives way. */
    for (int i = 0; i < tn->image_count && !slot; i++)
        if (!tn_image_held(tn, tn->images[i].key, &tn->images[i].dsc)) {
            image_let_go(tn, &tn->images[i]);
            slot = &tn->images[i];
        }
    if (!slot) { free(px); return false; }
    if (!slot->px) {
        memset(slot, 0, sizeof *slot);
        snprintf(slot->key, sizeof slot->key, "%s", key);
    }
    const int bytes = tn_image_bytes_per_pixel(tn);
    uint8_t *old = slot->px;
    const lv_image_dsc_t was = slot->dsc;
    /* The ordinary picture wire format stays readable on older screens.
     * The server feathers the edge against the chosen ground. Lift the
     * untouched ground into LVGL's alpha plane for overlap and motion. */
    const int ground = tn_picture_ground(tn, key);
    const size_t count = (size_t)w * h;
    bool cut = false;
    if (ground >= 0 && count <= UINT32_MAX / (bytes + 1)) {
        uint8_t *larger = realloc(px, count * (bytes + 1));
        if (larger) {
            px = larger;
            cut = true;
            if (bytes == 2) {
                uint8_t *alpha = px + 2 * count;
                for (size_t i = 0; i < count; i++)
                    alpha[i] = (px[2 * i] | px[2 * i + 1] << 8) == ground ? 0 : 255;
            } else {
                for (size_t i = count; i-- > 0;) {
                    px[2 * i + 1] = px[i] == ground ? 0 : 255;
                    px[2 * i] = px[i];
                }
            }
        }
    }
    slot->px = px;
    slot->made = ++tn->images_made;
    memset(&slot->dsc, 0, sizeof slot->dsc);
    slot->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    slot->dsc.header.cf = bytes == 1 ? LV_COLOR_FORMAT_L8 : LV_COLOR_FORMAT_RGB565;
    if (cut) slot->dsc.header.cf = bytes == 1 ? LV_COLOR_FORMAT_AL88 : LV_COLOR_FORMAT_RGB565A8;
    slot->dsc.header.w = (uint32_t)w;
    slot->dsc.header.h = (uint32_t)h;
    slot->dsc.header.stride = (uint32_t)w * (cut ? 2 : bytes);
    slot->dsc.data = px;
    slot->dsc.data_size = (uint32_t)(count * (bytes + (cut ? 1 : 0)));
    tn->was = old ? was : (lv_image_dsc_t){0};
    tn->was_for = &slot->dsc;
    tn_images_changed(tn, key, &slot->dsc);   /* every place that shows it takes the new one */
    tn->was_for = NULL;
    image_free(tn, old);
    /* The key at a size nothing asks for now (the cover the size of the
     * whole glass, opened and put away) is let go, once nothing shows it. */
    for (int i = 0; i < tn->image_count; i++) {
        tn_image_t *s = &tn->images[i];
        if (s != slot && s->px && strcmp(s->key, key) == 0 && !tn_image_held(tn, key, &s->dsc)) image_let_go(tn, s);
    }
    return true;
}

bool tn_set_image(tn_t *tn, const char *key, int32_t w, int32_t h, const uint8_t *pixels)
{
    if (!key || w <= 0 || h <= 0 || !pixels) return false;
    const size_t bytes = (size_t)w * h * tn_image_bytes_per_pixel(tn);
    uint8_t *px = malloc(bytes);
    if (!px) return false;
    memcpy(px, pixels, bytes);
    return tn_take_image(tn, key, w, h, px);
}

char *tn_values_json(const tn_t *tn) { return tn->data ? cJSON_PrintUnformatted(tn->data) : NULL; }

bool tn_set_values_json(tn_t *tn, const char *object_json)
{
    cJSON *doc = cJSON_Parse(object_json);
    if (!cJSON_IsObject(doc)) { cJSON_Delete(doc); return false; }
    const cJSON *item;
    cJSON_ArrayForEach(item, doc) {
        char *one = cJSON_PrintUnformatted(item);
        if (one) tn_set(tn, item->string, one);
        free(one);
    }
    cJSON_Delete(doc);
    return true;
}

/* ---- pages --------------------------------------------------------------- */

static const cJSON *pages(const tn_t *tn) { return cJSON_GetObjectItemCaseSensitive(tn->scene, "pages"); }

int tn_page_count(const tn_t *tn) { return tn->scene ? cJSON_GetArraySize(pages(tn)) : 0; }
int tn_page(const tn_t *tn) { return tn->page; }

/* A detail page is reached from a card ("opens") and left by its way back: it
 * has no dot, no menu title, and a swipe does not land on it. */
static bool is_detail(const tn_t *tn, int index)
{
    return tn_flag(cJSON_GetArrayItem(pages(tn), index), "detail", false);
}

/* A hidden page has no dot and no swipe lands on it either, and it has no way
 * back drawn on it: the page a resting glass shows, or one only a value or a
 * tile turns to. */
static bool off_rail(const tn_t *tn, int index)
{
    return is_detail(tn, index) || tn_flag(cJSON_GetArrayItem(pages(tn), index), "hidden", false);
}

/* The next page a swipe lands on in a direction, or -1. */
static int neighbour(const tn_t *tn, int from, int step)
{
    for (int i = from + step; i >= 0 && i < tn_page_count(tn); i += step)
        if (!off_rail(tn, i)) return i;
    return -1;
}

static void sheet_open(tn_t *tn, bool animate);

static void on_gesture(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    lv_indev_t *indev = lv_indev_active();
    lv_dir_t dir = lv_indev_get_gesture_dir(indev);
    /* A swipe is not a tap as well, whether or not it turns the page. LVGL
     * sends the tile the finger came down on a click when it lifts, unless
     * something scrolled, and a swipe across a page that does not scroll was
     * taken for a tap on whatever it began on: a light turned on with every
     * swipe that started on its tile (seen on the D1001 with touches played
     * to it, 10 Dec 2026). A swipe past the last page, or up or down, is no
     * different. A control that is dragged (a slider, a dial) keeps its
     * swipes to itself and never comes here. */
    lv_indev_wait_release(indev);
    if (is_detail(tn, tn->page)) {
        if (dir == LV_DIR_RIGHT) tn_show_page(tn, tn->back_page, true);
        return;
    }
    const int to = dir == LV_DIR_LEFT ? neighbour(tn, tn->page, 1) : dir == LV_DIR_RIGHT ? neighbour(tn, tn->page, -1) : -1;
    if (to >= 0) tn_show_page(tn, to, true);
}

static void rise_y(void *obj, int32_t v) { lv_obj_set_style_translate_y(obj, v, 0); }
static void rise_opa(void *obj, int32_t v) { lv_obj_set_style_opa(obj, (lv_opa_t)v, 0); }

/* The cards of a page come up one after the other. */
static void entrance(tn_t *tn, lv_obj_t *root)
{
    uint32_t n = lv_obj_get_child_count(root);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *child = lv_obj_get_child(root, (int32_t)i);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, child);
        lv_anim_set_delay(&a, 60 + (i < 10 ? i : 10) * 45);   /* a long page is not kept waiting */
        lv_anim_set_duration(&a, 420);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_set_early_apply(&a, true);
        lv_anim_set_values(&a, tn_px(tn, 18), 0);
        lv_anim_set_exec_cb(&a, rise_y);
        lv_anim_start(&a);
        lv_anim_set_values(&a, 0, 255);
        lv_anim_set_exec_cb(&a, rise_opa);
        lv_anim_start(&a);
    }
}

static void title_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    if (cJSON_IsString(value)) lv_label_set_text(b->obj, value->valuestring);
}

/* ---- Slides as pictures --------------------------------------------------- */

/* A slide that draws the page again at every step is as slow as the page is
 * to draw: several steps a second on a large glass with a small processor.
 * So what slides is a picture of it, taken once: each step is then a copy of
 * pixels, whatever is on the page. The picture is one opaque image over the
 * whole of what changes, which LVGL draws alone, without the page under it.
 * Where there is no memory for the picture, the page slides as it did. */
static void shot_gone(lv_event_t *e) { lv_draw_buf_destroy(lv_event_get_user_data(e)); }
static int s_own;
/* A picture's own move, carried out at once, inside the bracket: LVGL
 * carries a move out in its next layout, in the refresh, where it looked like
 * a change to the page under the picture. What was already waiting for that
 * layout is laid out first, outside it, and noted. */
static void own_move(void *o, int32_t v, bool down)
{
    lv_obj_update_layout(o);
    s_own++;
    if (down) lv_obj_set_style_translate_y(o, v, 0);
    else lv_obj_set_style_translate_x(o, v, 0);
    lv_obj_update_layout(o);
    s_own--;
}
static void shot_x(void *o, int32_t v) { own_move(o, v, false); }
static void quiet_delete(tn_t *tn, lv_obj_t *gone);

/* Straight onto the glass, as the sheet goes (below, "The sheet straight onto the glass"). */
static void glass_put(tn_t *tn, const lv_draw_buf_t *pic, int32_t from_x, int32_t from_y, int32_t x, int32_t y, int32_t w, int32_t h);
static void buffer_put(tn_t *tn, const lv_draw_buf_t *pic, int32_t from_x, int32_t from_y, int32_t x, int32_t y, int32_t w, int32_t h);
static bool sheet_direct_ok(tn_t *tn);
static void direct_begin(tn_t *tn, lv_obj_t *over);
static void direct_end(tn_t *tn, bool resync);

/* A step of a page's slide that goes straight onto the glass: the part of the
 * two pages side by side that the glass shows now. */
static void shot_x_straight(void *o, int32_t v)
{
    lv_obj_t *img = o;
    tn_t *tn = lv_obj_get_user_data(img);
    if (!tn || tn->sheet_sliding != img) return;
    /* The glass shows columns -v to -v + w of the two pages side by side. */
    if (tn->slide_by_host) {
        tn->host.slide_step(-v, tn->host.ctx);
        return;
    }
    const int32_t w = lv_display_get_horizontal_resolution(tn->display), h = lv_display_get_vertical_resolution(tn->display);
    glass_put(tn, tn->slide_left, -v, 0, 0, 0, w + v, h);
    glass_put(tn, tn->slide_right, 0, 0, w + v, 0, -v, h);
}

/* The slide's last step has been drawn: the page takes the picture's place. */
static void slide_settle(lv_timer_t *timer)
{
    tn_t *tn = lv_timer_get_user_data(timer);
    tn->quiet_timer = NULL;
    if (tn->slide_img && tn->slide_over) quiet_delete(tn, tn->slide_img);   /* not if the page went first */
}

static void shot_done(lv_anim_t *a)
{
    lv_obj_t *img = a->var;
    tn_t *tn = lv_obj_get_user_data(img);
    if (!tn || tn->slide_img != img || !tn->page_kept) { lv_obj_delete(img); return; }
    if (tn->sheet_sliding == img) {
        /* The glass shows the page that came, and now so does the buffer: the
         * picture goes at once, with nothing drawn but what changed under it. */
        buffer_put(tn, lv_image_get_src(img), 0, 0, 0, 0,
                   lv_display_get_horizontal_resolution(tn->display), lv_display_get_vertical_resolution(tn->display));
        direct_end(tn, false);
        quiet_delete(tn, img);
        return;
    }
    /* Its last step is drawn on the next picture; the page takes its place after that. */
    tn->slide_over = true;
    if (tn->quiet_timer) lv_timer_delete(tn->quiet_timer);
    tn->quiet_timer = lv_timer_create(slide_settle, 2 * LV_DEF_REFR_PERIOD, tn);
    lv_timer_set_repeat_count(tn->quiet_timer, 1);
}

static void slide_gone(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    if (tn->sheet_sliding == lv_event_get_target(e)) direct_end(tn, true);   /* went before it was over */
    if (tn->slide_img == lv_event_get_target(e)) {
        tn->slide_img = NULL;
        tn->slide_over = false;
        tn->slide_left = tn->slide_right = tn->slide_held = NULL;
    }
}

/* A picture as a floating child at the top left corner of the glass, whatever
 * room its parent keeps at its edges. It is freed with the object. */
static lv_obj_t *shot_show(lv_obj_t *parent, lv_draw_buf_t *shot)
{
    lv_obj_t *img = lv_image_create(parent);
    lv_image_set_src(img, shot);
    lv_obj_add_flag(img, LV_OBJ_FLAG_FLOATING | LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_pos(img, -lv_obj_get_style_pad_left(parent, 0), -lv_obj_get_style_pad_top(parent, 0));
    lv_obj_add_event_cb(img, shot_gone, LV_EVENT_DELETE, shot);
    return img;
}

void tn_page_kept(tn_t *tn, bool kept) { if (tn) tn->page_kept = kept; }

/* The page as the glass shows it, RGB565, the size of the display. Where the
 * host keeps the page whole in its display buffer that is a copy of rows, a
 * few milliseconds; elsewhere the page is drawn again into a picture, which
 * on a large glass takes as long as drawing the page does. */
static lv_draw_buf_t *page_picture(tn_t *tn, lv_obj_t *screen)
{
    const int32_t w = lv_display_get_horizontal_resolution(tn->display), h = lv_display_get_vertical_resolution(tn->display);
    lv_draw_buf_t *held = tn->page_kept ? lv_display_get_buf_active(tn->display) : NULL;
    if (held && held->data && held->header.cf == LV_COLOR_FORMAT_RGB565
        && (int32_t)held->header.w >= w && (int32_t)held->header.h >= h) {
        lv_draw_buf_t *copy = lv_draw_buf_create((uint32_t)w, (uint32_t)h, LV_COLOR_FORMAT_RGB565, 0);
        if (copy) {
            for (int32_t y = 0; y < h; y++)
                memcpy(copy->data + (size_t)y * copy->header.stride, held->data + (size_t)y * held->header.stride, (size_t)w * 2);
            return copy;
        }
    }
    return lv_snapshot_take(screen, LV_COLOR_FORMAT_RGB565);
}

/* ---- Pictures that go quietly ----------------------------------------------
 * A picture over the whole page at rest (the last step of a slide, the page
 * under a sheet going away) shows to the pixel what drawing the page would.
 * Where the display's buffer holds the page as shown, it goes with the glass's
 * invalidation off, so nothing is drawn again: drawing a page on a large glass
 * takes a quarter of a second and more (the D1001, 9 Dec 2026), and a slide
 * that ended in that was a stall at the end of every turn. What changed on the
 * page while the picture stood over it was noted as LVGL was told of it, and
 * only that is drawn. The picture's own moves are not noted (s_own). */

/* A place into a short list of places: left out where one holds it already,
 * and once the list is full, joined to the one it adds least to. */
static void area_note(lv_area_t *list, int *n, int cap, const lv_area_t *a)
{
    for (int i = 0; i < *n; i++)
        if (lv_area_is_in(a, &list[i], 0)) return;
    if (*n < cap) { list[(*n)++] = *a; return; }
    int best = 0;
    int64_t least = INT64_MAX;
    for (int i = 0; i < *n; i++) {
        lv_area_t u;
        lv_area_join(&u, &list[i], a);
        const int64_t grows = (int64_t)lv_area_get_size(&u) - (int64_t)lv_area_get_size(&list[i]);
        if (grows < least) { least = grows; best = i; }
    }
    lv_area_join(&list[best], &list[best], a);
}

static void stale_add(tn_t *tn, const lv_area_t *a)
{
    if (!tn->stale_all) area_note(tn->stale, &tn->stale_n, (int)(sizeof tn->stale / sizeof tn->stale[0]), a);
}

static void stale_note(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    const lv_area_t *a = lv_event_get_param(e);
    if (tn->watching && !s_own && a) stale_add(tn, a);
}

static void watch_begin(tn_t *tn)
{
    tn->watching = true;
    tn->stale_all = false;
    tn->stale_n = 0;
}

/* `gone` (the picture, or what holds it) goes, and what changed under it is drawn. */
static void stale_draw(tn_t *tn);
static void quiet_delete(tn_t *tn, lv_obj_t *gone)
{
    lv_display_enable_invalidation(tn->display, false);
    lv_obj_delete(gone);
    lv_display_enable_invalidation(tn->display, true);
    stale_draw(tn);
}

/* What changed under a picture that has gone is drawn. */
static void stale_draw(tn_t *tn)
{
    tn->watching = false;
    if (tn->stale_all) lv_obj_invalidate(lv_display_get_screen_active(tn->display));
    else for (int i = 0; i < tn->stale_n; i++) lv_inv_area(tn->display, &tn->stale[i]);
    tn->stale_n = 0;
}

/* A picture over the whole of a page, to go quietly once it has been drawn. */
static lv_obj_t *cover_with(tn_t *tn, lv_obj_t *screen, lv_draw_buf_t *picture)
{
    lv_obj_t *img = shot_show(screen, picture);
    lv_obj_set_user_data(img, tn);
    lv_obj_add_event_cb(img, slide_gone, LV_EVENT_DELETE, tn);
    tn->slide_img = img;
    tn->slide_over = false;
    return img;
}

static bool whole_picture(const tn_t *tn, const lv_draw_buf_t *p)
{
    return p && p->header.cf == LV_COLOR_FORMAT_RGB565 &&
           (int32_t)p->header.w == lv_display_get_horizontal_resolution(tn->display) &&
           (int32_t)p->header.h >= lv_display_get_vertical_resolution(tn->display);
}

/* Written straight onto the glass, the slide needs no picture of the two side
 * by side (a copy of both, 70 ms on the D1001): each step reads the two where
 * they are. The coming page's picture goes with the slide (it is taken from
 * `*given` where the caller gave it); the leaving page's is the slide's where
 * it was made here, and otherwise held while it slides. */
static bool slide_straight(tn_t *tn, lv_obj_t *to, bool forward, const lv_draw_buf_t *was, lv_draw_buf_t *was_own,
                           lv_draw_buf_t *next, bool next_own, lv_draw_buf_t **given)
{
    lv_obj_t *img = cover_with(tn, to, next);   /* the coming page, where the slide ends */
    if (!next_own) *given = NULL;
    if (was_own) lv_obj_add_event_cb(img, shot_gone, LV_EVENT_DELETE, was_own);
    else tn->slide_held = was;
    tn->slide_left = forward ? was : next;
    tn->slide_right = forward ? next : was;
    lv_obj_add_flag(img, LV_OBJ_FLAG_CLICKABLE);   /* a touch while it slides is nobody's */
    const int32_t w = lv_display_get_horizontal_resolution(tn->display);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, img);
    lv_anim_set_exec_cb(&a, shot_x_straight);
    lv_anim_set_values(&a, forward ? 0 : -w, forward ? -w : 0);
    lv_anim_set_duration(&a, 340);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_completed_cb(&a, shot_done);
    direct_begin(tn, img);
    /* A host that moves the slide itself is given the coming page once, here. */
    tn->slide_by_host = tn->host.slide_begin && tn->host.slide_step && tn->host.slide_end &&
                        tn->host.slide_begin((const uint16_t *)next->data, (int32_t)(next->header.stride / 2), forward,
                                             tn->host.ctx);
    lv_anim_start(&a);
    return true;
}

/* The page that is leaving and the one that is coming, side by side in one
 * picture laid over the one that is coming, which slides until that one is
 * what shows. False when it could not be made. `was`: the leaving page's
 * picture where the caller has one (a page that is kept), which stays the
 * caller's; `*given`: the coming page's, likewise, unless the slide takes it
 * (and sets it NULL). NULL for either to take it here. */
static bool slide_as_picture(tn_t *tn, lv_obj_t *from, lv_obj_t *to, bool forward, const lv_draw_buf_t *was, lv_draw_buf_t **given)
{
    lv_draw_buf_t *next = given ? *given : NULL;
    const int32_t w = lv_display_get_horizontal_resolution(tn->display), h = lv_display_get_vertical_resolution(tn->display);
    lv_obj_update_layout(to);
    lv_draw_buf_t *was_own = was ? NULL : page_picture(tn, from);   /* as the glass shows it: from the buffer where it is kept */
    if (!was) was = was_own;
    lv_draw_buf_t *next_own = !was || next ? NULL : lv_snapshot_take(to, LV_COLOR_FORMAT_RGB565);
    if (!next) next = next_own;
    if (!tn->sheet_sliding && sheet_direct_ok(tn) && whole_picture(tn, was) && whole_picture(tn, next))
        return slide_straight(tn, to, forward, was, was_own, next, next_own != NULL, given);
    lv_draw_buf_t *both = next ? lv_draw_buf_create((uint32_t)w * 2, (uint32_t)h, LV_COLOR_FORMAT_RGB565, 0) : NULL;
    if (!both || !whole_picture(tn, was) || !whole_picture(tn, next)) {
        if (was_own) lv_draw_buf_destroy(was_own);
        if (next_own) lv_draw_buf_destroy(next_own);
        if (both) lv_draw_buf_destroy(both);
        return false;
    }
    const lv_draw_buf_t *left = forward ? was : next, *right = forward ? next : was;
    for (int32_t y = 0; y < h; y++) {
        uint8_t *row = both->data + (size_t)y * both->header.stride;
        memcpy(row, left->data + (size_t)y * left->header.stride, (size_t)w * 2);
        memcpy(row + (size_t)w * 2, right->data + (size_t)y * right->header.stride, (size_t)w * 2);
    }
    if (was_own) lv_draw_buf_destroy(was_own);
    if (next_own) lv_draw_buf_destroy(next_own);
    lv_obj_t *img = cover_with(tn, to, both);
    lv_obj_add_flag(img, LV_OBJ_FLAG_CLICKABLE);   /* a touch while it slides is nobody's */
    lv_obj_set_style_translate_x(img, forward ? 0 : -w, 0);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, img);
    lv_anim_set_exec_cb(&a, shot_x);
    lv_anim_set_values(&a, forward ? 0 : -w, forward ? -w : 0);
    lv_anim_set_duration(&a, 340);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_completed_cb(&a, shot_done);
    lv_anim_start(&a);
    return true;
}

/* ---- Pages that are kept -----------------------------------------------------
 * Building a page takes a tenth of a second and more on a small processor,
 * and drawing it whole on a large glass as long again (the D1001, 9 Dec 2026).
 * A host with the room keeps pages built (tn_keep_pages), each with a picture
 * of itself as it was last on the glass: the page that is left is copied out
 * of the display's buffer as it goes, and the pages a swipe lands on next are
 * built and drawn ahead while nobody touches the glass. Turning to a kept page
 * puts its picture up, which is one copy, and lets it go quietly ("Pictures
 * that go quietly"): what is drawn is only what changed on the page while it
 * was away. LVGL forgets a change on a screen that is not shown; it tells it
 * here instead (lv_conf.h), and it is noted with the page. */

#define KEPT_MAX ((int)(sizeof ((tn_t *)0)->kept / sizeof ((tn_t *)0)->kept[0]))
#define PREP_IDLE_MS 1500   /* nobody has touched the glass for this long: the next pages are made ready */
static tn_t *s_keepers[4];  /* the instances that keep pages, for what LVGL tells of them */

static struct tn_kept *kept_of(tn_t *tn, int page)
{
    for (int i = 0; i < KEPT_MAX; i++)
        if (tn->kept[i].screen && tn->kept[i].page == page) return &tn->kept[i];
    return NULL;
}

static struct tn_kept *kept_on(tn_t *tn, const lv_obj_t *screen)
{
    for (int i = 0; screen && i < KEPT_MAX; i++)
        if (tn->kept[i].screen == screen) return &tn->kept[i];
    return NULL;
}

static void kept_note(struct tn_kept *k, const lv_area_t *a)
{
    if (!k->all) area_note(k->dirty, &k->dirty_n, (int)(sizeof k->dirty / sizeof k->dirty[0]), a);
}

void tn_offscreen_change(const void *obj, const void *area)
{
    const lv_obj_t *screen = lv_obj_get_screen(obj);
    for (int t = 0; t < (int)(sizeof s_keepers / sizeof s_keepers[0]); t++) {
        tn_t *tn = s_keepers[t];
        struct tn_kept *k = tn ? kept_on(tn, screen) : NULL;
        if (!k) continue;
        if (!k->picture) return;   /* nothing to keep up to date */
        lv_area_t a = *(const lv_area_t *)area;
        const lv_area_t glass = {0, 0, lv_display_get_horizontal_resolution(tn->display) - 1,
                                 lv_display_get_vertical_resolution(tn->display) - 1};
        if (lv_area_intersect(&a, &a, &glass)) kept_note(k, &a);
        return;
    }
}

/* A kept page's picture goes: a slide reading it goes first. */
static void picture_drop(tn_t *tn, lv_draw_buf_t *p)
{
    if (!p) return;
    if (p == tn->slide_held && tn->slide_img) lv_obj_delete(tn->slide_img);
    lv_draw_buf_destroy(p);
}

static void kept_free(tn_t *tn, struct tn_kept *k)
{
    picture_drop(tn, k->picture);
    free(k->built);
    memset(k, 0, sizeof *k);
}

/* A kept page goes, and its objects: unless it is the one on the glass, which goes as a page that is left does. */
static void kept_drop(tn_t *tn, struct tn_kept *k)
{
    lv_obj_t *screen = k->screen;
    kept_free(tn, k);   /* first: what its going tells LVGL is no change to note */
    if (screen && screen != lv_display_get_screen_active(tn->display)) lv_obj_delete(screen);
}

static void kept_forget(tn_t *tn)
{
    for (int i = 0; i < KEPT_MAX; i++)
        if (tn->kept[i].screen) kept_drop(tn, &tn->kept[i]);
}

/* A place for a page: a free one, or the one up longest ago that is neither on
 * the glass nor in `spare` (n of them). NULL when none may go. */
static struct tn_kept *kept_place(tn_t *tn, const int *spare, int n)
{
    lv_obj_t *active = lv_display_get_screen_active(tn->display);
    struct tn_kept *old = NULL;
    for (int i = 0; i < tn->keep_n; i++) {
        struct tn_kept *k = &tn->kept[i];
        if (!k->screen) return k;
        bool keep = k->screen == active;
        for (int j = 0; j < n; j++) keep |= k->page == spare[j];
        if (!keep && (!old || lv_tick_elaps(k->used) > lv_tick_elaps(old->used))) old = k;
    }
    if (old) kept_drop(tn, old);
    return old;
}

/* The editor's list of what each node became, for the page that is up: kept with a page while it is not. */
static void built_keep(tn_t *tn, struct tn_kept *k)
{
    free(k->built);
    k->built = NULL;
    k->built_count = 0;
    if (tn->built_count <= 0) return;
    const size_t bytes = (size_t)tn->built_count * sizeof *tn->built;
    if ((k->built = malloc(bytes)) != NULL) {
        memcpy(k->built, tn->built, bytes);
        k->built_count = tn->built_count;
    }
}

static void built_take(tn_t *tn, struct tn_kept *k)
{
    tn->built_count = 0;
    if (k->built && k->built_count > tn->built_cap) {
        void *grown = realloc(tn->built, (size_t)k->built_count * sizeof *tn->built);
        if (grown) { tn->built = grown; tn->built_cap = k->built_count; }
    }
    if (k->built && k->built_count <= tn->built_cap) {
        memcpy(tn->built, k->built, (size_t)k->built_count * sizeof *tn->built);
        tn->built_count = k->built_count;
    }
    free(k->built);
    k->built = NULL;
    k->built_count = 0;
}

/* Whether anything over every page shows (an alert, the dark of a resting
 * glass, the mark of a finger): a copy of the glass then holds it too, and is
 * no picture of the page. */
static bool draws(lv_obj_t *o)
{
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) || lv_obj_get_style_opa(o, LV_PART_MAIN) <= LV_OPA_MIN) return false;
    if (!lv_obj_check_type(o, &lv_obj_class)) return true;
    if (lv_obj_get_style_bg_opa(o, LV_PART_MAIN) > LV_OPA_MIN || lv_obj_get_style_bg_image_src(o, LV_PART_MAIN) ||
        (lv_obj_get_style_border_width(o, LV_PART_MAIN) && lv_obj_get_style_border_opa(o, LV_PART_MAIN) > LV_OPA_MIN) ||
        (lv_obj_get_style_shadow_width(o, LV_PART_MAIN) && lv_obj_get_style_shadow_opa(o, LV_PART_MAIN) > LV_OPA_MIN) ||
        (lv_obj_get_style_outline_width(o, LV_PART_MAIN) && lv_obj_get_style_outline_opa(o, LV_PART_MAIN) > LV_OPA_MIN)) return true;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++)
        if (draws(lv_obj_get_child(o, (int32_t)i))) return true;
    return false;
}

/* The ring where the glass is touched is not counted: it is gone a moment
 * after the finger lifts, and what it covered is drawn again then. */
static bool nothing_over_pages(tn_t *tn)
{
    lv_obj_t *layers[2] = {lv_display_get_layer_top(tn->display), lv_display_get_layer_sys(tn->display)};
    for (int l = 0; l < 2; l++)
        for (uint32_t i = 0; layers[l] && i < lv_obj_get_child_count(layers[l]); i++) {
            lv_obj_t *o = lv_obj_get_child(layers[l], (int32_t)i);
            if (o != tn->mark && draws(o)) return false;
        }
    return true;
}

/* The page that is up is left, and kept: with a copy of the glass as its
 * picture, where the glass is the page and nothing else just now. */
static void page_leave(tn_t *tn, struct tn_kept *k)
{
    built_keep(tn, k);
    picture_drop(tn, k->picture);
    k->picture = NULL;
    k->all = false;
    k->dirty_n = 0;
    k->used = lv_tick_get();
    int32_t cam[4];
    const bool camera = tn_glass_rect(tn, cam);   /* written to the glass past LVGL: not in its buffer */
    tn_glass_let_go(tn);
    lv_display_t *d = tn->display;
    if (!tn->page_kept || tn->sheet || tn->slide_img || tn->closing_over || tn->opened || tn->keys ||
        k->screen != lv_display_get_screen_active(d) || lv_display_get_screen_loading(d) || !nothing_over_pages(tn)) return;
    lv_draw_buf_t *held = lv_display_get_buf_active(d);
    const int32_t w = lv_display_get_horizontal_resolution(d), h = lv_display_get_vertical_resolution(d);
    if (!held || !held->data || held->header.cf != LV_COLOR_FORMAT_RGB565 || (int32_t)held->header.w < w || (int32_t)held->header.h < h) return;
    k->picture = lv_draw_buf_create((uint32_t)w, (uint32_t)h, LV_COLOR_FORMAT_RGB565, 0);
    if (!k->picture) return;
    for (int32_t y = 0; y < h; y++)
        memcpy(k->picture->data + (size_t)y * k->picture->header.stride, held->data + (size_t)y * held->header.stride, (size_t)w * 2);
    /* The ring where the finger was is in the copy: it is drawn again from the page. */
    if (tn->mark && !lv_obj_has_flag(tn->mark, LV_OBJ_FLAG_HIDDEN)) {
        lv_area_t ring;
        lv_obj_get_coords(tn->mark, &ring);
        lv_area_increase(&ring, 4, 4);
        const lv_area_t glass = {0, 0, w - 1, h - 1};
        if (lv_area_intersect(&ring, &ring, &glass)) kept_note(k, &ring);
    }
    /* What LVGL has still to draw is not in it yet. */
    for (uint32_t i = 0; i < d->inv_p; i++)
        if (!d->inv_area_joined[i]) kept_note(k, &d->inv_areas[i]);
    if (camera) {
        const lv_area_t c = {cam[0], cam[1], cam[0] + cam[2] - 1, cam[1] + cam[3] - 1};
        kept_note(k, &c);
    }
}

static bool is_modal(const tn_t *tn, int index)
{
    return is_detail(tn, index) && tn_flag(cJSON_GetArrayItem(pages(tn), index), "modal", false);
}

static void dismiss_modal(lv_event_t *e)
{
    if (lv_event_get_target(e) != lv_event_get_current_target(e)) return;
    tn_t *tn = lv_event_get_user_data(e);
    tn_show_page(tn, tn->back_page, true);
}

/* A detail still owns a screen, so no live target under the window can take
 * a tap. The inactive page is one dimmed picture on LCD. On paper the frame
 * alone separates the window, without allocating another full framebuffer. */
static lv_obj_t *modal_window(tn_t *tn, lv_obj_t *screen, const cJSON *page)
{
    const cJSON *grid = cJSON_GetObjectItemCaseSensitive(page, "root");
    const int32_t w = lv_display_get_horizontal_resolution(tn->display);
    const int32_t h = lv_display_get_vertical_resolution(tn->display);
    const int32_t inset = tn_px(tn, 16);
    const bool multi = tn_num(grid, "cols", 1) > 1;
    const int rows = (int)tn_num(grid, "rows", 1);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_set_flex_align(screen, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(screen, dismiss_modal, LV_EVENT_CLICKED, tn);
    lv_obj_t *window = lv_obj_create(screen);
    lv_obj_remove_style_all(window);
    lv_obj_remove_flag(window, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(window, LV_MIN(w - 2 * inset, tn_px(tn, multi ? 690 : 448)),
                    LV_MIN(h - 2 * inset, tn_px(tn, rows <= 1 ? 296 : rows == 2 ? 438 : 690)));
    lv_obj_set_flex_flow(window, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(window, inset, 0);
    lv_obj_set_style_pad_row(window, tn_px(tn, 4), 0);
    lv_obj_set_style_bg_color(window, tn->theme.page, 0);
    lv_obj_set_style_bg_opa(window, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(window, tn->theme.ink ? tn->theme.text : tn->theme.line, 0);
    lv_obj_set_style_border_width(window, tn_px(tn, tn->theme.ink ? 2 : 1), 0);
    if (tn->theme.look != TN_LOOK_OS7) lv_obj_set_style_radius(window, tn_px(tn, 26), 0);
    return window;
}

/* A page's objects, on a screen of their own that is not loaded. */
static lv_obj_t *page_build(tn_t *tn, int index, lv_obj_t **root_out)
{
    const int count = tn_page_count(tn);
    const cJSON *page = cJSON_GetArrayItem(pages(tn), index);
    const bool detail = is_detail(tn, index);
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_remove_style_all(screen);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, tn->theme.page, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(screen, tn->theme.text, 0);
    lv_obj_set_style_text_font(screen, tn_font(tn, TN_TYPE_BODY), 0);
    lv_obj_add_event_cb(screen, on_gesture, LV_EVENT_GESTURE, tn);

    const bool modal = is_modal(tn, index);
    const bool os7 = !modal && tn->theme.look == TN_LOOK_OS7;
    int32_t pad = tn_px(tn, (int32_t)tn_num(page, "pad", tn_num(tn->scene, "pad", 16)));   /* a page may have its own */
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_t *holder = screen;
    if (os7) {
        /* The desktop: the 50% pattern, a menu bar, and the windows under it
         * with room at the right and the bottom for their shadows. */
        lv_obj_set_style_bg_image_src(screen, &tn->checker, 0);
        lv_obj_set_style_bg_image_tiled(screen, true, 0);
        /* The pattern is opaque and covers the glass: the colour under it
         * would be a pass over every pixel for nothing (LVGL fills it first). */
        if (tn->checker_px) lv_obj_set_style_bg_opa(screen, LV_OPA_TRANSP, 0);
        tn_build_menubar(tn, screen, index);
        holder = lv_obj_create(screen);
        lv_obj_remove_style_all(holder);
        lv_obj_remove_flag(holder, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_width(holder, lv_pct(100));
        lv_obj_set_flex_grow(holder, 1);
        lv_obj_set_flex_flow(holder, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_all(holder, pad, 0);
        lv_obj_set_style_pad_right(holder, pad + 2 * tn->theme.unit, 0);
        lv_obj_set_style_pad_bottom(holder, pad + 2 * tn->theme.unit, 0);
    } else {
        lv_obj_set_style_pad_all(screen, pad, 0);
        lv_obj_set_style_pad_row(screen, tn_px(tn, 10), 0);
    }

    /* A page may stand on a picture (a dashboard its server rendered, say):
     * it fills the glass behind everything and takes no part in the layout. */
    const char *background = tn_str(page, "background", tn_str(tn->scene, "background", NULL));
    if (background && !modal) {
        lv_obj_t *picture = tn_build_picture(tn, screen, background);
        if (picture) {
            lv_obj_add_flag(picture, LV_OBJ_FLAG_FLOATING);
            lv_obj_set_size(picture, lv_display_get_horizontal_resolution(tn->display),
                            lv_display_get_vertical_resolution(tn->display));
            lv_obj_set_pos(picture, -lv_obj_get_style_pad_left(screen, 0), -lv_obj_get_style_pad_top(screen, 0));
            lv_obj_move_to_index(picture, 0);
        }
    }

    if (modal) holder = modal_window(tn, screen, page);
    if (detail) {
        lv_obj_t *head = tn_build_back_header(tn, holder, tn_str(page, "title", tn_str(page, "id", "")), modal);
        /* "title_bind": the page is named by a value, as what was picked. */
        const char *named = tn_str(page, "title_bind", NULL);
        if (named && head) tn_bind(tn, named, lv_obj_get_child(head, -1), title_apply, NULL);
    }

    lv_obj_t *root = NULL;
    const cJSON *node = cJSON_GetObjectItemCaseSensitive(page, "root");
    tn->built_count = 0;
    if (node) root = tn_build_node(tn, holder, node);
    if (root) {
        lv_obj_set_width(root, lv_pct(100));
        lv_obj_set_flex_grow(root, 1);
    }

    int regular = 0;
    for (int i = 0; i < count; i++) regular += !off_rail(tn, i);
    /* One dot a page; os7 has them in its menu bar, and a scene with tabs of
     * its own drawing says "dots": false. */
    if (regular > 1 && !os7 && !off_rail(tn, index) && tn_flag(tn->scene, "dots", true)) {
        lv_obj_t *dots = lv_obj_create(screen);
        lv_obj_remove_style_all(dots);
        lv_obj_set_size(dots, lv_pct(100), tn_px(tn, 8));
        lv_obj_set_flex_flow(dots, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(dots, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(dots, tn_px(tn, 8), 0);
        for (int i = 0; i < count; i++) {
            if (off_rail(tn, i)) continue;
            lv_obj_t *dot = lv_obj_create(dots);
            lv_obj_remove_style_all(dot);
            lv_obj_set_size(dot, tn_px(tn, i == index ? 20 : 8), tn_px(tn, 8));
            lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
            lv_obj_set_style_bg_color(dot, i == index ? tn->theme.text : tn->theme.line, 0);
        }
    }
    *root_out = root;
    return screen;
}

/* A grid copied from a wide screen can have very narrow cells on a
 * square one. Reserve room for a control and its label without moving
 * tiles. Free layouts, detail windows and explicit scales keep their units. */
static int32_t page_scale(const tn_t *tn, int index)
{
    const int32_t w = lv_display_get_horizontal_resolution(tn->display);
    const int32_t h = lv_display_get_vertical_resolution(tn->display);
    double scale = tn_num(tn->scene, "scale", 1.0) * LV_MIN(w, h) / 480.0;
    if (tn->theme.look == TN_LOOK_STUDIO && !is_detail(tn, index) &&
        !cJSON_GetObjectItemCaseSensitive(tn->scene, "scale")) {
        const cJSON *page = cJSON_GetArrayItem(pages(tn), index);
        const cJSON *grid = cJSON_GetObjectItemCaseSensitive(page, "root");
        if (strcmp(tn_str(grid, "type", ""), "grid") == 0) {
            const double cols = LV_MAX(1, tn_num(grid, "cols", 1));
            const double rows = LV_MAX(1, tn_num(grid, "rows", 1));
            scale = LV_MIN(scale, w / (192.0 * cols));
            scale = LV_MIN(scale, h / (232.0 * rows));
        }
    }
    /* Keep the D1001's 1280x800 frame exact, including JPEG request widths. */
    return LV_MAX(2500, (int32_t)(scale * 10000.0 + 0.5));
}

/* While nobody touches the glass: the pages a swipe lands on next are built,
 * and drawn into their pictures, one a tick. */
static void prep_tick(lv_timer_t *timer)
{
    tn_t *tn = lv_timer_get_user_data(timer);
    lv_display_t *d = tn->display;
    if (tn->keep_n <= 0 || !tn->shown || !tn->scene || tn->theme.ink) return;
    if (lv_display_get_inactive_time(d) < PREP_IDLE_MS) return;
    if (tn->sheet || tn->slide_img || tn->closing_over || tn->quiet_timer || tn->opened || tn->keys || tn->lock ||
        tn->retheme_timer || tn->ringing) return;
    if (!lv_display_get_screen_active(d) || lv_display_get_screen_loading(d) || lv_display_get_screen_prev(d)) return;
    int want[2], n = 0;
    if (is_detail(tn, tn->page)) want[n++] = tn->back_page;
    else {
        const int next = neighbour(tn, tn->page, 1), prev = neighbour(tn, tn->page, -1);
        if (next >= 0) want[n++] = next;
        if (prev >= 0 && prev != next) want[n++] = prev;
    }
    for (int i = 0; i < n; i++) {
        struct tn_kept *k = kept_of(tn, want[i]);
        if (!k) {
            struct tn_kept *place = kept_place(tn, want, n);
            if (!place) return;
            /* Built aside: the editor's list stays the page's that is up. */
            void *list = NULL;
            const int listed = tn->built_count;
            if (listed > 0 && (list = malloc((size_t)listed * sizeof *tn->built)) != NULL) memcpy(list, tn->built, (size_t)listed * sizeof *tn->built);
            lv_obj_t *root;
            const int32_t saved_scale = tn->scale_10k;
            tn->scale_10k = page_scale(tn, want[i]);
            lv_obj_t *screen = page_build(tn, want[i], &root);
            place->page = want[i];
            place->screen = screen;
            place->root = root;
            place->used = lv_tick_get() - 1000000;   /* not up yet: the first to go */
            built_keep(tn, place);
            tn->built_count = 0;
            if (list) { memcpy(tn->built, list, (size_t)listed * sizeof *tn->built); tn->built_count = listed; }
            free(list);
            lv_obj_update_layout(screen);
            tn->scale_10k = saved_scale;
            return;
        }
        if (tn->page_kept && (!k->picture || k->all)) {
            lv_obj_update_layout(k->screen);
            lv_draw_buf_t *shot = lv_snapshot_take(k->screen, LV_COLOR_FORMAT_RGB565);
            if (!whole_picture(tn, shot)) { if (shot) lv_draw_buf_destroy(shot); return; }
            picture_drop(tn, k->picture);
            k->picture = shot;
            k->all = false;
            k->dirty_n = 0;
            return;
        }
    }
}

void tn_keep_pages(tn_t *tn, int n)
{
    if (!tn) return;
    tn->keep_n = n < 0 ? 0 : n > KEPT_MAX ? KEPT_MAX : n;
    for (int i = tn->keep_n; i < KEPT_MAX; i++)
        if (tn->kept[i].screen) kept_drop(tn, &tn->kept[i]);
    int free_at = -1, at = -1;
    for (int t = 0; t < (int)(sizeof s_keepers / sizeof s_keepers[0]); t++) {
        if (s_keepers[t] == tn) at = t;
        if (!s_keepers[t] && free_at < 0) free_at = t;
    }
    if (tn->keep_n && at < 0 && free_at >= 0) s_keepers[free_at] = tn;
    if (tn->keep_n && !tn->prep_timer) tn->prep_timer = lv_timer_create(prep_tick, 250, tn);
}

void tn_show_page(tn_t *tn, int index, bool animate)
{
    int count = tn_page_count(tn);
    if (count == 0) return;
    tn->watching = false;   /* a new page is drawn whole */
    if (index < 0) index = 0;
    if (index >= count) index = count - 1;
    if (tn->opened && index != tn->page) lv_obj_delete(tn->opened);   /* a picture opened over the page that is leaving */
    /* Keys that are up go with their page. They stay over a page that is only
     * built again (a new palette, a scene loaded again): they hold nothing of it. */
    if (index != tn->page) tn_keys_close(tn);
    lv_obj_t *on_glass = lv_display_get_screen_active(tn->display);
    /* The page that is up, again: it is built again, because what it is built
     * from has changed (a palette, the scene), and so has every page kept. */
    const bool again = !tn->shown || index == tn->page;
    struct tn_kept *was = NULL;
    if (again) kept_forget(tn);
    else {
        was = kept_on(tn, on_glass);
        if (was) {
            page_leave(tn, was);
            /* What lay over it went with it when a page that was left went. */
            if (tn->sheet) lv_obj_delete(tn->sheet);
            if (tn->closing_over) lv_obj_delete(tn->closing_over);
            if (tn->slide_img) lv_obj_delete(tn->slide_img);
        }
    }
    const bool modal = is_modal(tn, index);
    const bool leaving_modal = is_modal(tn, tn->page);
    bool forward = index >= tn->page;
    const bool detail = is_detail(tn, index);
    if (detail && !is_detail(tn, tn->page)) tn->back_page = tn->page;
    if (detail) forward = true;
    else if (is_detail(tn, tn->page)) forward = false;   /* the way back */
    tn->page = index;
    tn->scale_10k = page_scale(tn, index);

    struct tn_kept *k = again ? NULL : kept_of(tn, index);
    lv_obj_t *screen, *root;
    const bool fresh = !k;
    if (k) {
        screen = k->screen;
        root = k->root;
        built_take(tn, k);
        lv_obj_update_layout(screen);   /* while it is out of sight: what moves is noted with what changed */
    } else {
        screen = page_build(tn, index, &root);
        int spare = index;
        /* The backdrop belongs to this visit. Never cache it with a page. */
        if (modal && !again && !leaving_modal && !tn->theme.ink && on_glass && !lv_display_get_screen_loading(tn->display)) {
            lv_draw_buf_t *shot = was && was->picture ? was->picture : page_picture(tn, on_glass);
            if (was) was->picture = NULL;
            if (shot) {
                lv_obj_t *picture = shot_show(screen, shot);
                lv_obj_remove_flag(picture, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_set_style_image_recolor(picture, lv_color_black(), 0);
                lv_obj_set_style_image_recolor_opa(picture, LV_OPA_60, 0);
                lv_obj_move_to_index(picture, 0);
            }
        }
        if (!modal && (k = kept_place(tn, &spare, 1)) != NULL) {
            k->page = index;
            k->screen = screen;
            k->root = root;
        }
    }
    tn->root = root;
    if (k) k->used = lv_tick_get();
    /* Its picture, where it has one that may stand for it: it is the page's
     * no longer, the page being up. What changed since goes with it. */
    lv_draw_buf_t *picture = k && k->picture && !k->all && tn->page_kept ? k->picture : NULL;
    lv_area_t since[8];
    int since_n = 0;
    if (picture) {
        since_n = k->dirty_n;
        memcpy(since, k->dirty, sizeof since);
    } else if (k) picture_drop(tn, k->picture);
    if (k) { k->picture = NULL; k->all = false; k->dirty_n = 0; }

    /* "slide": false on the document: a page takes the place of the last at
     * once, with no slide and no rise. For a scene whose pages are reached by
     * tabs of its own, and for a glass that cannot draw two full pages many
     * times in a third of a second. */
    const bool slides = tn_flag(tn->scene, "slide", true);
    bool move = animate && slides && tn->theme.motion && tn->shown && !modal && !leaving_modal;
    /* As a picture where there is room for one; and no slide is begun on top
     * of another, whose page LVGL is still to delete. */
    const bool pictured = move && !lv_display_get_screen_loading(tn->display) && on_glass &&
                          slide_as_picture(tn, on_glass, screen, forward, was ? was->picture : NULL, &picture);
    bool covered = false;
    if (move && !pictured) {
        /* LVGL slides the two pages itself, and deletes the one that leaves: neither is kept. */
        if (was) kept_free(tn, was);
        if (k) kept_free(tn, k);
        lv_screen_load_anim(screen, forward ? LV_SCREEN_LOAD_ANIM_MOVE_LEFT : LV_SCREEN_LOAD_ANIM_MOVE_RIGHT,
                            340, 0, true);
    } else {
        /* Which page is the one to delete depends on whether another was still
         * sliding in. If none was, it is the page on the glass. If one was,
         * loading this page finishes that slide first, and LVGL itself deletes
         * the page the slide was leaving (every slide here is started with
         * auto-delete); what is left over is the page that was sliding in.
         * Deleting the page on the glass in that case deleted it twice. */
        lv_obj_t *arriving = lv_display_get_screen_loading(tn->display);
        lv_obj_t *old = arriving && arriving != on_glass ? arriving : on_glass;
        /* A kept page that comes up with no slide, where the host writes to
         * the glass itself: its picture goes straight onto the glass and into
         * the display's buffer, and the page is loaded with nothing drawn.
         * Covered with its picture instead, the whole glass was drawn again by
         * LVGL first: 77 to 97 ms on the Waveshare ESP32-S3-Touch-LCD-4, whose
         * memory is what it waits on, against two copies of the glass. */
        const bool straight = !pictured && picture && !move && !arriving && sheet_direct_ok(tn) && whole_picture(tn, picture);
        if (straight) {
            const int32_t w = lv_display_get_horizontal_resolution(tn->display), h = lv_display_get_vertical_resolution(tn->display);
            glass_put(tn, picture, 0, 0, 0, 0, w, h);
            buffer_put(tn, picture, 0, 0, 0, 0, w, h);
            lv_display_enable_invalidation(tn->display, false);
        } else if (!pictured && picture) {
            cover_with(tn, screen, picture);
            picture = NULL;
            tn->slide_over = true;
            covered = true;
        }
        lv_screen_load(screen);
        if (old && old != screen && !kept_on(tn, old)) lv_obj_delete(old);
        if (straight) {
            lv_obj_update_layout(screen);   /* its own placing is not a change to draw */
            lv_display_enable_invalidation(tn->display, true);
            for (int i = 0; i < since_n; i++) lv_inv_area(tn->display, &since[i]);   /* what changed while it was away */
        }
        if (!pictured && fresh && animate && slides && tn->theme.motion && root) {
            if (modal) {
                lv_anim_t a;
                lv_anim_init(&a);
                lv_anim_set_var(&a, lv_obj_get_parent(root));
                lv_anim_set_values(&a, tn_px(tn, 14), 0);
                lv_anim_set_exec_cb(&a, rise_y);
                lv_anim_set_duration(&a, 190);
                lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
                lv_anim_start(&a);
            } else if (!leaving_modal) entrance(tn, root);
        }
    }
    if (picture) lv_draw_buf_destroy(picture);   /* it went into the slide's */
    tn->shown = true;
    if ((pictured || covered) && tn->page_kept) {
        lv_obj_update_layout(screen);   /* its own placing is not a change to note */
        watch_begin(tn);
        for (int i = 0; i < since_n; i++) stale_add(tn, &since[i]);
    }
    if (covered) {
        if (tn->quiet_timer) lv_timer_delete(tn->quiet_timer);
        tn->quiet_timer = lv_timer_create(slide_settle, 2 * LV_DEF_REFR_PERIOD, tn);
        lv_timer_set_repeat_count(tn->quiet_timer, 1);
    }
    tn_clock_tick(tn);
}

/* ---- for an editor ------------------------------------------------------- */

static void rect_of(lv_obj_t *obj, int32_t out[4])
{
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    out[0] = a.x1;
    out[1] = a.y1;
    out[2] = a.x2 - a.x1 + 1;
    out[3] = a.y2 - a.y1 + 1;
}

bool tn_root_rect(tn_t *tn, int32_t out[4])
{
    if (!tn->root) return false;
    lv_obj_update_layout(tn->root);
    rect_of(tn->root, out);
    return true;
}

bool tn_child_rect(tn_t *tn, int index, int32_t out[4])
{
    if (!tn->root) return false;
    lv_obj_update_layout(tn->root);
    uint32_t n = lv_obj_get_child_count(tn->root);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *child = lv_obj_get_child(tn->root, (int32_t)i);
        if ((intptr_t)lv_obj_get_user_data(child) == index + 1) {
            rect_of(child, out);
            return true;
        }
    }
    return false;
}

static const cJSON *page_root(tn_t *tn)
{
    return cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(pages(tn), tn->page), "root");
}

static lv_obj_t *built_obj(tn_t *tn, const cJSON *node)
{
    for (int i = tn->built_count - 1; i >= 0; i--)
        if (tn->built[i].node == node && lv_obj_is_valid(tn->built[i].obj)) return tn->built[i].obj;
    return NULL;
}

bool tn_node_rect(tn_t *tn, const char *path, int32_t out[4])
{
    const cJSON *node = page_root(tn);
    while (node && path && *path) {
        char *end;
        const long index = strtol(path, &end, 10);
        if (end == path) return false;
        node = cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(node, "children"), (int)index);
        path = *end == '/' ? end + 1 : end;
    }
    lv_obj_t *obj = node ? built_obj(tn, node) : NULL;
    if (!obj) return false;
    lv_obj_update_layout(obj);
    rect_of(obj, out);
    return true;
}

/* The path of `want` under `node`, written at `at`; false if it is not there. */
static bool path_to(const cJSON *node, const cJSON *want, char *path, size_t len, size_t at)
{
    if (node == want) { if (at < len) path[at] = 0; return true; }
    int index = 0;
    const cJSON *child;
    cJSON_ArrayForEach(child, cJSON_GetObjectItemCaseSensitive(node, "children")) {
        const int n = snprintf(path + at, len - at, at ? "/%d" : "%d", index++);
        if (n > 0 && at + (size_t)n < len && path_to(child, want, path, len, at + (size_t)n)) return true;
    }
    return false;
}

bool tn_node_at(tn_t *tn, int32_t x, int32_t y, char *path, size_t len)
{
    const cJSON *root = page_root(tn);
    const cJSON *best = NULL;
    int64_t best_area = INT64_MAX;
    for (int i = 0; i < tn->built_count; i++) {
        if (!lv_obj_is_valid(tn->built[i].obj) || lv_obj_has_flag_any(tn->built[i].obj, LV_OBJ_FLAG_HIDDEN)) continue;
        int32_t r[4];
        rect_of(tn->built[i].obj, r);
        if (x < r[0] || y < r[1] || x >= r[0] + r[2] || y >= r[1] + r[3]) continue;
        const int64_t area = (int64_t)r[2] * r[3];
        /* The innermost: the smallest, and of two the same size the later built. */
        if (area <= best_area) { best_area = area; best = tn->built[i].node; }
    }
    return best && root && len > 0 && path_to(root, best, path, len, 0);
}

int32_t tn_scale_pct(const tn_t *tn) { return (tn->scale_10k + 50) / 100; }

/* ---- os7 patterns ----------------------------------------------------------- */

#define TILE 64 /* a tile's side: large enough that a glass is a hundred tiles, not thousands */

/* A tile of ink and paper in the glass's own format, which the tiled background
 * draws without a conversion. `ink_at` says which pixels are ink. */
static uint8_t *pattern(tn_t *tn, lv_image_dsc_t *dsc, int w, int h, bool (*ink_at)(int x, int y, int unit))
{
    const bool luma = lv_display_get_color_format(tn->display) == LV_COLOR_FORMAT_L8;
    const int bytes = luma ? 1 : 2;
    uint8_t *px = malloc((size_t)w * h * bytes);
    if (!px) return NULL;
    const uint16_t ink = lv_color_to_u16(tn->theme.text), paper = lv_color_to_u16(tn->theme.card);
    const uint8_t ink_l = lv_color_luminance(tn->theme.text), paper_l = lv_color_luminance(tn->theme.card);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const bool on = ink_at(x, y, tn->theme.unit);
            if (luma) px[y * w + x] = on ? ink_l : paper_l;
            else memcpy(px + (size_t)(y * w + x) * 2, on ? &ink : &paper, 2);
        }
    }
    memset(dsc, 0, sizeof *dsc);
    dsc->header.magic = LV_IMAGE_HEADER_MAGIC;
    dsc->header.cf = luma ? LV_COLOR_FORMAT_L8 : LV_COLOR_FORMAT_RGB565;
    dsc->header.w = (uint32_t)w;
    dsc->header.h = (uint32_t)h;
    dsc->header.stride = (uint32_t)(w * bytes);
    dsc->data = px;
    dsc->data_size = (uint32_t)(w * h * bytes);
    return px;
}

static bool checker_at(int x, int y, int unit) { return ((x / unit) + (y / unit)) % 2 == 0; }
static bool stripe_at(int x, int y, int unit) { (void)x; return (y / unit) % 2 == 0; }

/* ---- rest ------------------------------------------------------------------
 *
 * "rest" on the scene: a lit glass nobody has touched for a while goes dim, and
 * darker at night. {"after": seconds, "level": percent, "off_after": seconds,
 * "wake": key, "night": {"from": "22:00", "to": "07:00", "level", "after",
 * "off_after", "awake"}}. A touch wakes it, and that touch does nothing else:
 * a finger that finds the glass in the dark does not also turn a lamp on.
 * While the value under "wake" is on (somebody is in the room) it stays awake.
 * Paper does not rest; it has no light to save.
 *
 * What a resting glass shows: "page": id, or "pages": [ids] turned every
 * "every" seconds (30), in "rest" or in its "night". The page that was up
 * comes back at a touch. "night" may also say "bind": key, and is then the
 * night while that value is on, whatever the clock says. "switch": key is the
 * house's own switch for the glass: while its value is off the glass is dark,
 * and a touch lights it for a moment. "now": key rests the glass at once while
 * its value is on. "shift": true moves the whole page a pixel or two every
 * minute, so nothing burns into a glass that stays lit. */
static void veil_opa(void *o, int32_t v) { lv_obj_set_style_bg_opa(o, (lv_opa_t)v, 0); }
static void rest_tick(lv_timer_t *timer);
static void pull_tick(lv_timer_t *timer);
static void veil_touched(lv_event_t *e) { rest_tick(((tn_t *)lv_event_get_user_data(e))->rest_timer); }

/* The light as it stands this moment, on its way from one level to the next:
 * a host with a backlight is told each step, and one without has the veil
 * darkened to match, so both fade and neither jumps. */
static void rest_light(void *var, int32_t v)
{
    tn_t *tn = var;
    if (v == tn->rest_shown) return;
    tn->rest_shown = v;
    v = v * tn->light / 100;   /* under what a hand has set on the screen's sheet */
    if (tn->host.brightness) tn->host.brightness(v, tn->host.ctx);
    else if (tn->veil) veil_opa(tn->veil, (100 - v) * 255 / 100);
}

static void rest_fade(tn_t *tn, int from, int to, uint32_t ms)
{
    lv_anim_delete(tn, rest_light);
    tn->rest_shown = -1;   /* whatever it was: the first step is told */
    rest_light(tn, from);
    if (from == to) return;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, tn);
    lv_anim_set_exec_cb(&a, rest_light);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, ms);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

static void veil_make(tn_t *tn)
{
    if (!tn->veil) {
        tn->veil = lv_obj_create(lv_display_get_layer_top(tn->display));
        lv_obj_remove_style_all(tn->veil);
        lv_obj_remove_flag(tn->veil, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(tn->veil, lv_pct(100), lv_pct(100));
        lv_obj_set_style_bg_color(tn->veil, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(tn->veil, LV_OPA_TRANSP, 0);
        lv_obj_add_event_cb(tn->veil, veil_touched, LV_EVENT_PRESSED, tn);
    }
    lv_obj_move_foreground(tn->veil);
}

static void rest_set(tn_t *tn, int level)
{
    if (level < 0) level = 0;
    if (level > 100) level = 100;
    if (level == tn->rest_level) return;
    const bool waking = level > tn->rest_level;
    const int from = tn->rest_shown >= 0 && tn->rest_shown <= 100 ? tn->rest_shown : (tn->rest_level > 100 ? 100 : tn->rest_level);
    tn->rest_level = level;
    veil_make(tn);
    /* While it rests the veil takes the touch that wakes it: rest_tick says
     * when that is. A glass that is only dim, as an awake one is at night,
     * still answers a touch. */
    rest_fade(tn, from, level, waking ? 180 : 900);
}

/* One of a screen's panels has taken another's place (its timetable, or a
 * hand): the glass comes up from dark over a moment, so the change reads as
 * a change and not as a page that jumped. A save of the panel that is up
 * changes nothing here. */
static void rest_rise(tn_t *tn)
{
    if (tn->theme.ink || tn->rest_level <= 0 || tn->rest_level > 100) return;
    if (!tn->host.brightness && !tn->veil) {
        const int level = tn->rest_level;
        tn->rest_level = 101;
        rest_set(tn, level);   /* makes the veil */
    }
    rest_fade(tn, 0, tn->rest_level, 420);
}

static int clock_minutes(const char *s)
{
    int h = 0, m = 0;
    return s && sscanf(s, "%d:%d", &h, &m) >= 1 ? h * 60 + m : -1;
}

static bool is_night(tn_t *tn, const cJSON *night)
{
    const int from = clock_minutes(tn_str(night, "from", NULL)), to = clock_minutes(tn_str(night, "to", NULL));
    if (from < 0 || to < 0 || from == to) return false;
    struct tm now;
    if (tn->host.local_time) {
        if (!tn->host.local_time(&now, tn->host.ctx)) return false;
    } else {
        time_t t = time(NULL);
        struct tm *lt = localtime(&t);
        if (!lt) return false;
        now = *lt;
    }
    const int at = now.tm_hour * 60 + now.tm_min;
    return from < to ? (at >= from && at < to) : (at >= from || at < to);
}

static bool rest_on(const cJSON *v)
{
    return cJSON_IsTrue(v) || (cJSON_IsNumber(v) && v->valuedouble != 0) ||
           (cJSON_IsString(v) && (strcmp(v->valuestring, "on") == 0 || strcmp(v->valuestring, "home") == 0 || strcmp(v->valuestring, "true") == 0));
}

static int page_by_id(const tn_t *tn, const char *id)
{
    int index = 0;
    const cJSON *p;
    if (!id) return -1;
    cJSON_ArrayForEach(p, pages(tn)) {
        if (strcmp(tn_str(p, "id", ""), id) == 0) return index;
        index++;
    }
    return -1;
}

/* The page a resting glass shows, as `from` (the rest, or its night) says, or -1. */
static int rest_page(const tn_t *tn, const cJSON *from)
{
    const cJSON *several = cJSON_GetObjectItemCaseSensitive(from, "pages");
    const int n = cJSON_IsArray(several) ? cJSON_GetArraySize(several) : 0;
    if (n > 0) {
        double every = tn_num(from, "every", 30);
        if (every < 2) every = 2;
        const cJSON *id = cJSON_GetArrayItem(several, (int)((lv_tick_get() / (uint32_t)(every * 1000)) % (uint32_t)n));
        return cJSON_IsString(id) ? page_by_id(tn, id->valuestring) : -1;
    }
    return page_by_id(tn, tn_str(from, "page", NULL));
}

/* ---- The screen's own sheet ---------------------------------------------- */

/* A lit glass has a sheet of its own, pulled down from the top edge: which of
 * the screen's panels is up (the scene's "_panels", which the server sets),
 * how bright the glass is, how firm a touch is taken and whether the ring
 * where it lands shows, and what the host says of itself (the value
 * "_sys": an object of names and words, such as its network and firmware).
 * It is the screen's, not the scene's: it looks the same over every page,
 * dark over a dark scene and light over a light one. A choice is sent as an action: "_panel" with
 * the panel's id, "_light" with the level, "_touch" with "light", "normal" or
 * "firm", "_touch_ring" with true or false. A host that can start again has
 * a key for it at the head, which goes to the host, not the house
 * (tn_host_t's restart). `"sheet": false` on a scene: none. */
/* Tesserae's own colours, as its pages have them, dark or light as the scene
 * under it is: warm ink and paper, and the mark's red for what is chosen. */
typedef struct { uint32_t ground, card, key, down, text, muted, handle; } sheet_look_t;
static const sheet_look_t SHEET_DARK = {0x141310, 0x232019, 0x34302A, 0x4A453C, 0xF1EEE4, 0x807C70, 0x4A453C};
static const sheet_look_t SHEET_LIGHT = {0xE7E4DC, 0xF7F5F0, 0xE1DDD2, 0xCFCABD, 0x1B1A16, 0x837F73, 0xB9B4A6};
static const sheet_look_t *s_sheet = &SHEET_DARK;
#define SHEET_GROUND (s_sheet->ground)
#define SHEET_CARD   (s_sheet->card)
#define SHEET_KEY    (s_sheet->key)
#define SHEET_TEXT   (s_sheet->text)
#define SHEET_MUTED  (s_sheet->muted)
#define SHEET_RED    0xD0493C
#define SHEET_ON_RED 0xFFFDF8

static void light_tell(tn_t *tn)
{
    const int rest = tn->rest_shown >= 0 && tn->rest_shown <= 100 ? tn->rest_shown : 100;
    const int v = rest * tn->light / 100;
    if (tn->host.brightness) { tn->host.brightness(v, tn->host.ctx); return; }
    veil_make(tn);
    veil_opa(tn->veil, (100 - v) * 255 / 100);
}

/* ---- The sheet straight onto the glass ----------------------------------------
 * Where the host writes to the glass itself (glass_rows) and keeps the page in
 * its display buffer, each step of the sheet's slide is written to the glass
 * here: its picture where it now is, and the dimmed page where it was. LVGL's
 * refresh waits while it slides. Drawing a step was the dimmed page and the
 * sheet over the whole of where the sheet moved, then a copy of that onto the
 * glass: three passes through memory where this is one, on a chip whose
 * memory is what it waits on (the D1001: 2 MB copied in PSRAM is 30 ms). When
 * it is over, LVGL's buffer is given what the glass shows, and nothing is drawn. */

static void glass_put(tn_t *tn, const lv_draw_buf_t *pic, int32_t from_x, int32_t from_y, int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (w <= 0 || h <= 0) return;
    const uint16_t *px = (const uint16_t *)(pic->data + (size_t)from_y * pic->header.stride) + from_x;
    tn->host.glass_rows(x, y, w, h, px, (int32_t)(pic->header.stride / 2), tn->host.ctx);
}

/* The same into the display's buffer, which then holds what the glass shows. */
static void buffer_put(tn_t *tn, const lv_draw_buf_t *pic, int32_t from_x, int32_t from_y, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_draw_buf_t *held = lv_display_get_buf_active(tn->display);
    if (!held || !held->data) return;
    for (int32_t r = 0; r < h; r++)
        memcpy(held->data + (size_t)(y + r) * held->header.stride + (size_t)x * 2,
               pic->data + (size_t)(from_y + r) * pic->header.stride + (size_t)from_x * 2, (size_t)w * 2);
}

void tn_sheet_straight(tn_t *tn, bool on) { if (tn) tn->sheet_lvgl = !on; }

static bool sheet_direct_ok(tn_t *tn)
{
    return !tn->sheet_lvgl && tn->host.glass_rows && tn->page_kept && nothing_over_pages(tn);
}


static void mark_opa(void *obj, int32_t v);
static void direct_begin(tn_t *tn, lv_obj_t *over)
{
    tn_glass_let_go(tn);   /* a camera writing to the glass would write over the sheet */
    if (tn->mark) {   /* the ring would stand still over what slides: it goes now, not as it fades */
        lv_anim_delete(tn->mark, mark_opa);
        lv_obj_add_flag(tn->mark, LV_OBJ_FLAG_HIDDEN);
    }
    tn->sheet_sliding = over;
    lv_timer_pause(lv_display_get_refr_timer(tn->display));
}

/* LVGL resumes its refresh whenever it is asked to draw something (each
 * change asks): while the sheet slides straight on, it waits again. What was
 * asked is kept, and noted where it is a change to the page under the sheet. */
static void refr_held(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    if (tn->sheet_sliding) lv_timer_pause(lv_display_get_refr_timer(tn->display));
}

/* The slide is over, or went. What LVGL was asked to draw meanwhile was the
 * sheet's own, over the page: let go. `resync`: the buffer does not hold what
 * the glass shows, and all of it is drawn again. */
static void direct_end(tn_t *tn, bool resync)
{
    if (!tn->sheet_sliding) return;
    if (tn->slide_by_host) {   /* before LVGL draws again: what it draws goes where the glass is now */
        tn->slide_by_host = false;
        tn->host.slide_end(tn->host.ctx);
    }
    tn->sheet_sliding = NULL;
    tn->sheet_dim = NULL;
    tn->display->inv_p = 0;
    lv_timer_resume(lv_display_get_refr_timer(tn->display));
    if (resync) lv_obj_invalidate(lv_display_get_screen_active(tn->display));
}

static void sheet_put(tn_t *tn, lv_obj_t *ghost, int32_t from, int32_t to)
{
    const lv_draw_buf_t *shot = lv_image_get_src(ghost), *dim = tn->sheet_dim;
    if (!shot || !dim) return;
    const int32_t W = lv_display_get_horizontal_resolution(tn->display), H = lv_display_get_vertical_resolution(tn->display);
    const lv_area_t at = tn->sheet_at;
    const int32_t w = lv_area_get_width(&at), h = lv_area_get_height(&at);
    /* The rows it has on the glass now, and had: [n1, n2], [o1, o2], either empty. */
    const int32_t n1 = LV_MAX(at.y1 + to, 0), n2 = LV_MIN(at.y1 + to + h - 1, H - 1);
    const int32_t o1 = LV_MAX(at.y1 + from, 0), o2 = LV_MIN(at.y1 + from + h - 1, H - 1);
    if (tn->sheet_first) {
        tn->sheet_first = false;
        if (n2 < n1) glass_put(tn, dim, 0, 0, 0, 0, W, H);
        else {
            glass_put(tn, dim, 0, 0, 0, 0, W, n1);
            glass_put(tn, dim, 0, n2 + 1, 0, n2 + 1, W, H - 1 - n2);
            glass_put(tn, dim, 0, n1, 0, n1, at.x1, n2 - n1 + 1);
            glass_put(tn, dim, at.x2 + 1, n1, at.x2 + 1, n1, W - 1 - at.x2, n2 - n1 + 1);
        }
    } else if (o2 >= o1) {
        /* Where it was and is not. */
        int32_t v1 = o1, v2 = o2;
        if (n2 >= n1) {
            if (to < from) v1 = LV_MAX(n2 + 1, o1);
            else v2 = LV_MIN(n1 - 1, o2);
        }
        if (v2 >= v1) glass_put(tn, dim, at.x1, v1, at.x1, v1, w, v2 - v1 + 1);
    }
    if (n2 >= n1) glass_put(tn, shot, 0, n1 - (at.y1 + to), at.x1, n1, w, n2 - n1 + 1);
}

static void sheet_gone(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    if (tn->sheet_sliding == lv_event_get_target(e)) direct_end(tn, true);
    if (lv_event_get_target(e) != tn->sheet) return;
    tn->sheet = NULL;
    if (tn->sheet_page) { lv_draw_buf_destroy(tn->sheet_page); tn->sheet_page = NULL; }
}

/* The sheet itself among the pictures that may lie with it. */
static lv_obj_t *sheet_card(lv_obj_t *over)
{
    for (uint32_t i = 0; i < lv_obj_get_child_count(over); i++) {
        lv_obj_t *child = lv_obj_get_child(over, (int32_t)i);
        if (!lv_obj_check_type(child, &lv_image_class)) return child;
    }
    return NULL;
}

static void sheet_slide(void *o, int32_t v) { own_move(o, v, true); }

static void sheet_slide_direct(void *o, int32_t v)
{
    lv_obj_t *ghost = o;
    tn_t *tn = lv_obj_get_user_data(ghost);
    const int32_t from = tn->sheet_v;
    sheet_slide(o, v);   /* where LVGL has it, for when it draws again */
    tn->sheet_v = v;
    if (!tn->sheet_sliding) return;
    sheet_put(tn, ghost, from, v);
}

/* The sheet slides as a picture of itself over a picture of the page, dimmed
 * as the page behind the sheet is. Both are taken once, and each step draws
 * the two pictures where the sheet was and is, nothing of the page. The
 * dimming does not fade: it is there from the first step to the last. */
/* The picture at rest is the sheet to the pixel, drawn on the page's dimmed
 * picture as it would be: so the sheet takes its place with nothing drawn
 * again. The dimmed picture of the page stays under it, opaque, so the page
 * is not drawn under a see-through veil either; what changes on the page
 * shows when the sheet goes. */
static void sheet_settle(lv_timer_t *timer)
{
    tn_t *tn = lv_timer_get_user_data(timer);
    lv_obj_t *over = tn->sheet, *card = over ? sheet_card(over) : NULL, *ghost = NULL, *page = NULL;
    if (!card) return;
    for (uint32_t i = 0; i < lv_obj_get_child_count(over); i++) {
        lv_obj_t *child = lv_obj_get_child(over, (int32_t)i);
        if (child == card) continue;
        if (lv_obj_get_user_data(child) == tn) ghost = child; else page = child;
    }
    if (!ghost) return;
    lv_display_enable_invalidation(tn->display, false);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_HIDDEN);
    lv_obj_delete(ghost);
    if (page) lv_obj_move_to_index(page, 0);
    lv_obj_update_layout(over);   /* placed now, while nothing is drawn for it */
    lv_display_enable_invalidation(tn->display, true);
}

/* A sheet that went away: its last picture has been drawn. */
static void closing_gone(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    if (tn->sheet_sliding == lv_event_get_target(e)) direct_end(tn, true);
    if (tn->closing_over == lv_event_get_target(e)) tn->closing_over = NULL;
}

static void sheet_gone_quietly(lv_timer_t *timer)
{
    tn_t *tn = lv_timer_get_user_data(timer);
    tn->quiet_timer = NULL;
    if (!tn->closing_over) return;   /* gone with its page already */
    quiet_delete(tn, tn->closing_over);
}

static void sheet_slid(lv_anim_t *a)
{
    lv_obj_t *ghost = a->var, *over = lv_obj_get_parent(ghost);
    tn_t *tn = lv_obj_get_user_data(ghost);
    if (tn->sheet != over) {   /* it was going away */
        lv_draw_buf_t *page = tn->closing_page;
        tn->closing_page = NULL;
        if (tn->sheet_sliding == over) {
            /* The page as it is, undimmed, straight onto the glass and into
             * the buffer; then the sheet goes with nothing drawn but what
             * changed on the page under it. */
            const bool whole = whole_picture(tn, page) && tn->watching;
            if (whole) {
                const int32_t W = lv_display_get_horizontal_resolution(tn->display), H = lv_display_get_vertical_resolution(tn->display);
                glass_put(tn, page, 0, 0, 0, 0, W, H);
                buffer_put(tn, page, 0, 0, 0, 0, W, H);
            }
            direct_end(tn, !whole);
            if (page) lv_draw_buf_destroy(page);
            lv_display_enable_invalidation(tn->display, false);
            lv_obj_delete(over);
            lv_display_enable_invalidation(tn->display, true);
            if (whole) stale_draw(tn);
            else tn->watching = false;
            return;
        }
        if (!page || !tn->page_kept || !tn->watching) {
            if (page) lv_draw_buf_destroy(page);
            lv_obj_delete(over);
            return;
        }
        /* The page as it is, undimmed, over all of it for one picture; then
         * it and the sheet go without the page being drawn again. */
        s_own++;
        lv_obj_t *last = shot_show(over, page);
        lv_obj_set_pos(last, 0, 0);
        lv_obj_update_layout(lv_obj_get_screen(over));
        s_own--;
        if (tn->quiet_timer) lv_timer_delete(tn->quiet_timer);
        tn->quiet_timer = lv_timer_create(sheet_gone_quietly, 2 * LV_DEF_REFR_PERIOD, tn);
        lv_timer_set_repeat_count(tn->quiet_timer, 1);
        return;
    }
    if (tn->sheet_sliding == over) {
        /* The glass shows the sheet at rest on the dimmed page: so does the buffer now. */
        const lv_draw_buf_t *dim = tn->sheet_dim, *shot = lv_image_get_src(ghost);
        if (dim && shot) {
            buffer_put(tn, dim, 0, 0, 0, 0, lv_display_get_horizontal_resolution(tn->display), lv_display_get_vertical_resolution(tn->display));
            buffer_put(tn, shot, 0, 0, tn->sheet_at.x1, tn->sheet_at.y1, lv_area_get_width(&tn->sheet_at), lv_area_get_height(&tn->sheet_at));
        }
        direct_end(tn, !dim || !shot);
    }
    /* Its last step is drawn on the next picture; the sheet takes its place after that. */
    lv_timer_t *t = lv_timer_create(sheet_settle, 2 * LV_DEF_REFR_PERIOD, tn);
    lv_timer_set_repeat_count(t, 1);
}

/* The sheet drawn once straight onto the dimmed page where it comes to rest,
 * in the glass's own format: what slides is then opaque, each step a copy.
 * Only the part of it on the glass. Its rounded corners carry the page from
 * where the sheet rests, which while it moves is a few pixels of dimmed page
 * a little out of place. NULL when there is no memory for it. */
static lv_draw_buf_t *sheet_on_page(tn_t *tn, lv_obj_t *card, const lv_draw_buf_t *page, lv_area_t *at)
{
    lv_area_t area, glass = {0, 0, (int32_t)page->header.w - 1, (int32_t)page->header.h - 1};
    lv_obj_get_coords(card, &area);
    const int32_t ext = lv_obj_get_ext_draw_size(card);
    lv_area_increase(&area, ext, ext);
    if (!lv_area_intersect(&area, &area, &glass)) return NULL;
    const int32_t w = lv_area_get_width(&area), h = lv_area_get_height(&area);
    lv_draw_buf_t *buf = lv_draw_buf_create((uint32_t)w, (uint32_t)h, LV_COLOR_FORMAT_RGB565, 0);
    if (!buf) return NULL;
    for (int32_t y = 0; y < h; y++)
        memcpy(buf->data + (size_t)y * buf->header.stride,
               page->data + (size_t)(area.y1 + y) * page->header.stride + (size_t)area.x1 * 2, (size_t)w * 2);
    /* As lv_snapshot draws, but onto what is there rather than onto nothing. */
    lv_layer_t layer;
    lv_layer_init(&layer);
    layer.draw_buf = buf;
    layer.buf_area = area;
    layer.color_format = LV_COLOR_FORMAT_RGB565;
    layer._clip_area = area;
    layer.phy_clip_area = area;
    lv_display_t *was = lv_refr_get_disp_refreshing();
    lv_layer_t *head = tn->display->layer_head;
    tn->display->layer_head = &layer;
    lv_refr_set_disp_refreshing(tn->display);
    lv_obj_redraw(&layer, card);
    while (layer.draw_task_head) {
        lv_draw_dispatch_wait_for_request();
        lv_draw_dispatch();
    }
    tn->display->layer_head = head;
    lv_refr_set_disp_refreshing(was);
    *at = area;
    return buf;
}

/* `page`: a picture of the page as it is without the sheet, taken by the
 * caller, which this keeps. False when the pictures could not be made. */
static bool sheet_slide_pictures(tn_t *tn, lv_obj_t *over, lv_draw_buf_t *page, bool down)
{
    lv_obj_t *card = sheet_card(over);
    lv_obj_update_layout(over);
    if (!page) return false;
    /* Half as bright, as under the sheet: a copy, the page itself is kept. */
    lv_draw_buf_t *dim = lv_draw_buf_create(page->header.w, page->header.h, LV_COLOR_FORMAT_RGB565, 0);
    if (!dim) return false;
    for (uint32_t y = 0; y < page->header.h; y++) {
        const uint16_t *from = (const uint16_t *)(page->data + (size_t)y * page->header.stride);
        uint16_t *px = (uint16_t *)(dim->data + (size_t)y * dim->header.stride);
        for (uint32_t x = 0; x < page->header.w; x++) px[x] = (uint16_t)((from[x] >> 1) & 0x7BEF);
    }
    lv_area_t at;
    lv_draw_buf_t *shot = sheet_on_page(tn, card, dim, &at);
    if (!shot) {
        lv_draw_buf_destroy(dim);
        return false;
    }
    const int32_t tall = lv_area_get_height(&at);
    lv_obj_add_flag(card, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_opa(over, LV_OPA_TRANSP, 0);
    shot_show(over, dim);
    lv_obj_t *ghost = shot_show(over, shot);
    lv_obj_add_flag(ghost, LV_OBJ_FLAG_CLICKABLE);   /* a tap on it before the sheet is in its place is nobody's */
    lv_obj_set_pos(ghost, at.x1, at.y1);
    lv_obj_set_user_data(ghost, tn);
    lv_obj_set_style_translate_y(ghost, down ? -tall : 0, 0);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, ghost);
    const bool direct = sheet_direct_ok(tn);
    lv_anim_set_exec_cb(&a, direct ? sheet_slide_direct : sheet_slide);
    if (direct) {
        tn->sheet_dim = dim;
        tn->sheet_at = at;
        tn->sheet_v = down ? -tall : 0;
        tn->sheet_first = down;   /* going away, the glass shows the sheet on the dimmed page already */
        direct_begin(tn, over);
    }
    lv_anim_set_values(&a, down ? -tall : 0, down ? 0 : -tall);
    lv_anim_set_duration(&a, down ? 240 : 180);
    lv_anim_set_path_cb(&a, down ? lv_anim_path_ease_out : lv_anim_path_ease_in);
    lv_anim_set_completed_cb(&a, sheet_slid);
    lv_anim_start(&a);
    return true;
}

static void sheet_close(tn_t *tn, bool animate)
{
    lv_obj_t *over = tn->sheet;
    if (!over) return;
    tn->sheet = NULL;
    lv_draw_buf_t *page = tn->sheet_page;   /* the page as it was when the sheet came down */
    tn->sheet_page = NULL;
    if (tn->closing_page) { lv_draw_buf_destroy(tn->closing_page); tn->closing_page = NULL; }
    lv_obj_t *card = sheet_card(over);
    if (!animate || !tn->theme.motion || !card || lv_obj_has_flag(card, LV_OBJ_FLAG_HIDDEN)) {
        if (page) lv_draw_buf_destroy(page);
        tn->watching = false;
        lv_obj_delete(over);
        return;
    }
    /* What the sheet does to itself from here on is not a change to the page. */
    s_own++;
    lv_obj_remove_flag(over, LV_OBJ_FLAG_CLICKABLE);
    if (!page) {
        /* The page as it is under the sheet: the sheet is out of the way while it is taken. */
        lv_obj_add_flag(over, LV_OBJ_FLAG_HIDDEN);
        page = lv_snapshot_take(lv_obj_get_screen(over), LV_COLOR_FORMAT_RGB565);
        lv_obj_remove_flag(over, LV_OBJ_FLAG_HIDDEN);
    }
    const bool slides = sheet_slide_pictures(tn, over, page, false);
    lv_obj_update_layout(lv_obj_get_screen(over));   /* now, not on the next picture, where it would look like a change */
    s_own--;
    if (!slides) {
        if (page) lv_draw_buf_destroy(page);
        tn->watching = false;
        lv_obj_delete(over);
        return;
    }
    tn->closing_page = page;   /* for the last picture, when it has slid away (sheet_slid) */
    tn->closing_over = over;   /* and it goes with the page, if that goes first */
    lv_obj_add_event_cb(over, closing_gone, LV_EVENT_DELETE, tn);
}

static void sheet_away(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    if (lv_event_get_code(e) == LV_EVENT_GESTURE) {
        if (lv_indev_get_gesture_dir(lv_indev_active()) != LV_DIR_TOP) return;
        lv_indev_wait_release(lv_indev_active());
    } else if (lv_event_get_target(e) != lv_event_get_current_target(e)) return;   /* a tap on the sheet itself */
    sheet_close(tn, true);
}

/* Where the finger came down on a panel's key. A finger that has gone
 * further than the touch's scroll limit before it lifts was dragging, not
 * tapping: a key held fast under it (LVGL's press lock) would otherwise be
 * chosen wherever it lifted, as it is in rows that do not scroll. */
static lv_point_t s_panel_down;

static void sheet_panel(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    lv_indev_t *indev = lv_indev_active();
    lv_point_t at = {0, 0};
    if (indev) lv_indev_get_point(indev, &at);
    if (lv_event_get_code(e) == LV_EVENT_PRESSED) { s_panel_down = at; return; }
    const int32_t limit = indev ? indev->scroll_limit : 10;
    if (indev && (LV_ABS(at.x - s_panel_down.x) > limit || LV_ABS(at.y - s_panel_down.y) > limit)) return;
    const char *id = lv_obj_get_user_data(lv_event_get_current_target(e));
    char value[40];
    if (!id || !id[0]) return;
    snprintf(value, sizeof value, "\"%s\"", id);
    sheet_close(tn, true);
    if (strcmp(id, tn->panel) != 0) tn_emit(tn, "_panel", value);
}

static void sheet_light(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    lv_obj_t *bar = lv_event_get_current_target(e);
    lv_indev_t *indev = lv_indev_active();
    if (!indev) return;
    lv_point_t at;
    lv_indev_get_point(indev, &at);
    lv_area_t a;
    lv_obj_get_coords(bar, &a);
    int v = 10 + (int)((int64_t)(at.x - a.x1) * 90 / LV_MAX(a.x2 - a.x1, 1));
    v = LV_CLAMP(10, (v + 2) / 5 * 5, 100);
    if (v != tn->light) {
        tn->light = v;
        lv_bar_set_value(bar, v, LV_ANIM_OFF);
        lv_obj_t *words = lv_obj_get_user_data(bar);
        if (words) lv_label_set_text_fmt(words, "%d%%", v);
        light_tell(tn);
    }
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) {
        char value[8];
        snprintf(value, sizeof value, "%d", tn->light);
        tn_emit(tn, "_light", value);
    }
}

/* ---- how firm a touch is taken, and the ring where it lands ------------------
 *
 * The sheet's "Touch": how far a finger goes before it scrolls or swipes and
 * does not tap, and how long it stays before it holds. Normal is the finger as
 * the host made it, untouched: LVGL's own, 10 px to scroll, 50 px to swipe and
 * 400 ms to hold. Light is three fifths of the distances and three quarters of
 * the time (6 px, 30 px, 300 ms): a light or quick finger is still read as
 * moving, and a hold is still well past a tap. Firm is eight fifths and seven
 * quarters (16 px, 80 px, 700 ms): a finger that shakes on a tap, or rests a
 * moment, is still a tap. The renderer's own distances (the pull that brings
 * the sheet, a finger reading along a graph) go by the same share. Paper is
 * left as it is: it has no sheet to set it on. */
static const struct { int reach, hold; } TOUCH_FEEL[] = {
    [TN_TOUCH_NORMAL] = {100, 100},
    [TN_TOUCH_LIGHT] = {60, 75},
    [TN_TOUCH_FIRM] = {160, 175},
};
static const char *const TOUCH_NAMES[] = {[TN_TOUCH_NORMAL] = "normal", [TN_TOUCH_LIGHT] = "light", [TN_TOUCH_FIRM] = "firm"};

int32_t tn_touch_reach(const tn_t *tn, int32_t px)
{
    return tn->theme.ink ? px : px * TOUCH_FEEL[tn->touch].reach / 100;
}

static lv_indev_t *pull_finger(tn_t *tn);

/* The finger as the level says, from its own settings: with Normal they are
 * what they were. */
static void touch_apply(tn_t *tn)
{
    lv_indev_t *indev = tn->theme.ink ? NULL : pull_finger(tn);
    if (!indev) return;
    if (indev != tn->touch_indev) {
        tn->touch_indev = indev;
        tn->touch_scroll = indev->scroll_limit;
        tn->touch_gesture = indev->gesture_limit;
        tn->touch_hold = indev->long_press_time;
    }
    const int reach = TOUCH_FEEL[tn->touch].reach, hold = TOUCH_FEEL[tn->touch].hold;
    lv_indev_set_scroll_limit(indev, (uint8_t)LV_CLAMP(1, tn->touch_scroll * reach / 100, 255));
    indev->gesture_limit = (uint8_t)LV_CLAMP(1, tn->touch_gesture * reach / 100, 255);
    lv_indev_set_long_press_time(indev, (uint16_t)LV_CLAMP(1, (int32_t)tn->touch_hold * hold / 100, 65535));
}

/* The ring where the glass is touched shows while either wants it: the host
 * or its server's Demo (tn_touch_mark, the value "_touch_mark"), or a hand on
 * the sheet (the scene's "touch_ring"). Each turns off only its own. */
static void mark_show(tn_t *tn, bool on);
static void mark_want(tn_t *tn) { mark_show(tn, tn->mark_host || tn->mark_own); }

/* The three keys of the level, the one chosen in red. */
static void touch_keys_paint(lv_obj_t *keys, int touch)
{
    for (uint32_t i = 0; i < lv_obj_get_child_count(keys); i++) {
        lv_obj_t *key = lv_obj_get_child(keys, (int32_t)i);
        const bool on = (int)(intptr_t)lv_obj_get_user_data(key) - 1 == touch;
        lv_obj_set_style_bg_color(key, lv_color_hex(on ? SHEET_RED : SHEET_KEY), 0);
        lv_obj_t *word = lv_obj_get_child(key, 0);
        if (word) lv_obj_set_style_text_color(word, lv_color_hex(on ? SHEET_ON_RED : SHEET_TEXT), 0);
    }
}

static void sheet_touch(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    lv_obj_t *key = lv_event_get_current_target(e);
    const int level = (int)(intptr_t)lv_obj_get_user_data(key) - 1;
    if (level < TN_TOUCH_NORMAL || level > TN_TOUCH_FIRM || level == tn->touch) return;
    tn->touch = level;
    touch_apply(tn);
    touch_keys_paint(lv_obj_get_parent(key), level);
    char value[12];
    snprintf(value, sizeof value, "\"%s\"", TOUCH_NAMES[level]);
    tn_emit(tn, "_touch", value);
}

/* The switch: a track, red when on, with its knob at the end it is at. */
static void ring_paint(lv_obj_t *track, bool on)
{
    lv_obj_set_style_bg_color(track, lv_color_hex(on ? SHEET_RED : SHEET_KEY), 0);
    lv_obj_t *knob = lv_obj_get_child(track, 0);
    if (!knob) return;
    lv_obj_set_style_bg_color(knob, lv_color_hex(on ? SHEET_ON_RED : SHEET_MUTED), 0);
    const int32_t inset = (lv_obj_get_style_height(track, 0) - lv_obj_get_style_height(knob, 0)) / 2;
    lv_obj_align(knob, on ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID, on ? -inset : inset, 0);
}

static void sheet_ring(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    tn->mark_own = !tn->mark_own;
    mark_want(tn);
    ring_paint(lv_obj_get_user_data(lv_event_get_current_target(e)), tn->mark_own);
    tn_emit(tn, "_touch_ring", tn->mark_own ? "true" : "false");
}

/* Start the host again, from a key at the head of the sheet (only where the
 * host can: tn_host_t's restart). The first tap only asks: the key goes red
 * and says to tap it again, and goes back by itself when it is left. The
 * second tap starts the host again. A touch by mistake does not. The key's
 * user data is the timer that takes the asking back, while it asks. */
#define RESTART_ASKS_MS 4000

static void restart_paint(lv_obj_t *key, const char *word, bool asking)
{
    lv_obj_set_style_bg_color(key, lv_color_hex(asking ? SHEET_RED : SHEET_KEY), 0);
    const uint32_t n = lv_obj_get_child_count(key);
    for (uint32_t i = 0; i < n; i++)
        lv_obj_set_style_text_color(lv_obj_get_child(key, (int32_t)i), lv_color_hex(asking ? SHEET_ON_RED : SHEET_TEXT), 0);
    if (n) lv_label_set_text(lv_obj_get_child(key, (int32_t)n - 1), word);
}

static void restart_unask(lv_timer_t *timer)
{
    lv_obj_t *key = lv_timer_get_user_data(timer);
    lv_obj_set_user_data(key, NULL);
    lv_timer_delete(timer);
    restart_paint(key, "Restart", false);
}

static void restart_gone(lv_event_t *e)
{
    lv_timer_t *asking = lv_obj_get_user_data(lv_event_get_current_target(e));
    if (asking) lv_timer_delete(asking);
}

static void sheet_restart(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    lv_obj_t *key = lv_event_get_current_target(e);
    lv_timer_t *asking = lv_obj_get_user_data(key);
    if (!asking) {
        lv_obj_set_user_data(key, lv_timer_create(restart_unask, RESTART_ASKS_MS, key));
        restart_paint(key, "Tap again to restart", true);
        return;
    }
    lv_timer_delete(asking);
    lv_obj_set_user_data(key, NULL);
    lv_obj_remove_flag(key, LV_OBJ_FLAG_CLICKABLE);
    restart_paint(key, "Restarting", true);
    if (tn->host.restart) tn->host.restart(tn->host.ctx);
}

static lv_obj_t *sheet_box(lv_obj_t *parent, uint32_t fill, int32_t radius)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE | LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_style_bg_color(o, lv_color_hex(fill), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    return o;
}

static lv_obj_t *sheet_words(tn_t *tn, lv_obj_t *parent, const char *text, int face, int32_t size, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font_get(tn, face, tn_px(tn, size)), 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    return l;
}

/* By translation, carried out at once inside the bracket: the sheet's own
 * words rolling are no change to the page under it (s_own). */
static void sheet_roll(void *o, int32_t v) { own_move(o, v, true); }

static void sheet_said(tn_t *tn, lv_obj_t *said, bool thanks);

#define CREDITS_READ_MS 6000
static void credits_wait(void *o, int32_t v) { (void)o; (void)v; }

/* The credits have gone by: the card the names were on (the names' window's
 * parent) says the host's words again. */
static void credits_over(lv_anim_t *a)
{
    tn_t *tn = lv_anim_get_user_data(a);
    lv_obj_t *window = lv_obj_get_parent(a->var), *said = window ? lv_obj_get_parent(window) : NULL;
    if (tn && said) sheet_said(tn, said, false);
}

/* The card at the sheet's foot: what the host says of itself, or the credits,
 * the names of those who made Tesserae going by, as the credits of a film do. */
static void sheet_said(tn_t *tn, lv_obj_t *said, bool thanks)
{
    const int32_t was = lv_obj_get_height(said);
    lv_obj_clean(said);
    lv_obj_set_user_data(said, thanks ? said : NULL);
    lv_obj_remove_flag(said, LV_OBJ_FLAG_HIDDEN);
    const cJSON *credits = cJSON_GetObjectItemCaseSensitive(tn->scene, "_credits"), *line;
    if (thanks && cJSON_IsArray(credits)) {
        const int32_t tall = LV_MAX(was, tn_px(tn, 96));
        lv_obj_set_flex_flow(said, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_height(said, tall);
        lv_obj_t *head = sheet_words(tn, said, "Credits", FACE_REGULAR, 13, SHEET_MUTED);
        lv_obj_set_width(head, lv_pct(100));
        lv_obj_t *window = sheet_box(said, SHEET_CARD, 0);
        lv_obj_set_width(window, lv_pct(100));
        lv_obj_set_flex_grow(window, 1);
        lv_obj_t *names = lv_label_create(window);
        lv_obj_set_width(names, lv_pct(100));
        lv_obj_set_style_text_font(names, font_get(tn, FACE_REGULAR, tn_px(tn, 14)), 0);
        lv_obj_set_style_text_color(names, lv_color_hex(SHEET_TEXT), 0);
        lv_obj_set_style_text_line_space(names, tn_px(tn, 5), 0);
        lv_label_set_text(names, "");
        size_t len = 0;
        char *all = NULL;
        cJSON_ArrayForEach(line, credits) {
            if (!cJSON_IsString(line) || !line->valuestring[0]) continue;
            const size_t n = strlen(line->valuestring);
            char *more = realloc(all, len + n + 2);
            if (!more) break;
            all = more;
            memcpy(all + len, line->valuestring, n);
            len += n;
            all[len++] = '\n';
            all[len] = 0;
        }
        if (all) {
            all[len - 1] = 0;
            lv_label_set_text(names, all);
            free(all);
        }
        lv_obj_update_layout(said);
        const int32_t view = lv_obj_get_height(window), run = lv_obj_get_height(names);
        /* The names go by once, and the card says the host's words again. A
         * list too short to roll is read for a while first. */
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, names);
        lv_anim_set_user_data(&a, tn);
        lv_anim_set_completed_cb(&a, credits_over);
        if (tn->theme.motion && run > view) {
            lv_anim_set_exec_cb(&a, sheet_roll);
            lv_anim_set_values(&a, view, -run);
            lv_anim_set_duration(&a, (uint32_t)(view + run) * 1000 / (uint32_t)LV_MAX(tn_px(tn, 22), 1));
        } else {
            lv_anim_set_exec_cb(&a, credits_wait);
            lv_anim_set_values(&a, 0, 1);
            lv_anim_set_duration(&a, CREDITS_READ_MS);
        }
        lv_anim_start(&a);
        return;
    }
    lv_obj_set_flex_flow(said, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_height(said, LV_SIZE_CONTENT);
    const cJSON *sys = tn_value(tn, "_sys");
    int lines = 0;
    if (cJSON_IsObject(sys))
        cJSON_ArrayForEach(line, sys) {
            if (!cJSON_IsString(line) || !line->valuestring[0] || lines >= 6) continue;
            /* The word and its value side by side, the value to the right;
             * where the card is too narrow for both, the value goes under. */
            lv_obj_t *one = sheet_box(said, SHEET_CARD, 0);
            lv_obj_set_size(one, lv_pct(100), LV_SIZE_CONTENT);
            lv_obj_set_flex_flow(one, LV_FLEX_FLOW_ROW_WRAP);
            lv_obj_set_style_pad_column(one, tn_px(tn, 8), 0);
            sheet_words(tn, one, line->string, FACE_REGULAR, 13, SHEET_MUTED);
            lv_obj_t *value = sheet_words(tn, one, line->valuestring, FACE_REGULAR, 13, SHEET_TEXT);
            lv_obj_set_flex_grow(value, 1);
            lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_RIGHT, 0);
            lines++;
        }
    if (!lines) lv_obj_add_flag(said, LV_OBJ_FLAG_HIDDEN);
}

static void sheet_thanks(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    lv_obj_t *said = lv_obj_get_user_data(lv_event_get_current_target(e));
    if (said) sheet_said(tn, said, lv_obj_get_user_data(said) == NULL);
}

/* The mark: an ink tile, red at the top right and paper at the bottom left. */
static void sheet_mark(lv_obj_t *parent, int32_t side)
{
    lv_obj_t *tile = sheet_box(parent, 0x1C1B19, side * 72 / 256);
    lv_obj_set_size(tile, side, side);
    lv_obj_set_style_border_width(tile, 1, 0);
    lv_obj_set_style_border_color(tile, lv_color_hex(0xEDE9DF), 0);
    lv_obj_set_style_border_opa(tile, LV_OPA_30, 0);
    const int32_t q = side * 73 / 256, edge = side * 55 / 256, r = side * 27 / 256;
    for (int i = 0; i < 2; i++) {
        /* A quarter with one round corner: a window onto a rounded square twice its size. */
        lv_obj_t *window = sheet_box(tile, 0, 0);
        lv_obj_set_style_bg_opa(window, LV_OPA_TRANSP, 0);
        lv_obj_set_size(window, q, q);
        lv_obj_set_pos(window, i == 0 ? side / 2 - 1 : edge - 1, i == 0 ? edge - 1 : side / 2 - 1);
        lv_obj_t *square = sheet_box(window, i == 0 ? 0xD0493C : 0xFFFDF8, r);
        lv_obj_set_size(square, q * 2, q * 2);
        lv_obj_set_pos(square, i == 0 ? -q : 0, i == 0 ? 0 : -q);
    }
}

/* The panels in rows on a wide glass (see sheet_open): at most this many
 * rows, the left column at most this many design pixels taller than the
 * right (a little under two rows of keys), and this much of the page left
 * below the sheet. */
#define SHEET_ROWS 3
#define SHEET_ROWS_WIDE 720   /* and only on a glass this wide or wider, in design pixels: not a 320 x 240 one */
#define SHEET_ROWS_OVER 100
#define SHEET_PAGE_LEFT 64

static void sheet_open(tn_t *tn, bool animate)
{
    if (tn->sheet) lv_obj_delete(tn->sheet);
    s_sheet = lv_color_brightness(tn->theme.page) < 128 ? &SHEET_DARK : &SHEET_LIGHT;
    const int32_t gap = tn_px(tn, 12), pad = tn_px(tn, 22), round = tn_px(tn, 14);
    /* Over the page and a part of it, not over every page: so that the
     * pictures it slides as are all LVGL draws while it does (see above). */
    lv_obj_t *screen = lv_display_get_screen_active(tn->display);
    lv_draw_buf_t *page = animate && tn->theme.motion ? page_picture(tn, screen) : NULL;
    lv_obj_t *over = lv_obj_create(screen);
    tn->sheet = over;
    /* Kept, undimmed, for the slide back up: taking it again then would
     * mean drawing the page again, with the sheet out of the way. */
    tn->sheet_page = page;
    lv_obj_remove_style_all(over);
    lv_obj_remove_flag(over, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_GESTURE_BUBBLE);   /* a swipe on the sheet stops here */
    lv_obj_add_flag(over, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_FLOATING | LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_size(over, lv_display_get_horizontal_resolution(tn->display), lv_display_get_vertical_resolution(tn->display));
    lv_obj_set_pos(over, -lv_obj_get_style_pad_left(screen, 0), -lv_obj_get_style_pad_top(screen, 0));
    lv_obj_set_style_bg_color(over, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(over, LV_OPA_50, 0);
    lv_obj_add_event_cb(over, sheet_away, LV_EVENT_CLICKED, tn);
    lv_obj_add_event_cb(over, sheet_away, LV_EVENT_GESTURE, tn);
    lv_obj_add_event_cb(over, sheet_gone, LV_EVENT_DELETE, tn);

    /* The sheet: its top corners are off the glass. */
    lv_obj_t *card = sheet_box(over, SHEET_GROUND, tn_px(tn, 22));
    lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);   /* a tap on it does not put it away */
    lv_obj_remove_flag(card, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_width(card, lv_pct(100));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    lv_obj_set_y(card, -tn_px(tn, 22));
    lv_obj_set_style_pad_all(card, pad, 0);
    lv_obj_set_style_pad_top(card, pad + tn_px(tn, 22), 0);
    lv_obj_set_style_pad_bottom(card, tn_px(tn, 10), 0);
    lv_obj_set_style_pad_row(card, gap, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);

    /* The screen's name, and the key that starts it again where the host can
     * (see sheet_restart). */
    lv_obj_t *head = sheet_box(card, SHEET_GROUND, 0);
    lv_obj_set_size(head, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(head, gap, 0);
    lv_obj_t *named = sheet_words(tn, head, tn_str(tn->scene, "_name", "Screen"), FACE_SEMIBOLD, 20, SHEET_TEXT);
    lv_obj_set_flex_grow(named, 1);
    lv_label_set_long_mode(named, LV_LABEL_LONG_MODE_DOTS);
    char icon[8];
    if (tn->host.restart) {
        lv_obj_t *again = sheet_box(head, SHEET_KEY, tn_px(tn, 10));
        lv_obj_set_style_bg_color(again, lv_color_hex(s_sheet->down), LV_STATE_PRESSED);
        lv_obj_add_flag(again, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(again, LV_OBJ_FLAG_EVENT_BUBBLE);
        lv_obj_set_size(again, LV_SIZE_CONTENT, tn_px(tn, 34));
        lv_obj_set_style_pad_hor(again, tn_px(tn, 12), 0);
        lv_obj_set_style_pad_column(again, tn_px(tn, 8), 0);
        lv_obj_set_flex_flow(again, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(again, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_ext_click_area(again, tn_px(tn, 6));
        if (tn_icon_utf8("arrows-clockwise", icon)) {
            lv_obj_t *turn = lv_label_create(again);
            lv_label_set_text(turn, icon);
            lv_obj_set_style_text_font(turn, font_get(tn, FACE_ICONS, tn_px(tn, 18)), 0);
            lv_obj_set_style_text_color(turn, lv_color_hex(SHEET_TEXT), 0);
        }
        sheet_words(tn, again, "Restart", FACE_REGULAR, 14, SHEET_TEXT);
        lv_obj_add_event_cb(again, sheet_restart, LV_EVENT_CLICKED, tn);
        lv_obj_add_event_cb(again, restart_gone, LV_EVENT_DELETE, tn);
    }

    /* A wide glass has two columns: the panels and, under them, what the
     * host says of itself, beside the light and the touch. A narrow one has
     * the panels under everything else, across the whole width. */
    const int32_t glass_w = lv_display_get_horizontal_resolution(tn->display);
    const bool narrow = glass_w < tn_px(tn, 560);
    lv_obj_t *row = sheet_box(card, SHEET_GROUND, 0);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, narrow ? LV_FLEX_FLOW_COLUMN_REVERSE : LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, gap, 0);
    lv_obj_set_style_pad_row(row, gap, 0);
    lv_obj_t *choices = NULL;
    lv_obj_t *left = NULL;   /* the wide glass's left column */
    if (!narrow) {
        left = sheet_box(row, SHEET_GROUND, 0);
        lv_obj_set_height(left, LV_SIZE_CONTENT);
        lv_obj_set_flex_grow(left, 1);
        lv_obj_set_flex_flow(left, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(left, gap, 0);
    }

    /* Which panel is up, and the others to choose from. */
    const cJSON *panels = cJSON_GetObjectItemCaseSensitive(tn->scene, "_panels");
    if (cJSON_IsArray(panels) && cJSON_GetArraySize(panels) > 1) {
        /* The title, and under it the keys in one row, from edge to edge of
         * the card: more than it has room for scroll across, the last one
         * cut by the edge to say so. */
        lv_obj_t *box = sheet_box(left ? left : row, SHEET_CARD, round);
        lv_obj_set_size(box, lv_pct(100), LV_SIZE_CONTENT);
        lv_obj_set_style_pad_ver(box, gap, 0);
        lv_obj_set_style_pad_row(box, tn_px(tn, 8), 0);
        tn_round_cut(box, true);
        lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
        lv_obj_t *title = sheet_words(tn, box, "Panel", FACE_REGULAR, 13, SHEET_MUTED);
        lv_obj_set_width(title, lv_pct(100));
        lv_obj_set_style_pad_hor(title, gap, 0);
        lv_obj_t *strip = sheet_box(box, SHEET_CARD, 0);
        choices = strip;
        lv_obj_set_size(strip, lv_pct(100), LV_SIZE_CONTENT);
        lv_obj_set_style_pad_hor(strip, gap, 0);
        lv_obj_set_style_pad_column(strip, tn_px(tn, 8), 0);
        lv_obj_set_flex_flow(strip, LV_FLEX_FLOW_ROW);
        /* A drag across it scrolls it, once the finger has gone as far as the
         * touch's level says (LVGL's scroll limit); a key it began on is then
         * not tapped. A tap between the keys is the sheet's, which stays. */
        lv_obj_add_flag(strip, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_remove_flag(strip, LV_OBJ_FLAG_EVENT_BUBBLE);
        lv_obj_set_scroll_dir(strip, LV_DIR_HOR);
        lv_obj_set_scrollbar_mode(strip, LV_SCROLLBAR_MODE_OFF);
        const cJSON *one;
        cJSON_ArrayForEach(one, panels) {
            const char *id = tn_str(one, "id", "");
            if (!id[0]) continue;
            const bool up = strcmp(id, tn->panel) == 0;
            lv_obj_t *key = sheet_box(strip, SHEET_KEY, tn_px(tn, 10));
            if (up) lv_obj_set_style_bg_color(key, lv_color_hex(SHEET_RED), 0);
            lv_obj_set_style_bg_color(key, lv_color_hex(s_sheet->down), LV_STATE_PRESSED);
            lv_obj_add_flag(key, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_remove_flag(key, LV_OBJ_FLAG_EVENT_BUBBLE);
            lv_obj_set_size(key, tn_px(tn, 104), tn_px(tn, 50));
            lv_obj_set_user_data(key, (void *)id);   /* the scene's own words: they last as long as the sheet */
            lv_obj_add_event_cb(key, sheet_panel, LV_EVENT_PRESSED, tn);
            lv_obj_add_event_cb(key, sheet_panel, LV_EVENT_CLICKED, tn);
            lv_obj_t *name = sheet_words(tn, key, tn_str(one, "name", id), FACE_REGULAR, 14, SHEET_TEXT);
            if (up) lv_obj_set_style_text_color(name, lv_color_hex(SHEET_ON_RED), 0);
            lv_obj_set_width(name, tn_px(tn, 92));
            lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_center(name);
        }
    }

    lv_obj_t *side = sheet_box(row, SHEET_GROUND, 0);
    lv_obj_set_height(side, LV_SIZE_CONTENT);
    if (narrow) lv_obj_set_width(side, lv_pct(100));
    else lv_obj_set_flex_grow(side, 1);
    lv_obj_set_flex_flow(side, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(side, gap, 0);

    /* How bright: a tenth to all of what the scene's "rest" allows. */
    lv_obj_t *light = sheet_box(side, SHEET_CARD, round);
    lv_obj_set_size(light, lv_pct(100), tn_px(tn, 52));
    lv_obj_set_style_pad_hor(light, gap, 0);
    lv_obj_set_flex_flow(light, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(light, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(light, gap, 0);
    if (tn_icon_utf8("sun", icon)) {
        lv_obj_t *sun = lv_label_create(light);
        lv_label_set_text(sun, icon);
        lv_obj_set_style_text_font(sun, font_get(tn, FACE_ICONS, tn_px(tn, 20)), 0);
        lv_obj_set_style_text_color(sun, lv_color_hex(SHEET_TEXT), 0);
    }
    lv_obj_t *bar = lv_bar_create(light);
    lv_obj_remove_style_all(bar);
    lv_obj_set_height(bar, tn_px(tn, 20));
    lv_obj_set_flex_grow(bar, 1);
    lv_obj_add_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_GESTURE_BUBBLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_ext_click_area(bar, tn_px(tn, 14));
    lv_bar_set_range(bar, 0, 100);
    lv_bar_set_value(bar, tn->light, LV_ANIM_OFF);
    lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(bar, lv_color_hex(SHEET_KEY), 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(SHEET_RED), LV_PART_INDICATOR);
    lv_obj_add_event_cb(bar, sheet_light, LV_EVENT_PRESSED, tn);
    lv_obj_add_event_cb(bar, sheet_light, LV_EVENT_PRESSING, tn);
    lv_obj_add_event_cb(bar, sheet_light, LV_EVENT_RELEASED, tn);
    char level[8];
    snprintf(level, sizeof level, "%d%%", tn->light);
    lv_obj_t *words = sheet_words(tn, light, level, FACE_REGULAR, 15, SHEET_TEXT);
    lv_obj_set_width(words, tn_px(tn, 44));
    lv_obj_set_style_text_align(words, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_user_data(bar, words);

    /* How firm a touch is taken, and whether the glass shows where it is
     * touched: a row of three keys, and a switch. */
    lv_obj_t *feel = sheet_box(side, SHEET_CARD, round);
    lv_obj_set_size(feel, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_hor(feel, gap, 0);
    lv_obj_set_style_pad_ver(feel, tn_px(tn, 10), 0);
    lv_obj_set_style_pad_row(feel, tn_px(tn, 8), 0);
    lv_obj_set_flex_flow(feel, LV_FLEX_FLOW_COLUMN);
    lv_obj_t *firm = sheet_box(feel, SHEET_CARD, 0);
    lv_obj_set_size(firm, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(firm, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(firm, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(firm, gap, 0);
    if (tn_icon_utf8("hand-pointing", icon)) {
        lv_obj_t *hand = lv_label_create(firm);
        lv_label_set_text(hand, icon);
        lv_obj_set_style_text_font(hand, font_get(tn, FACE_ICONS, tn_px(tn, 20)), 0);
        lv_obj_set_style_text_color(hand, lv_color_hex(SHEET_TEXT), 0);
    }
    lv_obj_t *keys = sheet_box(firm, SHEET_CARD, 0);
    lv_obj_set_height(keys, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(keys, 1);
    lv_obj_set_flex_flow(keys, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(keys, tn_px(tn, 6), 0);
    static const struct { int level; const char *word; } FEELS[] = {
        {TN_TOUCH_LIGHT, "Light"}, {TN_TOUCH_NORMAL, "Normal"}, {TN_TOUCH_FIRM, "Firm"},
    };
    for (size_t i = 0; i < sizeof FEELS / sizeof *FEELS; i++) {
        lv_obj_t *key = sheet_box(keys, SHEET_KEY, tn_px(tn, 10));
        lv_obj_set_style_bg_color(key, lv_color_hex(s_sheet->down), LV_STATE_PRESSED);
        lv_obj_add_flag(key, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(key, LV_OBJ_FLAG_EVENT_BUBBLE);
        lv_obj_set_height(key, tn_px(tn, 34));
        lv_obj_set_flex_grow(key, 1);
        lv_obj_set_user_data(key, (void *)(intptr_t)(FEELS[i].level + 1));
        lv_obj_add_event_cb(key, sheet_touch, LV_EVENT_CLICKED, tn);
        lv_obj_t *word = sheet_words(tn, key, FEELS[i].word, FACE_REGULAR, 14, SHEET_TEXT);
        lv_obj_set_width(word, lv_pct(100));
        lv_label_set_long_mode(word, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_align(word, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(word);
    }
    touch_keys_paint(keys, tn->touch);
    lv_obj_t *ring = sheet_box(feel, SHEET_CARD, 0);
    lv_obj_set_size(ring, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(ring, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ring, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(ring, gap, 0);
    lv_obj_add_flag(ring, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(ring, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_ext_click_area(ring, tn_px(tn, 6));
    if (tn_icon_utf8("hand-tap", icon)) {
        lv_obj_t *tap = lv_label_create(ring);
        lv_label_set_text(tap, icon);
        lv_obj_set_style_text_font(tap, font_get(tn, FACE_ICONS, tn_px(tn, 20)), 0);
        lv_obj_set_style_text_color(tap, lv_color_hex(SHEET_TEXT), 0);
    }
    lv_obj_set_flex_grow(sheet_words(tn, ring, "Show touches", FACE_REGULAR, 15, SHEET_TEXT), 1);
    lv_obj_t *track = sheet_box(ring, SHEET_KEY, LV_RADIUS_CIRCLE);
    lv_obj_set_size(track, tn_px(tn, 44), tn_px(tn, 24));
    lv_obj_t *knob = sheet_box(track, SHEET_MUTED, LV_RADIUS_CIRCLE);
    lv_obj_set_size(knob, tn_px(tn, 18), tn_px(tn, 18));
    ring_paint(track, tn->mark_own);
    lv_obj_set_user_data(ring, track);
    lv_obj_add_event_cb(ring, sheet_ring, LV_EVENT_CLICKED, tn);

    /* What the host says of itself, and whose sheet this is. A tap on the
     * mark turns the host's words into the names of those who made Tesserae
     * (the scene's "_credits", which the server sets), rolling by; another
     * tap brings the words back. */
    lv_obj_t *foot = sheet_box(left ? left : side, SHEET_GROUND, 0);
    lv_obj_set_size(foot, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(foot, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(foot, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(foot, gap, 0);
    lv_obj_t *said = sheet_box(foot, SHEET_CARD, round);
    lv_obj_set_flex_grow(said, 1);
    lv_obj_set_style_pad_all(said, gap, 0);
    lv_obj_set_style_pad_row(said, tn_px(tn, 4), 0);
    tn_round_cut(said, true);
    sheet_said(tn, said, false);
    lv_obj_t *whose = sheet_box(foot, SHEET_GROUND, 0);
    lv_obj_set_size(whose, tn_px(tn, 96), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(whose, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(whose, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(whose, tn_px(tn, 6), 0);
    lv_obj_set_style_pad_ver(whose, tn_px(tn, 6), 0);
    sheet_mark(whose, tn_px(tn, 30));
    sheet_words(tn, whose, "tesserae", FACE_REGULAR, 13, SHEET_MUTED);
    const cJSON *credits = cJSON_GetObjectItemCaseSensitive(tn->scene, "_credits");
    if (cJSON_IsArray(credits) && cJSON_GetArraySize(credits) > 0) {
        lv_obj_add_flag(whose, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(whose, LV_OBJ_FLAG_EVENT_BUBBLE);
        lv_obj_set_ext_click_area(whose, tn_px(tn, 8));
        lv_obj_set_user_data(whose, said);
        lv_obj_add_event_cb(whose, sheet_thanks, LV_EVENT_CLICKED, tn);
    }

    /* The handle it is pushed back up by. */
    lv_obj_t *handle = sheet_box(card, s_sheet->handle, LV_RADIUS_CIRCLE);
    lv_obj_set_size(handle, tn_px(tn, 64), tn_px(tn, 4));
    lv_obj_set_style_align(handle, LV_ALIGN_CENTER, 0);
    lv_obj_set_style_margin_top(handle, tn_px(tn, 2), 0);
    lv_obj_set_style_flex_grow(handle, 0, 0);
    lv_obj_set_style_align(handle, LV_ALIGN_CENTER, 0);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START);

    /* The panels' keys: when they all fit, they share the row evenly; when
     * they do not, as many whole ones as there is room for, no narrower than
     * a key is, and close to half of the next showing at the edge, so it is
     * seen there are more. The one that is up is in view.
     *
     * A wide glass (SHEET_ROWS_WIDE) may lay them in rows instead, as many to a row as fit, so
     * that six or so are seen at once: up to SHEET_ROWS rows, while the
     * left column stays no more than SHEET_ROWS_OVER taller than the right
     * and the sheet leaves SHEET_PAGE_LEFT of the page below it. Past that
     * they are one row that scrolls across, as on a narrow glass. */
    if (choices) {
        lv_obj_update_layout(over);
        int32_t n = 0;
        for (uint32_t i = 0; i < lv_obj_get_child_count(choices); i++)
            if (lv_obj_get_user_data(lv_obj_get_child(choices, (int32_t)i))) n++;
        const int32_t inner = lv_obj_get_content_width(choices), between = tn_px(tn, 8), least = tn_px(tn, 104);
        const int32_t view = lv_obj_get_width(choices) - lv_obj_get_style_pad_left(choices, 0);   /* to the card's edge */
        int32_t wide = n > 0 ? (inner - (n - 1) * between) / n : least;
        if (wide < least && left && glass_w >= tn_px(tn, SHEET_ROWS_WIDE)) {
            const int32_t across = LV_MAX((inner + between) / (least + between), 1), need = (n + across - 1) / across;
            const int32_t step = lv_obj_get_height(lv_obj_get_child(choices, 0)) + tn_px(tn, 8);   /* a row of keys more */
            const int32_t over_by = lv_obj_get_height(left) - lv_obj_get_height(side);
            const int32_t room = lv_display_get_vertical_resolution(tn->display) - tn_px(tn, SHEET_PAGE_LEFT) -
                                 (lv_obj_get_y(card) + lv_obj_get_height(card));
            const int32_t more = need - 1;
            if (need <= SHEET_ROWS && over_by + more * step <= tn_px(tn, SHEET_ROWS_OVER) && more * step <= room) {
                lv_obj_set_flex_flow(choices, LV_FLEX_FLOW_ROW_WRAP);
                lv_obj_set_style_pad_row(choices, tn_px(tn, 8), 0);
                lv_obj_remove_flag(choices, LV_OBJ_FLAG_SCROLLABLE);
                wide = (inner - (across - 1) * between) / across;
            }
        }
        if (wide < least) {
            int32_t whole = 1;
            while ((view - (whole + 1) * between) * 100 / ((whole + 1) * 100 + 45) >= least) whole++;
            wide = (view - whole * between) * 100 / (whole * 100 + 45);
        }
        for (uint32_t i = 0; i < lv_obj_get_child_count(choices); i++) {
            lv_obj_t *key = lv_obj_get_child(choices, (int32_t)i);
            if (!lv_obj_get_user_data(key)) continue;
            lv_obj_set_width(key, wide);
            lv_obj_t *name = lv_obj_get_child(key, 0);
            if (name) lv_obj_set_width(name, wide - tn_px(tn, 12));
        }
        lv_obj_update_layout(over);
        for (uint32_t i = 0; i < lv_obj_get_child_count(choices); i++) {
            lv_obj_t *key = lv_obj_get_child(choices, (int32_t)i);
            const char *id = lv_obj_get_user_data(key);
            if (!id || strcmp(id, tn->panel) != 0) continue;
            /* As near the middle as the row's ends allow, with its neighbours either side. */
            const int32_t middle = lv_obj_get_x(key) + lv_obj_get_width(key) / 2 - lv_obj_get_width(choices) / 2;
            lv_obj_scroll_by_bounded(choices, -middle, 0, LV_ANIM_OFF);
            break;
        }
        lv_obj_update_layout(over);
    }

    /* Where the pictures cannot be made it is there at once, with no slide. */
    if (sheet_slide_pictures(tn, over, page, true) && tn->page_kept) {
        lv_obj_update_layout(screen);
        watch_begin(tn);
    }
}

static void rest_tick(lv_timer_t *timer)
{
    tn_t *tn = lv_timer_get_user_data(timer);
    const cJSON *rest = tn->scene ? cJSON_GetObjectItemCaseSensitive(tn->scene, "rest") : NULL;
    int level = 100, show = -1;
    bool asleep = false;   /* resting, off or switched off: the next touch only wakes it */
    if (cJSON_IsObject(rest) && !tn->theme.ink) {
        if (rest_on(tn_value(tn, tn_str(rest, "wake", NULL)))) lv_display_trigger_activity(tn->display);
        const double idle = lv_display_get_inactive_time(tn->display) / 1000.0;
        const cJSON *night = cJSON_GetObjectItemCaseSensitive(rest, "night");
        const char *night_key = tn_str(night, "bind", NULL);
        const bool dark = cJSON_IsObject(night) && (night_key ? rest_on(tn_value(tn, night_key)) : is_night(tn, night));
        double after = dark ? tn_num(night, "after", tn_num(rest, "after", 0)) : tn_num(rest, "after", 0);
        const double off = dark ? tn_num(night, "off_after", tn_num(rest, "off_after", 0)) : tn_num(rest, "off_after", 0);
        /* Told to rest now: as soon as the finger that last touched it has been gone a moment. */
        if (rest_on(tn_value(tn, tn_str(rest, "now", NULL))) && (after <= 0 || after > 3)) after = 3;
        const bool resting = after > 0 && idle >= after;
        if (dark) level = (int)tn_num(night, "awake", 100);
        if (resting) {
            asleep = true;
            const int dim = (int)(dark ? tn_num(night, "level", 5) : tn_num(rest, "level", cJSON_GetObjectItemCaseSensitive(rest, "page") || cJSON_GetObjectItemCaseSensitive(rest, "pages") ? 100 : 30));
            if (dim < level) level = dim;
            show = dark && (cJSON_GetObjectItemCaseSensitive(night, "page") || cJSON_GetObjectItemCaseSensitive(night, "pages")) ? rest_page(tn, night) : rest_page(tn, rest);
        }
        if (off > 0 && idle >= off) { level = 0; asleep = true; }
        /* The house's switch for the glass: off is dark, but for a few seconds after a touch. */
        const cJSON *sw = tn_value(tn, tn_str(rest, "switch", NULL));
        if (sw && !rest_on(sw) && idle >= 8) { level = 0; asleep = true; }
        /* Nothing burns in: the page sits a pixel or two elsewhere each minute. */
        if (tn_flag(rest, "shift", false)) {
            static const int8_t AT[4][2] = {{0, 0}, {2, 0}, {2, 2}, {0, 2}};
            const int8_t *at = AT[(lv_tick_get() / 60000) % 4];
            lv_obj_t *screen = lv_display_get_screen_active(tn->display);
            if (screen && lv_obj_get_style_translate_x(screen, 0) != at[0]) lv_obj_set_style_translate_x(screen, at[0], 0);
            if (screen && lv_obj_get_style_translate_y(screen, 0) != at[1]) lv_obj_set_style_translate_y(screen, at[1], 0);
        }
    }
    /* The page a resting glass shows, and the one that was up before it. */
    if (show >= 0) {
        if (!tn->saving) { tn->saving = true; tn->save_back = tn->page; }
        if (tn->page != show) tn_show_page(tn, show, true);
    } else if (tn->saving) {
        tn->saving = false;
        if (tn->save_back != tn->page) tn_show_page(tn, tn->save_back, true);
    }
    rest_set(tn, level);
    /* While it rests the veil takes the touch that wakes it, dimmed or not.
     * Awake, it takes none, however dim the night keeps the glass: "awake" in
     * a night is a level of light, and a glass at that level is in use. */
    if ((asleep || tn->saving) && !tn->veil) { tn->rest_level = 101; rest_set(tn, level); }
    if (tn->veil) {
        if (asleep || tn->saving) lv_obj_add_flag(tn->veil, LV_OBJ_FLAG_CLICKABLE);
        else lv_obj_remove_flag(tn->veil, LV_OBJ_FLAG_CLICKABLE);
    }
    /* Nobody is looking when the glass is dark, or when it rests with the
     * page that was up left on it: its pictures ask for nothing, and a camera
     * keeps the frame it had. A page the scene rests on is there to be seen. */
    const bool unseen = level * tn->light / 100 <= 0 || (asleep && !tn->saving);
    if (tn->asleep && !unseen) { tn->asleep = false; tn_pictures_woke(tn); }
    tn->asleep = unseen;
    tn_lock_tick(tn);
}

/* With what a hand set on the screen's sheet: a host that asks here (after
 * its own start-up screen, say) is told the same as one that is called. */
int tn_brightness(const tn_t *tn) { return (tn->rest_level > 100 ? 100 : tn->rest_level) * tn->light / 100; }

/* ---- scene --------------------------------------------------------------- */

static void clock_timer(lv_timer_t *t) { tn_clock_tick(lv_timer_get_user_data(t)); }

tn_t *tn_create(lv_display_t *display, tn_glass_t glass, const tn_host_t *host)
{
    tn_t *tn = calloc(1, sizeof *tn);
    if (!tn) return NULL;
    tn->display = display;
    tn->glass = glass;
    if (host) tn->host = *host;
    tn->scale_10k = 10000;
    tn->data = cJSON_CreateObject();
    tn->alerts_away = cJSON_CreateArray();
    tn_theme_pick(&tn->theme, NULL, glass);
    tn->clock_timer = lv_timer_create(clock_timer, 1000, tn);
    lv_display_add_event_cb(display, stale_note, LV_EVENT_INVALIDATE_AREA, tn);
    lv_display_add_event_cb(display, refr_held, LV_EVENT_REFR_REQUEST, tn);
    lv_display_add_event_cb(display, tn_scroll_redraw, LV_EVENT_INVALIDATE_AREA, tn);
    tn->light = 100;
    tn->rest_level = 100;
    tn->rest_shown = 100;
    tn->alarm_rang = tn->alarm_again = -1;
    tn->rest_timer = lv_timer_create(rest_tick, 250, tn);
    tn->pull_timer = lv_timer_create(pull_tick, 16, tn);
    return tn;
}

/* ---- the pull that brings the sheet ------------------------------------------ */

/* A finger that comes down near the top edge of a lit glass and goes down it
 * brings the screen's own sheet. The finger is watched here, not left to
 * LVGL's gesture: that one is not sent while something under the finger
 * scrolls, nor through a part that keeps its gestures (a bar, a pad), and it
 * forgets where it began when the finger starts slowly. A glass also seldom
 * reads a finger at its very edge, so the edge is its top sixth. */
static bool pull_far_enough(tn_t *tn, lv_indev_t *indev)
{
    lv_point_t at;
    lv_indev_get_point(indev, &at);
    const int32_t tall = lv_display_get_vertical_resolution(tn->display);
    const int32_t dx = LV_ABS(at.x - tn->pull_from.x), dy = at.y - tn->pull_from.y;
    const int32_t far = tn_touch_reach(tn, tall / 10);   /* a tenth, at Normal */
    if (dx > far && dx > dy) tn->pull_live = false;   /* across, not down: a page's swipe */
    return tn->pull_live && dy >= far && dy > dx * 2;
}

/* The finger coming down and lifting, as the touch device says it. A glass
 * that is slow to draw may read a quick pull only twice, once down at the
 * edge and once lifted further down, so the lift is asked the same question
 * as every step between. It is then no tap on what the finger came down on. */
static void pull_event(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    lv_indev_t *indev = lv_event_get_current_target(e);
    if (lv_event_get_code(e) == LV_EVENT_PRESSED) {
        lv_indev_get_point(indev, &tn->pull_from);
        tn->pull_live = tn->pull_from.y <= lv_display_get_vertical_resolution(tn->display) / 6 && tn->scene &&
                        !tn->theme.ink && !tn->sheet && tn_flag(tn->scene, "sheet", true);
        return;
    }
    if (!tn->pull_live) return;
    const bool pulled = pull_far_enough(tn, indev);
    tn->pull_live = false;
    if (!pulled) return;
    lv_indev_reset(indev, NULL);
    if (!tn->sheet) sheet_open(tn, true);
}

static lv_indev_t *pull_finger(tn_t *tn)
{
    lv_indev_t *indev = NULL;
    while ((indev = lv_indev_get_next(indev)) != NULL)
        if (lv_indev_get_type(indev) == LV_INDEV_TYPE_POINTER && lv_indev_get_display(indev) == tn->display) break;
    return indev;
}

static void pull_tick(lv_timer_t *timer)
{
    tn_t *tn = lv_timer_get_user_data(timer);
    lv_indev_t *indev = pull_finger(tn);
    if (indev != tn->pull_indev) {   /* the host makes its touch device when it likes */
        tn->pull_indev = indev;
        tn->pull_live = false;
        if (indev) {
            lv_indev_add_event_cb(indev, pull_event, LV_EVENT_PRESSED, tn);
            lv_indev_add_event_cb(indev, pull_event, LV_EVENT_RELEASED, tn);
            touch_apply(tn);   /* as firm as the sheet says */
        }
    }
    if (!indev || !tn->pull_live || lv_indev_get_state(indev) != LV_INDEV_STATE_PRESSED) return;
    if (!pull_far_enough(tn, indev)) return;
    tn->pull_live = false;
    lv_indev_wait_release(indev);   /* the finger lifting is not a tap on what it came down on */
    if (!tn->sheet) sheet_open(tn, true);
}

/* ---- the mark where the glass is touched -------------------------------------- */

#define MARK_SIZE 46

static void mark_opa(void *obj, int32_t v) { lv_obj_set_style_opa(obj, (lv_opa_t)v, 0); }

static void mark_tick(lv_timer_t *timer)
{
    tn_t *tn = lv_timer_get_user_data(timer);
    lv_indev_t *indev = NULL;
    while ((indev = lv_indev_get_next(indev)) != NULL)
        if (lv_indev_get_type(indev) == LV_INDEV_TYPE_POINTER && lv_indev_get_display(indev) == tn->display) break;
    if (!indev) return;
    const bool down = lv_indev_get_state(indev) == LV_INDEV_STATE_PRESSED;
    if (down) {
        lv_point_t at;
        lv_indev_get_point(indev, &at);
        lv_obj_set_pos(tn->mark, at.x - MARK_SIZE / 2, at.y - MARK_SIZE / 2);
        if (!tn->mark_down) {
            lv_anim_delete(tn->mark, mark_opa);
            lv_obj_set_style_opa(tn->mark, LV_OPA_COVER, 0);
            lv_obj_remove_flag(tn->mark, LV_OBJ_FLAG_HIDDEN);
        }
    } else if (tn->mark_down) {
        /* It stays a moment after the finger lifts: a tap is over in less
         * time than it takes to see. */
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, tn->mark);
        lv_anim_set_exec_cb(&a, mark_opa);
        lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
        lv_anim_set_delay(&a, 120);
        lv_anim_set_duration(&a, 260);
        lv_anim_start(&a);
    }
    tn->mark_down = down;
}

void tn_touch_mark(tn_t *tn, bool on)
{
    if (!tn) return;
    tn->mark_host = on;
    mark_want(tn);
}

static void mark_show(tn_t *tn, bool on)
{
    if (tn->theme.ink || on == (tn->mark != NULL)) return;
    if (!on) {
        lv_timer_delete(tn->mark_timer);
        lv_anim_delete(tn->mark, mark_opa);
        lv_obj_delete(tn->mark);
        tn->mark = NULL;
        tn->mark_timer = NULL;
        tn->mark_down = false;
        return;
    }
    /* A ring, light inside a dark edge, so it shows on a light page and a
     * dark one. On the layer over every page, and never in a touch's way. */
    tn->mark = lv_obj_create(lv_display_get_layer_sys(tn->display));
    lv_obj_remove_style_all(tn->mark);
    lv_obj_set_size(tn->mark, MARK_SIZE, MARK_SIZE);
    lv_obj_set_style_radius(tn->mark, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(tn->mark, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(tn->mark, LV_OPA_40, 0);
    lv_obj_set_style_border_color(tn->mark, lv_color_white(), 0);
    lv_obj_set_style_border_width(tn->mark, 3, 0);
    lv_obj_set_style_border_opa(tn->mark, LV_OPA_90, 0);
    lv_obj_set_style_outline_color(tn->mark, lv_color_black(), 0);
    lv_obj_set_style_outline_width(tn->mark, 2, 0);
    lv_obj_set_style_outline_opa(tn->mark, LV_OPA_50, 0);
    lv_obj_remove_flag(tn->mark, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(tn->mark, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_FLOATING);
    tn->mark_timer = lv_timer_create(mark_tick, 16, tn);
}

void tn_destroy(tn_t *tn)
{
    if (!tn) return;
    mark_show(tn, false);
    lv_anim_delete(tn, rest_light);
    if (tn->opened) lv_obj_delete(tn->opened);
    if (tn->sheet) lv_obj_delete(tn->sheet);
    lv_timer_delete(tn->clock_timer);
    if (tn->quiet_timer) lv_timer_delete(tn->quiet_timer);
    if (tn->prep_timer) lv_timer_delete(tn->prep_timer);
    kept_forget(tn);
    for (int t = 0; t < (int)(sizeof s_keepers / sizeof s_keepers[0]); t++)
        if (s_keepers[t] == tn) s_keepers[t] = NULL;
    lv_display_remove_event_cb_with_user_data(tn->display, stale_note, tn);
    lv_display_remove_event_cb_with_user_data(tn->display, refr_held, tn);
    if (tn->closing_page) lv_draw_buf_destroy(tn->closing_page);
    if (tn->retheme_timer) lv_timer_delete(tn->retheme_timer);
    lv_timer_delete(tn->rest_timer);
    lv_timer_delete(tn->pull_timer);
    if (tn->pull_indev && pull_finger(tn) == tn->pull_indev) lv_indev_remove_event_cb_with_user_data(tn->pull_indev, pull_event, tn);
    if (tn->touch_indev && pull_finger(tn) == tn->touch_indev) { tn->touch = TN_TOUCH_NORMAL; touch_apply(tn); }   /* the finger as it was made */
    tn_keys_close(tn);
    if (tn->lock) lv_obj_delete(tn->lock);
    if (tn->ringing) lv_obj_delete(tn->ringing);
    if (tn->alerts) lv_obj_delete(tn->alerts);
    if (tn->veil) lv_obj_delete(tn->veil);
    tn->root = NULL;
    lv_obj_t *blank = lv_obj_create(NULL);
    lv_obj_t *old = lv_display_get_screen_active(tn->display);
    lv_screen_load(blank);
    if (old) lv_obj_delete(old);
    for (int i = 0; i < tn->font_count; i++) font_destroy(tn->fonts[i].font);
    if (tn->spare_timer) lv_timer_delete(tn->spare_timer);
    fonts_spare_free_now(tn);
    cJSON_Delete(tn->scene);
    cJSON_Delete(tn->data);
    cJSON_Delete(tn->alerts_away);
    free(tn->bindings);
    free(tn->built);
    free(tn->checker_px);
    free(tn->stripes_px);
    for (int i = 0; i < tn->image_count; i++) image_free(tn, tn->images[i].px);
    for (int i = 0; i < TN_LEAVING; i++)
        if (tn->leaving[i].let_go) free(tn->leaving[i].px);
    if (tn->leaving_timer) lv_timer_delete(tn->leaving_timer);
    free(tn);
}

bool tn_load(tn_t *tn, const char *scene_json, char *err, size_t err_len)
{
    cJSON *scene = cJSON_Parse(scene_json);
    if (!scene) {
        if (err) snprintf(err, err_len, "the scene is not JSON");
        return false;
    }
    const cJSON *list = cJSON_GetObjectItemCaseSensitive(scene, "pages");
    if (!cJSON_IsArray(list) || cJSON_GetArraySize(list) == 0) {
        if (err) snprintf(err, err_len, "the scene has no pages");
        cJSON_Delete(scene);
        return false;
    }
    bool first = tn->scene == NULL;
    const char *panel = tn_str(scene, "_panel", "");
    const bool another = !first && panel[0] && tn->panel[0] && strcmp(panel, tn->panel) != 0;
    snprintf(tn->panel, sizeof tn->panel, "%s", panel);
    if (tn->opened) lv_obj_delete(tn->opened);   /* a picture opened over the scene that is leaving */
    /* A question, a pad or the keyboard asked from the leaving scene answers for
     * a node that is about to go: a yes there would press whatever is built in
     * its place. It goes with the scene. */
    tn_keys_close(tn);
    const bool sheet_up = tn->sheet != NULL;   /* it holds the leaving scene's words: it is made again from the new one */
    if (tn->sheet) lv_obj_delete(tn->sheet);
    /* The alerts of the scene that is leaving hold on to its nodes: they go first. */
    if (tn->alerts) { lv_obj_delete(tn->alerts); tn->alerts = NULL; }
    kept_forget(tn);   /* the pages kept are built from the scene that is leaving */
    if (!first) fonts_set_aside(tn);
    cJSON_Delete(tn->scene);
    tn->scene = scene;

    int32_t w = lv_display_get_horizontal_resolution(tn->display);
    int32_t h = lv_display_get_vertical_resolution(tn->display);

    tn_theme_pick(&tn->theme, tn_str(scene, "theme", NULL), tn->glass);
    const char *look = tn_str(scene, "look", "soft");
    const bool studio = strcmp(look, "studio") == 0;
    if (studio && !cJSON_GetObjectItemCaseSensitive(scene, "palette") && !tn_str(scene, "palette_bind", NULL))
        tn_studio_base(&tn->theme, !strcmp(tn_str(scene, "theme", "dark"), "light"));
    tn->theme.plain_type = !tn_flag(scene, "pixel_type", true);
    tn->theme.fine_icons = strcmp(tn_str(scene, "icons", "bold"), "regular") == 0;
    if (!tn->theme.ink || tn->theme.colour || tn->glass == TN_GLASS_INK16) {
        /* Low-depth paper keeps its high-contrast defaults. "accent" alone is the
         * older, shorter form. */
        const cJSON *palette = cJSON_GetObjectItemCaseSensitive(scene, "palette");
        take_palette(tn, palette);
        /* And over that, a palette that arrives as a value ("palette_bind"):
         * colours taken from an album's cover, say. */
        const char *bound = tn_str(scene, "palette_bind", NULL);
        if (bound) take_palette(tn, cJSON_GetObjectItemCaseSensitive(tn->data, bound));
        const char *accent = tn_str(scene, "accent", NULL);
        if (tn_hex(accent, &tn->theme.accent)) {
            tn->theme.accent_set = true;
            /* What is written on it has to be read on it: unless the palette says. */
            if (!cJSON_GetObjectItemCaseSensitive(palette, "on_accent")) tn->theme.on_accent = tn_color_on(tn->theme.accent);
        }
    }
    if (strcmp(look, "os7") == 0 && !tn->theme.ink && !tn_str(scene, "theme", NULL) &&
        !cJSON_GetObjectItemCaseSensitive(scene, "palette")) {
        /* Left to itself System 7 is black on white, on a lit glass too. */
        tn->theme.text = lv_color_black();
        tn->theme.card = lv_color_white();
    }
    tn_theme_look(&tn->theme, studio ? TN_LOOK_STUDIO : strcmp(look, "os7") == 0 ? TN_LOOK_OS7 : TN_LOOK_SOFT, w < h ? w : h);

    /* The old tiles go once the page that used them is gone, below. */
    uint8_t *old_checker = tn->checker_px, *old_stripes = tn->stripes_px;
    tn->checker_px = tn->stripes_px = NULL;
    if (tn->theme.look == TN_LOOK_OS7) {
        const int period = 2 * tn->theme.unit, side = (TILE / period) * period;
        tn->checker_px = pattern(tn, &tn->checker, side, side, checker_at);
        tn->stripes_px = pattern(tn, &tn->stripes, TILE, period, stripe_at);
    }

    /* The scene's values are what shows until the host sets a key; a value the
     * host has set stays over a reload. */
    const cJSON *defaults = cJSON_GetObjectItemCaseSensitive(scene, "data");
    const cJSON *item;
    cJSON_ArrayForEach(item, defaults) {
        if (!cJSON_GetObjectItemCaseSensitive(tn->data, item->string))
            cJSON_AddItemToObject(tn->data, item->string, cJSON_Duplicate(item, true));
    }

    /* The same panel built again keeps its page; another panel opens on its
     * first, not on whichever page the last one was left at. */
    int page = !another && tn->page < cJSON_GetArraySize(list) ? tn->page : 0;
    if ((first || another) && page_bind_key(tn)) {   /* or on the page its value names */
        const int named = page_bound(tn, tn_value(tn, page_bind_key(tn)));
        if (named >= 0) page = named;
    }
    tn->page = page;
    tn_show_page(tn, page, first);
    tn_build_alerts(tn);
    free(old_checker);
    free(old_stripes);
    fonts_spare_later(tn);
    /* The level a hand set on the screen's sheet, as the server kept it. */
    const int light = LV_CLAMP(10, (int)tn_num(scene, "light", 100), 100);
    if (light != tn->light) { tn->light = light; light_tell(tn); }
    /* And how firm a touch is taken, and the ring a hand chose there. */
    const char *feel = tn_str(scene, "touch", "normal");
    tn->touch = strcmp(feel, "light") == 0 ? TN_TOUCH_LIGHT : strcmp(feel, "firm") == 0 ? TN_TOUCH_FIRM : TN_TOUCH_NORMAL;
    touch_apply(tn);
    tn->mark_own = tn_flag(scene, "touch_ring", false);
    mark_want(tn);
    if (sheet_up && !another && !tn->theme.ink && tn_flag(scene, "sheet", true)) sheet_open(tn, false);
    if (another) rest_rise(tn);
    return true;
}
