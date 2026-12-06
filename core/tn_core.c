/* The instance: scene, values, pages, fonts. Components are in tn_components.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tn_internal.h"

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

/* Black or white, whichever reads on a colour. */
lv_color_t tn_color_on(lv_color_t c)
{
    /* By how light the eye finds it (green counts most, blue least). LVGL's own
     * brightness weighs blue heaviest, which put white on amber and black on violet. */
    const int light = (299 * c.red + 587 * c.green + 114 * c.blue) / 1000;
    return light > 150 ? lv_color_hex(0x15120C) : lv_color_white();
}

/* ---- sizes and fonts ----------------------------------------------------- */

int32_t tn_px(const tn_t *tn, int32_t design)
{
    if (design == 0) return 0;
    int32_t v = (design * tn->scale_pct + (design > 0 ? 50 : -50)) / 100;
    if (v == 0) v = design > 0 ? 1 : -1;
    return v;
}

static const lv_font_t *font_get(tn_t *tn, int face, int32_t px)
{
    for (int i = 0; i < tn->font_count; i++)
        if (tn->fonts[i].face == face && tn->fonts[i].px == px) return tn->fonts[i].font;
    if (tn->font_count == TN_FONT_SLOTS) return LV_FONT_DEFAULT;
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
    tn->fonts[tn->font_count].face = face;
    tn->fonts[tn->font_count].px = px;
    tn->fonts[tn->font_count].font = font;
    tn->font_count++;
    return font;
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
const lv_font_t *tn_font_named(tn_t *tn, const char *name, int32_t design_px)
{
    static const struct { const char *name; int face; } FACES[] = {
        {"regular", FACE_REGULAR}, {"semibold", FACE_SEMIBOLD}, {"display", FACE_DISPLAY}, {"outfit", FACE_OUTFIT},
        {"pixel", FACE_PIXEL}, {"pixel-bold", FACE_PIXEL_BOLD}, {"dot", FACE_DOT}, {"condensed", FACE_CONDENSED}, {"chicago", FACE_CHICAGO},
    };
    int face = FACE_REGULAR;
    for (size_t i = 0; i < sizeof FACES / sizeof *FACES; i++)
        if (name && strcmp(name, FACES[i].name) == 0) face = FACES[i].face;
    return font_get(tn, face, tn_px(tn, design_px));
}

const lv_font_t *tn_icon_font(tn_t *tn, int32_t design_px)
{
    return font_get(tn, tn->theme.fine_icons ? FACE_ICONS_REGULAR : FACE_ICONS, tn_px(tn, design_px));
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
        if (hex && hex[0] == '#' && strlen(hex) == 7) *COLOURS[i].into = lv_color_hex((uint32_t)strtoul(hex + 1, NULL, 16));
    }
    if (!tn_str(palette, "border", NULL)) tn->theme.border_color = tn->theme.line;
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
    if (held) cJSON_ReplaceItemInObjectCaseSensitive(tn->data, key, value);
    else cJSON_AddItemToObject(tn->data, key, value);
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
    if (bound && strcmp(bound, key) == 0 && (!tn->theme.ink || tn->theme.colour) && cJSON_IsObject(value)) {
        take_palette(tn, value);
        /* Not at once: the parts that follow a colour of their own are fading
         * to it, and the page is built again under them when they are there. */
        if (tn->retheme_timer) lv_timer_delete(tn->retheme_timer);
        tn->retheme_timer = lv_timer_create(retheme, tn->theme.motion ? 650 : 1, tn);
        lv_timer_set_repeat_count(tn->retheme_timer, 1);
        lv_timer_set_auto_delete(tn->retheme_timer, false);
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
    for (int i = 0; i < tn->image_count; i++)
        if (strcmp(tn->images[i].key, key) == 0) return tn->images[i].px ? &tn->images[i].dsc : NULL;
    return NULL;
}

bool tn_set_image(tn_t *tn, const char *key, int32_t w, int32_t h, const uint8_t *pixels)
{
    if (!key || w <= 0 || h <= 0 || !pixels) return false;
    tn_image_t *slot = NULL;
    for (int i = 0; i < tn->image_count; i++)
        if (strcmp(tn->images[i].key, key) == 0) slot = &tn->images[i];
    if (!slot) {
        if (tn->image_count == TN_IMAGE_SLOTS) return false;
        slot = &tn->images[tn->image_count++];
        memset(slot, 0, sizeof *slot);
        snprintf(slot->key, sizeof slot->key, "%s", key);
    }
    const int bytes = tn_image_bytes_per_pixel(tn);
    uint8_t *px = malloc((size_t)w * h * bytes);
    if (!px) return false;
    memcpy(px, pixels, (size_t)w * h * bytes);
    uint8_t *old = slot->px;
    slot->px = px;
    memset(&slot->dsc, 0, sizeof slot->dsc);
    slot->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    slot->dsc.header.cf = bytes == 1 ? LV_COLOR_FORMAT_L8 : LV_COLOR_FORMAT_RGB565;
    slot->dsc.header.w = (uint32_t)w;
    slot->dsc.header.h = (uint32_t)h;
    slot->dsc.header.stride = (uint32_t)(w * bytes);
    slot->dsc.data = px;
    slot->dsc.data_size = (uint32_t)(w * h * bytes);
    tn_images_changed(tn, key);   /* every place that shows it takes the new one */
    free(old);
    return true;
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

/* The next page a swipe lands on in a direction, or -1. */
static int neighbour(const tn_t *tn, int from, int step)
{
    for (int i = from + step; i >= 0 && i < tn_page_count(tn); i += step)
        if (!is_detail(tn, i)) return i;
    return -1;
}

static void on_gesture(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_active());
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

void tn_show_page(tn_t *tn, int index, bool animate)
{
    int count = tn_page_count(tn);
    if (count == 0) return;
    if (index < 0) index = 0;
    if (index >= count) index = count - 1;
    /* Keys that are up go with their page. They stay over a page that is only
     * built again (a new palette, a scene loaded again): they hold nothing of it. */
    if (index != tn->page) tn_keys_close(tn);
    const cJSON *page = cJSON_GetArrayItem(pages(tn), index);
    bool forward = index >= tn->page;
    const bool detail = is_detail(tn, index);
    if (detail && !is_detail(tn, tn->page)) tn->back_page = tn->page;
    if (detail) forward = true;
    else if (is_detail(tn, tn->page)) forward = false;   /* the way back */
    tn->page = index;

    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_remove_style_all(screen);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, tn->theme.page, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(screen, tn->theme.text, 0);
    lv_obj_set_style_text_font(screen, tn_font(tn, TN_TYPE_BODY), 0);
    lv_obj_add_event_cb(screen, on_gesture, LV_EVENT_GESTURE, tn);

    const bool os7 = tn->theme.look == TN_LOOK_OS7;
    int32_t pad = tn_px(tn, (int32_t)tn_num(page, "pad", tn_num(tn->scene, "pad", 16)));   /* a page may have its own */
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_t *holder = screen;
    if (os7) {
        /* The desktop: the 50% pattern, a menu bar, and the windows under it
         * with room at the right and the bottom for their shadows. */
        lv_obj_set_style_bg_image_src(screen, &tn->checker, 0);
        lv_obj_set_style_bg_image_tiled(screen, true, 0);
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
    if (background) {
        lv_obj_t *picture = tn_build_picture(tn, screen, background);
        if (picture) {
            lv_obj_add_flag(picture, LV_OBJ_FLAG_FLOATING);
            lv_obj_set_size(picture, lv_display_get_horizontal_resolution(tn->display),
                            lv_display_get_vertical_resolution(tn->display));
            lv_obj_set_pos(picture, -lv_obj_get_style_pad_left(screen, 0), -lv_obj_get_style_pad_top(screen, 0));
            lv_obj_move_to_index(picture, 0);
        }
    }

    if (detail) {
        lv_obj_t *head = tn_build_back_header(tn, holder, tn_str(page, "title", tn_str(page, "id", "")));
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
    tn->root = root;

    int regular = 0;
    for (int i = 0; i < count; i++) regular += !is_detail(tn, i);
    /* One dot a page; os7 has them in its menu bar, and a scene with tabs of
     * its own drawing says "dots": false. */
    if (regular > 1 && !os7 && !detail && tn_flag(tn->scene, "dots", true)) {
        lv_obj_t *dots = lv_obj_create(screen);
        lv_obj_remove_style_all(dots);
        lv_obj_set_size(dots, lv_pct(100), tn_px(tn, 8));
        lv_obj_set_flex_flow(dots, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(dots, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(dots, tn_px(tn, 8), 0);
        for (int i = 0; i < count; i++) {
            if (is_detail(tn, i)) continue;
            lv_obj_t *dot = lv_obj_create(dots);
            lv_obj_remove_style_all(dot);
            lv_obj_set_size(dot, tn_px(tn, i == index ? 20 : 8), tn_px(tn, 8));
            lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
            lv_obj_set_style_bg_color(dot, i == index ? tn->theme.text : tn->theme.line, 0);
        }
    }

    bool move = animate && tn->theme.motion && tn->shown;
    if (move) {
        lv_screen_load_anim(screen, forward ? LV_SCREEN_LOAD_ANIM_MOVE_LEFT : LV_SCREEN_LOAD_ANIM_MOVE_RIGHT,
                            340, 0, true);
    } else {
        /* Which page is the one to delete depends on whether another was still
         * sliding in. If none was, it is the page on the glass. If one was,
         * loading this page finishes that slide first, and LVGL itself deletes
         * the page the slide was leaving (every slide here is started with
         * auto-delete); what is left over is the page that was sliding in.
         * Deleting the page on the glass in that case deleted it twice. */
        lv_obj_t *on_glass = lv_display_get_screen_active(tn->display);
        lv_obj_t *arriving = lv_display_get_screen_loading(tn->display);
        lv_obj_t *old = arriving && arriving != on_glass ? arriving : on_glass;
        lv_screen_load(screen);
        if (old && old != screen) lv_obj_delete(old);
        if (animate && tn->theme.motion && root) entrance(tn, root);
    }
    tn->shown = true;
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

int32_t tn_scale_pct(const tn_t *tn) { return tn->scale_pct; }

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
 * Paper does not rest; it has no light to save. */
static void veil_opa(void *o, int32_t v) { lv_obj_set_style_bg_opa(o, (lv_opa_t)v, 0); }
static void rest_tick(lv_timer_t *timer);
static void veil_touched(lv_event_t *e) { rest_tick(((tn_t *)lv_event_get_user_data(e))->rest_timer); }

static void rest_set(tn_t *tn, int level)
{
    if (level < 0) level = 0;
    if (level > 100) level = 100;
    if (level == tn->rest_level) return;
    const bool waking = level > tn->rest_level;
    tn->rest_level = level;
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
    /* While it rests the veil takes the touch that wakes it. */
    if (level < 100) lv_obj_add_flag(tn->veil, LV_OBJ_FLAG_CLICKABLE);
    else lv_obj_remove_flag(tn->veil, LV_OBJ_FLAG_CLICKABLE);
    if (tn->host.brightness) { tn->host.brightness(level, tn->host.ctx); return; }
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, tn->veil);
    lv_anim_set_exec_cb(&a, veil_opa);
    lv_anim_set_values(&a, lv_obj_get_style_bg_opa(tn->veil, 0), (100 - level) * 255 / 100);
    lv_anim_set_duration(&a, waking ? 180 : 900);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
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

static void rest_tick(lv_timer_t *timer)
{
    tn_t *tn = lv_timer_get_user_data(timer);
    const cJSON *rest = tn->scene ? cJSON_GetObjectItemCaseSensitive(tn->scene, "rest") : NULL;
    int level = 100;
    if (cJSON_IsObject(rest) && !tn->theme.ink) {
        const cJSON *held = tn_value(tn, tn_str(rest, "wake", NULL));
        if (cJSON_IsTrue(held) || (cJSON_IsNumber(held) && held->valuedouble != 0) ||
            (cJSON_IsString(held) && (strcmp(held->valuestring, "on") == 0 || strcmp(held->valuestring, "home") == 0)))
            lv_display_trigger_activity(tn->display);
        const double idle = lv_display_get_inactive_time(tn->display) / 1000.0;
        const cJSON *night = cJSON_GetObjectItemCaseSensitive(rest, "night");
        const bool dark = cJSON_IsObject(night) && is_night(tn, night);
        const double after = dark ? tn_num(night, "after", tn_num(rest, "after", 0)) : tn_num(rest, "after", 0);
        const double off = dark ? tn_num(night, "off_after", tn_num(rest, "off_after", 0)) : tn_num(rest, "off_after", 0);
        if (dark) level = (int)tn_num(night, "awake", 100);
        if (after > 0 && idle >= after) {
            const int dim = (int)(dark ? tn_num(night, "level", 5) : tn_num(rest, "level", 30));
            if (dim < level) level = dim;
        }
        if (off > 0 && idle >= off) level = 0;
    }
    rest_set(tn, level);
}

int tn_brightness(const tn_t *tn) { return tn->rest_level; }

/* ---- scene --------------------------------------------------------------- */

static void clock_timer(lv_timer_t *t) { tn_clock_tick(lv_timer_get_user_data(t)); }

tn_t *tn_create(lv_display_t *display, tn_glass_t glass, const tn_host_t *host)
{
    tn_t *tn = calloc(1, sizeof *tn);
    if (!tn) return NULL;
    tn->display = display;
    tn->glass = glass;
    if (host) tn->host = *host;
    tn->scale_pct = 100;
    tn->data = cJSON_CreateObject();
    tn_theme_pick(&tn->theme, NULL, glass);
    tn->clock_timer = lv_timer_create(clock_timer, 1000, tn);
    tn->rest_level = 100;
    tn->rest_timer = lv_timer_create(rest_tick, 250, tn);
    return tn;
}

void tn_destroy(tn_t *tn)
{
    if (!tn) return;
    lv_timer_delete(tn->clock_timer);
    if (tn->retheme_timer) lv_timer_delete(tn->retheme_timer);
    lv_timer_delete(tn->rest_timer);
    tn_keys_close(tn);
    if (tn->alerts) lv_obj_delete(tn->alerts);
    if (tn->veil) lv_obj_delete(tn->veil);
    tn->root = NULL;
    lv_obj_t *blank = lv_obj_create(NULL);
    lv_obj_t *old = lv_display_get_screen_active(tn->display);
    lv_screen_load(blank);
    if (old) lv_obj_delete(old);
    for (int i = 0; i < tn->font_count; i++) lv_tiny_ttf_destroy(tn->fonts[i].font);
    cJSON_Delete(tn->scene);
    cJSON_Delete(tn->data);
    free(tn->bindings);
    free(tn->built);
    free(tn->checker_px);
    free(tn->stripes_px);
    for (int i = 0; i < tn->image_count; i++) free(tn->images[i].px);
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
    /* The alerts of the scene that is leaving hold on to its nodes: they go first. */
    if (tn->alerts) { lv_obj_delete(tn->alerts); tn->alerts = NULL; }
    cJSON_Delete(tn->scene);
    tn->scene = scene;

    int32_t w = lv_display_get_horizontal_resolution(tn->display);
    int32_t h = lv_display_get_vertical_resolution(tn->display);

    tn_theme_pick(&tn->theme, tn_str(scene, "theme", NULL), tn->glass);
    tn->theme.plain_type = !tn_flag(scene, "pixel_type", true);
    tn->theme.fine_icons = strcmp(tn_str(scene, "icons", "bold"), "regular") == 0;
    if (!tn->theme.ink || tn->theme.colour) {
        /* A palette names the colours of a lit glass one by one ("#RRGGBB").
         * Paper keeps its inks, unless it prints colour. "accent" alone is the
         * older, shorter form. */
        const cJSON *palette = cJSON_GetObjectItemCaseSensitive(scene, "palette");
        take_palette(tn, palette);
        /* And over that, a palette that arrives as a value ("palette_bind"):
         * colours taken from an album's cover, say. */
        const char *bound = tn_str(scene, "palette_bind", NULL);
        if (bound) take_palette(tn, cJSON_GetObjectItemCaseSensitive(tn->data, bound));
        const char *accent = tn_str(scene, "accent", NULL);
        if (accent && accent[0] == '#') {
            tn->theme.accent = lv_color_hex((uint32_t)strtoul(accent + 1, NULL, 16));
            /* What is written on it has to be read on it: unless the palette says. */
            if (!cJSON_GetObjectItemCaseSensitive(palette, "on_accent")) tn->theme.on_accent = tn_color_on(tn->theme.accent);
        }
    }
    const char *look = tn_str(scene, "look", "soft");
    if (strcmp(look, "os7") == 0 && !tn->theme.ink && !tn_str(scene, "theme", NULL) &&
        !cJSON_GetObjectItemCaseSensitive(scene, "palette")) {
        /* Left to itself System 7 is black on white, on a lit glass too. */
        tn->theme.text = lv_color_black();
        tn->theme.card = lv_color_white();
    }
    tn_theme_look(&tn->theme, strcmp(look, "os7") == 0 ? TN_LOOK_OS7 : TN_LOOK_SOFT, w < h ? w : h);

    /* The old tiles go once the page that used them is gone, below. */
    uint8_t *old_checker = tn->checker_px, *old_stripes = tn->stripes_px;
    tn->checker_px = tn->stripes_px = NULL;
    if (tn->theme.look == TN_LOOK_OS7) {
        const int period = 2 * tn->theme.unit, side = (TILE / period) * period;
        tn->checker_px = pattern(tn, &tn->checker, side, side, checker_at);
        tn->stripes_px = pattern(tn, &tn->stripes, TILE, period, stripe_at);
    }

    tn->scale_pct = (int32_t)(tn_num(scene, "scale", 1.0) * 100.0 * (w < h ? w : h) / 480.0);
    if (tn->scale_pct < 25) tn->scale_pct = 25;

    /* The scene's values are what shows until the host sets a key; a value the
     * host has set stays over a reload. */
    const cJSON *defaults = cJSON_GetObjectItemCaseSensitive(scene, "data");
    const cJSON *item;
    cJSON_ArrayForEach(item, defaults) {
        if (!cJSON_GetObjectItemCaseSensitive(tn->data, item->string))
            cJSON_AddItemToObject(tn->data, item->string, cJSON_Duplicate(item, true));
    }

    int page = tn->page < cJSON_GetArraySize(list) ? tn->page : 0;
    tn->page = page;
    tn_show_page(tn, page, first);
    tn_build_alerts(tn);
    free(old_checker);
    free(old_stripes);
    return true;
}
