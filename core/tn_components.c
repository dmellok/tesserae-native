/* Components: what a scene node becomes. Each takes its colours from the theme
 * and its sizes from tn_px(), so one description draws on any glass. */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>

#include "tn_internal.h"
#include "lvgl_private.h"   /* a playing camera draws what lies over it into a layer of its own */

/* Muted text is the text colour, thinner, so it follows a card that inverts.
 * With black and white alone a thinner stroke would break up, so there muted
 * text is plain ink. */
/* Six inks have no grey either: a thinner stroke would print as specks. */
#define MUTED_OPA ((tn->glass == TN_GLASS_INK2 || tn->glass == TN_GLASS_INK6 || tn->theme.look == TN_LOOK_OS7) ? LV_OPA_COVER : STUDIO ? 184 : 150)
#define OS7 (tn->theme.look == TN_LOOK_OS7)
#define STUDIO (tn->theme.look == TN_LOOK_STUDIO)

/* ---- parts --------------------------------------------------------------- */

static lv_obj_t *box(lv_obj_t *parent)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return o;
}

static lv_obj_t *flex(lv_obj_t *parent, bool row)
{
    lv_obj_t *o = box(parent);
    lv_obj_set_flex_flow(o, row ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
    lv_obj_set_width(o, lv_pct(100));
    lv_obj_set_height(o, LV_SIZE_CONTENT);
    return o;
}

static lv_obj_t *spacer(lv_obj_t *parent)
{
    lv_obj_t *o = box(parent);
    lv_obj_set_size(o, 1, 1);
    lv_obj_set_flex_grow(o, 1);
    return o;
}

static lv_obj_t *text(tn_t *tn, lv_obj_t *parent, const char *s, tn_type_t type, bool muted)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_set_style_text_font(l, tn_font(tn, type), 0);
    if (muted) lv_obj_set_style_text_opa(l, MUTED_OPA, 0);
    if (type == TN_TYPE_LABEL && !OS7 && !STUDIO) {
        lv_obj_set_style_text_letter_space(l, tn_px(tn, 1), 0);
        char up[96];
        size_t i = 0;
        for (; s && s[i] && i < sizeof up - 1; i++) up[i] = (char)(((unsigned char)s[i] < 128) ? toupper((unsigned char)s[i]) : s[i]);
        up[i] = 0;
        lv_label_set_text(l, up);
    } else {
        lv_label_set_text(l, s ? s : "");
    }
    return l;
}

static lv_obj_t *icon(tn_t *tn, lv_obj_t *parent, const char *name, int32_t design_px)
{
    char utf8[5];
    if (!tn_icon_utf8(name, utf8)) return NULL;
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_set_style_text_font(l, tn_icon_font(tn, design_px), 0);
    lv_label_set_text(l, utf8);
    return l;
}

/* Large figures without the air a font keeps above and below a line: the box is
 * as high as a digit and its bottom is the baseline, so what stands beside or
 * under a figure is set against the ink and not against the line. */
static lv_obj_t *figure(tn_t *tn, lv_obj_t *parent, tn_type_t type)
{
    const lv_font_t *font = tn_font(tn, type);
    lv_font_glyph_dsc_t g;
    int32_t digit = lv_font_get_glyph_dsc(font, &g, '0', 0) ? g.box_h : font->line_height - font->base_line;
    lv_obj_t *wrap = box(parent);
    lv_obj_add_flag(wrap, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_set_size(wrap, LV_SIZE_CONTENT, digit);
    lv_obj_t *l = text(tn, wrap, "", type, false);
    lv_obj_align(l, LV_ALIGN_BOTTOM_LEFT, 0, font->base_line);
    return l;
}

static const lv_style_prop_t EASE_PROPS[] = {LV_STYLE_BG_COLOR, LV_STYLE_TEXT_COLOR, LV_STYLE_BORDER_COLOR,
                                             LV_STYLE_TRANSLATE_X, LV_STYLE_BG_OPA, 0};
static lv_style_transition_dsc_t EASE;

static void ease(tn_t *tn, lv_obj_t *o)
{
    if (!tn->theme.motion) return;
    if (!EASE.props) lv_style_transition_dsc_init(&EASE, EASE_PROPS, lv_anim_path_ease_out, 220, 0, NULL);
    lv_obj_set_style_transition(o, &EASE, 0);
    lv_obj_set_style_transition(o, &EASE, LV_STATE_CHECKED);
    lv_obj_set_style_transition(o, &EASE, LV_STATE_PRESSED);
}

/* ---- scrolling -------------------------------------------------------------
 *
 * "scroll": true on a row, a column, an each or a list: what does not fit is
 * reached with a finger. On a lit glass it follows the finger, runs on when
 * let go and springs back at its ends. Nothing moves on paper: there a swipe
 * turns to the next windowful at once, and a mark at the edge says how far
 * through one is. "snap": "start" or "center" brings a child to rest there. */
typedef struct { tn_t *tn; bool row; int32_t from, sx, sy; } scroll_t;

/* Where the row has to stand for child i to rest at its snap point. */
static int32_t snap_target(lv_obj_t *o, bool row, lv_obj_t *child)
{
    const lv_scroll_snap_t how = row ? lv_obj_get_scroll_snap_x(o) : lv_obj_get_scroll_snap_y(o);
    lv_area_t a, c;
    lv_obj_get_coords(o, &a);
    lv_obj_get_coords(child, &c);
    const int32_t at = row ? lv_obj_get_scroll_x(o) : lv_obj_get_scroll_y(o);
    const int32_t pad0 = row ? lv_obj_get_style_pad_left(o, 0) : lv_obj_get_style_pad_top(o, 0);
    const int32_t pad1 = row ? lv_obj_get_style_pad_right(o, 0) : lv_obj_get_style_pad_bottom(o, 0);
    const int32_t o0 = row ? a.x1 : a.y1, o1 = row ? a.x2 : a.y2, c0 = row ? c.x1 : c.y1, c1 = row ? c.x2 : c.y2;
    if (how == LV_SCROLL_SNAP_CENTER) return at + (c0 + c1) / 2 - (o0 + pad0 + o1 - pad1) / 2;
    if (how == LV_SCROLL_SNAP_END) return at + c1 - (o1 - pad1);
    return at + c0 - (o0 + pad0);
}

static void snap_from(lv_event_t *e)
{
    scroll_t *s = lv_event_get_user_data(e);
    lv_obj_t *o = lv_event_get_current_target_obj(e);
    s->from = s->row ? lv_obj_get_scroll_x(o) : lv_obj_get_scroll_y(o);
}

/* A row that snaps turns like pages: as the finger lifts it goes on to the
 * next child the way it was swiped, one child however fast the swipe. (LVGL's
 * own limit to one child misses at a "start" snap.) */
static void snap_one(lv_event_t *e)
{
    scroll_t *s = lv_event_get_user_data(e);
    lv_obj_t *o = lv_event_get_current_target_obj(e);
    const int32_t now = s->row ? lv_obj_get_scroll_x(o) : lv_obj_get_scroll_y(o);
    const int n = (int)lv_obj_get_child_count(o);
    int rest = -1, best = 0;
    for (int i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(o, i);
        if (lv_obj_has_flag_any(c, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_FLOATING) || !lv_obj_has_flag(c, LV_OBJ_FLAG_SNAPPABLE)) continue;
        const int32_t d = LV_ABS(snap_target(o, s->row, c) - s->from);
        if (rest < 0 || d < best) { rest = i; best = d; }
    }
    if (rest < 0) return;
    const int32_t moved = now - s->from, least = tn_px(s->tn, 12);
    int to = rest;
    for (int i = rest + (moved > 0 ? 1 : -1); moved > least || moved < -least; i += moved > 0 ? 1 : -1) {
        if (i < 0 || i >= n) break;
        lv_obj_t *c = lv_obj_get_child(o, i);
        if (lv_obj_has_flag_any(c, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_FLOATING) || !lv_obj_has_flag(c, LV_OBJ_FLAG_SNAPPABLE)) continue;
        to = i;
        break;
    }
    int32_t target = snap_target(o, s->row, lv_obj_get_child(o, to));
    const int32_t most = now + (s->row ? lv_obj_get_scroll_right(o) : lv_obj_get_scroll_bottom(o));
    if (target > most) target = most;
    if (target < 0) target = 0;
    lv_indev_t *finger = lv_event_get_param(e);
    if (finger) lv_indev_reset(finger, o);   /* no throw of its own */
    if (s->row) lv_obj_scroll_to_x(o, target, LV_ANIM_ON);
    else lv_obj_scroll_to_y(o, target, LV_ANIM_ON);
}

static void scroll_swipe(lv_event_t *e)
{
    scroll_t *s = lv_event_get_user_data(e);
    lv_obj_t *o = lv_event_get_current_target_obj(e);
    lv_indev_t *finger = lv_indev_active();
    if (!finger) return;
    const lv_dir_t dir = lv_indev_get_gesture_dir(finger);
    const bool along = s->row ? (dir == LV_DIR_LEFT || dir == LV_DIR_RIGHT) : (dir == LV_DIR_TOP || dir == LV_DIR_BOTTOM);
    if (!along) {   /* across it: the page's own, a swipe to the next page */
        lv_obj_send_event(lv_obj_get_screen(o), LV_EVENT_GESTURE, lv_event_get_param(e));
        return;
    }
    const bool on = dir == LV_DIR_LEFT || dir == LV_DIR_TOP;   /* further into it */
    const int32_t window = s->row ? lv_obj_get_content_width(o) : lv_obj_get_content_height(o);
    const int32_t left = on ? (s->row ? lv_obj_get_scroll_right(o) : lv_obj_get_scroll_bottom(o))
                            : (s->row ? lv_obj_get_scroll_left(o) : lv_obj_get_scroll_top(o));
    int32_t by = window * 4 / 5;   /* a little of the last windowful stays, to read on from */
    if (by > left) by = left;
    lv_indev_wait_release(finger);   /* the finger lifting is not a tap on what it started on */
    if (by <= 0) return;
    if (on) by = -by;
    lv_obj_scroll_by(o, s->row ? by : 0, s->row ? 0 : by, LV_ANIM_OFF);
}

/* Paper's mark: a short rule at the far edge, as long as the share that is seen. */
static void scroll_mark(lv_event_t *e)
{
    scroll_t *s = lv_event_get_user_data(e);
    tn_t *tn = s->tn;
    lv_obj_t *o = lv_event_get_current_target_obj(e);
    int32_t before = s->row ? lv_obj_get_scroll_left(o) : lv_obj_get_scroll_top(o);
    int32_t after = s->row ? lv_obj_get_scroll_right(o) : lv_obj_get_scroll_bottom(o);
    if (before < 0) before = 0;
    if (after < 0) after = 0;
    if (before + after == 0) return;
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    const int32_t len = s->row ? lv_area_get_width(&a) : lv_area_get_height(&a), thick = tn_px(tn, 4);
    int32_t bar = (int32_t)((int64_t)len * len / (len + before + after));
    if (bar < tn_px(tn, 28)) bar = tn_px(tn, 28);
    if (bar > len) bar = len;
    const int32_t at = (int32_t)((int64_t)(len - bar) * before / (before + after));
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = tn->theme.text;
    d.bg_opa = LV_OPA_COVER;
    d.radius = OS7 ? 0 : thick / 2;
    lv_area_t mark = a;
    if (s->row) { mark.y1 = a.y2 - thick + 1; mark.x1 = a.x1 + at; mark.x2 = mark.x1 + bar - 1; }
    else { mark.x1 = a.x2 - thick + 1; mark.y1 = a.y1 + at; mark.y2 = mark.y1 + bar - 1; }
    lv_draw_rect(lv_event_get_layer(e), &d, &mark);
}

/* Freed a moment later, not as the node goes: a list that empties itself as it
 * goes scrolls once more, and its snap is told. */
static void scroll_free(void *s) { free(s); }
static void scroll_gone(lv_event_t *e) { lv_async_call(scroll_free, lv_event_get_user_data(e)); }

/* ---- a scroll's step moved, not drawn -------------------------------------
 *
 * A step of a scroll shows mostly what the step before did, a few rows along.
 * Where the host keeps the page as shown and can move part of it
 * (host.glass_moved), the pixels are moved there, and only what comes into
 * view, and whatever lies over the scroll, is drawn again. LVGL alone draws
 * the whole of what scrolls at every step: a column of cards took 30 ms of an
 * ESP32-S3 each time (Waveshare 4", 11 Dec 2026). Only where all that shows
 * in the scroll is its own children over plain colour: no picture or
 * gradient behind it, nothing that stays put showing through it, no camera on
 * the glass. Anywhere else the step is drawn whole, as before. */

/* Whether `o` draws nothing over `r` but plain colour, or nothing at all. */
static bool plain_over(lv_obj_t *o, const lv_area_t *r)
{
    if (lv_obj_get_class(o) != &lv_obj_class) return false;
    if (lv_obj_get_style_opa(o, LV_PART_MAIN) < LV_OPA_MAX || lv_obj_get_layer_type(o) != LV_LAYER_TYPE_NONE) return false;
    lv_area_t c;
    lv_obj_get_coords(o, &c);
    const int32_t radius = lv_obj_get_style_radius(o, LV_PART_MAIN);
    if (lv_obj_get_style_clip_corner(o, LV_PART_MAIN) && radius && !lv_area_is_in(r, &c, radius)) return false;
    const lv_opa_t bg = lv_obj_get_style_bg_opa(o, LV_PART_MAIN);
    if (bg > LV_OPA_MIN) {
        if (lv_obj_get_style_bg_grad_dir(o, LV_PART_MAIN) != LV_GRAD_DIR_NONE || lv_obj_get_style_bg_grad(o, LV_PART_MAIN) ||
            lv_obj_get_style_bg_image_src(o, LV_PART_MAIN) || !lv_area_is_in(r, &c, radius)) return false;
        /* a shadow under colour that lets it through */
        if (bg < LV_OPA_MAX && lv_obj_get_style_shadow_width(o, LV_PART_MAIN) && lv_obj_get_style_shadow_opa(o, LV_PART_MAIN) > LV_OPA_MIN) return false;
    }
    const int32_t edge = lv_obj_get_style_border_width(o, LV_PART_MAIN);
    if (edge > 0 && lv_obj_get_style_border_opa(o, LV_PART_MAIN) > LV_OPA_MIN) {
        lv_area_t in = c;
        lv_area_increase(&in, -edge, -edge);
        if (!lv_area_is_in(r, &in, LV_MAX(radius - edge, 0))) return false;
    }
    /* Nothing drawn over it by the renderer's own hand. */
    for (uint32_t i = 0; i < lv_obj_get_event_count(o); i++) {
        const uint32_t f = lv_obj_get_event_dsc(o, i)->filter & ~(uint32_t)LV_EVENT_PREPROCESS;
        if (f == LV_EVENT_ALL || (f >= LV_EVENT_DRAW_MAIN_BEGIN && f <= LV_EVENT_DRAW_TASK_ADDED)) return false;
    }
    return true;
}

/* What lies over the scroll and does not move with it: drawn again where it
 * is and where its pixels were moved to. */
#define MOVED_OVER 12
typedef struct { lv_area_t a[MOVED_OVER]; int n; bool full; } over_t;

static void over_add(over_t *v, const lv_area_t *a)
{
    for (int i = 0; i < v->n; i++) if (lv_area_is_in(a, &v->a[i], 0)) return;
    if (v->n < MOVED_OVER) v->a[v->n++] = *a;
    else v->full = true;
}

static void over_obj(over_t *v, lv_obj_t *o, const lv_area_t *r)
{
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return;
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    const int32_t ext = lv_obj_get_ext_draw_size(o);
    lv_area_increase(&a, ext, ext);
    if (lv_area_intersect(&a, &a, r)) over_add(v, &a);
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) over_obj(v, lv_obj_get_child(o, i), r);
}

static void scroll_moved(lv_event_t *e)
{
    scroll_t *s = lv_event_get_user_data(e);
    lv_obj_t *o = lv_event_get_current_target_obj(e);
    tn_t *tn = s->tn;
    const int32_t sx = lv_obj_get_scroll_x(o), sy = lv_obj_get_scroll_y(o);
    const int32_t dx = s->sx - sx, dy = s->sy - sy;   /* how far its children went */
    s->sx = sx;
    s->sy = sy;
    tn->moved = false;
    if (!tn->host.glass_moved || !tn->page_kept || tn->watching || (dx && dy) || (!dx && !dy)) return;
    lv_display_t *d = tn->display;
    lv_obj_t *screen = lv_display_get_screen_active(d);
    if (lv_obj_get_screen(o) != screen || lv_display_get_screen_loading(d) || d->prev_scr) return;

    /* What shows of it: what LVGL would draw again. */
    lv_area_t r;
    lv_obj_get_coords(o, &r);
    const int32_t ext = lv_obj_get_ext_draw_size(o);
    lv_area_increase(&r, ext, ext);
    if (!lv_obj_area_is_visible(o, &r)) return;
    const int32_t w = lv_area_get_width(&r), h = lv_area_get_height(&r);
    if (LV_ABS(dx) * 2 >= w || LV_ABS(dy) * 2 >= h) return;   /* little of it the same */
    int32_t cam[4];
    if (tn_glass_rect(tn, cam)) {
        const lv_area_t c = {cam[0], cam[1], cam[0] + cam[2] - 1, cam[1] + cam[3] - 1};
        lv_area_t both;
        if (lv_area_intersect(&both, &c, &r)) return;
    }

    /* Plain colour under it, down to what LVGL starts drawing it from, and
     * nothing under it in any of those showing through. */
    lv_obj_t *from = lv_refr_get_top_obj(&r, screen);
    for (lv_obj_t *a = o;; ) {
        if (!a || !plain_over(a, &r)) return;
        if (a == from) break;
        lv_obj_t *up = lv_obj_get_parent(a);
        if (!up) return;
        for (int32_t i = 0; i < lv_obj_get_index(a); i++) {
            lv_obj_t *under = lv_obj_get_child(up, i);
            lv_area_t u;
            lv_obj_get_coords(under, &u);
            const int32_t uext = lv_obj_get_ext_draw_size(under);
            lv_area_increase(&u, uext, uext);
            if (!lv_obj_has_flag(under, LV_OBJ_FLAG_HIDDEN) && lv_area_intersect(&u, &u, &r)) return;
        }
        a = up;
    }

    /* Over it: what comes after it and after each that holds it, the layers
     * over the page, its own children that stay put, and its scroll bar. */
    over_t v = {0};
    for (lv_obj_t *n = o; lv_obj_get_parent(n); n = lv_obj_get_parent(n)) {
        lv_obj_t *up = lv_obj_get_parent(n);
        for (uint32_t i = (uint32_t)lv_obj_get_index(n) + 1; i < lv_obj_get_child_count(up); i++) over_obj(&v, lv_obj_get_child(up, i), &r);
    }
    lv_obj_t *layers[] = {lv_display_get_layer_top(d), lv_display_get_layer_sys(d)};
    for (size_t l = 0; l < sizeof layers / sizeof *layers; l++)
        if (layers[l]) for (uint32_t i = 0; i < lv_obj_get_child_count(layers[l]); i++) over_obj(&v, lv_obj_get_child(layers[l], i), &r);
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++)
        if (lv_obj_has_flag(lv_obj_get_child(o, i), LV_OBJ_FLAG_FLOATING)) over_obj(&v, lv_obj_get_child(o, i), &r);
    if (lv_obj_get_scrollbar_mode(o) != LV_SCROLLBAR_MODE_OFF) {
        lv_area_t c, bar;
        lv_obj_get_coords(o, &c);
        bar = c;
        if (dy) {
            const int32_t side = lv_obj_get_style_pad_right(o, LV_PART_SCROLLBAR), thick = lv_obj_get_style_width(o, LV_PART_SCROLLBAR);
            if (lv_obj_get_style_base_dir(o, LV_PART_MAIN) == LV_BASE_DIR_RTL) { bar.x1 = c.x1 + side - 1; bar.x2 = c.x1 + side + thick; }
            else { bar.x2 = c.x2 - side + 1; bar.x1 = c.x2 - side - thick; }
        } else {
            const int32_t side = lv_obj_get_style_pad_bottom(o, LV_PART_SCROLLBAR), thick = lv_obj_get_style_height(o, LV_PART_SCROLLBAR);
            bar.y2 = c.y2 - side + 1;
            bar.y1 = c.y2 - side - thick;
        }
        if (lv_area_intersect(&bar, &bar, &r)) over_add(&v, &bar);
    }
    if (v.full) return;

    if (!tn->host.glass_moved(r.x1, r.y1, w, h, dx, dy, tn->host.ctx)) return;
    /* What LVGL had still to draw in it is drawn where it has moved to as
     * well, and what lies over it where it is and where it went. */
    const uint32_t pending = d->inv_p;
    for (uint32_t i = 0; i < pending; i++) {
        lv_area_t j;
        if (!lv_area_intersect(&j, &d->inv_areas[i], &r)) continue;
        lv_area_move(&j, dx, dy);
        if (lv_area_intersect(&j, &j, &r)) lv_inv_area(d, &j);
    }
    for (int i = 0; i < v.n; i++) {
        lv_inv_area(d, &v.a[i]);
        lv_area_t m = v.a[i];
        lv_area_move(&m, dx, dy);
        if (lv_area_intersect(&m, &m, &r)) lv_inv_area(d, &m);
    }
    /* LVGL's own redraw of all of it, next, is of what came into view. */
    lv_area_t shown = r;
    if (dy > 0) shown.y2 = r.y1 + dy - 1;
    else if (dy < 0) shown.y1 = r.y2 + dy + 1;
    if (dx > 0) shown.x2 = r.x1 + dx - 1;
    else if (dx < 0) shown.x1 = r.x2 + dx + 1;
    tn->moved = true;
    tn->moved_whole = r;
    tn->moved_shown = shown;
}

void tn_scroll_redraw(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    if (!tn->moved) return;
    tn->moved = false;
    lv_area_t *a = lv_event_get_param(e);
    if (a && a->x1 == tn->moved_whole.x1 && a->y1 == tn->moved_whole.y1 && a->x2 == tn->moved_whole.x2 && a->y2 == tn->moved_whole.y2)
        *a = tn->moved_shown;
}

static bool scrolls(tn_t *tn, lv_obj_t *o, const cJSON *node, bool row)
{
    if (!tn_flag(node, "scroll", false)) return false;
    scroll_t *s = calloc(1, sizeof *s);
    if (!s) return false;
    s->tn = tn;
    s->row = row;
    lv_obj_add_event_cb(o, scroll_gone, LV_EVENT_DELETE, s);
    /* It takes the finger itself: a press between two of its children would
     * otherwise be the page's, and the page does not scroll. */
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_scroll_dir(o, row ? LV_DIR_HOR : LV_DIR_VER);
    const char *snap = tn_str(node, "snap", NULL);
    const lv_scroll_snap_t how = !snap ? LV_SCROLL_SNAP_NONE : strcmp(snap, "center") == 0 ? LV_SCROLL_SNAP_CENTER
                                 : strcmp(snap, "start") == 0 ? LV_SCROLL_SNAP_START : LV_SCROLL_SNAP_NONE;
    if (tn->theme.ink) {
        /* Not scrollable to LVGL, so that a finger drags nothing: a swipe is a
         * gesture, and the gesture is this node's and not the page's. */
        lv_obj_remove_flag(o, LV_OBJ_FLAG_GESTURE_BUBBLE);
        lv_obj_add_event_cb(o, scroll_swipe, LV_EVENT_GESTURE, s);
        lv_obj_add_event_cb(o, scroll_mark, LV_EVENT_DRAW_POST, s);
        return true;
    }
    lv_obj_add_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    if (tn->host.glass_moved) lv_obj_add_event_cb(o, scroll_moved, LV_EVENT_SCROLL, s);
    if (row) lv_obj_set_scroll_snap_x(o, how);
    else lv_obj_set_scroll_snap_y(o, how);
    if (how != LV_SCROLL_SNAP_NONE) {
        lv_obj_add_event_cb(o, snap_from, LV_EVENT_SCROLL_BEGIN, s);
        lv_obj_add_event_cb(o, snap_one, LV_EVENT_SCROLL_THROW_BEGIN, s);
    }
    lv_obj_set_scrollbar_mode(o, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_style_bg_color(o, tn->theme.text, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(o, 90, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(o, OS7 ? 0 : LV_RADIUS_CIRCLE, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(o, tn_px(tn, 4), LV_PART_SCROLLBAR);    /* the upright one's */
    lv_obj_set_style_height(o, tn_px(tn, 4), LV_PART_SCROLLBAR);   /* the level one's */
    return true;
}

static void scroll_child(tn_t *tn, lv_obj_t *made, const cJSON *child, bool row);

/* A card: the ground every component stands on. A column by default. */
static lv_obj_t *card(tn_t *tn, lv_obj_t *parent)
{
    const tn_theme_t *t = &tn->theme;
    lv_obj_t *c = box(parent);
    lv_obj_set_size(c, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_bg_color(c, t->card, 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(c, t->text, 0);
    if (OS7) {
        /* A window: paper, a rule of ink, and a hard square shadow. */
        lv_obj_set_style_pad_all(c, tn_px(tn, 14), 0);
        lv_obj_set_style_pad_row(c, tn_px(tn, 6), 0);
        lv_obj_set_style_border_width(c, t->unit, 0);
        lv_obj_set_style_border_color(c, t->text, 0);
        lv_obj_set_style_shadow_width(c, 1, 0); /* LVGL draws none at 0; 1 is as hard as it gets */
        lv_obj_set_style_shadow_offset_x(c, 2 * t->unit, 0);
        lv_obj_set_style_shadow_offset_y(c, 2 * t->unit, 0);
        lv_obj_set_style_shadow_color(c, t->text, 0);
        lv_obj_set_style_shadow_opa(c, LV_OPA_COVER, 0);
        return c;
    }
    lv_obj_set_style_radius(c, tn_px(tn, STUDIO ? 19 : 22), 0);
    lv_obj_set_style_pad_all(c, tn_px(tn, STUDIO ? 16 : 20), 0);
    if (STUDIO) lv_obj_set_style_pad_bottom(c, tn_px(tn, 22), 0);
    lv_obj_set_style_pad_row(c, tn_px(tn, STUDIO ? 5 : 6), 0);
    if (t->border) {
        lv_obj_set_style_border_width(c, t->ink ? tn_px(tn, t->border) : t->border, 0);
        lv_obj_set_style_border_color(c, t->border_color, 0);
    }
    if (t->shadow) {
        lv_obj_set_style_shadow_width(c, tn_px(tn, t->shadow), 0);
        lv_obj_set_style_shadow_offset_y(c, tn_px(tn, 6), 0);
        lv_obj_set_style_shadow_color(c, lv_color_black(), 0);
        lv_obj_set_style_shadow_opa(c, t->shadow_opa, 0);
    }
    return c;
}

/* The line at the top of a card: an icon and what the card is. */
/* os7: a window's title bar spans the window, whatever the window's padding. */
static void titlebar_fit(lv_event_t *e)
{
    lv_obj_t *window = lv_event_get_target_obj(e), *bar = lv_event_get_user_data(e);
    lv_obj_set_width(bar, lv_obj_get_width(window) - 2 * lv_obj_get_style_border_width(window, 0));
}

/* os7: pinstripes across the top (inset a few pixels, as System 7 drew them),
 * the title on a plate of paper in their middle, and a close box at the left. */
static lv_obj_t *titlebar(tn_t *tn, lv_obj_t *c, const char *title)
{
    const tn_theme_t *t = &tn->theme;
    const int32_t u = t->unit, bar_h = 13 * u, pad = lv_obj_get_style_pad_left(c, 0), below = tn_px(tn, 10);
    lv_obj_set_style_pad_top(c, bar_h + below, 0);

    lv_obj_t *bar = box(c);
    lv_obj_add_flag(bar, LV_OBJ_FLAG_FLOATING);
    lv_obj_set_pos(bar, -pad, -(bar_h + below));
    lv_obj_set_height(bar, bar_h);
    lv_obj_set_style_bg_color(bar, t->card, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(bar, u, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(bar, t->text, 0);
    lv_obj_set_style_pad_hor(bar, 3 * u, 0);
    lv_obj_add_event_cb(c, titlebar_fit, LV_EVENT_SIZE_CHANGED, bar);

    lv_obj_t *stripes = box(bar);
    lv_obj_set_size(stripes, lv_pct(100), 5 * u); /* three lines of ink, two of paper between */
    lv_obj_align(stripes, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_image_src(stripes, &tn->stripes, 0);
    lv_obj_set_style_bg_image_tiled(stripes, true, 0);

    lv_obj_t *close = box(bar);
    lv_obj_set_size(close, 7 * u, 7 * u);
    lv_obj_align(close, LV_ALIGN_LEFT_MID, 4 * u, 0);
    lv_obj_set_style_bg_color(close, t->card, 0);
    lv_obj_set_style_bg_opa(close, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(close, u, 0);
    lv_obj_set_style_border_color(close, t->text, 0);
    lv_obj_set_style_outline_width(close, u, 0);
    lv_obj_set_style_outline_color(close, t->card, 0);
    lv_obj_set_style_outline_pad(close, 0, 0);

    lv_obj_t *plate = text(tn, bar, title, TN_TYPE_LABEL, false);
    lv_obj_set_style_bg_color(plate, t->card, 0);
    lv_obj_set_style_bg_opa(plate, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(plate, 5 * u, 0);
    lv_obj_set_style_text_color(plate, t->text, 0);
    lv_obj_align(plate, LV_ALIGN_CENTER, 0, 0);
    return bar;
}

/* ---- a card that lies down when it is wide -----------------------------------
 *
 * Two parts of a card, one under the other while the card is narrow and side by
 * side once it is wide enough (or, for `by_height`, once it is too short to
 * stack them). The second part is `second_w` design pixels wide when beside the
 * first, or as wide as what is in it for 0; a negative `second_w` is the first
 * part's width instead, and the second takes the rest. */
typedef struct {
    tn_t *tn;
    lv_obj_t *card, *body, *first, *second, *air;
    int32_t at, second_w;
    bool by_height, wide, known;
} lying_t;

static void lying_fit(lv_event_t *e)
{
    lying_t *l = lv_event_get_user_data(e);
    tn_t *tn = l->tn;
    const int32_t room = l->by_height ? lv_obj_get_content_height(l->card) : lv_obj_get_content_width(l->card);
    if (room <= 0) return;
    const bool wide = l->by_height ? room < tn_px(tn, l->at) : room >= tn_px(tn, l->at);
    if (l->known && wide == l->wide) return;
    l->known = true;
    l->wide = wide;
    lv_obj_set_flex_flow(l->body, wide ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(l->body, wide ? LV_FLEX_ALIGN_SPACE_BETWEEN : LV_FLEX_ALIGN_START,
                          wide ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    if (l->second_w < 0) {   /* the first is that wide, and the second takes what it leaves */
        lv_obj_set_width(l->first, wide ? tn_px(tn, -l->second_w) : lv_pct(100));
        lv_obj_set_flex_grow(l->first, 0);
        lv_obj_set_width(l->second, wide ? LV_SIZE_CONTENT : lv_pct(100));
        lv_obj_set_flex_grow(l->second, wide ? 1 : 0);
    } else {
        lv_obj_set_width(l->first, wide ? LV_SIZE_CONTENT : lv_pct(100));
        lv_obj_set_flex_grow(l->first, wide ? 1 : 0);
        lv_obj_set_width(l->second, !wide ? lv_pct(100) : l->second_w ? tn_px(tn, l->second_w) : LV_SIZE_CONTENT);
    }
    if (l->air) {
        if (wide) lv_obj_add_flag(l->air, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_remove_flag(l->air, LV_OBJ_FLAG_HIDDEN);
    }
}

static void lying_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }

/* The body that holds the two parts; they are built into it, then lies() is told of them. */
static lv_obj_t *lying_body(tn_t *tn, lv_obj_t *c)
{
    lv_obj_t *body = flex(c, false);
    lv_obj_add_flag(body, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_set_style_pad_row(body, tn_px(tn, 6), 0);
    lv_obj_set_style_pad_column(body, tn_px(tn, 20), 0);
    return body;
}

static void lies(tn_t *tn, lv_obj_t *c, lv_obj_t *body, lv_obj_t *first, lv_obj_t *second, lv_obj_t *air,
                 int32_t at, int32_t second_w, bool by_height)
{
    lying_t *l = calloc(1, sizeof *l);
    if (!l) return;
    *l = (lying_t){.tn = tn, .card = c, .body = body, .first = first, .second = second, .air = air,
                   .at = at, .second_w = second_w, .by_height = by_height};
    lv_obj_add_event_cb(c, lying_fit, LV_EVENT_SIZE_CHANGED, l);
    lv_obj_add_event_cb(c, lying_gone, LV_EVENT_DELETE, l);
}

static lv_obj_t *header(tn_t *tn, lv_obj_t *c, const cJSON *node)
{
    const char *label = tn_str(node, "label", NULL);
    const char *name = tn_str(node, "icon", NULL);
    if (!label && !name) return NULL;
    if (OS7) return label ? titlebar(tn, c, label) : NULL;
    lv_obj_t *row = flex(c, true);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, tn_px(tn, 8), 0);
    if (STUDIO) {
        lv_obj_t *symbol = icon(tn, row, name, 22);
        if (symbol && tn->theme.studio_tones)
            lv_obj_set_style_text_color(symbol, tn->theme.muted, 0);
        if (label) {
            lv_obj_t *word = text(tn, row, label, TN_TYPE_CAPTION, false);
            lv_obj_set_style_text_font(word, tn_font_figure(tn, 16), 0);
            lv_obj_set_flex_grow(word, 1);
            lv_label_set_long_mode(word, LV_LABEL_LONG_MODE_DOTS);
        }
        return row;
    }
    lv_obj_t *i = icon(tn, row, name, 20);
    if (i) lv_obj_set_style_text_opa(i, MUTED_OPA, 0);
    if (label) text(tn, row, label, TN_TYPE_LABEL, true);
    return row;
}

static void format_number(char *buf, size_t len, double v, int precision)
{
    if (precision < 0) precision = fabs(v - round(v)) < 0.05 ? 0 : 1;
    snprintf(buf, len, "%.*f", precision, v);
    /* A real minus sign reads better than a hyphen at this size. */
    if (buf[0] == '-' && strlen(buf) + 3 < len) {
        memmove(buf + 3, buf + 1, strlen(buf));
        memcpy(buf, "\xE2\x88\x92", 3);
    }
}

/* ---- a number that counts to its new value -------------------------------- */

typedef struct {
    lv_obj_t *label;
    lv_obj_t *arc;       /* a gauge's arc, or NULL */
    double shown, from, to;
    double min, max;
    int precision;
    bool has;
} number_t;

static void number_paint(number_t *n)
{
    char buf[32];
    format_number(buf, sizeof buf, n->shown, n->precision);
    lv_label_set_text(n->label, buf);
    if (n->arc) {
        double span = n->max - n->min;
        double part = span > 0 ? (n->shown - n->min) / span : 0;
        if (part < 0) part = 0;
        if (part > 1) part = 1;
        lv_arc_set_value(n->arc, (int32_t)(part * 1000));
    }
}

static void number_step(void *var, int32_t v)
{
    number_t *n = var;
    n->shown = n->from + (n->to - n->from) * v / 1000.0;
    number_paint(n);
}

static void number_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    number_t *n = b->state;
    if (cJSON_IsString(value)) {
        lv_anim_delete(n, NULL);
        lv_label_set_text(n->label, value->valuestring);
        n->has = false;
        return;
    }
    if (!cJSON_IsNumber(value)) {
        lv_label_set_text(n->label, "\xE2\x80\x93");
        if (n->arc) lv_arc_set_value(n->arc, 0);
        n->has = false;
        return;
    }
    double to = value->valuedouble;
    if (!tn->theme.motion || (!n->has && !first)) {
        lv_anim_delete(n, NULL);
        n->shown = n->to = to;
        n->has = true;
        number_paint(n);
        return;
    }
    /* On a lit glass the first value counts up from the bottom of its range,
     * and a later one from what is shown. */
    n->from = n->has ? n->shown : (n->arc ? n->min : to);
    n->to = to;
    n->has = true;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, n);
    lv_anim_set_values(&a, 0, 1000);
    lv_anim_set_duration(&a, first ? 900 : 520);
    lv_anim_set_delay(&a, first ? 200 : 0);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&a, number_step);
    lv_anim_set_early_apply(&a, true);
    lv_anim_start(&a);
}

/* A big number with its unit on the same baseline. */
static number_t *number_row(tn_t *tn, lv_obj_t *parent, const cJSON *node, tn_type_t type, lv_obj_t **row_out)
{
    number_t *n = calloc(1, sizeof *n);
    if (!n) return NULL;
    lv_obj_t *row = flex(parent, true);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(row, tn_px(tn, 4), 0);
    lv_obj_add_flag(row, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    n->label = figure(tn, row, type);
    n->precision = (int)tn_num(node, "precision", -1);
    n->min = tn_num(node, "min", 0);
    n->max = tn_num(node, "max", 100);
    const char *unit = tn_str(node, "unit", NULL);
    if (unit) {
        lv_obj_t *u = text(tn, row, unit, TN_TYPE_BODY, true);
        lv_obj_set_style_translate_y(u, tn_font(tn, TN_TYPE_BODY)->base_line, 0);
    }
    if (row_out) *row_out = row;
    return n;
}

/* ---- a line of history ---------------------------------------------------- */

/* A history is a list of numbers, oldest first, or an object whose "points"
 * are that list (with "from" and "to", the times of the first and the last).
 * Either way, the list. A null in it is a gap. */
static const cJSON *history_points(const cJSON *value)
{
    return cJSON_IsObject(value) ? cJSON_GetObjectItemCaseSensitive(value, "points") : value;
}

/* The older chart's points, in hundredths. LVGL's chart works its sums out on a
 * missing point before it leaves it out, so a gap there holds the last value
 * (the first that is known, before any). The graph drawn by itself shows gaps. */
static void history_hundredths(const cJSON *list, int32_t *points, int count)
{
    int32_t last = 0;
    bool known = false;
    for (int i = 0; i < count; i++) {
        const cJSON *v = cJSON_GetArrayItem(list, i);
        if (!known) {   /* before the first number: the first number */
            for (const cJSON *ahead = v; ahead && !known; ahead = ahead->next)
                if (cJSON_IsNumber(ahead)) { last = (int32_t)lround(ahead->valuedouble * 100.0); known = true; }
        }
        if (cJSON_IsNumber(v)) last = (int32_t)lround(v->valuedouble * 100.0);
        else if (!cJSON_IsNull(v)) last = 0;   /* as it always was: what is not a number is nought */
        points[i] = last;
    }
}

typedef struct {
    lv_obj_t *chart;
    lv_chart_series_t *series;
    int32_t *points;
    int count;
} history_t;

static void history_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    history_t *h = b->state;
    value = history_points(value);
    int count = cJSON_IsArray(value) ? cJSON_GetArraySize(value) : 0;
    if (count < 2) { lv_obj_add_flag(h->chart, LV_OBJ_FLAG_HIDDEN); return; }
    lv_obj_remove_flag(h->chart, LV_OBJ_FLAG_HIDDEN);
    int32_t *points = realloc(h->points, (size_t)count * sizeof *points);
    if (!points) return;
    h->points = points;
    h->count = count;
    int32_t lo = INT32_MAX, hi = INT32_MIN;
    history_hundredths(value, points, count);
    for (int i = 0; i < count; i++) {
        if (points[i] < lo) lo = points[i];
        if (points[i] > hi) hi = points[i];
    }
    int32_t room = (hi - lo) / 8 + 1;
    lv_chart_set_point_count(h->chart, (uint32_t)count);
    lv_chart_set_axis_range(h->chart, LV_CHART_AXIS_PRIMARY_Y, lo - room, hi + room);
    lv_chart_set_series_ext_y_array(h->chart, h->series, h->points);
    lv_chart_refresh(h->chart);
}

static void history_gone(lv_event_t *e) { free(((history_t *)lv_event_get_user_data(e))->points); }

static lv_obj_t *history(tn_t *tn, lv_obj_t *parent, lv_obj_t *owner, const char *key, int32_t design_h)
{
    history_t *h = calloc(1, sizeof *h);
    if (!h) return NULL;
    lv_obj_t *c = lv_chart_create(parent);
    lv_obj_remove_style_all(c);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_width(c, lv_pct(100));
    if (design_h > 0) lv_obj_set_height(c, tn_px(tn, design_h));
    else lv_obj_set_flex_grow(c, 1);
    lv_chart_set_type(c, LV_CHART_TYPE_LINE);
    lv_chart_set_div_line_count(c, 0, 0);
    lv_obj_set_style_line_width(c, OS7 ? 2 * tn->theme.unit : tn_px(tn, 3), LV_PART_ITEMS);
    lv_obj_set_style_line_rounded(c, !OS7, LV_PART_ITEMS);
    lv_obj_set_style_width(c, 0, LV_PART_INDICATOR);
    lv_obj_set_style_height(c, 0, LV_PART_INDICATOR);
    lv_obj_set_style_pad_ver(c, tn_px(tn, 3), 0);
    h->chart = c;
    h->series = lv_chart_add_series(c, tn->theme.accent, LV_CHART_AXIS_PRIMARY_Y);
    /* Bound to the chart itself: its points are freed before its binding is. */
    (void)owner;
    lv_obj_add_event_cb(c, history_gone, LV_EVENT_DELETE, h);
    tn_bind(tn, key, c, history_apply, h);
    return c;
}

/* A rolling line goes round at a reading pace, four fifths of its own line
 * height a second however long it is. Its time round was a fixed 9 s, so a
 * long title in a big face raced across a big glass (9 Dec 2026). Paced again
 * when its words or its face change.
 *
 * LVGL starts the roll when the words are set, with the time the line has then,
 * and a new time alone does not start it again: the time is not a property that
 * restyles the line. So a line whose words came from a value went round in the
 * time of the words before, and a title that replaced an empty line (after a
 * restart, say) went round in 2 s (10 Dec 2026). Once the new time is set the
 * words are set again, as they are, which starts the roll with it; that does
 * not restyle the line, so it does not come back here. */
#define ROLLING LV_OBJ_FLAG_USER_2

static void roll_pace(lv_obj_t *l)
{
    if (!lv_obj_has_flag(l, ROLLING)) return;
    const lv_font_t *font = lv_obj_get_style_text_font(l, 0);
    lv_point_t size;
    lv_text_get_size(&size, lv_label_get_text(l), font, lv_obj_get_style_text_letter_space(l, 0), 0,
                     LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int32_t speed = LV_MAX(16, lv_font_get_line_height(font) * 4 / 5);
    const int32_t gap = lv_font_get_glyph_width(font, ' ', ' ') * LV_LABEL_WAIT_CHAR_COUNT;
    uint32_t ms = (uint32_t)((int64_t)(size.x + gap) * 1000 / speed);
    if (ms < 2000) ms = 2000;
    if (lv_obj_get_style_anim_duration(l, 0) == ms) return;
    lv_obj_set_style_anim_duration(l, ms, 0);
    lv_label_set_text(l, NULL);
}

static void roll_restyled(lv_event_t *e) { roll_pace(lv_event_get_target(e)); }

/* ---- value ---------------------------------------------------------------- */

static void caption_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    lv_obj_t *label = *(lv_obj_t **)b->state;
    lv_label_set_text(label, cJSON_IsString(value) ? value->valuestring : "");
    roll_pace(label);
}

static void bind_text(tn_t *tn, lv_obj_t *owner, lv_obj_t *label, const char *key)
{
    lv_obj_t **slot = malloc(sizeof *slot);
    if (!slot) return;
    *slot = label;
    tn_bind(tn, key, owner, caption_apply, slot);
}

static lv_obj_t *build_value(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    lv_obj_t *c = card(tn, parent);
    header(tn, c, node);
    spacer(c);
    number_t *n = number_row(tn, c, node, TN_TYPE_NUMBER, NULL);
    const char *caption = tn_str(node, "caption", NULL);
    const char *caption_key = tn_str(node, "caption_bind", NULL);
    if (caption || caption_key) {
        lv_obj_t *l = text(tn, c, caption ? caption : "", TN_TYPE_CAPTION, true);
        if (caption_key) bind_text(tn, c, l, caption_key);
    }
    const char *spark = tn_str(node, "history", NULL);
    if (spark) {
        lv_obj_t *gap = box(c);
        lv_obj_set_size(gap, 1, tn_px(tn, 4));
        history(tn, c, c, spark, 40);
    }
    if (n) tn_bind(tn, tn_str(node, "bind", ""), c, number_apply, n);
    return c;
}

/* ---- gauge ---------------------------------------------------------------- */

/* The arc is a circle as large as its area allows, in the middle of it. */
typedef struct { tn_t *tn; lv_obj_t *arc, *middle, *beside; } gauge_t;

/* The dial is as large as the tile is high. In a wide tile it moves to the
 * left and the number is written large beside it, and not small inside it. */
static void gauge_fit(lv_event_t *e)
{
    lv_obj_t *area = lv_event_get_target_obj(e);
    gauge_t *g = lv_event_get_user_data(e);
    int32_t w = lv_obj_get_content_width(area), h = lv_obj_get_content_height(area);
    int32_t side = w < h ? w : h;
    lv_obj_set_size(g->arc, side, side);
    const bool wide = g->beside && w >= 2 * h && w >= tn_px(g->tn, 300);
    if (wide) {
        lv_obj_align(g->arc, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_add_flag(g->middle, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(g->beside, LV_OBJ_FLAG_HIDDEN);
        lv_obj_align(g->beside, LV_ALIGN_LEFT_MID, side + tn_px(g->tn, 24), 0);
    } else {
        lv_obj_center(g->arc);
        lv_obj_remove_flag(g->middle, LV_OBJ_FLAG_HIDDEN);
        if (g->beside) lv_obj_add_flag(g->beside, LV_OBJ_FLAG_HIDDEN);
    }
}

static void gauge_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }

static lv_obj_t *build_gauge(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const tn_theme_t *t = &tn->theme;
    lv_obj_t *c = card(tn, parent);
    header(tn, c, node);
    lv_obj_t *area = box(c);
    lv_obj_set_width(area, lv_pct(100));
    lv_obj_set_flex_grow(area, 1);

    lv_obj_t *arc = lv_arc_create(area);
    lv_obj_remove_style_all(arc);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    gauge_t *fit = calloc(1, sizeof *fit);
    if (!fit) return c;
    fit->tn = tn;
    fit->arc = arc;
    lv_obj_add_event_cb(area, gauge_fit, LV_EVENT_SIZE_CHANGED, fit);
    lv_obj_add_event_cb(area, gauge_gone, LV_EVENT_DELETE, fit);
    lv_arc_set_rotation(arc, 135);
    lv_arc_set_bg_angles(arc, 0, 270);
    lv_arc_set_range(arc, 0, 1000);
    lv_arc_set_value(arc, 0);
    int32_t width = tn_px(tn, 12);
    /* With black and white alone the track cannot be a grey: it is a thin
     * line of ink, and the value a thick one over it. */
    const bool two = tn->glass == TN_GLASS_INK2 || tn->glass == TN_GLASS_INK6 || OS7;
    lv_obj_set_style_arc_width(arc, two ? tn_px(tn, 2) : width, LV_PART_MAIN);
    if (two) lv_obj_set_style_pad_all(arc, (width - tn_px(tn, 2)) / 2, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, t->line, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, !OS7, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, t->accent, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, !OS7, LV_PART_INDICATOR);

    lv_obj_t *middle = box(area);
    lv_obj_set_size(middle, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(middle, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(middle, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_center(middle);
    fit->middle = middle;
    /* The same number, large, for beside the dial. */
    lv_obj_t *beside = box(area);
    lv_obj_set_size(beside, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_add_flag(beside, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_t *beside_row = NULL;
    number_t *large = number_row(tn, beside, node, TN_TYPE_NUMBER, &beside_row);
    if (beside_row) lv_obj_set_width(beside_row, LV_SIZE_CONTENT);
    if (large) { fit->beside = beside; tn_bind(tn, tn_str(node, "bind", ""), beside, number_apply, large); }
    number_t *n = calloc(1, sizeof *n);
    if (n) {
        n->label = text(tn, middle, "", TN_TYPE_TITLE, false);
        if (OS7) lv_obj_set_style_text_font(n->label, tn_font_figure(tn, 30), 0);
        n->arc = arc;
        n->precision = (int)tn_num(node, "precision", -1);
        n->min = tn_num(node, "min", 0);
        n->max = tn_num(node, "max", 100);
    }
    const char *unit = tn_str(node, "unit", NULL);
    if (unit) text(tn, middle, unit, TN_TYPE_CAPTION, true);
    if (n) tn_bind(tn, tn_str(node, "bind", ""), c, number_apply, n);
    return c;
}

static void paint(tn_t *tn, lv_obj_t *o, const cJSON *style, lv_style_selector_t sel);

/* Reuse box paints for individual parts, including their bound colours. */
static void part_paint(tn_t *tn, lv_obj_t *obj, const cJSON *node, const char *key, lv_style_selector_t part)
{
    const cJSON *style = cJSON_GetObjectItemCaseSensitive(node, key);
    if (!cJSON_IsObject(style)) return;
    paint(tn, obj, style, part);
    const cJSON *on = cJSON_GetObjectItemCaseSensitive(style, "on");
    if (cJSON_IsObject(on)) paint(tn, obj, on, part | LV_STATE_CHECKED);
}

/* ---- toggle --------------------------------------------------------------- */

typedef struct {
    tn_t *tn;
    lv_obj_t *card, *track, *knob, *state_label, *symbol;
    lv_obj_t *also;      /* a part that turns with it (a light's level bar), or NULL */
    char action[48];
    char key[64];        /* the value it shows: what a tap sets is kept there, so it is still so when the page is built again */
    char on_text[24], off_text[24];
    bool on;
    lv_obj_t *top, *gap, *words;   /* for a wide card: the name moves up beside the icon */
    bool wide, known;
    const double *level;   /* a light's level, written after "On" while it is on, or NULL */
} toggle_t;

static void toggle_paint(toggle_t *g)
{
    lv_obj_t *all[] = {g->card, g->track, g->knob, g->also, g->symbol};
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) {
        if (!all[i]) continue;
        if (g->on) lv_obj_add_state(all[i], LV_STATE_CHECKED);
        else lv_obj_remove_state(all[i], LV_STATE_CHECKED);
    }
    if (g->on && g->level) lv_label_set_text_fmt(g->state_label, "%s \xC2\xB7 %d%%", g->on_text, (int)(*g->level + 0.5));
    else lv_label_set_text(g->state_label, g->on ? g->on_text : g->off_text);
}

static bool truthy(const cJSON *v)
{
    if (cJSON_IsBool(v)) return cJSON_IsTrue(v);
    if (cJSON_IsNumber(v)) return v->valuedouble != 0;
    if (cJSON_IsString(v)) return strcmp(v->valuestring, "on") == 0 || strcmp(v->valuestring, "true") == 0;
    return false;
}

static void toggle_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    toggle_t *g = b->state;
    g->on = truthy(value);
    toggle_paint(g);
}

static void toggle_tap(lv_event_t *e)
{
    toggle_t *g = lv_event_get_user_data(e);
    /* The glass answers at once; the host's next value confirms or corrects it. */
    g->on = !g->on;
    toggle_paint(g);
    const bool on = g->on;
    tn_t *tn = g->tn;
    char action[48], key[64];
    snprintf(action, sizeof action, "%s", g->action);
    snprintf(key, sizeof key, "%s", g->key);
    if (key[0]) tn_set(tn, key, on ? "true" : "false");
    if (action[0]) tn_emit(tn, action, on ? "true" : "false");
}

/* A wide switch is one line: its icon, its name and what it is, and the switch
 * at the far end, all level with one another. A narrow one keeps the name at
 * its foot. */
static void toggle_fit(lv_event_t *e)
{
    toggle_t *g = lv_event_get_user_data(e);
    if (!g->top || !g->words) return;
    const int32_t room = lv_obj_get_content_width(g->card);
    if (room <= 0) return;
    const bool wide = room >= tn_px(g->tn, 300) &&
        (g->tn->theme.look != TN_LOOK_STUDIO || room >= lv_obj_get_content_height(g->card) * 3 / 2);
    if (g->known && wide == g->wide) return;
    g->known = true;
    g->wide = wide;
    if (wide) {
        lv_obj_set_parent(g->words, g->top);
        lv_obj_move_to_index(g->words, 1);
        lv_obj_set_flex_grow(g->words, 1);
        lv_obj_set_flex_grow(g->top, 1);
        lv_obj_add_flag(g->gap, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_set_parent(g->words, g->card);
        lv_obj_move_to_index(g->words, lv_obj_get_index(g->gap) + 1);
        lv_obj_set_flex_grow(g->words, 0);
        lv_obj_set_width(g->words, lv_pct(100));
        lv_obj_set_flex_grow(g->top, 0);
        lv_obj_set_height(g->top, LV_SIZE_CONTENT);
        lv_obj_remove_flag(g->gap, LV_OBJ_FLAG_HIDDEN);
    }
}

static lv_obj_t *build_toggle(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const tn_theme_t *t = &tn->theme;
    toggle_t *g = calloc(1, sizeof *g);
    if (!g) return NULL;
    g->tn = tn;
    snprintf(g->action, sizeof g->action, "%s", tn_str(node, "action", ""));
    snprintf(g->key, sizeof g->key, "%s", tn_str(node, "bind", ""));
    snprintf(g->on_text, sizeof g->on_text, "%s", tn_str(node, "on", "On"));
    snprintf(g->off_text, sizeof g->off_text, "%s", tn_str(node, "off", "Off"));

    lv_obj_t *c = card(tn, parent);
    g->card = c;
    const bool minimal = t->studio_tones;
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    if (!OS7) {
        if (!minimal) {
            lv_obj_set_style_bg_color(c, t->accent, LV_STATE_CHECKED);
            lv_obj_set_style_text_color(c, t->on_accent, LV_STATE_CHECKED);
            lv_obj_set_style_border_color(c, t->accent, LV_STATE_CHECKED);
        }
        if (!t->ink) lv_obj_set_style_bg_color(c, t->card_down, LV_STATE_PRESSED);
        ease(tn, c);
    } else {
        header(tn, c, node);
    }

    lv_obj_t *top = flex(c, true);
    g->top = top;
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(top, tn_px(tn, 14), 0);
    lv_obj_t *symbol = icon(tn, top, tn_str(node, "icon", "power"), STUDIO ? 26 : 30);
    if (minimal && symbol) {
        g->symbol = symbol;
        lv_obj_set_style_text_color(symbol, t->muted, 0);
        lv_obj_set_style_text_color(symbol, t->accent, LV_STATE_CHECKED);
        ease(tn, symbol);
    }

    /* The switch: a track and a knob that crosses it. On paper the track is a
     * line when off and solid when on, so it reads without a grey. */
    if (OS7) {
        /* A check box: a square of paper with a rule, crossed when on. */
        const int32_t side = 12 * t->unit;
        lv_obj_t *check = box(top);
        g->track = check;
        lv_obj_set_size(check, side, side);
        lv_obj_set_style_bg_color(check, t->card, 0);
        lv_obj_set_style_bg_opa(check, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(check, t->unit, 0);
        lv_obj_set_style_border_color(check, t->text, 0);
        lv_obj_t *cross = icon(tn, check, "x", 22);
        g->knob = cross ? cross : box(check);
        lv_obj_center(g->knob);
        lv_obj_set_style_text_color(g->knob, t->text, 0);
        lv_obj_set_style_opa(g->knob, LV_OPA_TRANSP, 0);
        lv_obj_set_style_opa(g->knob, LV_OPA_COVER, LV_STATE_CHECKED);
        spacer(c);
        g->state_label = text(tn, c, "", TN_TYPE_TITLE, false);
        lv_obj_add_event_cb(c, toggle_tap, LV_EVENT_CLICKED, g);
        tn_bind(tn, tn_str(node, "bind", ""), c, toggle_apply, g);
        return c;
    }
    int32_t tw = tn_px(tn, 50), th = tn_px(tn, 30), inset = tn_px(tn, 4), kn = th - 2 * inset;
    lv_obj_t *track = box(top);
    g->track = track;
    lv_obj_set_size(track, tw, th);
    lv_obj_set_style_radius(track, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(track, LV_OPA_COVER, 0);
    if (t->ink) {
        lv_obj_set_style_bg_color(track, t->card, 0);
        lv_obj_set_style_border_width(track, tn_px(tn, 2), 0);
        lv_obj_set_style_border_color(track, t->text, 0);
        lv_obj_set_style_border_color(track, t->on_accent, LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(track, t->on_accent, LV_STATE_CHECKED);
    } else {
        lv_obj_set_style_bg_color(track, t->line, 0);
        lv_obj_set_style_bg_color(track, minimal ? t->accent : t->on_accent, LV_STATE_CHECKED);
        if (!minimal) lv_obj_set_style_bg_opa(track, 70, LV_STATE_CHECKED);
    }
    ease(tn, track);
    lv_obj_t *knob = box(track);
    g->knob = knob;
    lv_obj_set_size(knob, kn, kn);
    lv_obj_align(knob, LV_ALIGN_LEFT_MID, inset - (t->ink ? tn_px(tn, 2) : 0), 0);
    lv_obj_set_style_radius(knob, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(knob, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(knob, t->ink ? t->text : t->muted, 0);
    lv_obj_set_style_bg_color(knob, t->ink ? t->accent : t->on_accent, LV_STATE_CHECKED);
    lv_obj_set_style_translate_x(knob, tw - kn - 2 * inset, LV_STATE_CHECKED);
    ease(tn, knob);
    part_paint(tn, track, node, "track_style", 0);
    part_paint(tn, knob, node, "thumb_style", 0);

    g->gap = spacer(c);
    g->words = flex(c, false);
    lv_obj_set_style_pad_row(g->words, tn_px(tn, 4), 0);
    lv_obj_t *name = text(tn, g->words, tn_str(node, "label", ""), TN_TYPE_STRONG, false);
    if (STUDIO) {
        lv_obj_set_width(name, lv_pct(100));
        lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(name, lv_font_get_line_height(tn_font(tn, TN_TYPE_STRONG)));
    }
    g->state_label = text(tn, g->words, "", TN_TYPE_CAPTION, true);

    lv_obj_add_event_cb(c, toggle_tap, LV_EVENT_CLICKED, g);
    lv_obj_add_event_cb(c, toggle_fit, LV_EVENT_SIZE_CHANGED, g);
    tn_bind(tn, tn_str(node, "bind", ""), c, toggle_apply, g);
    return c;
}

/* ---- clock ---------------------------------------------------------------- */

typedef struct {
    tn_t *tn;
    lv_obj_t *time, *date;
    bool twelve;
    bool brief;  /* a narrow tile: the date in short */
    int minute;  /* the minute on the glass, -1 before the first */
} clock_face_t;

static void clock_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)value; (void)first;
    clock_face_t *k = b->state;
    struct tm now;
    if (tn->host.local_time) {
        if (!tn->host.local_time(&now, tn->host.ctx)) return;
    } else {
        time_t t = time(NULL);
        struct tm *lt = localtime(&t);
        if (!lt) return;
        now = *lt;
    }
    int minute = now.tm_hour * 60 + now.tm_min;
    if (minute == k->minute) return;
    k->minute = minute;
    char buf[48];
    int hour = now.tm_hour;
    if (k->twelve) { hour %= 12; if (hour == 0) hour = 12; }
    snprintf(buf, sizeof buf, k->twelve ? "%d:%02d" : "%02d:%02d", hour, now.tm_min);
    lv_label_set_text(k->time, buf);
    if (k->date) {
        static const char *DAYS[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
        static const char *MONTHS[] = {"January", "February", "March", "April", "May", "June", "July",
                                       "August", "September", "October", "November", "December"};
        if (k->brief) snprintf(buf, sizeof buf, "%.3s %d %.3s", DAYS[now.tm_wday % 7], now.tm_mday, MONTHS[now.tm_mon % 12]);
        else snprintf(buf, sizeof buf, "%s %d %s", DAYS[now.tm_wday % 7], now.tm_mday, MONTHS[now.tm_mon % 12]);
        lv_label_set_text(k->date, buf);
    }
}

/* A text that says the time or the day: "time" on a text node is "24" or "12"
 * (the time), "date" (Wednesday 2 December), "weekday" or "day" (2 December).
 * For a page of the scene's own drawing, where the clock card would not fit. */
typedef struct { int minute, kind; lv_obj_t *label; int flip; char next[48], last[48]; bool has; int left; struct tm from; } time_text_t;

/* What a text of the time says, of a kind, at a moment. */
static void time_say(int kind, const struct tm *now, char *buf, size_t n)
{
    static const char *DAYS[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char *MONTHS[] = {"January", "February", "March", "April", "May", "June", "July",
                                   "August", "September", "October", "November", "December"};
    const char *day = DAYS[now->tm_wday % 7], *month = MONTHS[now->tm_mon % 12];
    int hour = now->tm_hour;
    if (kind == 1) { hour %= 12; if (hour == 0) hour = 12; }
    if (kind == 0) snprintf(buf, n, "%02d:%02d", hour, now->tm_min);
    else if (kind == 1) snprintf(buf, n, "%d:%02d", hour, now->tm_min);
    else if (kind == 2) snprintf(buf, n, "%s %d %s", day, now->tm_mday, month);
    else if (kind == 3) snprintf(buf, n, "%s", day);
    else if (kind == 5) snprintf(buf, n, "%02d", now->tm_hour);       /* the parts by themselves, for a clock of cards */
    else if (kind == 6) snprintf(buf, n, "%02d", now->tm_min);
    else if (kind == 7) snprintf(buf, n, "%d", now->tm_mday);
    else if (kind == 8) snprintf(buf, n, "%.3s", day);
    else if (kind == 9) snprintf(buf, n, "%.3s", month);
    else snprintf(buf, n, "%d %s", now->tm_mday, month);
}

/* The same a few cards earlier: the hour before, yesterday, last month. */
static void time_earlier(int kind, const struct tm *now, int by, char *buf, size_t n)
{
    struct tm t = *now;
    if (kind == 5) t.tm_hour = ((t.tm_hour - by) % 24 + 24) % 24;
    else if (kind == 6) t.tm_min = ((t.tm_min - by) % 60 + 60) % 60;
    else if (kind == 7) t.tm_mday = ((t.tm_mday - 1 - by) % 28 + 28) % 28 + 1;
    else if (kind == 9) t.tm_mon = ((t.tm_mon - by) % 12 + 12) % 12;
    else if (kind == 0 || kind == 1) {
        const int m = ((t.tm_hour * 60 + t.tm_min - by) % 1440 + 1440) % 1440;
        t.tm_hour = m / 60;
        t.tm_min = m % 60;
    } else {
        t.tm_wday = ((t.tm_wday - by) % 7 + 7) % 7;
        t.tm_mday = ((t.tm_mday - 1 - by) % 28 + 28) % 28 + 1;
    }
    time_say(kind, &t, buf, n);
}

/* "flip": ms on a text that says the time: when what it says changes, the old
 * figure closes to its middle and the new one opens from it, as the leaves of
 * a flip clock fall. When the page comes up every such card turns through a
 * few earlier figures to the one it should show ("flip_start": how many, 4 by
 * default; 0 for none). Not on paper. */
static void time_flip(void *var, int32_t v)
{
    time_text_t *k = var;
    if (v >= 256 && k->next[0]) { lv_label_set_text(k->label, k->next); k->next[0] = 0; }
    int32_t open = v < 256 ? 256 - v : v - 256;
    if (open < 6) open = 6;
    lv_obj_set_style_transform_scale_y(k->label, open, 0);
}

static void time_flip_go(time_text_t *k, const char *to, uint32_t ms, uint32_t delay);

static void time_flip_done(lv_anim_t *a)
{
    time_text_t *k = a->var;
    if (k->left <= 0) return;
    k->left--;
    char buf[48];
    if (k->left > 0) time_earlier(k->kind, &k->from, k->left, buf, sizeof buf);
    else snprintf(buf, sizeof buf, "%s", k->last);   /* the last turn lands on what the time is by now */
    time_flip_go(k, buf, (uint32_t)(k->flip * 6 / 10), 0);
}

static void time_flip_go(time_text_t *k, const char *to, uint32_t ms, uint32_t delay)
{
    snprintf(k->next, sizeof k->next, "%s", to);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, k);
    lv_anim_set_exec_cb(&a, time_flip);
    lv_anim_set_values(&a, 0, 512);
    lv_anim_set_duration(&a, ms);
    lv_anim_set_delay(&a, delay);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_set_completed_cb(&a, time_flip_done);
    lv_anim_start(&a);
}

static void time_text_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)value; (void)first;
    time_text_t *k = b->state;
    struct tm now;
    if (tn->host.local_time) {
        if (!tn->host.local_time(&now, tn->host.ctx)) return;
    } else {
        time_t t = time(NULL);
        struct tm *lt = localtime(&t);
        if (!lt) return;
        now = *lt;
    }
    const int minute = now.tm_yday * 1440 + now.tm_hour * 60 + now.tm_min;
    if (minute == k->minute) return;
    k->minute = minute;
    char buf[48];
    time_say(k->kind, &now, buf, sizeof buf);
    if (k->has && strcmp(k->last, buf) == 0) return;
    k->label = b->obj;
    const bool flips = k->flip > 0 && tn->theme.motion;
    if (flips && !k->has && k->left > 0) {
        /* The page has just come up: the card starts a few figures back and turns to now. */
        k->from = now;
        snprintf(k->last, sizeof k->last, "%s", buf);
        char early[48];
        time_earlier(k->kind, &now, k->left, early, sizeof early);
        lv_label_set_text(b->obj, early);
        time_earlier(k->kind, &now, k->left - 1, early, sizeof early);
        k->left--;
        time_flip_go(k, k->left > 0 ? early : buf, (uint32_t)(k->flip * 6 / 10), (uint32_t)(250 + (k->kind % 5) * 90));
    } else if (flips && k->left > 0) {
        snprintf(k->last, sizeof k->last, "%s", buf);   /* still turning: it will land on this */
    } else if (flips && k->has) {
        time_flip_go(k, buf, (uint32_t)k->flip, 0);
    } else if (!k->next[0]) {
        lv_label_set_text(b->obj, buf);
    }
    snprintf(k->last, sizeof k->last, "%s", buf);
    k->has = true;
}

/* A text that says the time, of a kind ("24", "12", "date", ...): it is
 * written again each minute, and with "flip" it turns as a flip clock does. */
static void says_time(tn_t *tn, lv_obj_t *l, const cJSON *node, const char *says)
{
    static const char *KINDS[] = {"24", "12", "date", "weekday", "day", "hour", "minute", "day-number", "weekday-short", "month-short"};
    time_text_t *k = calloc(1, sizeof *k);
    if (!k) return;
    k->minute = -1;
    for (int i = 0; i < 10; i++) if (strcmp(says, KINDS[i]) == 0) k->kind = i;
    k->flip = (int)tn_num(node, "flip", 0);
    k->left = k->flip > 0 ? (int)tn_num(node, "flip_start", 4) : 0;
    if (k->flip > 0) {
        lv_obj_set_style_transform_pivot_x(l, lv_pct(50), 0);
        lv_obj_set_style_transform_pivot_y(l, lv_pct(50), 0);
    }
    tn_bind(tn, "", l, time_text_apply, k);
}

/* A text that writes a time a value holds against the glass's clock, so a
 * countdown keeps moving between the house's answers:
 *   "until": key     minutes until it: "14 min", "1 h 20 min"; "Now" once it is here
 *   "since": key     minutes since it: "3 min ago", "1 h 5 min ago"; "just now" under a minute
 *   "clock_of": key  the moment in the glass's own time, as "format" says (default "H:mm")
 * The value is unix seconds or an ISO 8601 time ("2026-12-02T10:30:00+11:00");
 * an ISO time with no zone is a time of the glass's own day. "now" is the word
 * for "Now" or "just now" (written without the prefix), "unit" takes the
 * place of " min", "prefix" goes before. A value that is missing or not a time writes the node's "text".
 * Written again each minute, as a text of the time is, on paper too. */
enum { LIVE_UNTIL, LIVE_SINCE, LIVE_CLOCK };
typedef struct { int kind; bool has; int64_t minute; char prefix[16], unit[16], now[32], format[32], fallback[96], last[128]; } live_time_t;

static int64_t days_from_civil(int y, int m, int d);

/* Unix seconds from a value; *zoned is false for an ISO time that names no
 * zone, whose seconds are then those of the glass's own clock. */
static bool live_when(const cJSON *v, double *t, bool *zoned)
{
    *zoned = true;
    if (cJSON_IsNumber(v)) { *t = v->valuedouble; return *t > 0; }
    if (!cJSON_IsString(v)) return false;
    const char *s = v->valuestring;
    while (*s == ' ') s++;
    char *end;
    const double n = strtod(s, &end);
    if (end != s && *end == 0 && !strchr(s, '-') && !strchr(s, ':')) { *t = n; return n > 0; }   /* "1764633600" */
    int y, mo, d, h = 0, mi = 0, used = 0;
    double sec = 0;
    if (sscanf(s, "%4d-%2d-%2d%n", &y, &mo, &d, &used) != 3 || mo < 1 || mo > 12 || d < 1 || d > 31) return false;
    const char *p = s + used;
    if ((*p == 'T' || *p == 't' || *p == ' ') && isdigit((unsigned char)p[1])) {
        if (sscanf(p + 1, "%2d:%2d%n", &h, &mi, &used) != 2 || h > 24 || mi > 59) return false;
        p += 1 + used;
        if (*p == ':') { sec = strtod(p + 1, &end); p = end; }
    }
    *t = (double)days_from_civil(y, mo, d) * 86400.0 + h * 3600.0 + mi * 60.0 + sec;
    int zh = 0, zm = 0;
    if (*p == 'Z' || *p == 'z') return true;
    if ((*p == '+' || *p == '-') && sscanf(p + 1, "%2d%*1[:]%2d", &zh, &zm) >= 1) {
        if (zm == 0 && isdigit((unsigned char)p[3]) && isdigit((unsigned char)p[4])) zm = (p[3] - '0') * 10 + (p[4] - '0');   /* +1100 */
        *t -= (*p == '-' ? -1 : 1) * (zh * 3600.0 + zm * 60.0);
        return true;
    }
    *zoned = false;
    return true;
}

/* The glass's clock as seconds of its own day count, and its distance from
 * UTC: the host's clock against the chip's, 0 when that cannot be believed. */
static bool live_now(tn_t *tn, int64_t *local, int *zone)
{
    struct tm now;
    if (tn->host.local_time) {
        if (!tn->host.local_time(&now, tn->host.ctx)) return false;
    } else {
        time_t t = time(NULL);
        struct tm *lt = localtime(&t);
        if (!lt) return false;
        now = *lt;
    }
    if (now.tm_year < 100) return false;   /* a clock with no year is no clock to count from */
    *local = days_from_civil(now.tm_year + 1900, now.tm_mon + 1, now.tm_mday) * 86400 + now.tm_hour * 3600 + now.tm_min * 60 + now.tm_sec;
    const time_t utc = time(NULL);
    int64_t off = *local - (int64_t)utc;
    off = (off >= 0 ? off + 450 : off - 450) / 900 * 900;   /* zones go by quarter hours */
    *zone = utc < 1600000000 || off > 14 * 3600 || off < -14 * 3600 ? 0 : (int)off;
    return true;
}

/* A moment as the "format" says: H HH h mm a ddd D MMM; anything else as it is. */
static void live_clock_say(const char *format, const struct tm *t, char *buf, size_t n)
{
    static const char *DAYS[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    static const char *MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    size_t at = 0;
    buf[0] = 0;
    for (const char *f = format; *f && at + 1 < n;) {
        char part[8];
        int twelve = t->tm_hour % 12 == 0 ? 12 : t->tm_hour % 12;
        if (strncmp(f, "HH", 2) == 0) { snprintf(part, sizeof part, "%02d", t->tm_hour); f += 2; }
        else if (*f == 'H') { snprintf(part, sizeof part, "%d", t->tm_hour); f++; }
        else if (*f == 'h') { snprintf(part, sizeof part, "%d", twelve); f++; }
        else if (strncmp(f, "mm", 2) == 0) { snprintf(part, sizeof part, "%02d", t->tm_min); f += 2; }
        else if (*f == 'a') { snprintf(part, sizeof part, "%s", t->tm_hour < 12 ? "am" : "pm"); f++; }
        else if (strncmp(f, "ddd", 3) == 0) { snprintf(part, sizeof part, "%s", DAYS[t->tm_wday % 7]); f += 3; }
        else if (*f == 'D') { snprintf(part, sizeof part, "%d", t->tm_mday); f++; }
        else if (strncmp(f, "MMM", 3) == 0) { snprintf(part, sizeof part, "%s", MONTHS[t->tm_mon % 12]); f += 3; }
        else { part[0] = *f++; part[1] = 0; }
        at += (size_t)snprintf(buf + at, n - at, "%s", part);
        if (at >= n) at = n - 1;
    }
}

/* Minutes as "14 min" or "1 h 20 min", with the unit the node gives. */
static void live_minutes(int64_t m, const char *unit, const char *after, char *buf, size_t n)
{
    if (m < 60) snprintf(buf, n, "%lld%s%s", (long long)m, unit, after);
    else if (m % 60 == 0) snprintf(buf, n, "%lld h%s", (long long)(m / 60), after);
    else snprintf(buf, n, "%lld h %lld%s%s", (long long)(m / 60), (long long)(m % 60), unit, after);
}

static void live_time_write(tn_t *tn, tn_binding_t *b, const cJSON *value)
{
    live_time_t *k = b->state;
    char said[96] = "", buf[128];
    const char *bare = NULL;
    double t;
    bool zoned;
    int64_t local = 0;
    int zone = 0;
    const bool clock = live_now(tn, &local, &zone);
    k->minute = clock ? local / 60 : -1;
    const bool when = live_when(value, &t, &zoned);
    if (when && (clock || (k->kind == LIVE_CLOCK && !zoned))) {
        /* The moment in the glass's own seconds; counted from the start of the present minute. */
        const int64_t at = (int64_t)floor(t) + (zoned ? zone : 0), from = (local / 60) * 60;
        if (k->kind == LIVE_CLOCK) {
            const time_t own = (time_t)at;
            struct tm civil;
            if (gmtime_r(&own, &civil)) live_clock_say(k->format, &civil, said, sizeof said);
        } else {
            const int64_t d = k->kind == LIVE_UNTIL ? at - from : from - at;
            const int64_t m = d >= 0 ? d / 60 : -((-d + 59) / 60);
            if (m <= 0) bare = k->now;   /* "in Now" would not read: the word stands alone */
            else live_minutes(m, k->unit, k->kind == LIVE_SINCE ? " ago" : "", said, sizeof said);
        }
    }
    if (bare) snprintf(buf, sizeof buf, "%s", bare);
    else if (said[0]) snprintf(buf, sizeof buf, "%s%s", k->prefix, said);
    else snprintf(buf, sizeof buf, "%s", k->fallback);
    if (k->has && strcmp(buf, k->last) == 0) return;   /* the same words: nothing to draw again */
    k->has = true;
    snprintf(k->last, sizeof k->last, "%s", buf);
    lv_label_set_text(b->obj, buf);
}

static void live_time_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)first;
    live_time_write(tn, b, value);
}

/* Each second from the clock's timer: written again when the minute has turned. */
static void live_time_tick(tn_t *tn, tn_binding_t *b)
{
    live_time_t *k = b->state;
    int64_t local;
    int zone;
    const int64_t minute = live_now(tn, &local, &zone) ? local / 60 : -1;
    if (minute != k->minute) live_time_write(tn, b, tn_value(tn, b->key));
}

/* True when the node is such a text, and it is bound. */
static bool live_time(tn_t *tn, lv_obj_t *l, const cJSON *node)
{
    static const char *KEYS[] = {"until", "since", "clock_of"};
    for (int kind = 0; kind < 3; kind++) {
        const char *key = tn_str(node, KEYS[kind], NULL);
        if (!key || !key[0]) continue;
        live_time_t *k = calloc(1, sizeof *k);
        if (!k) return true;
        k->kind = kind;
        k->minute = -1;
        snprintf(k->prefix, sizeof k->prefix, "%s", tn_str(node, "prefix", ""));
        snprintf(k->unit, sizeof k->unit, "%s", tn_str(node, "unit", " min"));
        snprintf(k->now, sizeof k->now, "%s", tn_str(node, "now", kind == LIVE_UNTIL ? "Now" : "just now"));
        snprintf(k->format, sizeof k->format, "%s", tn_str(node, "format", "H:mm"));
        snprintf(k->fallback, sizeof k->fallback, "%s", tn_str(node, "text", ""));
        tn_bind(tn, key, l, live_time_apply, k);
        return true;
    }
    return false;
}

static void turn_time_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first);

static void timers_tick(tn_t *tn);
static void alarm_tick(tn_t *tn);

void tn_clock_tick(tn_t *tn)
{
    timers_tick(tn);
    alarm_tick(tn);
    for (int i = 0; i < tn->binding_count; i++) {
        tn_binding_t *b = &tn->bindings[i];
        if (b->apply == clock_apply) clock_apply(tn, b, NULL, false);
        else if (b->apply == time_text_apply) time_text_apply(tn, b, NULL, false);
        else if (b->apply == turn_time_apply) turn_time_apply(tn, b, NULL, false);
        else if (b->apply == live_time_apply) live_time_tick(tn, b);
    }
}

/* The time is set as large as the tile is wide, so a clock in one column is a
 * smaller clock and not half of a large one; the date goes short with it. */
static void clock_fit(lv_event_t *e)
{
    clock_face_t *k = lv_event_get_user_data(e);
    tn_t *tn = k->tn;
    const int32_t room = lv_obj_get_content_width(lv_event_get_target_obj(e));
    if (room <= 0) return;
    static const int32_t SIZES[] = {112, 96, 80, 66, 54, 44};
    const lv_font_t *font = NULL;
    int32_t space = 0;
    for (size_t i = 0; i < sizeof SIZES / sizeof *SIZES; i++) {
        font = i == 0 ? tn_font(tn, TN_TYPE_HERO) : tn_font_named(tn, OS7 ? "outfit" : "display", SIZES[i]);
        space = -tn_px(tn, SIZES[i] > 80 ? 3 : SIZES[i] > 54 ? 2 : 1);
        lv_point_t size;
        lv_text_get_size(&size, k->twelve ? "12:00" : "00:00", font, space, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (size.x <= room) break;
    }
    if (font && font != lv_obj_get_style_text_font(k->time, 0)) {
        lv_font_glyph_dsc_t g;
        const int32_t digit = lv_font_get_glyph_dsc(font, &g, '0', 0) ? g.box_h : font->line_height - font->base_line;
        lv_obj_set_style_text_font(k->time, font, 0);
        lv_obj_set_style_text_letter_space(k->time, space, 0);
        lv_obj_set_height(lv_obj_get_parent(k->time), digit);
        lv_obj_align(k->time, LV_ALIGN_BOTTOM_LEFT, 0, font->base_line);
    }
    /* In a wide tile the time stands in the middle, with its date under it. */
    const bool middle = room >= tn_px(tn, 420);
    lv_obj_set_flex_align(lv_event_get_target_obj(e), LV_FLEX_ALIGN_START, middle ? LV_FLEX_ALIGN_CENTER : LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START);
    if (k->date) lv_obj_set_style_text_align(k->date, middle ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT, 0);
    const bool brief = room < tn_px(tn, 250);
    if (brief != k->brief) {
        k->brief = brief;
        /* Written again, the other way. Not through the clock's tick: that
         * walks every binding, and this may be called while a page is built. */
        k->minute = -1;
        tn_binding_t self = {.state = k};
        clock_apply(tn, &self, NULL, false);
    }
}

static lv_obj_t *build_clock(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    if (strcmp(tn_str(node, "style", ""), "text") == 0) {
        /* "style": "text": the time alone as a line of text, no card. Its face,
         * size and colour are the node's own (font, font_size, color, as on any
         * text); without them it is set as a "number". */
        lv_obj_t *l = text(tn, parent, "", TN_TYPE_NUMBER, tn_flag(node, "muted", false));
        lv_obj_set_width(l, lv_pct(100));
        const char *align = tn_str(node, "align", "left");
        lv_obj_set_style_text_align(l, strcmp(align, "center") == 0 ? LV_TEXT_ALIGN_CENTER
                                       : strcmp(align, "right") == 0 ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, 0);
        says_time(tn, l, node, strcmp(tn_str(node, "hours", "24"), "12") == 0 ? "12" : "24");
        return l;
    }
    clock_face_t *k = calloc(1, sizeof *k);
    if (!k) return NULL;
    k->tn = tn;
    k->minute = -1;
    k->twelve = strcmp(tn_str(node, "hours", "24"), "12") == 0;
    lv_obj_t *c = card(tn, parent);
    header(tn, c, node);
    spacer(c);
    k->time = figure(tn, c, TN_TYPE_HERO);
    lv_obj_set_style_text_letter_space(k->time, -tn_px(tn, 3), 0);
    lv_obj_t *air = box(c);
    lv_obj_set_size(air, 1, tn_px(tn, 6));
    if (tn_flag(node, "date", true)) k->date = text(tn, c, "", TN_TYPE_BODY, true);
    const char *caption_key = tn_str(node, "caption_bind", NULL);
    if (caption_key) {
        lv_obj_t *l = text(tn, c, "", TN_TYPE_BODY, false);
        bind_text(tn, c, l, caption_key);
    }
    if (k->date) {
        lv_obj_set_width(k->date, lv_pct(100));
        lv_label_set_long_mode(k->date, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(k->date, lv_font_get_line_height(tn_font(tn, TN_TYPE_BODY)));
    }
    tn_bind(tn, "", c, clock_apply, k);
    lv_obj_add_event_cb(c, clock_fit, LV_EVENT_SIZE_CHANGED, k);
    return c;
}

/* ---- list ----------------------------------------------------------------- */

typedef struct {
    tn_t *tn;
    lv_obj_t *rows;
    int max;
    char action[48];   /* with one, a row is ticked off by a tap */
    char put[40], opens[48];   /* with "put", a tap on a row picks it and may open a page */
} list_t;

typedef struct { tn_t *tn; char action[48]; char id[64]; bool done; } tick_t;

static void tick_tap(lv_event_t *e)
{
    tick_t *t = lv_event_get_user_data(e);
    char buf[128];
    snprintf(buf, sizeof buf, "{\"id\":\"%s\",\"done\":%s}", t->id, t->done ? "false" : "true");
    tn_emit(t->tn, t->action, buf);
}

static void tick_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }

/* ---- a tap that picks, and a tap that opens ----------------------------------- */

/* "opens": "<page id>" on a node: a tap on it shows that page. "put": "<key>"
 * with "from": "<key or path>": the tap first puts that value under the key,
 * so the page it opens can show what was tapped. */
typedef struct { tn_t *tn; int go; char put[40]; char from[72]; } go_t;

static int page_named(const tn_t *tn, const char *id)
{
    int index = 0;
    const cJSON *p;
    if (!id) return -1;
    cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(tn->scene, "pages")) {
        if (strcmp(tn_str(p, "id", ""), id) == 0) return index;
        index++;
    }
    return -1;
}

static void go_tap(lv_event_t *e)
{
    go_t *g = lv_event_get_user_data(e);
    tn_t *tn = g->tn;
    const int go = g->go;
    if (g->put[0]) {
        char *held = cJSON_PrintUnformatted(tn_value(tn, g->from));
        char key[40];
        snprintf(key, sizeof key, "%s", g->put);
        if (held) tn_set(tn, key, held);   /* may build rows again, and this one with them */
        free(held);
    }
    if (go >= 0) tn_show_page(tn, go, true);
}

static void go_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }

static void goes(tn_t *tn, lv_obj_t *made, const char *page, const char *put, const char *from)
{
    const int go = page_named(tn, page);
    if (!made || (go < 0 && !(put && from))) return;
    go_t *g = calloc(1, sizeof *g);
    if (!g) return;
    g->tn = tn;
    g->go = go;
    if (put && from) {
        snprintf(g->put, sizeof g->put, "%s", put);
        snprintf(g->from, sizeof g->from, "%s", from);
    }
    lv_obj_add_flag(made, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(made, go_tap, LV_EVENT_CLICKED, g);
    lv_obj_add_event_cb(made, go_gone, LV_EVENT_DELETE, g);
}

static void list_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)first;
    list_t *l = b->state;
    lv_obj_clean(l->rows);
    int shown = 0;
    const cJSON *item;
    cJSON_ArrayForEach(item, value) {
        if (shown == l->max) break;
        const char *main_text = cJSON_IsString(item) ? item->valuestring : tn_str(item, "text", "");
        const char *detail = cJSON_IsObject(item) ? tn_str(item, "detail", NULL) : NULL;
        const char *name = cJSON_IsObject(item) ? tn_str(item, "icon", NULL) : NULL;
        if (shown > 0) { /* a hairline between two rows */
            lv_obj_t *line = box(l->rows);
            lv_obj_set_size(line, lv_pct(100), OS7 ? tn->theme.unit : tn->theme.ink ? tn_px(tn, 1) : 1);
            lv_obj_set_style_bg_color(line, tn->theme.line, 0);
            lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
        }
        lv_obj_t *row = flex(l->rows, true);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, tn_px(tn, 10), 0);
        lv_obj_set_style_pad_ver(row, tn_px(tn, 9), 0);
        if (l->action[0]) {
            /* A thing to do: a box to tick, and the whole row takes the tap. */
            const bool done = cJSON_IsObject(item) && tn_flag(item, "done", false);
            lv_obj_t *tick = box(row);
            lv_obj_set_size(tick, tn_px(tn, 22), tn_px(tn, 22));
            lv_obj_set_style_radius(tick, OS7 ? 0 : tn_px(tn, 6), 0);
            lv_obj_set_style_border_width(tick, OS7 ? tn->theme.unit : tn_px(tn, 2), 0);
            lv_obj_set_style_border_color(tick, tn->theme.text, 0);
            lv_obj_set_style_bg_color(tick, tn->theme.text, 0);
            lv_obj_set_style_bg_opa(tick, done ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
            if (done) {
                lv_obj_t *mark = icon(tn, tick, "check", 16);
                if (mark) { lv_obj_set_style_text_color(mark, tn->theme.card, 0); lv_obj_center(mark); }
            }
            tick_t *t = calloc(1, sizeof *t);
            if (t) {
                t->tn = tn;
                t->done = done;
                snprintf(t->action, sizeof t->action, "%s", l->action);
                snprintf(t->id, sizeof t->id, "%s", cJSON_IsObject(item) ? tn_str(item, "id", main_text) : main_text);
                lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_add_event_cb(row, tick_tap, LV_EVENT_CLICKED, t);
                lv_obj_add_event_cb(row, tick_gone, LV_EVENT_DELETE, t);
            }
        }
        if (l->put[0] && !l->action[0]) {
            /* A row to open: the tap puts this item under "put" and shows the page. */
            char from[72];
            snprintf(from, sizeof from, "%s.%d", b->key, shown);
            goes(tn, row, l->opens, l->put, from);
        }
        icon(tn, row, name, 20);
        lv_obj_t *m = text(tn, row, main_text, TN_TYPE_BODY, false);
        lv_obj_set_flex_grow(m, 1);
        lv_label_set_long_mode(m, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(m, lv_font_get_line_height(tn_font(tn, TN_TYPE_BODY)));
        if (detail) text(tn, row, detail, TN_TYPE_CAPTION, true);
        if (l->put[0] && !l->action[0]) { lv_obj_t *more = icon(tn, row, "caret-right", 16); if (more) lv_obj_set_style_text_color(more, tn->theme.muted, 0); }
        shown++;
    }
    if (shown == 0) text(tn, l->rows, "Nothing here", TN_TYPE_BODY, true);
}

static lv_obj_t *build_list(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    list_t *l = calloc(1, sizeof *l);
    if (!l) return NULL;
    l->tn = tn;
    l->max = (int)tn_num(node, "max", 4);
    snprintf(l->put, sizeof l->put, "%s", tn_str(node, "put", ""));
    snprintf(l->opens, sizeof l->opens, "%s", tn_str(node, "opens", ""));
    snprintf(l->action, sizeof l->action, "%s", tn_str(node, "action", ""));
    lv_obj_t *c = card(tn, parent);
    header(tn, c, node);
    l->rows = flex(c, false);
    if (scrolls(tn, l->rows, node, false)) {   /* the rows take what the card has left, and the rest is under them */
        lv_obj_set_flex_grow(l->rows, 1);
        l->max = (int)tn_num(node, "max", 30);
    }
    tn_bind(tn, tn_str(node, "bind", ""), c, list_apply, l);
    return c;
}

/* ---- chart ---------------------------------------------------------------- */

static lv_obj_t *build_graph(tn_t *tn, lv_obj_t *parent, const cJSON *node);

static lv_obj_t *build_chart(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    lv_obj_t *c = card(tn, parent);
    header(tn, c, node);
    const char *now = tn_str(node, "bind", NULL);
    if (now) {
        number_t *n = number_row(tn, c, node, TN_TYPE_TITLE, NULL);
        if (n) tn_bind(tn, now, c, number_apply, n);
    }
    static const char *GRAPH_KEYS[] = {"kind", "history2", "range", "series", "axes", "grid", "legend", "scrub", "stacked"};
    bool graphed = false;
    for (size_t i = 0; i < sizeof GRAPH_KEYS / sizeof *GRAPH_KEYS; i++)
        graphed |= cJSON_GetObjectItemCaseSensitive(node, GRAPH_KEYS[i]) != NULL;
    if (graphed) {
        build_graph(tn, c, node);
    } else {
        history(tn, c, c, tn_str(node, "history", ""), 0);
    }
    return c;
}

/* ---- text and button ------------------------------------------------------ */

static tn_type_t type_named(const char *name)
{
    static const char *NAMES[TN_TYPE_COUNT] = {"caption", "label", "body", "strong", "title", "number", "hero"};
    for (int i = 0; i < TN_TYPE_COUNT; i++)
        if (name && strcmp(name, NAMES[i]) == 0) return (tn_type_t)i;
    return TN_TYPE_BODY;
}

/* A line of text bound to a value: a string as it is, a number with the
 * decimals, the prefix and the unit the node gives it, a truth as On or Off. */
typedef struct { int precision, counting; char prefix[16], suffix[16]; lv_obj_t *label; double shown; bool has; } label_fmt_t;

/* The decimals a number is written with when nothing says: none for a whole one. */
static int decimals_of(double v)
{
    for (int d = 0; d < 3; d++, v *= 10)
        if (fabs(v - round(v)) < 1e-6) return d;
    return 3;
}

static void label_fmt_write(label_fmt_t *f, double v)
{
    char number[32], buf[96];
    format_number(number, sizeof number, v, f->precision);
    snprintf(buf, sizeof buf, "%s%s%s", f->prefix, number, f->suffix);
    lv_label_set_text(f->label, buf);
}

/* Thousandths, so a count between numbers with decimals passes through them;
 * between whole numbers it goes through whole numbers, as the value only ever is. */
static void label_fmt_count(void *var, int32_t v)
{
    label_fmt_t *f = var;
    f->shown = v / 1000.0;
    const int keep = f->precision;
    if (keep < 0) f->precision = f->counting;
    label_fmt_write(f, f->shown);
    f->precision = keep;
}

static void label_fmt_gone(lv_event_t *e) { lv_anim_delete(lv_event_get_user_data(e), label_fmt_count); }

static void label_fmt_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    label_fmt_t *f = b->state;
    f->label = b->obj;
    char buf[96] = "";
    if (cJSON_IsNumber(value)) {
        const double to = value->valuedouble;
        /* A number counts to its new value on a lit glass, as a figure in a value card does. */
        if (tn->theme.motion && !first && f->has && fabs(to - f->shown) < 100000) {
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, f);
            lv_anim_set_exec_cb(&a, label_fmt_count);
            const int from_d = decimals_of(f->shown), to_d = decimals_of(to);
            f->counting = from_d || to_d ? 1 : 0;   /* left to itself a number has one decimal at most */
            lv_anim_set_values(&a, (int32_t)lround(f->shown * 1000), (int32_t)lround(to * 1000));
            lv_anim_set_duration(&a, 350);
            lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
            lv_anim_start(&a);
        } else {
            lv_anim_delete(f, label_fmt_count);
            f->shown = to;
            label_fmt_write(f, to);
        }
        f->has = true;
        return;
    }
    lv_anim_delete(f, label_fmt_count);
    f->has = false;
    if (cJSON_IsString(value)) snprintf(buf, sizeof buf, "%s%s%s", f->prefix, value->valuestring, f->suffix);
    else if (cJSON_IsBool(value)) snprintf(buf, sizeof buf, "%s", cJSON_IsTrue(value) ? "On" : "Off");
    lv_label_set_text(b->obj, buf);
    roll_pace(b->obj);
}

static lv_obj_t *build_text(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    lv_obj_t *l = text(tn, parent, tn_str(node, "text", ""), type_named(tn_str(node, "style", NULL)),
                       tn_flag(node, "muted", false));
    lv_obj_set_width(l, lv_pct(100));
    const char *align = tn_str(node, "align", "left");
    lv_obj_set_style_text_align(l, strcmp(align, "center") == 0 ? LV_TEXT_ALIGN_CENTER
                                       : strcmp(align, "right") == 0 ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, 0);
    /* "roll": true keeps a long line to one line: on a lit glass it rolls
     * round, on paper it ends in dots. */
    if (tn_flag(node, "roll", false)) {
        lv_label_set_long_mode(l, tn->theme.motion ? LV_LABEL_LONG_MODE_SCROLL_CIRCULAR : LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(l, lv_font_get_line_height(lv_obj_get_style_text_font(l, 0)));
        if (tn->theme.motion) {
            lv_obj_add_flag(l, ROLLING);
            lv_obj_add_event_cb(l, roll_restyled, LV_EVENT_STYLE_CHANGED, NULL);
            roll_pace(l);
        }
    }
    const char *says = tn_str(node, "time", NULL);
    if (says) {
        says_time(tn, l, node, says);
        return l;
    }
    if (live_time(tn, l, node)) return l;
    const char *key = tn_str(node, "bind", NULL);
    /* Words looked up from the value ("map") are written by the map, not as the value itself. */
    if (cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(node, "map"), "text")) key = NULL;
    if (key) {
        label_fmt_t *f = calloc(1, sizeof *f);
        if (f) {
            f->precision = (int)tn_num(node, "precision", -1);
            snprintf(f->prefix, sizeof f->prefix, "%s", tn_str(node, "prefix", ""));
            snprintf(f->suffix, sizeof f->suffix, "%s", tn_str(node, "unit", tn_str(node, "suffix", "")));
            lv_obj_add_event_cb(l, label_fmt_gone, LV_EVENT_DELETE, f);
            tn_bind(tn, key, l, label_fmt_apply, f);
        }
    }
    return l;
}

typedef struct { tn_t *tn; char action[48]; int go; } button_t;

static void button_tap(lv_event_t *e)
{
    button_t *b = lv_event_get_user_data(e);
    if (b->go >= 0) tn_show_page(b->tn, b->go, true);
    else tn_emit(b->tn, b->action, "null");
}

static void button_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }

static lv_obj_t *build_button(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    button_t *b = calloc(1, sizeof *b);
    if (!b) return NULL;
    b->tn = tn;
    b->go = (int)tn_num(node, "page", -1);
    snprintf(b->action, sizeof b->action, "%s", tn_str(node, "action", ""));
    lv_obj_t *c = card(tn, parent);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, tn_px(tn, 10), 0);
    if (OS7) {
        /* The default button of a dialog: a rounded rectangle in a heavy ring. */
        const int32_t u = tn->theme.unit;
        lv_obj_set_style_radius(c, 9 * u, 0);
        lv_obj_set_style_shadow_opa(c, LV_OPA_TRANSP, 0);
        lv_obj_set_style_outline_width(c, 2 * u, 0);
        lv_obj_set_style_outline_pad(c, 2 * u, 0);
        lv_obj_set_style_outline_color(c, tn->theme.text, 0);
        lv_obj_set_style_margin_all(c, 4 * u, 0);
    }
    if (tn->theme.ink || OS7) {
        lv_obj_set_style_bg_color(c, tn->theme.text, LV_STATE_PRESSED);
        lv_obj_set_style_text_color(c, tn->theme.card, LV_STATE_PRESSED);
    } else {
        lv_obj_set_style_bg_color(c, tn->theme.card_down, LV_STATE_PRESSED);
    }
    ease(tn, c);
    paint(tn, c, node, 0);
    part_paint(tn, c, node, "down", LV_STATE_PRESSED);
    icon(tn, c, tn_str(node, "icon", NULL), STUDIO ? 30 : 34);
    lv_obj_t *title = text(tn, c, tn_str(node, "label", ""), TN_TYPE_STRONG, false);
    if (STUDIO) {
        lv_obj_set_width(title, lv_pct(100));
        lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    }
    lv_obj_add_event_cb(c, button_tap, LV_EVENT_CLICKED, b);
    lv_obj_add_event_cb(c, button_gone, LV_EVENT_DELETE, b);
    return c;
}

/* ---- a round key ---------------------------------------------------------- */

typedef struct { tn_t *tn; char action[48]; } tap_t;

static void tap_send(lv_event_t *e)
{
    tap_t *t = lv_event_get_user_data(e);
    tn_emit(t->tn, t->action, "null");
}

static void tap_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }

/* A round key with an icon. With an action it sends it; without, the caller
 * hangs its own handler on it. */
static lv_obj_t *round_key(tn_t *tn, lv_obj_t *parent, const char *icon_name, int32_t design_px, const char *action)
{
    const tn_theme_t *t = &tn->theme;
    lv_obj_t *k = box(parent);
    int32_t side = tn_px(tn, design_px);
    lv_obj_set_size(k, side, side);
    lv_obj_add_flag(k, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(k, tn_px(tn, 8));
    lv_obj_set_style_radius(k, OS7 ? 4 * t->unit : LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(k, LV_OPA_COVER, 0);
    if (t->ink || OS7) {
        lv_obj_set_style_bg_color(k, t->card, 0);
        lv_obj_set_style_border_width(k, OS7 ? t->unit : tn_px(tn, 2), 0);
        lv_obj_set_style_border_color(k, t->text, 0);
        lv_obj_set_style_text_color(k, t->text, 0);
        lv_obj_set_style_bg_color(k, t->text, LV_STATE_PRESSED);
        lv_obj_set_style_text_color(k, t->card, LV_STATE_PRESSED);
    } else {
        lv_obj_set_style_bg_color(k, t->line, 0);
        lv_obj_set_style_bg_color(k, t->accent, LV_STATE_PRESSED);
        lv_obj_set_style_text_color(k, t->on_accent, LV_STATE_PRESSED);
    }
    ease(tn, k);
    lv_obj_t *i = icon(tn, k, icon_name, design_px / 2);
    if (i) lv_obj_center(i);
    if (action && action[0]) {
        tap_t *tap = calloc(1, sizeof *tap);
        if (tap) {
            tap->tn = tn;
            snprintf(tap->action, sizeof tap->action, "%s", action);
            lv_obj_add_event_cb(k, tap_send, LV_EVENT_CLICKED, tap);
            lv_obj_add_event_cb(k, tap_gone, LV_EVENT_DELETE, tap);
        }
    }
    return k;
}

/* ---- slider --------------------------------------------------------------- */

typedef struct {
    tn_t *tn;
    lv_obj_t *bar, *label;
    double value, min, max, step;
    int precision;
    char action[48];
    char key[64];
    const char *power_key;       /* mask the level while off, keeping the last reading */
    bool preview;
    bool held; /* a finger is on it: the host's values wait */
    void *owner; /* the switch a light's bar belongs to: its words say the level too */
    void *runs;  /* a bar that goes on by itself (runs_t), or NULL */
    lv_obj_t *thumb;             /* what a finger takes hold of, when the scene draws one */
    int32_t thumb_w, thumb_h;    /* its size, in glass pixels */
} slider_t;

static void toggle_paint(toggle_t *g);

/* Where the thumb stands. Its middle goes from half its length in from one
 * end to half its length in from the other, so it never leaves the bar; across
 * the bar it sits in the middle, and may be wider than the bar is. */
static void thumb_place(slider_t *s)
{
    if (!s->thumb) return;
    const int32_t wide = lv_obj_get_width(s->bar), tall = lv_obj_get_height(s->bar);
    const double span = s->max - s->min;
    double part = span > 0 ? (s->value - s->min) / span : 0;
    if (part < 0) part = 0;
    if (part > 1) part = 1;
    if (tall > wide) lv_obj_set_pos(s->thumb, (wide - s->thumb_w) / 2, (int32_t)lround((1 - part) * (tall - s->thumb_h)));
    else lv_obj_set_pos(s->thumb, (int32_t)lround(part * (wide - s->thumb_w)), (tall - s->thumb_h) / 2);
    /* The fill ends under the thumb's middle, not short of it or past it. */
    const int32_t whole = tall > wide ? tall : wide, len = tall > wide ? s->thumb_h : s->thumb_w;
    if (whole > 0) lv_bar_set_value(s->bar, (int32_t)lround((part * (whole - len) + len / 2.0) * 1000 / whole), LV_ANIM_OFF);
}
static void thumb_resized(lv_event_t *e) { thumb_place(lv_event_get_user_data(e)); }
/* A thumb wider than its bar is drawn past the bar's edge: the bar says how far. */
static void thumb_reach(lv_event_t *e)
{
    const slider_t *s = lv_event_get_user_data(e);
    int32_t *reach = lv_event_get_param(e);
    const int32_t most = LV_MAX(s->thumb_w, s->thumb_h) + lv_obj_calculate_ext_draw_size(s->thumb, LV_PART_MAIN);
    if (most > *reach) *reach = most;
}


/* Overflow alone still clips children at the parent's extended draw area. */
static void extra_reach(lv_event_t *e)
{
    lv_event_set_ext_draw_size(e, (int32_t)(intptr_t)lv_event_get_user_data(e));
}

static void slider_draw(slider_t *s, bool animate)
{
    if (s->owner) toggle_paint(s->owner);
    char buf[32];
    format_number(buf, sizeof buf, s->value, s->precision);
    if (s->label) lv_label_set_text(s->label, buf);
    double span = s->max - s->min;
    const int32_t value = span > 0 ? (int32_t)((s->value - s->min) * 1000 / span) : 0;
    /* An incoming value gets one transition from its current position.
     * Fingers and custom thumbs must stay in sync with the fill. */
    if (animate && !s->thumb) {
        lv_obj_set_style_anim_duration(s->bar, 220, 0);
        lv_bar_set_value(s->bar, value, LV_ANIM_ON);
    } else {
        lv_bar_set_value(s->bar, value, LV_ANIM_OFF);
        thumb_place(s);
    }
}

static void slider_paint(slider_t *s) { slider_draw(s, false); }

static void slider_read(slider_t *s, const cJSON *value, bool first)
{
    tn_t *tn = s->tn;
    if (s->held) return;
    if (s->power_key && (!truthy(tn_value(tn, s->power_key)) || !cJSON_IsNumber(value))) s->value = s->min;
    else if (cJSON_IsNumber(value)) s->value = value->valuedouble;
    else return;
    slider_draw(s, tn->theme.motion && !first);
}

static void slider_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn;
    slider_read(b->state, value, first);
}

static void slider_power(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)value;
    slider_t *s = *(slider_t **)b->state;
    if (!first) slider_read(s, tn_value(tn, s->key), false);
}

/* A preview goes straight to the numeric text reading the same key. It
 * must not change saved data, move a page bound to that key or run actions. */
static void slider_preview(slider_t *s, const cJSON *value)
{
    for (int i = 0; i < s->tn->binding_count; i++) {
        tn_binding_t *b = &s->tn->bindings[i];
        if (b->apply == label_fmt_apply && strcmp(b->key, s->key) == 0)
            label_fmt_apply(s->tn, b, value, true);   /* no count-up during a drag */
    }
}

static void slider_touch(lv_event_t *e)
{
    slider_t *s = lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESS_LOST) {
        const cJSON *value = tn_value(s->tn, s->key);
        s->held = false;
        s->value = s->min;
        if (cJSON_IsNumber(value) || s->power_key) slider_read(s, value, true);
        else slider_paint(s);
        if (s->preview) slider_preview(s, value);
        return;
    }
    lv_indev_t *indev = lv_indev_active();
    if (!indev) return;
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    lv_area_t a;
    lv_obj_get_coords(s->bar, &a);
    /* A bar taller than it is wide stands up, and fills from the foot: the
     * finger is read along it the same way. */
    const int32_t wide = a.x2 - a.x1, tall = a.y2 - a.y1;
    double part = tall > wide ? (double)(a.y2 - p.y) / (double)(tall > 0 ? tall : 1)
                              : (double)(p.x - a.x1) / (double)(wide > 0 ? wide : 1);
    if (s->thumb) {
        /* The finger holds the thumb by its middle, which stops half a thumb short of each end. */
        const int32_t len = tall > wide ? s->thumb_h : s->thumb_w, room = (tall > wide ? tall : wide) - len;
        part = tall > wide ? (a.y2 - len / 2.0 - p.y) / (double)(room > 0 ? room : 1)
                           : (p.x - a.x1 - len / 2.0) / (double)(room > 0 ? room : 1);
    }
    if (part < 0) part = 0;
    if (part > 1) part = 1;
    double v = s->min + part * (s->max - s->min);
    if (s->step > 0) v = s->min + round((v - s->min) / s->step) * s->step;
    s->held = code != LV_EVENT_RELEASED;
    /* A glass of paper prints once, where the finger lifts; a lit one follows it. */
    if (code == LV_EVENT_RELEASED || s->tn->theme.motion) {
        if (s->preview && (s->value != v || code != LV_EVENT_PRESSING)) {
            const cJSON sample = {.type = cJSON_Number, .valuedouble = v};
            slider_preview(s, &sample);
        }
        s->value = !s->held && s->power_key && !truthy(tn_value(s->tn, s->power_key)) ? s->min : v;
        slider_paint(s);
    }
    if (code == LV_EVENT_RELEASED) {
        char buf[32], action[48], key[64];
        tn_t *tn = s->tn;
        snprintf(buf, sizeof buf, "%.*f", s->precision < 0 ? 2 : s->precision, v);
        snprintf(action, sizeof action, "%s", s->action);
        snprintf(key, sizeof key, "%s", s->key);
        if (key[0]) tn_set(tn, key, buf);
        if (action[0]) tn_emit(tn, action, buf);
    }
}

/* The bar of a level: a track, filled as far as the value, that a finger drags. */
static lv_obj_t *level_bar(tn_t *tn, lv_obj_t *c, slider_t *s)
{
    const tn_theme_t *t = &tn->theme;
    lv_obj_t *bar = lv_bar_create(c);
    s->bar = bar;
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, lv_pct(100), tn_px(tn, t->studio_tones ? 12 : 16));
    lv_obj_add_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_GESTURE_BUBBLE | LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_CHAIN);
    lv_obj_set_ext_click_area(bar, tn_px(tn, t->studio_tones ? 16 : 14));
    lv_bar_set_range(bar, 0, 1000);
    lv_obj_set_style_radius(bar, OS7 ? 0 : LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_radius(bar, OS7 ? 0 : LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(bar, t->ink ? t->card : t->line, 0);
    lv_obj_set_style_bg_color(bar, t->accent, LV_PART_INDICATOR);
    if (OS7) { /* the grey of a scroll bar under the level, in a rule */
        lv_obj_set_style_bg_color(bar, t->card, 0);
        lv_obj_set_style_bg_image_src(bar, &tn->checker, 0);
        lv_obj_set_style_bg_image_tiled(bar, true, 0);
        lv_obj_set_style_border_width(bar, t->unit, 0);
        lv_obj_set_style_border_color(bar, t->text, 0);
    } else if (t->ink) {
        lv_obj_set_style_border_width(bar, tn_px(tn, 2), 0);
        lv_obj_set_style_border_color(bar, t->text, 0);
    }
    lv_obj_add_event_cb(bar, slider_touch, LV_EVENT_PRESSED, s);
    lv_obj_add_event_cb(bar, slider_touch, LV_EVENT_PRESSING, s);
    lv_obj_add_event_cb(bar, slider_touch, LV_EVENT_RELEASED, s);
    return bar;
}

static lv_obj_t *build_slider(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    slider_t *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->tn = tn;
    s->min = tn_num(node, "min", 0);
    s->max = tn_num(node, "max", 100);
    s->step = tn_num(node, "step", 1);
    s->precision = (int)tn_num(node, "precision", 0);
    s->value = s->min;
    snprintf(s->action, sizeof s->action, "%s", tn_str(node, "action", ""));
    snprintf(s->key, sizeof s->key, "%s", tn_str(node, "bind", ""));

    lv_obj_t *c = card(tn, parent);
    header(tn, c, node);
    spacer(c);
    lv_obj_t *row = flex(c, true);
    lv_obj_add_flag(row, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(row, tn_px(tn, 4), 0);
    s->label = figure(tn, row, TN_TYPE_NUMBER);
    const char *unit = tn_str(node, "unit", NULL);
    if (unit) {
        lv_obj_t *u = text(tn, row, unit, TN_TYPE_BODY, true);
        lv_obj_set_style_translate_y(u, tn_font(tn, TN_TYPE_BODY)->base_line, 0);
    }
    lv_obj_t *air = box(c);
    lv_obj_set_size(air, 1, tn_px(tn, 10));

    lv_obj_t *bar = level_bar(tn, c, s);
    part_paint(tn, bar, node, "track_style", 0);
    part_paint(tn, bar, node, "fill_style", LV_PART_INDICATOR);
    slider_paint(s);
    tn_bind(tn, tn_str(node, "bind", ""), c, slider_apply, s);
    return c;
}

/* ---- climate -------------------------------------------------------------- */

typedef struct {
    tn_t *tn;
    lv_obj_t *target_label;
    double target, step, min, max;
    bool has;
    char action[48], unit[12], key[64];
} climate_t;

static void climate_paint(climate_t *k)
{
    if (!k->has) { lv_label_set_text(k->target_label, "\xE2\x80\x93"); return; }
    char number[24], buf[48];
    format_number(number, sizeof number, k->target, -1);
    snprintf(buf, sizeof buf, "%s%s", number, k->unit);
    lv_label_set_text(k->target_label, buf);
}

static void climate_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    climate_t *k = b->state;
    k->has = cJSON_IsNumber(value);
    if (k->has) k->target = value->valuedouble;
    climate_paint(k);
}

static void climate_step(climate_t *k, double by)
{
    if (!k->has) return;
    double v = k->target + by;
    if (v < k->min) v = k->min;
    if (v > k->max) v = k->max;
    k->target = v;
    climate_paint(k);
    {
        char buf[24], action[48], key[64];
        tn_t *tn = k->tn;
        snprintf(buf, sizeof buf, "%.2f", v);
        snprintf(action, sizeof action, "%s", k->action);
        snprintf(key, sizeof key, "%s", k->key);
        if (key[0]) tn_set(tn, key, buf);
        if (action[0]) tn_emit(tn, action, buf);
    }
}

static void climate_less(lv_event_t *e) { climate_t *k = lv_event_get_user_data(e); climate_step(k, -k->step); }
static void climate_more(lv_event_t *e) { climate_t *k = lv_event_get_user_data(e); climate_step(k, k->step); }

static lv_obj_t *build_climate(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    climate_t *k = calloc(1, sizeof *k);
    if (!k) return NULL;
    k->tn = tn;
    k->step = tn_num(node, "step", 0.5);
    k->min = tn_num(node, "min", 5);
    k->max = tn_num(node, "max", 35);
    snprintf(k->action, sizeof k->action, "%s", tn_str(node, "action", ""));
    snprintf(k->key, sizeof k->key, "%s", tn_str(node, strcmp(tn_str(node, "type", ""), "climate") == 0 ? "target" : "bind", ""));
    snprintf(k->unit, sizeof k->unit, "%s", tn_str(node, "unit", "\xC2\xB0"));

    lv_obj_t *c = card(tn, parent);
    header(tn, c, node);
    spacer(c);
    /* Wide, the temperature stands at the left and its setpoint at the right,
     * with the keys close either side of it and not a card's width apart. */
    lv_obj_t *body = lying_body(tn, c), *now_row = NULL;
    number_t *now = number_row(tn, body, node, TN_TYPE_NUMBER, &now_row);
    lv_obj_t *air = box(body);
    lv_obj_set_size(air, 1, tn_px(tn, 4));

    lv_obj_t *row = flex(body, true);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    if (now_row) lies(tn, c, body, now_row, row, air, 300, 190, false);
    lv_obj_t *less = round_key(tn, row, "minus", 36, NULL);
    lv_obj_t *middle = box(row);
    lv_obj_set_size(middle, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(middle, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(middle, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    text(tn, middle, tn_str(node, "target_label", "Set to"), TN_TYPE_CAPTION, true);
    k->target_label = text(tn, middle, "", TN_TYPE_STRONG, false);
    lv_obj_set_style_text_font(k->target_label, tn_font_figure(tn, 20), 0);
    lv_obj_t *more = round_key(tn, row, "plus", 36, NULL);
    lv_obj_add_event_cb(less, climate_less, LV_EVENT_CLICKED, k);
    lv_obj_add_event_cb(more, climate_more, LV_EVENT_CLICKED, k);

    if (now) tn_bind(tn, tn_str(node, "bind", ""), c, number_apply, now);
    tn_bind(tn, tn_str(node, "target", ""), c, climate_apply, k);
    return c;
}

/* ---- media ---------------------------------------------------------------- */

typedef struct {
    lv_obj_t *play_icon;
    tn_t *tn;
    lv_obj_t *card, *top, *cover, *words, *title, *artist;
    int32_t fitted_w, fitted_h;
    char said[96];   /* the title as given: a label that has cut its text short no longer holds it */
} media_t;

/* A player lays itself out for the room it has: in a tall tile the cover is
 * large and what is playing stands under it; in a low one the cover is small
 * and they stand side by side. A title too long for its line is set smaller,
 * on two lines, before it is cut short. */
static void media_fit(media_t *m)
{
    tn_t *tn = m->tn;
    const int32_t w = lv_obj_get_content_width(m->card), h = lv_obj_get_content_height(m->card);
    if (w <= 0 || h <= 0) return;
    const bool tall = m->cover && h >= tn_px(tn, 300);
    int32_t side = tn_px(tn, h >= tn_px(tn, 190) ? 92 : 76), room = w;
    /* Reserve the controls and grip before allocating a square for the album. */
    const bool compact = STUDIO && h < tn_px(tn, 190);
    if (compact) side = LV_MIN(side, LV_MAX(tn_px(tn, 36), h - tn_px(tn, 104)));
    if (m->cover) {
        if (tall) {
            side = h - tn_px(tn, 212);
            if (side > w) side = w;
            lv_obj_set_flex_flow(m->top, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_style_pad_row(m->top, tn_px(tn, 14), 0);
            lv_obj_set_width(m->words, lv_pct(100));
            lv_obj_set_flex_grow(m->words, 0);
        } else {
            lv_obj_set_flex_flow(m->top, LV_FLEX_FLOW_ROW);
            lv_obj_set_width(m->words, 1);
            lv_obj_set_flex_grow(m->words, 1);
            room = w - side - tn_px(tn, 14);
        }
        lv_obj_set_flex_align(m->top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_size(m->cover, side, side);
        lv_obj_set_style_text_align(m->title, tall ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_set_style_text_align(m->artist, tall ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT, 0);
    }
    const lv_font_t *large = tn_font(tn, TN_TYPE_TITLE), *small = tn_font(tn, TN_TYPE_STRONG);
    lv_point_t size;
    lv_text_get_size(&size, m->said, large, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const bool fits = size.x <= room && !compact;
    lv_text_get_size(&size, m->said, small, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_obj_set_style_text_font(m->title, fits ? large : small, 0);
    lv_obj_set_height(m->title, fits ? lv_font_get_line_height(large) : (compact || size.x <= room ? 1 : 2) * lv_font_get_line_height(small));
    lv_label_set_text(m->title, m->said);
    m->fitted_w = w;
    m->fitted_h = h;
}

static void media_sized(lv_event_t *e)
{
    media_t *m = lv_event_get_user_data(e);
    if (lv_obj_get_content_width(m->card) != m->fitted_w || lv_obj_get_content_height(m->card) != m->fitted_h) media_fit(m);
}

static void media_title_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    media_t *m = *(media_t **)b->state;
    snprintf(m->said, sizeof m->said, "%s", cJSON_IsString(value) ? value->valuestring : "");
    lv_label_set_text(m->title, m->said);
    media_fit(m);
}

static void media_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    media_t *m = b->state;
    bool playing = truthy(value) || (cJSON_IsString(value) && strcmp(value->valuestring, "playing") == 0);
    char utf8[5];
    if (m->play_icon && tn_icon_utf8(playing ? "pause" : "play", utf8)) lv_label_set_text(m->play_icon, utf8);
}

static lv_obj_t *build_media(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    media_t *m = calloc(1, sizeof *m);
    if (!m) return NULL;
    lv_obj_t *c = card(tn, parent);
    header(tn, c, node);
    spacer(c);
    lv_obj_t *words = c;
    const char *art = tn_str(node, "art", NULL);
    if (art) {
        /* The cover at the left, and what is playing beside it. */
        lv_obj_t *top = flex(c, true);
        lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(top, tn_px(tn, 14), 0);
        lv_obj_t *cover = tn_build_picture(tn, top, art);
        m->top = top;
        m->cover = cover;
        if (cover && STUDIO) {
            /* Keep the artwork slot useful while a player has no picture.
             * The real image paints over the fallback as soon as it arrives. */
            lv_obj_set_style_bg_color(cover, tn->theme.ink ? tn->theme.card : tn->theme.line, 0);
            lv_obj_set_style_bg_opa(cover, LV_OPA_COVER, 0);
            lv_obj_t *mark = icon(tn, cover, "music-note", 24);
            if (mark) {
                lv_obj_center(mark);
                lv_obj_move_to_index(mark, 0);
            }
        }
        if (cover) {
            lv_obj_set_size(cover, tn_px(tn, 76), tn_px(tn, 76));
            lv_obj_set_style_radius(cover, OS7 ? 0 : tn_px(tn, 10), 0);
            tn_round_cut(cover, !OS7);
            lv_obj_set_style_border_width(cover, tn->theme.ink || OS7 ? tn->theme.unit : 0, 0);
            lv_obj_set_style_border_color(cover, tn->theme.text, 0);
        }
        words = flex(top, false);
        lv_obj_set_flex_grow(words, 1);
        lv_obj_set_style_pad_row(words, tn_px(tn, 4), 0);
    }
    lv_obj_t *title = text(tn, words, "", TN_TYPE_TITLE, false);
    lv_obj_set_width(title, lv_pct(100));
    lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(title, lv_font_get_line_height(tn_font(tn, TN_TYPE_TITLE)));
    lv_obj_t *artist = text(tn, words, "", TN_TYPE_BODY, true);
    lv_obj_set_width(artist, lv_pct(100));
    lv_label_set_long_mode(artist, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(artist, lv_font_get_line_height(tn_font(tn, TN_TYPE_BODY)));
    m->tn = tn;
    m->card = c;
    m->words = words;
    m->title = title;
    m->artist = artist;
    const char *key = tn_str(node, "title", NULL);
    media_t **held = key ? malloc(sizeof *held) : NULL;
    if (held) { *held = m; tn_bind(tn, key, title, media_title_apply, held); }
    key = tn_str(node, "artist", NULL);
    if (key) bind_text(tn, c, artist, key);
    lv_obj_add_event_cb(c, media_sized, LV_EVENT_SIZE_CHANGED, m);
    if (STUDIO) {
        lv_obj_set_style_pad_row(c, tn_px(tn, 3), 0);
    } else {
        lv_obj_t *air = box(c);
        lv_obj_set_size(air, 1, tn_px(tn, 10));
    }

    /* The keys in the middle of the card, where a thumb looks for them. */
    lv_obj_t *row = flex(c, true);
    lv_obj_set_width(row, lv_pct(100));
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, tn_px(tn, 22), 0);
    round_key(tn, row, "skip-back", 44, tn_str(node, "action_previous", ""));
    lv_obj_t *play = round_key(tn, row, "play", 56, tn_str(node, "action", ""));
    if (tn->theme.studio_tones) {
        lv_obj_set_style_bg_color(play, tn->theme.text, 0);
        lv_obj_set_style_text_color(play, tn->theme.card, 0);
    }
    m->play_icon = lv_obj_get_child(play, 0);
    round_key(tn, row, "skip-forward", 44, tn_str(node, "action_next", ""));
    tn_bind(tn, tn_str(node, "bind", ""), c, media_apply, m);
    return c;
}

/* ---- weather -------------------------------------------------------------- */

/* A condition as Home Assistant words it, to an icon of the set. */
static const char *weather_icon(const char *condition)
{
    static const struct { const char *word, *icon; } MAP[] = {
        {"clear-night", "moon"},     {"sunny", "sun"},             {"partlycloudy", "cloud-sun"},
        {"cloudy", "cloud"},         {"fog", "cloud"},             {"rainy", "cloud-rain"},
        {"pouring", "cloud-rain"},   {"hail", "cloud-snow"},       {"snowy", "cloud-snow"},
        {"snowy-rainy", "cloud-snow"}, {"lightning", "cloud-lightning"},
        {"lightning-rainy", "cloud-lightning"}, {"windy", "wind"}, {"windy-variant", "wind"},
    };
    for (size_t i = 0; condition && i < sizeof MAP / sizeof *MAP; i++)
        if (strcmp(condition, MAP[i].word) == 0) return MAP[i].icon;
    return "cloud-sun";
}

static lv_obj_t *line_of(tn_t *tn, lv_obj_t *parent, const char *s, tn_type_t type, bool muted);
static void state_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first);
static bool hex_of(const cJSON *value, const char *field, lv_color_t *out);

/* ---- a print job ---------------------------------------------------------------
 *
 * What a printer is doing, on one card: how far it is, what it says of itself,
 * how long is left, which layer, how hot, and what it is making. Any of them
 * may be left out, and the card closes up. */
typedef struct {
    tn_t *tn;
    lv_obj_t *left, *layer_label, *nozzle, *bed;
    double layer, layers;
    bool has_layer, has_layers;
    double per;   /* minutes in one of the remaining time's units */
} print_t;
typedef struct { print_t *p; int what; } print_part_t;
enum { PRINT_LEFT, PRINT_LAYER, PRINT_LAYERS, PRINT_NOZZLE, PRINT_BED };

static void print_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    print_part_t *part = b->state;
    print_t *p = part->p;
    const bool is = cJSON_IsNumber(value);
    const double v = is ? value->valuedouble : 0;
    char buf[48];
    switch (part->what) {
    case PRINT_LEFT: {
        const int minutes = (int)(v * p->per + 0.5);
        if (!is || minutes <= 0) buf[0] = 0;
        else if (minutes >= 60) snprintf(buf, sizeof buf, "%d h %02d m left", minutes / 60, minutes % 60);
        else snprintf(buf, sizeof buf, "%d min left", minutes);
        lv_label_set_text(p->left, buf);
        break;
    }
    case PRINT_LAYER:
    case PRINT_LAYERS:
        if (part->what == PRINT_LAYER) { p->layer = v; p->has_layer = is; }
        else { p->layers = v; p->has_layers = is; }
        if (p->has_layer && p->has_layers && p->layers > 0) snprintf(buf, sizeof buf, "Layer %.0f of %.0f", p->layer, p->layers);
        else if (p->has_layer) snprintf(buf, sizeof buf, "Layer %.0f", p->layer);
        else buf[0] = 0;
        lv_label_set_text(p->layer_label, buf);
        break;
    default:
        if (is) snprintf(buf, sizeof buf, "%.0f\xC2\xB0", v);
        else snprintf(buf, sizeof buf, "\xE2\x80\x93");
        lv_label_set_text(part->what == PRINT_NOZZLE ? p->nozzle : p->bed, buf);
    }
}

static void print_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }

static void print_bind(tn_t *tn, lv_obj_t *c, print_t *p, const char *key, int what)
{
    if (!key) return;
    print_part_t *part = calloc(1, sizeof *part);
    if (!part) return;
    part->p = p;
    part->what = what;
    tn_bind(tn, key, c, print_apply, part);
}

static lv_obj_t *print_reading(tn_t *tn, lv_obj_t *row, const char *icon_name, const char *word)
{
    lv_obj_t *pair = box(row);
    lv_obj_set_size(pair, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(pair, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(pair, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(pair, tn_px(tn, 4), 0);
    lv_obj_t *i = icon(tn, pair, icon_name, 16);
    if (i) lv_obj_set_style_text_opa(i, MUTED_OPA, 0);
    lv_obj_set_width(text(tn, pair, word, TN_TYPE_CAPTION, true), LV_SIZE_CONTENT);
    lv_obj_t *l = text(tn, pair, "\xE2\x80\x93", TN_TYPE_CAPTION, false);
    lv_obj_set_width(l, LV_SIZE_CONTENT);
    return l;
}

static lv_obj_t *build_print(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    print_t *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->tn = tn;
    const char *unit = tn_str(node, "remaining_in", "min");
    p->per = strcmp(unit, "h") == 0 ? 60 : strcmp(unit, "s") == 0 ? 1.0 / 60 : 1;
    lv_obj_t *c = card(tn, parent);
    lv_obj_add_event_cb(c, print_gone, LV_EVENT_DELETE, p);
    header(tn, c, node);
    spacer(c);

    /* How far, large; and beside it what it says of itself, how long, which layer. */
    lv_obj_t *top = flex(c, true);
    lv_obj_add_flag(top, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(top, tn_px(tn, 14), 0);
    const char *art = tn_str(node, "art", NULL);
    if (art) {
        lv_obj_t *cover = tn_build_picture(tn, top, art);
        if (cover) {
            lv_obj_set_size(cover, tn_px(tn, 58), tn_px(tn, 58));
            lv_obj_set_style_radius(cover, OS7 ? 0 : tn_px(tn, 8), 0);
            tn_round_cut(cover, !OS7);
            lv_obj_set_style_border_width(cover, tn->theme.ink || OS7 ? tn->theme.unit : 0, 0);
            lv_obj_set_style_border_color(cover, tn->theme.text, 0);
        }
    }
    cJSON *percent = cJSON_CreateObject();   /* the figure reads as a share, whatever the node says */
    cJSON_AddStringToObject(percent, "unit", "%");
    cJSON_AddNumberToObject(percent, "precision", 0);
    lv_obj_t *figure_row = NULL;
    number_t *far = number_row(tn, top, percent, TN_TYPE_NUMBER, &figure_row);
    cJSON_Delete(percent);
    if (figure_row) lv_obj_set_width(figure_row, LV_SIZE_CONTENT);
    lv_obj_t *says = flex(top, false);
    lv_obj_set_flex_grow(says, 1);
    lv_obj_set_style_pad_row(says, tn_px(tn, 2), 0);
    lv_obj_t *state = line_of(tn, says, "", TN_TYPE_STRONG, false);
    p->left = line_of(tn, says, "", TN_TYPE_CAPTION, true);
    p->layer_label = line_of(tn, says, "", TN_TYPE_CAPTION, true);
    for (uint32_t i = 0; i < lv_obj_get_child_count(says); i++)
        lv_obj_set_style_text_align(lv_obj_get_child(says, (int32_t)i), LV_TEXT_ALIGN_RIGHT, 0);

    /* The same share as a bar across the card. */
    slider_t *bar_state = calloc(1, sizeof *bar_state);
    if (bar_state) {
        bar_state->tn = tn;
        bar_state->max = 100;
        lv_obj_t *bar = level_bar(tn, c, bar_state);
        lv_obj_set_height(bar, tn_px(tn, 8));
        lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
        slider_paint(bar_state);
        tn_bind(tn, tn_str(node, "bind", ""), bar, slider_apply, bar_state);
    }

    /* How hot, and what is being made. */
    lv_obj_t *foot = flex(c, true);
    lv_obj_set_flex_align(foot, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(foot, tn_px(tn, 14), 0);
    lv_obj_set_style_pad_top(foot, tn_px(tn, 2), 0);
    const char *nozzle = tn_str(node, "nozzle", NULL), *bed = tn_str(node, "bed", NULL);
    if (nozzle) p->nozzle = print_reading(tn, foot, "thermometer-hot", "Nozzle");
    if (bed) p->bed = print_reading(tn, foot, "thermometer-simple", "Bed");
    const char *title = tn_str(node, "title", NULL);
    if (title) {
        lv_obj_t *name = line_of(tn, foot, "", TN_TYPE_CAPTION, true);
        lv_obj_set_flex_grow(name, 1);
        lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_RIGHT, 0);
        bind_text(tn, c, name, title);
    }

    if (far) tn_bind(tn, tn_str(node, "bind", ""), c, number_apply, far);
    const char *state_key = tn_str(node, "state", NULL);
    lv_obj_t **slot = state_key ? malloc(sizeof *slot) : NULL;
    if (slot) { *slot = state; tn_bind(tn, state_key, c, state_apply, slot); }
    print_bind(tn, c, p, tn_str(node, "remaining", NULL), PRINT_LEFT);
    print_bind(tn, c, p, tn_str(node, "layer", NULL), PRINT_LAYER);
    print_bind(tn, c, p, tn_str(node, "layers", NULL), PRINT_LAYERS);
    if (nozzle) print_bind(tn, c, p, nozzle, PRINT_NOZZLE);
    if (bed) print_bind(tn, c, p, bed, PRINT_BED);
    return c;
}

typedef struct { tn_t *tn; lv_obj_t *icon, *words, *days; struct sky *sky; } weather_t;

/* ---- the weather itself, behind the card ----------------------------------------
 *
 * "sky": true on a weather card: the card has no ground of its own, and the
 * weather is drawn across all of it. A sun that glows, clouds that drift, rain
 * and snow that fall, stars that come and go, lightning. On a lit glass they
 * move; where nothing moves they stand still. Paper keeps the plain card. */
typedef struct sky {
    tn_t *tn;
    lv_obj_t *card, *layer;
    char now[24];
    int32_t w, h;
    uint32_t seed;
    /* The ground of the sky as a strip eight pixels wide, dithered: sixteen bits
     * of colour step visibly down a tall soft gradient, and this does not. */
    lv_image_dsc_t ground;
    uint8_t *ground_px;
} sky_t;

static int32_t sky_rand(sky_t *k, int32_t below)
{
    k->seed = k->seed * 1103515245u + 12345u;
    return below > 0 ? (int32_t)((k->seed >> 16) % (uint32_t)below) : 0;
}

static void sky_x(void *o, int32_t v) { lv_obj_set_style_translate_x(o, v, 0); }
static void sky_y(void *o, int32_t v) { lv_obj_set_style_translate_y(o, v, 0); }
static void sky_opa(void *o, int32_t v) { lv_obj_set_style_opa(o, (lv_opa_t)v, 0); }

/* `delay` waits before the first round; a negative one starts that far into it,
 * so that rain is already falling when the card is first seen. */
static void sky_move(sky_t *k, lv_obj_t *o, lv_anim_exec_xcb_t how, int32_t from, int32_t to, uint32_t ms, int32_t delay, bool back)
{
    if (!k->tn->theme.motion) return;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_exec_cb(&a, how);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, ms);
    if (delay >= 0) lv_anim_set_delay(&a, (uint32_t)delay);
    else a.act_time = -delay;
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    if (back) {
        lv_anim_set_playback_duration(&a, ms);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    } else {
        lv_anim_set_path_cb(&a, lv_anim_path_linear);
    }
    lv_anim_start(&a);
}

static lv_obj_t *sky_dot(sky_t *k, lv_obj_t *in, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t c, lv_opa_t opa)
{
    lv_obj_t *o = box(in);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(o, c, 0);
    lv_obj_set_style_bg_opa(o, opa, 0);
    (void)k;
    return o;
}

/* A cloud: a few rounds run together, in one piece that drifts. */
static void sky_cloud(sky_t *k, int32_t x, int32_t y, int32_t size, lv_color_t c, lv_opa_t opa, uint32_t ms)
{
    lv_obj_t *cloud = box(k->layer);
    lv_obj_remove_flag(cloud, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(cloud, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_set_pos(cloud, x, y);
    lv_obj_set_size(cloud, size * 2, size);
    lv_obj_set_style_opa(cloud, opa, 0);
    sky_dot(k, cloud, 0, size * 40 / 100, size * 70 / 100, size * 60 / 100, c, LV_OPA_COVER);
    sky_dot(k, cloud, size * 35 / 100, size * 5 / 100, size * 85 / 100, size * 85 / 100, c, LV_OPA_COVER);
    sky_dot(k, cloud, size * 85 / 100, size * 25 / 100, size * 75 / 100, size * 70 / 100, c, LV_OPA_COVER);
    sky_dot(k, cloud, size * 20 / 100, size * 55 / 100, size * 120 / 100, size * 45 / 100, c, LV_OPA_COVER);
    sky_move(k, cloud, sky_x, -size / 4, size / 3, ms, 0, true);
}

static void sky_falling(sky_t *k, int count, int32_t w, int32_t h, lv_opa_t opa, uint32_t ms, bool round)
{
    const lv_color_t white = lv_color_white();
    for (int i = 0; i < count; i++) {
        const int32_t x = sky_rand(k, k->w), each = round ? w + sky_rand(k, w) : w;
        lv_obj_t *o = sky_dot(k, k->layer, x, -h * 2, each, round ? each : h + sky_rand(k, h / 2), white, opa);
        if (k->tn->theme.motion) {
            const uint32_t each_ms = ms + (uint32_t)sky_rand(k, (int32_t)ms / 2);
            sky_move(k, o, sky_y, 0, k->h + h * 3, each_ms, -sky_rand(k, (int32_t)each_ms), false);
            if (round) sky_move(k, o, sky_x, -h, h, 1700 + (uint32_t)sky_rand(k, 900), 0, true);
        } else {
            lv_obj_set_y(o, sky_rand(k, k->h));   /* stood still, part of the way down */
        }
    }
}

static void sky_paint(sky_t *k)
{
    tn_t *tn = k->tn;
    if (k->w <= 0 || k->h <= 0) return;
    lv_obj_clean(k->layer);
    k->seed = 20261204u;
    const char *c = k->now;
    const bool night = strcmp(c, "clear-night") == 0;
    const bool rain = strstr(c, "rain") || strcmp(c, "pouring") == 0 || strcmp(c, "hail") == 0;
    const bool snow = strstr(c, "snow") != NULL;
    const bool storm = strstr(c, "lightning") != NULL;
    const bool sun = strcmp(c, "sunny") == 0 || strcmp(c, "partlycloudy") == 0 || c[0] == 0;
    const bool fog = strcmp(c, "fog") == 0;
    const bool cloud = !night && strcmp(c, "sunny") != 0 && c[0] != 0;
    /* The ground: day, dusk-blue of a wet day, slate of a storm, the dark of a clear night. */
    uint32_t top = 0x2D7FE0, foot = 0x69BDF2;
    if (night) { top = 0x0A1030; foot = 0x26386E; }
    else if (storm) { top = 0x1E2233; foot = 0x424A66; }
    else if (rain) { top = 0x2C4460; foot = 0x56789C; }
    else if (snow) { top = 0x5E7390; foot = 0x9DB0C8; }
    else if (fog) { top = 0x66727F; foot = 0x98A3AE; }
    else if (strcmp(c, "cloudy") == 0 || strstr(c, "windy")) { top = 0x4F6480; foot = 0x8AA0BA; }
    lv_obj_set_style_bg_color(k->layer, lv_color_hex(top), 0);
    lv_obj_set_style_bg_grad_color(k->layer, lv_color_hex(foot), 0);
    lv_obj_set_style_bg_grad_dir(k->layer, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(k->layer, LV_OPA_COVER, 0);
    if (lv_display_get_color_format(tn->display) == LV_COLOR_FORMAT_RGB565) {
        static const uint8_t BAYER[8][8] = {
            {0, 32, 8, 40, 2, 34, 10, 42},  {48, 16, 56, 24, 50, 18, 58, 26}, {12, 44, 4, 36, 14, 46, 6, 38},
            {60, 28, 52, 20, 62, 30, 54, 22}, {3, 35, 11, 43, 1, 33, 9, 41},  {51, 19, 59, 27, 49, 17, 57, 25},
            {15, 47, 7, 39, 13, 45, 5, 37}, {63, 31, 55, 23, 61, 29, 53, 21}};
        uint8_t *px = malloc((size_t)k->h * 8 * 2);
        if (px) {
            for (int32_t y = 0; y < k->h; y++) {
                const float part = k->h > 1 ? (float)y / (float)(k->h - 1) : 0;
                /* The shade at the foot is in the ground itself here: laid over it as a
                 * fill it would step as the sky did. */
                const int32_t shade_h = k->h * 3 / 5;
                const float dark = y > k->h - shade_h && shade_h > 0 ? 1.0f - (120.0f / 255.0f) * (float)(y - (k->h - shade_h)) / (float)shade_h : 1.0f;
                const float r = ((float)(top >> 16 & 255) + ((float)(foot >> 16 & 255) - (float)(top >> 16 & 255)) * part) * dark;
                const float g = ((float)(top >> 8 & 255) + ((float)(foot >> 8 & 255) - (float)(top >> 8 & 255)) * part) * dark;
                const float b = ((float)(top & 255) + ((float)(foot & 255) - (float)(top & 255)) * part) * dark;
                for (int x = 0; x < 8; x++) {
                    const float t = ((float)BAYER[y & 7][x] + 0.5f) / 64.0f;
                    uint32_t r5 = (uint32_t)(r * 31.0f / 255.0f + t), g6 = (uint32_t)(g * 63.0f / 255.0f + t), b5 = (uint32_t)(b * 31.0f / 255.0f + t);
                    if (r5 > 31) r5 = 31;
                    if (g6 > 63) g6 = 63;
                    if (b5 > 31) b5 = 31;
                    const uint16_t c = (uint16_t)(r5 << 11 | g6 << 5 | b5);
                    memcpy(px + ((size_t)y * 8 + (size_t)x) * 2, &c, 2);
                }
            }
            uint8_t *old = k->ground_px;
            memset(&k->ground, 0, sizeof k->ground);
            k->ground.header.magic = LV_IMAGE_HEADER_MAGIC;
            k->ground.header.cf = LV_COLOR_FORMAT_RGB565;
            k->ground.header.w = 8;
            k->ground.header.h = (uint32_t)k->h;
            k->ground.header.stride = 16;
            k->ground.data = px;
            k->ground.data_size = (uint32_t)k->h * 16;
            k->ground_px = px;
            lv_obj_set_style_bg_image_src(k->layer, &k->ground, 0);
            lv_obj_set_style_bg_image_tiled(k->layer, true, 0);
            free(old);
        }
    }

    const int32_t u = tn_px(tn, 1);
    const lv_color_t white = lv_color_white();
    if (night) {
        for (int i = 0; i < 26; i++) {
            const int32_t size = (2 + sky_rand(k, 3)) * u;
            lv_obj_t *star = sky_dot(k, k->layer, sky_rand(k, k->w), sky_rand(k, k->h * 3 / 4), size, size, white, LV_OPA_COVER);
            lv_obj_set_style_opa(star, (lv_opa_t)(110 + sky_rand(k, 120)), 0);
            sky_move(k, star, sky_opa, 60, 255, 1400 + (uint32_t)sky_rand(k, 2200), sky_rand(k, 2000), true);
        }
        const int32_t moon = 64 * u;
        lv_obj_t *halo = sky_dot(k, k->layer, k->w - moon * 2, 22 * u - moon / 4, moon * 3 / 2, moon * 3 / 2, lv_color_hex(0xDCE6FF), 40);
        sky_move(k, halo, sky_opa, 120, 255, 3600, 0, true);
        sky_dot(k, k->layer, k->w - moon * 7 / 4, 22 * u, moon, moon, lv_color_hex(0xF2F5FF), LV_OPA_COVER);
    }
    if (sun) {
        /* The sun at the far corner, part of it off the card, in rings that breathe. */
        const int32_t size = 120 * u, cx = k->w - size * 2 / 3, cy = -size / 4;
        static const int32_t RINGS[] = {250, 190, 140};
        static const lv_opa_t OPAS[] = {26, 44, 70};
        for (int i = 0; i < 3; i++) {
            const int32_t r = size * RINGS[i] / 100;
            lv_obj_t *ring = sky_dot(k, k->layer, cx - (r - size) / 2, cy - (r - size) / 2, r, r, lv_color_hex(0xFFE27A), OPAS[i]);
            sky_move(k, ring, sky_opa, 130, 255, 2600 + (uint32_t)i * 700, i * 400, true);
        }
        sky_dot(k, k->layer, cx, cy, size, size, lv_color_hex(0xFFD84A), LV_OPA_COVER);
    }
    if (cloud) {
        const lv_color_t tone = storm ? lv_color_hex(0x6B7390) : rain ? lv_color_hex(0xAEBED2) : white;
        const lv_opa_t opa = fog ? 110 : sun ? 235 : 200;
        const int32_t size = 86 * u;
        sky_cloud(k, k->w - size * 5 / 2, k->h / 12, size, tone, opa, 15000);
        if (!sun) {
            sky_cloud(k, k->w / 3, -size / 5, size * 5 / 4, tone, (lv_opa_t)(opa * 3 / 4), 21000);
            sky_cloud(k, k->w * 3 / 5, k->h / 3, size * 3 / 4, tone, (lv_opa_t)(opa * 2 / 3), 12000);
        }
    }
    if (fog) {
        for (int i = 0; i < 4; i++) {
            lv_obj_t *band = sky_dot(k, k->layer, -k->w / 4, k->h * (i + 1) / 6, k->w * 3 / 2, 26 * u, white, (lv_opa_t)(26 + i * 9));
            sky_move(k, band, sky_x, -30 * u, 30 * u, 9000 + (uint32_t)i * 2500, 0, true);
        }
    }
    if (rain) sky_falling(k, strcmp(c, "pouring") == 0 || storm ? 46 : 28, 2 * u, 14 * u, 120, strcmp(c, "pouring") == 0 ? 520 : 760, false);
    if (snow) sky_falling(k, 30, 4 * u, 6 * u, 215, 5200, true);
    if (storm) {
        /* Lightning: the whole sky goes white for an instant, now and then. */
        lv_obj_t *flash = sky_dot(k, k->layer, 0, 0, k->w, k->h, white, LV_OPA_COVER);
        lv_obj_set_style_radius(flash, 0, 0);
        lv_obj_set_style_opa(flash, LV_OPA_TRANSP, 0);
        if (tn->theme.motion) {
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, flash);
            lv_anim_set_exec_cb(&a, sky_opa);
            lv_anim_set_values(&a, 170, 0);
            lv_anim_set_duration(&a, 420);
            lv_anim_set_delay(&a, 1800);
            lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
            lv_anim_set_repeat_delay(&a, 4300);
            lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
            lv_anim_start(&a);
        }
    }
    /* A shade at the foot, so what is written there is read on any sky. */
    lv_obj_t *shade = box(k->layer);
    if (k->ground_px) lv_obj_add_flag(shade, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(shade, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(shade, k->w, k->h * 3 / 5);
    lv_obj_set_pos(shade, 0, k->h - k->h * 3 / 5);
    lv_obj_set_style_bg_color(shade, lv_color_black(), 0);
    lv_obj_set_style_bg_grad_color(shade, lv_color_black(), 0);
    lv_obj_set_style_bg_grad_dir(shade, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_main_opa(shade, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_grad_opa(shade, 120, 0);
    lv_obj_set_style_bg_opa(shade, LV_OPA_COVER, 0);
}

static void sky_sized(lv_event_t *e)
{
    sky_t *k = lv_event_get_user_data(e);
    const int32_t w = lv_obj_get_width(k->card), h = lv_obj_get_height(k->card);
    if (w == k->w && h == k->h) return;
    k->w = w;
    k->h = h;
    const int32_t edge = lv_obj_get_style_border_width(k->card, 0);
    lv_obj_set_size(k->layer, w, h);
    lv_obj_set_pos(k->layer, -lv_obj_get_style_pad_left(k->card, 0) - edge, -lv_obj_get_style_pad_top(k->card, 0) - edge);
    sky_paint(k);
}

static void sky_gone(lv_event_t *e)
{
    sky_t *k = lv_event_get_user_data(e);
    free(k->ground_px);
    free(k);
}

static sky_t *sky_make(tn_t *tn, lv_obj_t *c)
{
    sky_t *k = calloc(1, sizeof *k);
    if (!k) return NULL;
    k->tn = tn;
    k->card = c;
    k->layer = box(c);
    lv_obj_add_flag(k->layer, LV_OBJ_FLAG_FLOATING | LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_remove_flag(k->layer, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    tn_round_cut(c, true);
    lv_obj_set_style_shadow_width(c, 0, 0);
    lv_obj_set_style_text_color(c, lv_color_white(), 0);
    lv_obj_add_event_cb(c, sky_sized, LV_EVENT_SIZE_CHANGED, k);
    lv_obj_add_event_cb(c, sky_gone, LV_EVENT_DELETE, k);
    return k;
}

static void weather_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    weather_t *w = b->state;
    const char *condition = cJSON_IsString(value) ? value->valuestring : "";
    char utf8[5];
    if (w->icon && tn_icon_utf8(weather_icon(condition), utf8)) lv_label_set_text(w->icon, utf8);
    /* As Home Assistant words it, made to read: a capital, and spaces. */
    char words[40];
    snprintf(words, sizeof words, "%s", strcmp(condition, "partlycloudy") == 0 ? "partly cloudy" : condition);
    for (char *c = words; *c; c++)
        if (*c == '-') *c = ' ';
    words[0] = (char)toupper((unsigned char)words[0]);
    lv_label_set_text(w->words, words);
    if (w->sky && strcmp(w->sky->now, condition) != 0) {
        snprintf(w->sky->now, sizeof w->sky->now, "%s", condition);
        sky_paint(w->sky);
    }
}

static void forecast_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)first;
    weather_t *w = b->state;
    lv_obj_clean(w->days);
    int shown = 0;
    const cJSON *day;
    cJSON_ArrayForEach(day, value) {
        /* The plain faces run wider than the pixel ones: a day fewer on a line. */
        if (shown == (OS7 && tn->theme.plain_type ? 3 : 4) || !cJSON_IsObject(day)) break;
        char buf[48], high[12];
        format_number(high, sizeof high, tn_num(day, "high", 0), 0);
        lv_obj_t *col = box(w->days);
        lv_obj_set_size(col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        if (OS7) {
            /* A window's title bar leaves less height: a day is one line. */
            lv_obj_set_flex_flow(col, LV_FLEX_FLOW_ROW);
            lv_obj_set_style_pad_column(col, tn_px(tn, 5), 0);
            icon(tn, col, weather_icon(tn_str(day, "condition", "")), 20);
            snprintf(buf, sizeof buf, "%s %s\xC2\xB0", tn_str(day, "day", ""), high);
            /* As wide as it reads, whatever the face: a share of the row cut a wider one short. */
            lv_obj_set_width(text(tn, col, buf, TN_TYPE_CAPTION, false), LV_SIZE_CONTENT);
        } else {
            lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_style_pad_row(col, tn_px(tn, 4), 0);
            text(tn, col, tn_str(day, "day", ""), TN_TYPE_LABEL, true);
            icon(tn, col, weather_icon(tn_str(day, "condition", "")), 24);
            snprintf(buf, sizeof buf, "%s\xC2\xB0", high);
            text(tn, col, buf, TN_TYPE_CAPTION, false);
        }
        shown++;
    }
    if (shown == 0) lv_obj_add_flag(w->days, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(w->days, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t *build_weather(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    weather_t *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    w->tn = tn;
    lv_obj_t *c = card(tn, parent);
    /* Made first, so that it lies behind everything else on the card. */
    if (tn_flag(node, "sky", false) && !tn->theme.ink && !OS7) w->sky = sky_make(tn, c);
    header(tn, c, node);
    spacer(c);
    /* In a tile of one row there is no height for the days under the
     * temperature: they stand beside it. In a taller one they go under. */
    lv_obj_t *body = lying_body(tn, c);
    lv_obj_t *nowpart = flex(body, false);
    lv_obj_add_flag(nowpart, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_set_style_pad_row(nowpart, tn_px(tn, 6), 0);
    lv_obj_t *top = flex(nowpart, true);
    lv_obj_add_flag(top, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(top, tn_px(tn, 12), 0);
    w->icon = icon(tn, top, "cloud-sun", 52);
    lv_obj_t *side = box(top);
    lv_obj_add_flag(side, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_set_size(side, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(side, 1);
    number_t *temp = number_row(tn, side, node, TN_TYPE_NUMBER, NULL);
    w->words = text(tn, nowpart, "", TN_TYPE_BODY, true);

    w->days = flex(body, true);
    lv_obj_set_flex_align(w->days, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_top(w->days, tn_px(tn, 4), 0);
    lv_obj_add_flag(w->days, LV_OBJ_FLAG_HIDDEN);
    lies(tn, c, body, nowpart, w->days, NULL, 230, -176, true);

    if (temp) tn_bind(tn, tn_str(node, "bind", ""), c, number_apply, temp);
    const char *forecast = tn_str(node, "forecast", NULL);
    weather_t *days = forecast ? calloc(1, sizeof *days) : NULL;
    if (days) { /* a binding owns its state: the row of days gets its own */
        days->tn = tn;
        days->days = w->days;
        tn_bind(tn, forecast, w->days, forecast_apply, days);
    }
    tn_bind(tn, tn_str(node, "condition", ""), c, weather_apply, w);
    return c;
}

/* ---- pictures --------------------------------------------------------------- */

/* A playing camera, written to the glass past LVGL.
 *
 * Each frame of a camera drawn the usual way makes LVGL draw its whole place
 * again, and everything lying over it with it: a shade, a card of words and
 * numbers, a round key, all blended anew several times a second. On a small
 * processor that is most of what a frame costs (about 110 of 145 ms on an
 * ESP32-S3 with a 480 x 480 glass), and the frame is copied through slow
 * memory three times on the way.
 *
 * So where the host can write rows of pixels to its glass itself
 * (host.glass_rows), a playing camera is not drawn by LVGL at all. What lies
 * over it is drawn once, by LVGL, into a see-through layer, and kept as runs
 * of one colour and one strength: a few kilobytes for a page of cards. Each
 * frame that comes is read a band of rows at a time, the runs are laid on,
 * and the band goes to the glass. When something over the camera changes,
 * LVGL says where (it asks for that place to be drawn again), and only that
 * place of the layer is drawn again and only its rows are written again.
 *
 * LVGL goes on drawing everything else as it did, and the host leaves out of
 * what LVGL flushes the part the camera has (tn_glass_rect). When the camera
 * is not plainly in view (a page is turning, something above it is see-through
 * or turned), all of this is let go and the camera is drawn the usual way until
 * it is again. A box that rounds it off is laid on with what lies over it: its
 * corners, in the one colour behind the box (glass_cut). Behind a box with no
 * one colour there (a picture, a fade), it is drawn the usual way too. */
#define GLASS_BAND 16    /* rows kept, and written, together */
#define GLASS_DIRTY 6
/* A band's runs lie in one block all the bands share, this many numbers
 * each: on a device, many small blocks would come out of the little memory
 * its radio lives on, and one large one does not. A band with more runs than
 * that (16 rows of small print) has a block of its own, which is then a large
 * one too. */
#define GLASS_BAND_RUNS 8192

/* `covered`: something in the band is not see-through (tn_glass_bare). */
typedef struct { uint16_t *runs; bool own, covered; uint16_t row[GLASS_BAND + 1]; } glass_band_t;

typedef struct picture_s {
    tn_t *tn; lv_obj_t *holder, *image; char key[40]; int32_t asked_w, asked_h; lv_timer_t *again; uint32_t asked_at; bool waiting;
    int cutout;                 /* ground to lift, stored as the pixel plus one */
    bool plays;                 /* a camera as it is: frames one after another */
    uint32_t every_ms;          /* ...no closer together than this */
    uint32_t again_ms;          /* how often it is asked for again, when it is (0: never) */
    bool quiet;                 /* asks for nothing: it has been tapped open, and the picture over it has its key */
    bool shown;                 /* has had a picture: the next one is a change, and fades in */
    lv_obj_t *under;            /* the picture it had, under the one fading in over it */
    lv_image_dsc_t under_dsc;
    bool missed;                /* let an ask go by while nobody was looking: asks when the glass wakes */
    struct picture_s *from;     /* for a picture opened to the whole glass: the one that was tapped */
    bool direct;                /* its frames go to the glass past LVGL */
    lv_area_t rect;             /* the part of the glass it has */
    int32_t fx, fy, fw, fh;     /* the frame's corner on the glass, and its size */
    glass_band_t *bands;        /* what lies over it, a band of rows at a time */
    int band_n;
    uint16_t *runs;             /* the block their runs lie in */
    uint16_t *rows;             /* a band of the picture kept being finished: made when first wanted */
    uint16_t *scratch;          /* a band's runs being made */
    uint8_t *line_a;            /* a row being made: each pixel's strength... */
    uint16_t *line_c;           /* ...and colour */
    lv_area_t dirty[GLASS_DIRTY];   /* where what lies over it has changed */
    int dirty_n;
    uint32_t dirty_at;          /* ...since when */
    bool banded;                /* its last frame came a band at a time: the picture kept is an older one */
    lv_timer_t *tick;
    uint32_t busy_at;           /* much of it changing, often: since when, and how often */
    int busy;
} picture_t;

/* The picture a place shows: a still's own, at the size it asked for, once
 * that has come; until then, and for a camera, the key's newest at any size. */
static const lv_image_dsc_t *picture_dsc(const picture_t *p)
{
    if (!p->plays && p->asked_w > 0 && p->asked_h > 0) {
        const lv_image_dsc_t *own = tn_image_at(p->tn, p->key, p->asked_w, p->asked_h);
        if (own) return own;
    }
    return tn_image(p->tn, p->key);
}

static void picture_opa(void *obj, int32_t v) { lv_obj_set_style_opa(obj, (lv_opa_t)v, 0); }
static struct picture_s *s_opened_from;   /* the picture whose tap opened the one over the page */
static void picture_live(lv_timer_t *timer);
static void picture_again(lv_timer_t *timer);

static picture_t *s_glass_of;        /* one camera at a time has the glass: the one that began first */
static bool s_glass_quiet;           /* what is asked to be drawn again here is not a change to follow */
static uint32_t s_glass_big_at;      /* when much of the glass last changed */
static bool s_glass_big;
static lv_display_t *s_glass_display;
static bool s_glass_ending;

static void glass_end(picture_t *p, bool gone);
static void picture_ask(picture_t *p, bool again);
static bool picture_under_opened(const picture_t *p);

/* A camera is the dearest thing a lit glass draws, and it is never what the
 * hand is doing: while a finger is down, while anything scrolls or coasts,
 * while the page changes and for HUSH_AFTER_MS after, a playing camera asks
 * for nothing and lets go of a frame that comes unseen. It keeps the frame it
 * had. Then it catches up with one ask. So too while nobody is looking: the
 * glass is dark, or rests on the page that was up (rest_tick). */
#define HUSH_AFTER_MS 600
void tn_hush(tn_t *tn, bool on) { if (tn) tn->hush_off = !on; }

static bool tn_hushed(tn_t *tn)
{
    if (tn->theme.ink) return false;
    if (tn->asleep) return true;
    if (tn->hush_off) return false;
    if (tn->sheet && !lv_obj_get_style_bg_opa(tn->sheet, 0)) return true;   /* under the sheet's picture of the page: nothing shows */
    bool busy = lv_display_get_screen_prev(tn->display) != NULL;
    for (lv_indev_t *i = lv_indev_get_next(NULL); i && !busy; i = lv_indev_get_next(i)) {
        if (lv_indev_get_type(i) != LV_INDEV_TYPE_POINTER) continue;
        const lv_display_t *on = lv_indev_get_display(i);
        if (on && on != tn->display) continue;
        if (lv_indev_get_state(i) == LV_INDEV_STATE_PRESSED || lv_indev_get_scroll_obj(i)) busy = true;
    }
    if (busy) {
        tn->hush_at = lv_tick_get();
        tn->hushing = true;
        return true;
    }
    if (tn->hushing && lv_tick_elaps(tn->hush_at) < HUSH_AFTER_MS) return true;
    tn->hushing = false;
    return false;
}

/* Whether a playing camera's next frame may be asked for now, the last one
 * having just come. Frames are asked for no closer together than the scene
 * says, give or take a quarter: a camera giving exactly that many comes a
 * few milliseconds early as often as late, and one held to the letter then
 * waited for its timer and lost every other frame. */
static bool picture_due(const picture_t *p)
{
    return lv_tick_elaps(p->asked_at) + p->every_ms / 4 >= p->every_ms;
}

static void glass_hide(picture_t *p, bool hide)
{
    const bool quiet = s_glass_quiet;
    s_glass_quiet = true;
    if (hide) lv_obj_set_style_opa_layered(p->image, LV_OPA_TRANSP, LV_PART_MAIN);
    else lv_obj_remove_local_style_prop(p->image, LV_STYLE_OPA_LAYERED, LV_PART_MAIN);
    s_glass_quiet = quiet;
}

/* A box that rounds off what is in it. */
static bool glass_rounds(const lv_obj_t *o)
{
    return lv_obj_get_style_radius(o, LV_PART_MAIN) != 0 && lv_obj_get_style_clip_corner(o, LV_PART_MAIN);
}

/* The one colour that lies behind a box's corners: the first thing it is in
 * that has a background, if that is one colour all over and not rounded off
 * where the box's corners are. False when there is no such colour. */
static bool glass_behind(const lv_obj_t *o, lv_color_t *color)
{
    lv_area_t box;
    lv_obj_get_coords(o, &box);
    for (const lv_obj_t *a = lv_obj_get_parent(o); a; a = lv_obj_get_parent(a)) {
        const lv_opa_t opa = lv_obj_get_style_bg_opa(a, LV_PART_MAIN);
        if (opa <= LV_OPA_MIN) continue;
        if (opa < LV_OPA_MAX || lv_obj_get_style_bg_grad_dir(a, LV_PART_MAIN) != LV_GRAD_DIR_NONE ||
            lv_obj_get_style_bg_grad(a, LV_PART_MAIN) || lv_obj_get_style_bg_image_src(a, LV_PART_MAIN)) return false;
        const int32_t r = lv_obj_get_style_radius(a, LV_PART_MAIN);
        if (r) {
            lv_area_t in;
            lv_obj_get_coords(a, &in);
            if ((box.x1 < in.x1 + r || box.x2 > in.x2 - r) && (box.y1 < in.y1 + r || box.y2 > in.y2 - r)) return false;
        }
        if (color) *color = lv_obj_get_style_bg_color(a, LV_PART_MAIN);
        return true;
    }
    return false;
}

/* A box's rounding laid on what has been drawn over the camera in `strip`
 * (ARGB8888, `buf`'s first row and column at the strip's corner): each pixel
 * of its corners keeps of the camera and of what lies over it as much as the
 * box covers there, and shows the colour behind the box in the rest. */
static void glass_cut(const lv_obj_t *o, lv_draw_buf_t *buf, const lv_area_t *strip)
{
    lv_color_t behind;
    if (!glass_behind(o, &behind)) return;
    lv_area_t box;
    lv_obj_get_coords(o, &box);
    const int32_t r = LV_MIN(lv_obj_get_style_radius(o, LV_PART_MAIN), LV_MIN(lv_area_get_width(&box), lv_area_get_height(&box)) / 2);
    if (r < 1) return;
    for (int k = 0; k < 4; k++) {
        const int32_t x1 = k & 1 ? box.x2 - r + 1 : box.x1, y1 = k & 2 ? box.y2 - r + 1 : box.y1;
        const lv_area_t corner = {x1, y1, x1 + r - 1, y1 + r - 1};
        lv_area_t in;
        if (!lv_area_intersect(&in, &corner, strip)) continue;
        const float cx = (float)(k & 1 ? box.x2 + 1 - r : box.x1 + r), cy = (float)(k & 2 ? box.y2 + 1 - r : box.y1 + r);
        for (int32_t y = in.y1; y <= in.y2; y++) {
            uint8_t *px = buf->data + (size_t)(y - strip->y1) * buf->header.stride + (size_t)(in.x1 - strip->x1) * 4;
            const float dy = (float)y + 0.5f - cy;
            for (int32_t x = in.x1; x <= in.x2; x++, px += 4) {
                const float dx = (float)x + 0.5f - cx;
                float keep = (float)r + 0.5f - sqrtf(dx * dx + dy * dy);
                if (keep >= 1.0f) continue;
                if (keep < 0.0f) keep = 0.0f;
                const float a = px[3] / 255.0f, now = 1.0f - keep * (1.0f - a);
                const float b = keep * a / now, f = (1.0f - keep) / now;
                px[0] = (uint8_t)(px[0] * b + behind.blue * f + 0.5f);
                px[1] = (uint8_t)(px[1] * b + behind.green * f + 0.5f);
                px[2] = (uint8_t)(px[2] * b + behind.red * f + 0.5f);
                px[3] = (uint8_t)(now * 255.0f + 0.5f);
            }
        }
    }
}

/* Whether the camera is plainly in view, and where: its frame on the glass,
 * nothing above it see-through or turned, nothing rounding it off but boxes
 * with one colour behind them. */
static bool glass_view(const picture_t *p, lv_area_t *rect, int32_t *fx, int32_t *fy)
{
    const tn_t *tn = p->tn;
    if (!tn->host.glass_rows || !p->plays || tn->theme.ink) return false;
    const lv_image_dsc_t *dsc = picture_dsc(p);
    if (!dsc || dsc->header.cf != LV_COLOR_FORMAT_RGB565) return false;
    lv_display_t *display = lv_obj_get_display(p->holder);
    if (lv_obj_get_screen(p->holder) != lv_display_get_screen_active(display) || lv_display_get_screen_prev(display)) return false;
    if (!lv_obj_is_visible(p->holder)) return false;
    /* A picture opened to the whole glass lies over it on the top layer, which
     * its parents do not tell of. Took the glass, it was given the opened
     * picture's frames, and as it asks for nothing the opened one stood still. */
    if (picture_under_opened(p)) return false;
    lv_area_t at;
    lv_obj_get_coords(p->image, &at);
    if (p->direct ? (p->fw != (int32_t)dsc->header.w || p->fh != (int32_t)dsc->header.h)
                  : (lv_area_get_width(&at) != (int32_t)dsc->header.w || lv_area_get_height(&at) != (int32_t)dsc->header.h)) return false;
    lv_area_t r = {0, 0, lv_display_get_horizontal_resolution(display) - 1, lv_display_get_vertical_resolution(display) - 1};
    if (!lv_area_intersect(&r, &r, &at)) return false;
    for (lv_obj_t *o = p->image; o; o = lv_obj_get_parent(o)) {
        if (lv_obj_get_style_opa(o, LV_PART_MAIN) < LV_OPA_MAX) return false;
        if (lv_obj_get_style_transform_scale_x(o, LV_PART_MAIN) != LV_SCALE_NONE || lv_obj_get_style_transform_scale_y(o, LV_PART_MAIN) != LV_SCALE_NONE) return false;
        if (lv_obj_get_style_transform_rotation(o, LV_PART_MAIN) != 0) return false;
        if (lv_obj_get_style_blend_mode(o, LV_PART_MAIN) != LV_BLEND_MODE_NORMAL) return false;
        if (o == p->image) continue;
        if (lv_obj_get_style_opa_layered(o, LV_PART_MAIN) < LV_OPA_MAX) return false;
        if (glass_rounds(o) && !glass_behind(o, NULL)) return false;
        lv_area_t in;
        lv_obj_get_coords(o, &in);
        if (!lv_area_intersect(&r, &r, &in)) return false;
    }
    if (lv_area_get_width(&r) < 64 || lv_area_get_height(&r) < 64) return false;   /* too small to be worth it */
    *rect = r;
    *fx = at.x1;
    *fy = at.y1;
    return true;
}

static void glass_mark(picture_t *p, const lv_area_t *area)
{
    lv_area_t a;
    if (!lv_area_intersect(&a, area, &p->rect)) return;
    if (!p->dirty_n) p->dirty_at = lv_tick_get();
    for (int i = 0; i < p->dirty_n; i++) {
        lv_area_t *d = &p->dirty[i];
        if (a.x1 > d->x2 + 1 || a.x2 < d->x1 - 1 || a.y1 > d->y2 + 1 || a.y2 < d->y1 - 1) continue;
        lv_area_join(d, d, &a);
        return;
    }
    if (p->dirty_n == GLASS_DIRTY) {   /* too many places: the first takes this one in */
        lv_area_join(&p->dirty[0], &p->dirty[0], &a);
        return;
    }
    p->dirty[p->dirty_n++] = a;
}

/* Something has asked to be drawn again. */
static void glass_changed(lv_event_t *e)
{
    const lv_area_t *area = lv_event_get_param(e);
    lv_display_t *display = lv_event_get_target(e);
    if (s_glass_quiet || !area || display->rendering_in_progress) return;   /* a refresh asks too, of a host that rounds its bands */
    if ((int64_t)lv_area_get_width(area) * lv_area_get_height(area) * 4 >=
        (int64_t)lv_display_get_horizontal_resolution(display) * lv_display_get_vertical_resolution(display)) {
        s_glass_big_at = lv_tick_get();
        s_glass_big = true;
    }
    if (s_glass_of) glass_mark(s_glass_of, area);
}

/* Before anything is drawn: is the camera still plainly where it was? */
static void glass_check(lv_event_t *e)
{
    (void)e;
    picture_t *p = s_glass_of;
    if (!p) return;
    lv_area_t rect;
    int32_t fx, fy;
    if (!glass_view(p, &rect, &fx, &fy) || fx != p->fx || fy != p->fy || memcmp(&rect, &p->rect, sizeof rect) != 0) glass_end(p, false);
}

/* A band's runs made again from the layer just drawn: its rows that lie in
 * `strip` have their pixels from `strip`'s left to its right taken from
 * `buf` (ARGB8888: blue, green, red, strength), the rest stay as they were.
 * A run is three numbers: how many pixels, their strength (0 to 64) and
 * their colour. */
static bool glass_keep(picture_t *p, int b, const lv_area_t *strip, const lv_draw_buf_t *buf)
{
    glass_band_t *band = &p->bands[b];
    const int32_t w = lv_area_get_width(&p->rect), top = p->rect.y1 + b * GLASS_BAND;
    const int32_t rows = LV_MIN(GLASS_BAND, p->rect.y2 - top + 1);
    uint16_t *out = p->scratch, row[GLASS_BAND + 1];
    uint32_t n = 0;
    for (int32_t r = 0; r < rows; r++) {
        const int32_t y = top + r;
        const uint16_t *old = band->runs ? band->runs + band->row[r] : NULL;
        const uint32_t old_n = band->runs ? (uint32_t)(band->row[r + 1] - band->row[r]) : 0;
        row[r] = (uint16_t)n;
        if (y < strip->y1 || y > strip->y2) {
            if (old) { memcpy(out + n, old, old_n * sizeof *out); n += old_n; }
            else { out[n++] = (uint16_t)w; out[n++] = 0; out[n++] = 0; }
            continue;
        }
        int32_t x = 0;
        for (uint32_t i = 0; old && i + 2 < old_n; i += 3)
            for (uint16_t len = old[i]; len && x < w; len--, x++) { p->line_a[x] = (uint8_t)old[i + 1]; p->line_c[x] = old[i + 2]; }
        for (; x < w; x++) { p->line_a[x] = 0; p->line_c[x] = 0; }
        const uint8_t *src = buf->data + (size_t)(y - strip->y1) * buf->header.stride;
        for (x = strip->x1 - p->rect.x1; x <= strip->x2 - p->rect.x1; x++, src += 4) {
            const uint8_t a = (uint8_t)((src[3] * 64u + 127u) / 255u);
            p->line_a[x] = a;
            p->line_c[x] = a ? (uint16_t)(((src[2] & 0xF8) << 8) | ((src[1] & 0xFC) << 3) | (src[0] >> 3)) : 0;
        }
        for (x = 0; x < w;) {
            int32_t len = 1;
            while (x + len < w && p->line_a[x + len] == p->line_a[x] && p->line_c[x + len] == p->line_c[x]) len++;
            out[n++] = (uint16_t)len; out[n++] = p->line_a[x]; out[n++] = p->line_c[x];
            x += len;
        }
    }
    row[rows] = (uint16_t)n;
    uint16_t *runs = p->runs + (size_t)b * GLASS_BAND_RUNS;
    if (n > GLASS_BAND_RUNS && !(runs = malloc(n * sizeof *runs))) return false;
    memcpy(runs, out, n * sizeof *runs);
    if (band->own) free(band->runs);
    band->runs = runs;
    band->own = n > GLASS_BAND_RUNS;
    memcpy(band->row, row, sizeof row);
    band->covered = false;
    for (uint32_t i = 1; i < n && !band->covered; i += 3) band->covered = out[i] != 0;
    return true;
}

/* What lies over the camera in `area`, drawn again and kept. It is drawn as
 * a refresh would draw it, into a layer that starts clear: everything that
 * comes after the camera's picture, which is its younger brothers and sisters
 * and those of each thing it is in, then the layers that lie over every page.
 * False when it could not be, and the glass has been let go. */
static bool glass_over(picture_t *p, const lv_area_t *area)
{
    lv_display_t *display = lv_obj_get_display(p->holder);
    const int32_t w = lv_area_get_width(area);
    lv_draw_buf_t *buf = lv_draw_buf_create((uint32_t)w, GLASS_BAND, LV_COLOR_FORMAT_ARGB8888, 0);
    if (!buf) { glass_end(p, false); return false; }
    for (int b = (area->y1 - p->rect.y1) / GLASS_BAND; b < p->band_n && p->rect.y1 + b * GLASS_BAND <= area->y2; b++) {
        const int32_t top = p->rect.y1 + b * GLASS_BAND;
        const lv_area_t strip = {area->x1, LV_MAX(top, area->y1), area->x2, LV_MIN(LV_MIN(top + GLASS_BAND - 1, area->y2), p->rect.y2)};
        lv_draw_buf_clear(buf, NULL);
        lv_layer_t layer;
        lv_layer_init(&layer);
        layer.draw_buf = buf;
        layer.buf_area = (lv_area_t){strip.x1, strip.y1, strip.x1 + w - 1, strip.y1 + GLASS_BAND - 1};
        layer.color_format = LV_COLOR_FORMAT_ARGB8888;
        layer._clip_area = strip;
        layer.phy_clip_area = strip;
        lv_display_t *was = lv_refr_get_disp_refreshing();
        lv_layer_t *head = display->layer_head;
        display->layer_head = &layer;
        lv_refr_set_disp_refreshing(display);
        lv_obj_t *border = p->image, *parent = lv_obj_get_parent(border);
        while (parent) {
            bool go = false;
            const uint32_t count = lv_obj_get_child_count(parent);
            for (uint32_t i = 0; i < count; i++) {
                lv_obj_t *child = lv_obj_get_child(parent, (int32_t)i);
                if (go) lv_obj_refr(&layer, child);
                else if (child == border) go = true;
            }
            /* What is in a box that rounds it off is cut by its corners before
             * the box's own last touches go on, as LVGL draws it. */
            if (glass_rounds(parent)) {
                while (layer.draw_task_head) {
                    lv_draw_dispatch_wait_for_request();
                    lv_draw_dispatch();
                }
                glass_cut(parent, buf, &strip);
            }
            lv_obj_send_event(parent, LV_EVENT_DRAW_POST_BEGIN, &layer);
            lv_obj_send_event(parent, LV_EVENT_DRAW_POST, &layer);
            lv_obj_send_event(parent, LV_EVENT_DRAW_POST_END, &layer);
            border = parent;
            parent = lv_obj_get_parent(parent);
        }
        lv_obj_refr(&layer, lv_display_get_layer_top(display));
        lv_obj_refr(&layer, lv_display_get_layer_sys(display));
        while (layer.draw_task_head) {
            lv_draw_dispatch_wait_for_request();
            lv_draw_dispatch();
        }
        display->layer_head = head;
        lv_refr_set_disp_refreshing(was);
        if (!glass_keep(p, b, &strip, buf)) { lv_draw_buf_destroy(buf); glass_end(p, false); return false; }
    }
    lv_draw_buf_destroy(buf);
    return true;
}

/* One row's runs laid on its pixels, from column `x1` to column `x2` of the
 * camera's part of the glass; `px` is the pixel at column 0. A run that is
 * see-through is passed, one that is solid is written, the rest are mixed:
 * strength in 64ths, red and blue together and green by itself, two
 * multiplications a pixel. */
static void glass_runs(uint16_t *px, const uint16_t *run, const uint16_t *end, int32_t x1, int32_t x2)
{
    int32_t x = 0;
    for (; run < end && x <= x2; run += 3) {
        uint32_t len = run[0];
        const uint32_t a = run[1], c = run[2];
        x += (int32_t)len;
        if (a == 0 || x <= x1) { px += len; continue; }   /* see-through, or left of what is wanted */
        if (a >= 64) { for (; len; len--) *px++ = (uint16_t)c; continue; }
        const uint32_t na = 64 - a;
        const uint32_t mine = ((((c & 0xF81F) * a + 0x10020) >> 6) & 0xF81F) | ((((c & 0x07E0) * a + 0x400) >> 6) & 0x07E0);
        for (; len; len--, px++) {
            const uint32_t d = *px;
            *px = (uint16_t)(((((d & 0xF81F) * na) >> 6) & 0xF81F) | ((((d & 0x07E0) * na) >> 6) & 0x07E0)) + (uint16_t)mine;
        }
    }
}

/* The bands of the picture kept that hold rows `from` to `to`, finished and
 * written to the glass, from column `left` to column `right` of it. */
static void glass_put(picture_t *p, int32_t from, int32_t to, int32_t left, int32_t right)
{
    const lv_image_dsc_t *dsc = picture_dsc(p);
    if (!dsc || (int32_t)dsc->header.w != p->fw || (int32_t)dsc->header.h != p->fh) return;
    const int32_t w = lv_area_get_width(&p->rect), x1 = left - p->rect.x1, x2 = right - p->rect.x1;
    if (!p->rows && !(p->rows = malloc((size_t)w * GLASS_BAND * sizeof *p->rows))) return;
    for (int b = (from - p->rect.y1) / GLASS_BAND; b < p->band_n && p->rect.y1 + b * GLASS_BAND <= to; b++) {
        const glass_band_t *band = &p->bands[b];
        const int32_t top = p->rect.y1 + b * GLASS_BAND;
        const int32_t rows = LV_MIN(GLASS_BAND, p->rect.y2 - top + 1);
        for (int32_t r = 0; r < rows; r++) {
            uint16_t *px = p->rows + (size_t)r * w;
            memcpy(px + x1, dsc->data + ((size_t)(top + r - p->fy) * p->fw + (size_t)(left - p->fx)) * 2, (size_t)(x2 - x1 + 1) * 2);
            if (band->runs) glass_runs(px, band->runs + band->row[r], band->runs + band->row[r + 1], x1, x2);
        }
        p->tn->host.glass_rows(left, top, x2 - x1 + 1, rows, p->rows + x1, w, p->tn->host.ctx);
    }
}

/* What has changed over the camera, drawn again and kept. False when the
 * glass has been let go. */
static bool glass_redraw(picture_t *p, lv_area_t *dirty, int *count)
{
    const int n = p->dirty_n;
    memcpy(dirty, p->dirty, sizeof p->dirty);
    p->dirty_n = 0;
    *count = n;
    int64_t changed = 0;
    for (int i = 0; i < n; i++) changed += (int64_t)lv_area_get_width(&dirty[i]) * lv_area_get_height(&dirty[i]);
    /* Much of it changing, time after time (something fading, or sliding
     * over it): drawing that into a layer costs more than drawing it the
     * usual way does, so the usual way has it until it is still again. */
    if (changed * 5 >= (int64_t)lv_area_get_width(&p->rect) * lv_area_get_height(&p->rect) * 2) {
        if (lv_tick_elaps(p->busy_at) > 600) { p->busy = 0; p->busy_at = lv_tick_get(); }
        if (++p->busy > 3) { s_glass_big_at = lv_tick_get(); s_glass_big = true; glass_end(p, false); return false; }
    }
    for (int i = 0; i < n; i++)
        if (!glass_over(p, &dirty[i])) return false;
    return true;
}

/* What has changed over the camera is drawn again, and its rows written
 * from the picture kept. With `all`, a new picture has come and every row is
 * written. */
static void glass_refresh(picture_t *p, bool all)
{
    lv_area_t dirty[GLASS_DIRTY];
    int n;
    if (!glass_redraw(p, dirty, &n)) return;
    if (all) { glass_put(p, p->rect.y1, p->rect.y2, p->rect.x1, p->rect.x2); return; }
    for (int i = 0; i < n; i++) glass_put(p, dirty[i].y1, dirty[i].y2, dirty[i].x1, dirty[i].x2);
}

/* A camera whose frames come a band at a time leaves no picture to write a
 * change from: what changed over it goes onto the glass with its next frame,
 * which is soon. When none has come for this long the camera has stopped, and
 * it is drawn the usual way, where everything moves as it should. */
#define GLASS_STOPPED_MS 400
static void glass_tick(lv_timer_t *timer)
{
    picture_t *p = lv_timer_get_user_data(timer);
    if (!p->direct || !p->dirty_n) return;
    if (!p->banded) glass_refresh(p, false);
    else if (lv_tick_elaps(p->dirty_at) > GLASS_STOPPED_MS) glass_end(p, false);
}

/* The camera has a frame and is drawn the usual way: take the glass for it,
 * if it is plainly in view and the page is still. */
static void glass_begin(picture_t *p)
{
    if (s_glass_of || p->direct || s_glass_ending) return;
    if (s_glass_big && lv_tick_elaps(s_glass_big_at) < 500) return;
    lv_area_t rect;
    int32_t fx, fy;
    if (!glass_view(p, &rect, &fx, &fy)) return;
    const lv_image_dsc_t *dsc = picture_dsc(p);
    const int32_t w = lv_area_get_width(&rect), h = lv_area_get_height(&rect);
    p->band_n = (int)((h + GLASS_BAND - 1) / GLASS_BAND);
    p->bands = calloc((size_t)p->band_n, sizeof *p->bands);
    p->runs = malloc((size_t)p->band_n * GLASS_BAND_RUNS * sizeof *p->runs);
    p->rows = NULL;
    p->scratch = malloc((size_t)w * GLASS_BAND * 3 * sizeof *p->scratch);
    p->line_a = malloc((size_t)w);
    p->line_c = malloc((size_t)w * sizeof *p->line_c);
    p->rect = rect;
    p->fx = fx; p->fy = fy;
    p->fw = (int32_t)dsc->header.w; p->fh = (int32_t)dsc->header.h;
    p->direct = true;
    s_glass_of = p;
    p->banded = false;
    if (!p->bands || !p->runs || !p->scratch || !p->line_a || !p->line_c) { glass_end(p, false); return; }
    glass_hide(p, true);
    p->dirty[0] = rect;   /* all of what lies over it is still to be drawn */
    p->dirty_n = 1;
    p->busy = 0;
    p->tick = lv_timer_create(glass_tick, 15, p);
}

/* The camera is gone, or not plainly in view: it is drawn the usual way again. */
static void glass_end(picture_t *p, bool gone)
{
    if (!p->direct) return;
    p->direct = false;
    const bool stale = p->banded;
    p->banded = false;
    if (s_glass_of == p) s_glass_of = NULL;
    if (p->tick) lv_timer_delete(p->tick);
    p->tick = NULL;
    for (int i = 0; p->bands && i < p->band_n; i++)
        if (p->bands[i].own) free(p->bands[i].runs);
    free(p->bands); free(p->runs); free(p->rows); free(p->scratch); free(p->line_a); free(p->line_c);
    p->bands = NULL; p->runs = NULL; p->rows = NULL; p->scratch = NULL; p->line_a = NULL; p->line_c = NULL;
    p->band_n = 0;
    p->dirty_n = 0;
    if (gone) return;
    glass_hide(p, false);
    /* The picture kept is from before the camera took the glass: the host is
     * asked for its last frame as a picture, and hands it over here and now. */
    if (stale && p->tn->host.glass_frame) {
        s_glass_ending = true;
        p->tn->host.glass_frame(p->key, p->tn->host.ctx);
        s_glass_ending = false;
    }
    const lv_image_dsc_t *dsc = picture_dsc(p);
    const bool quiet = s_glass_quiet;
    s_glass_quiet = true;
    if (dsc) { lv_image_set_src(p->image, dsc); lv_obj_center(p->image); }
    lv_obj_invalidate(p->image);
    s_glass_quiet = quiet;
}

/* A frame for the camera that has the glass, to come a band at a time. What
 * has changed over it since the last is drawn into its layer first. */
bool tn_glass_frame(tn_t *tn, const char *key, int32_t w, int32_t h)
{
    picture_t *p = s_glass_of;
    if (!p || p->tn != tn || !key || strcmp(p->key, key) != 0 || w != p->fw || h != p->fh) return false;
    lv_area_t dirty[GLASS_DIRTY];
    int n;
    if (!glass_redraw(p, dirty, &n)) return false;
    p->waiting = false;
    p->banded = true;
    /* Frames that come a band at a time are finished where the host has
     * them: the band kept here for finishing a whole picture is not wanted. */
    free(p->rows);
    p->rows = NULL;
    /* The next is asked for now, to be on its way while this one is decoded. */
    if (lv_obj_is_visible(p->holder) && picture_due(p) && !tn_hushed(tn)) picture_ask(p, true);
    return true;
}

void tn_glass_lay(tn_t *tn, int32_t y, int32_t rows, uint16_t *pixels)
{
    picture_t *p = s_glass_of;
    if (!p || p->tn != tn || !p->banded || !pixels) return;
    const int32_t w = lv_area_get_width(&p->rect), left = p->rect.x1 - p->fx;
    int32_t first = -1, count = 0;
    for (int32_t r = 0; r < rows; r++) {
        const int32_t at = p->fy + y + r;   /* this row, on the glass */
        if (at < p->rect.y1 || at > p->rect.y2) continue;
        const glass_band_t *band = &p->bands[(at - p->rect.y1) / GLASS_BAND];
        const int32_t in = (at - p->rect.y1) % GLASS_BAND;
        if (band->runs) glass_runs(pixels + (size_t)r * p->fw + left, band->runs + band->row[in], band->runs + band->row[in + 1], 0, w - 1);
        if (first < 0) first = r;
        count++;
    }
    if (count) p->tn->host.glass_rows(p->rect.x1, p->fy + y + first, w, count, pixels + (size_t)first * p->fw + left, p->fw, p->tn->host.ctx);
}

bool tn_glass_bare(const tn_t *tn, int32_t y, int32_t rows)
{
    const picture_t *p = s_glass_of;
    if (!p || p->tn != tn || !p->banded || !p->bands || rows < 1) return false;
    /* The rows on the glass, within the camera's part of it: a row outside
     * that part is not shown, and nothing lies over it. */
    const int32_t from = LV_MAX(p->fy + y, p->rect.y1), to = LV_MIN(p->fy + y + rows - 1, p->rect.y2);
    if (from > to) return true;
    for (int b = (from - p->rect.y1) / GLASS_BAND; b <= (to - p->rect.y1) / GLASS_BAND && b < p->band_n; b++)
        if (p->bands[b].covered) return false;
    return true;
}

static void picture_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first);

bool tn_frame_unwanted(tn_t *tn, const char *key)
{
    if (!tn || !key || !tn_hushed(tn)) return false;
    bool unwanted = false;
    for (int i = 0; i < tn->binding_count; i++) {
        tn_binding_t *b = &tn->bindings[i];
        if (b->apply != picture_apply || strcmp(b->key, key) != 0) continue;
        picture_t *p = b->state;
        if (!p->plays) return false;   /* a still is always taken: it is asked for once */
        p->waiting = false;
        unwanted = true;
    }
    return unwanted;
}

void tn_glass_let_go(tn_t *tn)
{
    if (!s_glass_of || s_glass_of->tn != tn) return;
    /* Without asking the host for its last frame whole: a decode, a tenth of a
     * second on the D1001, for a picture about to be under something else. */
    s_glass_of->banded = false;
    glass_end(s_glass_of, false);
}

/* The part of the glass a playing camera has. */
bool tn_glass_rect(const tn_t *tn, int32_t out[4])
{
    const picture_t *p = s_glass_of;
    if (!p || p->tn != tn) return false;
    out[0] = p->rect.x1; out[1] = p->rect.y1;
    out[2] = lv_area_get_width(&p->rect); out[3] = lv_area_get_height(&p->rect);
    return true;
}

const char *tn_glass_key(const tn_t *tn)
{
    const picture_t *p = s_glass_of;
    return p && p->tn == tn ? p->key : NULL;
}

static void picture_ask(picture_t *p, bool again)
{
    if (p->quiet) return;
    const int32_t w = lv_obj_get_content_width(p->holder), h = lv_obj_get_content_height(p->holder);
    if (w <= 0 || h <= 0 || !p->tn->host.image_wanted) return;
    if (!again && w == p->asked_w && h == p->asked_h) return;
    p->asked_w = w;
    p->asked_h = h;
    p->asked_at = lv_tick_get();
    p->waiting = true;
    p->tn->host.image_wanted(p->key, w, h, p->tn->host.ctx);
}

/* A still shown before its own size has come (the same cover at another
 * size, kept for another place) is scaled to fill its place, centred, as its
 * own will: not the middle of a larger one, nor a smaller one in a frame of
 * nothing. A camera is shown as it comes. */
static void picture_cover(picture_t *p, const lv_image_dsc_t *dsc)
{
    int32_t scale = LV_SCALE_NONE;
    const int32_t w = lv_obj_get_content_width(p->holder), h = lv_obj_get_content_height(p->holder);
    const int32_t dw = (int32_t)dsc->header.w, dh = (int32_t)dsc->header.h;
    if (!p->plays && w > 0 && h > 0 && dw > 0 && dh > 0 && (dw != w || dh != h))
        scale = LV_MAX((w * LV_SCALE_NONE + dw - 1) / dw, (h * LV_SCALE_NONE + dh - 1) / dh);
    if ((int32_t)lv_image_get_scale(p->image) != scale) lv_image_set_scale(p->image, (uint32_t)scale);
}

#define PICTURE_FADE_MS 320

static void picture_under_off(picture_t *p)
{
    if (!p->under) return;
    lv_obj_add_flag(p->under, LV_OBJ_FLAG_HIDDEN);
    lv_image_set_src(p->under, NULL);
}

static void picture_faded(lv_anim_t *a)
{
    picture_t *p = lv_anim_get_user_data(a);
    if (p) picture_under_off(p);
}

/* The picture a place had, drawn under the one that takes its place until
 * that one is all there. Faded in over nothing, the place went to what lies
 * behind it and came back: a blink each time a still was asked for again
 * (seen on the reTerminal D1001, 11 Dec 2026). False when it cannot be kept. */
static bool picture_under(picture_t *p, const lv_image_dsc_t *was, int32_t scale)
{
    if (!was || !was->data || !tn_image_keep(p->tn, was->data, PICTURE_FADE_MS + 200)) return false;
    if (!p->under) {
        p->under = lv_image_create(p->holder);
        lv_obj_remove_flag(p->under, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_move_to_index(p->under, 0);
    }
    lv_image_set_src(p->under, NULL);   /* the same description, with another picture in it */
    p->under_dsc = *was;
    lv_image_set_src(p->under, &p->under_dsc);
    lv_image_set_scale(p->under, (uint32_t)scale);
    lv_obj_center(p->under);
    lv_obj_remove_flag(p->under, LV_OBJ_FLAG_HIDDEN);
    return true;
}

static void picture_show(picture_t *p)
{
    const lv_image_dsc_t *dsc = picture_dsc(p);
    if (!dsc) return;
    p->waiting = false;
    if (p->direct && ((int32_t)dsc->header.w != p->fw || (int32_t)dsc->header.h != p->fh)) glass_end(p, false);
    if (p->direct) {
        p->banded = false;
        glass_refresh(p, true);   /* straight to the glass, with what lies over it */
    } else {
        /* The camera's own redraw is not a change to what lies over it. */
        const bool quiet = s_glass_quiet;
        s_glass_quiet = true;
        /* A picture that takes another's place on a lit glass (the next
         * album's cover) comes up over a moment, over the one it replaces. A
         * camera's frames do not: there is one every moment. */
        const bool fade = p->shown && !p->plays && !p->tn->theme.ink;
        const void *src = lv_image_get_src(p->image);
        const lv_image_dsc_t *before =
            fade && src && lv_image_src_get_type(src) == LV_IMAGE_SRC_VARIABLE ? tn_image_before(p->tn, src) : NULL;
        const bool under = before && before != dsc && picture_under(p, before, (int32_t)lv_image_get_scale(p->image));
        lv_image_set_src(p->image, dsc);
        picture_cover(p, dsc);
        lv_obj_center(p->image);
        lv_obj_invalidate(p->image);
        s_glass_quiet = quiet;
        /* With nothing to show under it, the new one is there at once. */
        if (under) {
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, p->image);
            lv_anim_set_exec_cb(&a, picture_opa);
            lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
            lv_anim_set_duration(&a, PICTURE_FADE_MS);
            lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
            lv_anim_set_user_data(&a, p);
            lv_anim_set_completed_cb(&a, picture_faded);
            lv_anim_start(&a);
        } else if (fade) {
            lv_anim_delete(p->image, picture_opa);
            lv_obj_set_style_opa(p->image, LV_OPA_COVER, 0);
            picture_under_off(p);
        }
        p->shown = true;
        if (p->plays) glass_begin(p);
    }
    /* A camera's next frame is asked for now, not when this one has been
     * drawn: the asking and the drawing are two tasks' work on a device, and
     * one waiting for the other halves what it shows. */
    if (p->plays && lv_obj_is_visible(p->holder) && picture_due(p) && !tn_hushed(p->tn) && !picture_under_opened(p)) picture_ask(p, true);
}

/* The value bound to a picture's key is a word for which picture it is: when
 * it changes, the picture is asked for again. */
static void picture_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)value;
    picture_t *p = b->state;
    if (first) picture_show(p);   /* a page turned back to still has its picture */
    picture_ask(p, !first);
}

static void picture_sized(lv_event_t *e)
{
    picture_t *p = lv_event_get_user_data(e);
    /* A host can answer synchronously. Fit the cached picture before the
     * answer borrows its scale for the outgoing side of the crossfade. */
    const lv_image_dsc_t *shown = lv_image_get_src(p->image);
    if (shown && !p->direct && lv_image_src_get_type(shown) == LV_IMAGE_SRC_VARIABLE) {
        picture_cover(p, shown);
        lv_obj_center(p->image);
    }
    picture_ask(p, false);
}
static void picture_again(lv_timer_t *timer)
{
    picture_t *p = lv_timer_get_user_data(timer);
    lv_obj_t *screen = lv_obj_get_screen(p->holder);
    if (screen != lv_display_get_screen_active(lv_obj_get_display(screen))) return;   /* not for a page kept out of sight */
    if (p->tn->asleep && !p->tn->theme.ink) { p->missed = true; return; }   /* nor for a glass nobody is looking at */
    picture_ask(p, true);
}

void tn_pictures_woke(tn_t *tn)
{
    for (int i = 0; i < tn->binding_count; i++) {
        tn_binding_t *b = &tn->bindings[i];
        if (b->apply != picture_apply) continue;
        picture_t *p = b->state;
        if (!p->missed) continue;
        p->missed = false;
        lv_obj_t *screen = lv_obj_get_screen(p->holder);
        if (screen == lv_display_get_screen_active(lv_obj_get_display(screen))) picture_ask(p, true);
    }
}
static void picture_gone(lv_event_t *e)
{
    picture_t *p = lv_event_get_user_data(e);
    if (p->again) lv_timer_delete(p->again);
    p->again = NULL;
    lv_anim_delete(p->image, picture_opa);
    glass_end(p, true);
    /* The picture opened from this one goes with it; one that was opened
     * gives its key back to the one it came from. */
    if (p->tn->opened && s_opened_from == p) {
        s_opened_from = NULL;
        lv_obj_delete(p->tn->opened);
    }
    if (p->from) {
        p->from->quiet = false;
        if (s_opened_from == p->from) picture_ask(p->from, true);
    }
}

/* ---- a picture tapped open to the whole glass ("open": true) ------------------
 *
 * A camera in a tile is a glance; a tap on it is a wish to look. The tap puts
 * the same picture over the page on the whole glass: a dark sheet grows from
 * the tile to the edges, and the picture is asked for at that size and shown
 * as it comes (a camera goes on playing, and has the glass to itself, so it
 * plays at its best). A tap anywhere puts it away, and so does a turn of the
 * page. While it is open the tile asks for nothing: the large one is the
 * one looked at, and the tile's own is kept for when it is put away. */
static picture_t *picture_of(tn_t *tn, lv_obj_t *holder);

static void opened_gone(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    tn->opened = NULL;
    picture_t *from = s_opened_from;
    s_opened_from = NULL;
    if (from) {
        from->quiet = false;
        from->asked_w = from->asked_h = 0;   /* at its own size again */
        picture_ask(from, true);
    }
}

static void opened_tapped(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    if (tn->opened) lv_obj_delete_async(tn->opened);
}

static void opened_w(void *o, int32_t v) { lv_obj_set_width(o, v); }
static void opened_h(void *o, int32_t v) { lv_obj_set_height(o, v); }
static void opened_x(void *o, int32_t v) { lv_obj_set_x(o, v); }
static void opened_y(void *o, int32_t v) { lv_obj_set_y(o, v); }

/* The sheet has reached the edges: the picture goes on it. */
static void opened_ready(lv_anim_t *a)
{
    lv_obj_t *sheet = a->var;
    tn_t *tn = lv_obj_get_user_data(sheet);
    picture_t *from = s_opened_from;
    if (!tn || tn->opened != sheet || !from) return;
    lv_obj_t *holder = tn_build_picture(tn, sheet, from->key);
    if (!holder) return;
    picture_t *p = picture_of(tn, holder);
    if (!p) return;
    p->from = from;
    p->plays = from->plays;
    p->every_ms = from->every_ms;
    p->again_ms = from->again_ms;
    if (p->plays) p->again = lv_timer_create(picture_live, p->every_ms, p);
    else if (p->again_ms) p->again = lv_timer_create(picture_again, p->again_ms, p);
}

static void picture_open(lv_event_t *e)
{
    picture_t *p = lv_event_get_user_data(e);
    tn_t *tn = p->tn;
    if (tn->opened || !tn_image(tn, p->key)) return;
    lv_obj_t *top = lv_display_get_layer_top(tn->display);
    lv_obj_t *sheet = box(top);
    lv_obj_set_user_data(sheet, tn);
    lv_obj_set_style_bg_color(sheet, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_COVER, 0);
    lv_obj_add_flag(sheet, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(sheet, opened_tapped, LV_EVENT_CLICKED, tn);
    lv_obj_add_event_cb(sheet, opened_gone, LV_EVENT_DELETE, tn);
    lv_obj_move_to_index(sheet, 0);   /* under an alert, the lock and the dark of a resting glass */
    tn->opened = sheet;
    s_opened_from = p;
    p->quiet = true;
    const int32_t w = lv_display_get_horizontal_resolution(tn->display), h = lv_display_get_vertical_resolution(tn->display);
    lv_area_t at;
    lv_obj_get_coords(p->holder, &at);
    const struct { lv_anim_exec_xcb_t set; int32_t from, to; } moves[] = {
        {opened_x, at.x1, 0}, {opened_y, at.y1, 0}, {opened_w, lv_area_get_width(&at), w}, {opened_h, lv_area_get_height(&at), h}};
    lv_obj_set_pos(sheet, at.x1, at.y1);
    lv_obj_set_size(sheet, lv_area_get_width(&at), lv_area_get_height(&at));
    for (size_t i = 0; i < 4; i++) {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, sheet);
        lv_anim_set_exec_cb(&a, moves[i].set);
        lv_anim_set_values(&a, moves[i].from, moves[i].to);
        lv_anim_set_duration(&a, tn->theme.ink ? 0 : 200);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        if (i == 3) lv_anim_set_completed_cb(&a, opened_ready);
        lv_anim_start(&a);
    }
}

/* "open": true on an image: a tap opens it to the whole glass. */
static void picture_opens(tn_t *tn, lv_obj_t *holder)
{
    picture_t *p = picture_of(tn, holder);
    if (!p) return;
    lv_obj_add_flag(holder, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(holder, picture_open, LV_EVENT_CLICKED, p);
}

/* A live picture asks for the next one when the last has come, and no faster
 * than it was told: the host and the road to it set the pace, and a slow one
 * is not sent a queue of asks. One that is not seen (another child of its
 * stack is up) asks for nothing. An ask that was never answered is given up
 * after LIVE_LOST_MS and made again. */
#define LIVE_LOST_MS 5000

/* Under a picture opened to the whole glass: nobody sees it, and every frame
 * it took would be taken from the one that is looked at. */
static bool picture_under_opened(const picture_t *p)
{
    const lv_obj_t *over = p->tn->opened;
    if (!over) return false;
    for (const lv_obj_t *o = p->holder; o; o = lv_obj_get_parent(o))
        if (o == over) return false;
    return true;
}

static void picture_live(lv_timer_t *timer)
{
    picture_t *p = lv_timer_get_user_data(timer);
    if (!lv_obj_is_visible(p->holder) || picture_under_opened(p)) return;
    if (tn_hushed(p->tn)) return;
    if (p->waiting && lv_tick_elaps(p->asked_at) < LIVE_LOST_MS) return;
    picture_ask(p, true);
}

/* "every": seconds on an image: the picture is asked for again that often, a
 * camera's still. "live": true, or frames a second: a camera as it is, on a
 * lit glass; paper, which cannot keep up and should not try, takes a still a
 * minute. A host that cannot keep up asks no faster than it can: the rate is
 * the most the renderer asks for, not a promise. */
#define LIVE_FPS_MOST 30   /* the rate of most cameras; 15 until a board could show 30 */
static void picture_every(tn_t *tn, lv_obj_t *holder, const cJSON *node)
{
    const cJSON *live = cJSON_GetObjectItemCaseSensitive(node, "live");
    const bool is_live = cJSON_IsTrue(live) || (cJSON_IsNumber(live) && live->valuedouble > 0);
    double seconds = tn_num(node, "every", 0);
    if (is_live && tn->theme.ink && seconds <= 0) seconds = 60;
    const bool runs = is_live && !tn->theme.ink;
    const double least = tn->theme.ink ? 60 : 2;
    if ((seconds <= 0 && !runs) || !holder) return;
    double fps = cJSON_IsNumber(live) ? live->valuedouble : 5;
    if (fps > LIVE_FPS_MOST) fps = LIVE_FPS_MOST;
    for (int i = 0; i < tn->binding_count; i++) {
        tn_binding_t *b = &tn->bindings[i];
        if (b->obj != holder || b->apply != picture_apply) continue;
        picture_t *p = b->state;
        if (p->again) continue;
        p->plays = runs;
        p->again_ms = runs ? 0 : (uint32_t)((seconds < least ? least : seconds) * 1000);
        if (runs && tn->host.glass_rows && s_glass_display != tn->display) {
            lv_display_add_event_cb(tn->display, glass_changed, LV_EVENT_INVALIDATE_AREA, NULL);
            lv_display_add_event_cb(tn->display, glass_check, LV_EVENT_REFR_START, NULL);
            s_glass_display = tn->display;
        }
        p->every_ms = (uint32_t)(1000 / fps);
        if (runs) p->again = lv_timer_create(picture_live, p->every_ms, p);
        else p->again = lv_timer_create(picture_again, (uint32_t)((seconds < least ? least : seconds) * 1000), p);
    }
}

/* A picture came for a key: the places it is for show it. A place that has
 * its own at another size keeps it, and does not fade it in again. */
void tn_images_changed(tn_t *tn, const char *key, const lv_image_dsc_t *changed)
{
    for (int i = 0; i < tn->binding_count; i++) {
        tn_binding_t *b = &tn->bindings[i];
        if (b->apply == picture_apply && strcmp(b->key, key) == 0 && picture_dsc(b->state) == changed) picture_show(b->state);
    }
}

bool tn_image_held(const tn_t *tn, const char *key, const lv_image_dsc_t *dsc)
{
    for (int i = 0; i < tn->binding_count; i++) {
        const tn_binding_t *b = &tn->bindings[i];
        if (b->apply != picture_apply || strcmp(b->key, key) != 0) continue;
        const picture_t *p = b->state;
        if (lv_image_get_src(p->image) == dsc) return true;
        if (p->asked_w == (int32_t)dsc->header.w && p->asked_h == (int32_t)dsc->header.h) return true;
    }
    return false;
}

lv_obj_t *tn_build_picture(tn_t *tn, lv_obj_t *parent, const char *key)
{
    picture_t *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->tn = tn;
    snprintf(p->key, sizeof p->key, "%s", key ? key : "");
    p->holder = box(parent);
    lv_obj_set_size(p->holder, lv_pct(100), lv_pct(100));
    p->image = lv_image_create(p->holder);
    lv_obj_remove_flag(p->image, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_center(p->image);
    lv_obj_add_event_cb(p->holder, picture_sized, LV_EVENT_SIZE_CHANGED, p);
    lv_obj_add_event_cb(p->holder, picture_gone, LV_EVENT_DELETE, p);
    tn_bind(tn, p->key, p->holder, picture_apply, p);
    return p->holder;
}

static picture_t *picture_of(tn_t *tn, lv_obj_t *holder)
{
    for (int i = 0; i < tn->binding_count; i++)
        if (tn->bindings[i].obj == holder && tn->bindings[i].apply == picture_apply) return tn->bindings[i].state;
    return NULL;
}

int tn_picture_ground(const tn_t *tn, const char *key)
{
    for (int i = 0; i < tn->binding_count; i++) {
        const tn_binding_t *b = &tn->bindings[i];
        if (b->apply == picture_apply && strcmp(b->key, key) == 0) {
            const picture_t *p = b->state;
            if (p->cutout && !p->plays) return p->cutout - 1;
        }
    }
    return -1;
}

static lv_obj_t *build_image(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const char *key = tn_str(node, "bind", "");
    if (!tn_flag(node, "frame", true)) {   /* the bare picture */
        lv_obj_t *bare = tn_build_picture(tn, parent, key);
        picture_every(tn, bare, node);
        picture_t *p = picture_of(tn, bare);
        const char *ground = tn_str(node, "cutout", NULL);
        if (p && ground) {
            if (strcmp(ground, "black") == 0) p->cutout = 1;
            else if (strcmp(ground, "parchment") == 0 || strcmp(ground, "white") == 0) {
                const int white = tn_image_bytes_per_pixel(tn) == 1 ? 255 : 65535;
                p->cutout = 1 + (tn->theme.ink || strcmp(ground, "white") == 0 ? white : 0xf77b);
            }
        }
        if (bare && tn_flag(node, "open", false)) picture_opens(tn, bare);
        return bare;
    }
    lv_obj_t *c = card(tn, parent);
    header(tn, c, node);
    lv_obj_t *picture = tn_build_picture(tn, c, key);
    if (picture) {
        lv_obj_set_width(picture, lv_pct(100));
        lv_obj_set_flex_grow(picture, 1);
        picture_every(tn, picture, node);
        if (tn_flag(node, "open", false)) picture_opens(tn, picture);
    }
    return c;
}

/* One line that takes its column's width, and ends in dots when it is too long. */
static lv_obj_t *line_of(tn_t *tn, lv_obj_t *parent, const char *s, tn_type_t type, bool muted)
{
    lv_obj_t *l = text(tn, parent, s, type, muted);
    lv_obj_set_width(l, lv_pct(100));
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(l, lv_font_get_line_height(tn_font(tn, type)));
    return l;
}

/* ---- a word of state ---------------------------------------------------------- */

static void state_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    lv_obj_t *label = *(lv_obj_t **)b->state;
    char buf[64] = "\xE2\x80\x93";
    if (cJSON_IsString(value)) {
        /* As a server words a state ("not_home"), made to read. */
        snprintf(buf, sizeof buf, "%s", value->valuestring);
        for (char *c = buf; *c; c++) if (*c == '_') *c = ' ';
        buf[0] = (char)toupper((unsigned char)buf[0]);
    } else if (cJSON_IsNumber(value)) {
        format_number(buf, sizeof buf, value->valuedouble, -1);
    } else if (cJSON_IsBool(value)) {
        snprintf(buf, sizeof buf, "%s", cJSON_IsTrue(value) ? "On" : "Off");
    }
    lv_label_set_text(label, buf);
}

/* What something is, as a word: someone's whereabouts, a door, the sun. The
 * card of a value, with a word where the figure would be. */
static void state_fit(lv_event_t *e)
{
    lv_obj_t *c = lv_event_get_target_obj(e), *mark = lv_event_get_user_data(e);
    /* By its own size: the event gives no renderer to ask for design pixels. */
    if (lv_obj_get_content_width(c) >= 3 * lv_obj_get_height(mark)) lv_obj_remove_flag(mark, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(mark, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t *build_state(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    lv_obj_t *c = card(tn, parent);
    header(tn, c, node);
    spacer(c);
    lv_obj_t *value = line_of(tn, c, "", STUDIO ? TN_TYPE_STRONG : TN_TYPE_TITLE, false);
    lv_obj_t **slot = malloc(sizeof *slot);
    if (slot) { *slot = value; tn_bind(tn, tn_str(node, "bind", ""), c, state_apply, slot); }
    const char *caption = tn_str(node, "caption_bind", NULL);
    if (caption) bind_text(tn, c, line_of(tn, c, "", TN_TYPE_CAPTION, true), caption);
    /* A wide card has room for what it is about, drawn large and faint at the far side. */
    if (STUDIO) return c;
    lv_obj_t *mark = icon(tn, c, tn_str(node, "icon", "info"), 84);
    if (mark) {
        lv_obj_add_flag(mark, LV_OBJ_FLAG_FLOATING | LV_OBJ_FLAG_IGNORE_LAYOUT | LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_text_opa(mark, tn->theme.ink ? LV_OPA_COVER : LV_OPA_30, 0);
        lv_obj_align(mark, LV_ALIGN_RIGHT_MID, 0, 0);
        lv_obj_add_event_cb(c, state_fit, LV_EVENT_SIZE_CHANGED, mark);
    }
    return c;
}

/* ---- a light: a switch that can also be turned up and down ----------------------- */

/* The toggle's card, and under its name the slider's bar for how much. The bar
 * turns with the card, so it stays readable when the card fills. */
static lv_obj_t *build_light(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const tn_theme_t *t = &tn->theme;
    lv_obj_t *c = build_toggle(tn, parent, node);
    const char *level_key = tn_str(node, "level", NULL);
    if (!c || !level_key) return c;
    slider_t *s = calloc(1, sizeof *s);
    if (!s) return c;
    s->tn = tn;
    s->min = tn_num(node, "min", 0);
    s->max = tn_num(node, "max", 100);
    s->step = tn_num(node, "step", 5);
    s->value = s->min;
    snprintf(s->action, sizeof s->action, "%s", tn_str(node, "action_level", ""));
    snprintf(s->key, sizeof s->key, "%s", tn_str(node, "level", ""));
    lv_obj_t *air = box(c);
    lv_obj_set_size(air, 1, tn_px(tn, 8));
    lv_obj_t *bar = level_bar(tn, c, s);
    if (!OS7 && !t->studio_tones) {
        /* On, the card is the accent: the bar is drawn in what stands on it. */
        lv_obj_set_style_bg_color(bar, t->on_accent, LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(bar, t->ink ? LV_OPA_TRANSP : 70, LV_STATE_CHECKED);
        lv_obj_set_style_border_color(bar, t->on_accent, LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(bar, t->on_accent, LV_PART_INDICATOR | LV_STATE_CHECKED);
    }
    /* The toggle's state is the card's first binding: let the bar follow it. */
    for (int i = 0; i < tn->binding_count; i++)
        if (tn->bindings[i].obj == c && tn->bindings[i].apply == toggle_apply) {
            toggle_t *g = tn->bindings[i].state;
            g->also = bar;
            if (s->min == 0 && s->max == 100) { g->level = &s->value; s->owner = g; }
            toggle_paint(g);
        }
    slider_paint(s);
    tn_bind(tn, level_key, bar, slider_apply, s);
    return c;
}

/* ---- a state and the keys that act on it ---------------------------------------- */

/* A cover, a vacuum, an alarm, a timer: what it is doing, and what can be asked of it. */
static lv_obj_t *build_actions(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    lv_obj_t *c = card(tn, parent);
    header(tn, c, node);
    spacer(c);
    /* Wide, what it is stands at the left and its keys at the right. */
    lv_obj_t *body = lying_body(tn, c);
    lv_obj_t *words = flex(body, false);
    lv_obj_set_style_pad_row(words, tn_px(tn, 4), 0);
    lv_obj_t *state = text(tn, words, "", TN_TYPE_TITLE, false);
    lv_obj_t **slot = malloc(sizeof *slot);
    if (slot) { *slot = state; tn_bind(tn, tn_str(node, "bind", ""), c, state_apply, slot); }
    const char *caption_key = tn_str(node, "caption_bind", NULL);
    if (caption_key) bind_text(tn, c, text(tn, words, "", TN_TYPE_CAPTION, true), caption_key);
    lv_obj_t *air = box(body);
    lv_obj_set_size(air, 1, tn_px(tn, 2));
    lv_obj_t *row = flex(body, true);
    lies(tn, c, body, words, row, air, 300, 0, false);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, tn_px(tn, 10), 0);
    const cJSON *keys = cJSON_GetObjectItemCaseSensitive(node, "keys");
    const int count = cJSON_GetArraySize(keys);
    int shown = 0;
    const cJSON *key;
    cJSON_ArrayForEach(key, keys) {
        if (shown++ == 5) break;
        round_key(tn, row, tn_str(key, "icon", "power"), count > 3 ? 34 : count > 2 ? 38 : 48, tn_str(key, "action", ""));
    }
    return c;
}

/* ---- one of a few ---------------------------------------------------------------- */

typedef struct {
    tn_t *tn;
    lv_obj_t *row;
    char action[48];
    char key[64];
    char current[48];
    cJSON *options;
    lv_color_t accent, on_accent;   /* as they were when the tile was built: it may have an accent of its own */
    int columns;                    /* across, by how wide the card is */
} chips_t;
typedef struct { chips_t *chips; char option[48]; } chip_t;

static void chips_paint(chips_t *k);

/* The card has a width now, or another: the choices are laid out for it. Only
 * its width is looked at, since painting them changes the row's height. */
static void chips_sized(lv_event_t *e)
{
    chips_t *k = lv_event_get_user_data(e);
    const int32_t room = lv_obj_get_content_width(k->row);
    if (room <= 0 || room == (int32_t)(intptr_t)lv_obj_get_user_data(k->row)) return;
    lv_obj_set_user_data(k->row, (void *)(intptr_t)room);
    if (k->options) chips_paint(k);
}

static void chip_tap(lv_event_t *e)
{
    chip_t *one = lv_event_get_user_data(e);
    chips_t *k = one->chips;
    char option[48], buf[64];
    snprintf(option, sizeof option, "%s", one->option);   /* the repaint below frees `one` */
    snprintf(k->current, sizeof k->current, "%s", option);
    snprintf(buf, sizeof buf, "\"%s\"", option);
    chips_paint(k);
    {
        tn_t *tn = k->tn;
        char action[48], key[64];
        snprintf(action, sizeof action, "%s", k->action);
        snprintf(key, sizeof key, "%s", k->key);
        if (key[0]) tn_set(tn, key, buf);
        if (action[0]) tn_emit(tn, action, buf);
    }
}

static void chip_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }

static void chips_paint(chips_t *k)
{
    tn_t *tn = k->tn;
    const tn_theme_t *t = &tn->theme;
    lv_obj_clean(k->row);
    const int count = cJSON_GetArraySize(k->options);
    int columns = count <= 4 ? 2 : 3;
    /* A wide card has room for more side by side: about 110 a choice. */
    const int32_t room = lv_obj_get_content_width(k->row);
    if (room > 0 && room / tn_px(tn, 110) > columns) {
        int fit = LV_MIN(room / tn_px(tn, 110), LV_MAX(count, 2));
        if (fit > 6) fit = 6;
        /* Even rows where the number allows: four are two and two, not three and one. */
        columns = fit;
        for (int c = fit; c >= 2; c--)
            if (count % c == 0) { columns = c; break; }
    }
    k->columns = columns;
    const int32_t gap = tn_px(tn, 8);
    const int32_t each = room > 0 ? (room - gap * (columns - 1)) / columns : 0;
    const cJSON *option;
    cJSON_ArrayForEach(option, k->options) {
        if (!cJSON_IsString(option)) continue;
        const bool chosen = strcmp(option->valuestring, k->current) == 0;
        lv_obj_t *pill = box(k->row);
        /* Tiles of one width in even columns, cut like the cards they stand on. */
        if (each > 0) lv_obj_set_size(pill, each, tn_px(tn, 38));
        else lv_obj_set_size(pill, lv_pct(columns == 2 ? 48 : 31), tn_px(tn, 38));
        lv_obj_add_flag(pill, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(pill, OS7 ? 4 * t->unit : tn_px(tn, 10), 0);
        lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(pill, chosen ? k->accent : (t->ink || OS7 ? t->card : t->line), 0);
        lv_obj_set_style_text_color(pill, chosen ? k->on_accent : t->text, 0);
        lv_obj_set_style_border_width(pill, t->ink || OS7 ? (OS7 ? t->unit : tn_px(tn, 2)) : 0, 0);
        lv_obj_set_style_border_color(pill, t->text, 0);
        char words[48];
        snprintf(words, sizeof words, "%s", option->valuestring);
        for (char *c = words; *c; c++) if (*c == '_') *c = ' ';
        words[0] = (char)toupper((unsigned char)words[0]);
        lv_obj_t *l = text(tn, pill, words, TN_TYPE_CAPTION, false);
        lv_obj_center(l);
        chip_t *one = calloc(1, sizeof *one);
        if (one) {
            one->chips = k;
            snprintf(one->option, sizeof one->option, "%s", option->valuestring);
            lv_obj_add_event_cb(pill, chip_tap, LV_EVENT_CLICKED, one);
            lv_obj_add_event_cb(pill, chip_gone, LV_EVENT_DELETE, one);
        }
    }
}

static void chips_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    chips_t *k = b->state;
    snprintf(k->current, sizeof k->current, "%s", cJSON_IsString(value) ? value->valuestring : "");
    chips_paint(k);
}

typedef struct { chips_t *chips; } chips_options_t;

static void chips_options_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    chips_t *k = ((chips_options_t *)b->state)->chips;
    if (!cJSON_IsArray(value)) return;
    cJSON_Delete(k->options);
    k->options = cJSON_Duplicate(value, true);
    chips_paint(k);
}

static void chips_gone(lv_event_t *e) { cJSON_Delete(((chips_t *)lv_event_get_user_data(e))->options); }

/* A mode, a source, a preset: the choices as tiles, the one in force filled. */
static lv_obj_t *build_chips(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    chips_t *k = calloc(1, sizeof *k);
    if (!k) return NULL;
    k->tn = tn;
    k->accent = tn->theme.accent;
    k->on_accent = tn->theme.on_accent;
    snprintf(k->action, sizeof k->action, "%s", tn_str(node, "action", ""));
    snprintf(k->key, sizeof k->key, "%s", tn_str(node, strcmp(tn_str(node, "type", ""), "climate") == 0 ? "target" : "bind", ""));
    k->options = cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(node, "options"), true);
    lv_obj_t *c = card(tn, parent);
    header(tn, c, node);
    k->row = flex(c, true);
    lv_obj_set_flex_flow(k->row, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(k->row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(k->row, 0, 0);
    lv_obj_set_style_pad_row(k->row, tn_px(tn, 8), 0);
    lv_obj_set_style_pad_top(k->row, tn_px(tn, 6), 0);
    lv_obj_set_flex_align(k->row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(k->row, tn_px(tn, 8), 0);
    lv_obj_add_event_cb(k->row, chips_sized, LV_EVENT_SIZE_CHANGED, k);
    lv_obj_add_event_cb(c, chips_gone, LV_EVENT_DELETE, k);   /* before the binding, which frees k */
    tn_bind(tn, tn_str(node, "bind", ""), c, chips_apply, k);
    const char *options_key = tn_str(node, "options_bind", NULL);
    if (options_key) {
        chips_options_t *o = calloc(1, sizeof *o);
        if (o) { o->chips = k; tn_bind(tn, options_key, k->row, chips_options_apply, o); }
    }
    return c;
}

/* ---- blink and drift: a node that flashes, or moves to and fro ------------------ */

/* "blink": {"period": ms, "on": ms, "delay": ms, "low": percent, "bind": key}
 * shows the node for "on" of every "period" and at "low" opacity for the rest;
 * "delay" sets one node behind another, so a row of them chases.
 * "drift": {"x": px, "y": px, "period": ms, "delay": ms, "back": true, "bind": key}
 * moves it that far and (unless "back" is false) back again, eased.
 * With "bind" either runs only while the value is on. Neither runs on paper. */
typedef struct { lv_obj_t *obj; int32_t period, on, delay, dx, dy; uint8_t low; bool drift, back, running, smooth; } motion_t;

static void motion_step(lv_anim_t *a, int32_t v)
{
    motion_t *m = a->var;
    if (m->drift) {
        lv_obj_set_style_translate_x(m->obj, m->dx * v / 1024, 0);
        lv_obj_set_style_translate_y(m->obj, m->dy * v / 1024, 0);
    } else if (m->smooth) {
        lv_obj_set_style_opa(m->obj, (lv_opa_t)(m->low + (255 - m->low) * v / 1024), 0);
    } else {
        lv_obj_set_style_opa(m->obj, v < m->on ? LV_OPA_COVER : m->low, 0);
    }
}

static void motion_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)first;
    motion_t *m = b->state;
    const bool run = tn->theme.motion && (b->key[0] == 0 || truthy(value));
    if (run == m->running) return;
    m->running = run;
    lv_anim_delete(m, NULL);
    if (!run) {
        if (m->drift) { lv_obj_set_style_translate_x(m->obj, 0, 0); lv_obj_set_style_translate_y(m->obj, 0, 0); }
        else lv_obj_set_style_opa(m->obj, LV_OPA_COVER, 0);
        return;
    }
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, m);
    lv_anim_set_custom_exec_cb(&a, motion_step);
    lv_anim_set_delay(&a, (uint32_t)m->delay);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    if (m->drift) {
        lv_anim_set_values(&a, 0, 1024);
        lv_anim_set_duration(&a, (uint32_t)(m->back ? m->period / 2 : m->period));
        if (m->back) lv_anim_set_playback_duration(&a, (uint32_t)(m->period / 2));
        lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    } else if (m->smooth) {   /* a breath: down to "low" and up again, eased */
        lv_anim_set_values(&a, 1024, 0);
        lv_anim_set_duration(&a, (uint32_t)(m->period / 2));
        lv_anim_set_playback_duration(&a, (uint32_t)(m->period / 2));
        lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    } else {
        lv_anim_set_values(&a, 0, m->period);
        lv_anim_set_duration(&a, (uint32_t)m->period);
        lv_anim_set_path_cb(&a, lv_anim_path_linear);
    }
    lv_anim_start(&a);
}

static void moves(tn_t *tn, lv_obj_t *o, const cJSON *node)
{
    for (int kind = 0; kind < 2; kind++) {
        const cJSON *spec = cJSON_GetObjectItemCaseSensitive(node, kind ? "drift" : "blink");
        if (!cJSON_IsObject(spec)) continue;
        motion_t *m = calloc(1, sizeof *m);
        if (!m) return;
        m->obj = o;
        m->drift = kind == 1;
        m->period = (int32_t)tn_num(spec, "period", 1000);
        if (m->period < 40) m->period = 40;
        m->on = (int32_t)tn_num(spec, "on", m->period / 2);
        m->delay = (int32_t)tn_num(spec, "delay", 0);
        m->low = tn_opa(spec, "low", 0);
        m->dx = tn_px(tn, (int32_t)tn_num(spec, "x", 0));
        m->dy = tn_px(tn, (int32_t)tn_num(spec, "y", 0));
        m->back = tn_flag(spec, "back", true);
        m->smooth = tn_flag(spec, "smooth", false);
        tn_bind(tn, tn_str(spec, "bind", ""), o, motion_apply, m);   /* the binding owns m, and ends its animation */
    }
}

#define FREE_BOX LV_OBJ_FLAG_USER_1   /* its children are placed by x, y, w, h */

/* ---- each: one copy of a node for every item of a list ------------------------- */

static void aligned(lv_obj_t *o, const cJSON *node);
static bool length_of(tn_t *tn, const cJSON *node, const char *key, int32_t *out);

typedef struct {
    cJSON *node, *identity;
    lv_obj_t *obj;
    int32_t x, y;
    bool entering;
} each_copy_t;
typedef struct {
    tn_t *tn;
    lv_obj_t *holder;
    cJSON *item, *empty, *place, *following, *layouts;
    const cJSON *layout;   /* borrowed from layouts for the current count */
    each_copy_t *made;
    int made_count, max, shown;
    bool waiting, departing;
    char key[64];
} each_t;

/* Coordinates are measured to the middle of a mark. Keep the holder's real
 * size out of the scene: it can change after flex or grid layout. */
static double each_number(each_t *e, int index, const char *name)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(e->layout, name);
    if (!v) v = cJSON_GetObjectItemCaseSensitive(e->place, name);
    if (cJSON_IsArray(v)) v = cJSON_GetArrayItem(v, index);
    if (cJSON_IsString(v) && v->valuestring[0] == '$') {
        char path[96];
        snprintf(path, sizeof path, "%s.%d%s", e->key, index, v->valuestring + 1);
        v = tn_value(e->tn, path);
    }
    return cJSON_IsNumber(v) && isfinite(v->valuedouble) ? v->valuedouble : NAN;
}

static void each_x(void *o, int32_t x) { lv_obj_set_x(o, x); }
static void each_y(void *o, int32_t y) { lv_obj_set_y(o, y); }

static void each_move(lv_obj_t *o, lv_anim_exec_xcb_t set, int32_t from, int32_t to, int ms)
{
    lv_anim_delete(o, set);
    if (from == to) return;
    if (ms <= 0) { set(o, to); return; }
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_exec_cb(&a, set);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, (uint32_t)ms);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

static void each_scale(void *o, int32_t scale) { lv_obj_set_style_transform_scale(o, scale, 0); }

/* A surviving item can change size as well as position in a new layout.
 * Ease a uniform resize about the same centre. Leave a change of shape
 * and objects with their own transforms to their new design. */
static void each_fit(each_t *e, each_copy_t *made, const each_copy_t *old)
{
    const int ease = (int)LV_CLAMP(0, tn_num(e->place, "ease", 0), 5000);
    const cJSON *node = made->node;
    if (!ease || cJSON_HasObjectItem(node, "turn") || cJSON_HasObjectItem(node, "motion")) return;
    const double w = tn_num(node, "w", 0), h = tn_num(node, "h", 0);
    const double ow = tn_num(old->node, "w", 0), oh = tn_num(old->node, "h", 0);
    if (w <= 0 || h <= 0 || ow <= 0 || oh <= 0 || w == ow || ow * h != oh * w) return;
    const int32_t start = (int32_t)lround(LV_CLAMP(0.25, ow / w, 4.0) * LV_SCALE_NONE);
    lv_obj_set_style_transform_pivot_x(made->obj, lv_pct(50), 0);
    lv_obj_set_style_transform_pivot_y(made->obj, lv_pct(50), 0);
    each_move(made->obj, each_scale, start, LV_SCALE_NONE, ease);
}

static void each_place(each_t *e, bool animate)
{
    if (!e->place || !e->shown) return;
    const int w = lv_obj_get_content_width(e->holder), h = lv_obj_get_content_height(e->holder);
    if (w <= 0 || h <= 0) return;
    const bool polar = cJSON_GetObjectItemCaseSensitive(e->place, "bearing") != NULL;
    const bool pct = tn_flag(e->place, "percent", false);
    const double scale = e->tn->scale_10k / 10000.0;
    const int ease = animate && e->tn->theme.motion ? (int)LV_CLAMP(0, tn_num(e->place, "ease", 0), 5000) : 0;
    for (int i = 0; i < e->made_count; i++) {
        lv_obj_t *o = e->made[i].obj;
        if (!o) continue;
        double x, y;
        if (polar) {
            const double a = each_number(e, i, "bearing") * (3.14159265 / 180);
            const double d = each_number(e, i, "distance"), range = each_number(e, i, "range");
            const double r = range > 0 && d >= 0 && d <= range ? d / range * LV_MIN(w, h) / 2 : NAN;
            x = sin(a) * r;
            y = -cos(a) * r;
        } else {
            x = each_number(e, i, "x") * (pct ? w / 100.0 : scale) - w / 2.0;
            y = each_number(e, i, "y") * (pct ? h / 100.0 : scale) - h / 2.0;
        }
        /* Keep a missing fix off screen, without overriding "when". */
        const bool valid = fabs(x) <= w / 2.0 && fabs(y) <= h / 2.0;
        int32_t old_x = lv_obj_get_style_x(o, 0), old_y = lv_obj_get_style_y(o, 0);
        if (e->made[i].entering && valid) {
            old_x = (int32_t)lround(x);
            old_y = (int32_t)lround(y) + tn_px(e->tn, 12);
            lv_obj_set_pos(o, old_x, old_y);
            e->made[i].entering = false;
        }
        const int ms = valid && old_x >= -w ? ease : 0;
        lv_obj_set_align(o, LV_ALIGN_CENTER);
        each_move(o, each_x, old_x, valid ? (int32_t)lround(x) : -32000, ms);
        each_move(o, each_y, old_y, valid ? (int32_t)lround(y) : -32000, ms);
    }
}

static void each_resized(lv_event_t *event) { each_place(lv_event_get_user_data(event), false); }

/* In the copy for one item, "$" is that item: "$.title" becomes
 * "events.2.title", "@$.colour" a colour of it. A list inside the item keeps
 * its own "$" for its own items. */
static void each_names(cJSON *node, const char *item_key)
{
    const bool inner = cJSON_IsObject(node) && strcmp(tn_str(node, "type", ""), "each") == 0;
    for (cJSON *c = node->child; c; c = c->next) {
        if (inner && c->string && (strcmp(c->string, "item") == 0 || strcmp(c->string, "empty") == 0 ||
                                   strcmp(c->string, "place") == 0 || strcmp(c->string, "layouts") == 0 ||
                                   strcmp(c->string, "following") == 0)) continue;
        if (cJSON_IsString(c)) {
            const char *s = c->valuestring, *at = s[0] == '@' ? s + 1 : s;
            if (at[0] != '$' || (at[1] && at[1] != '.')) continue;
            char to[112];
            snprintf(to, sizeof to, "%s%s%s", at == s ? "" : "@", item_key, at + 1);
            cJSON_SetValuestring(c, to);
        } else if (c->child) {
            each_names(c, item_key);
        }
    }
}

/* A placed list can keep the identity of a row even when it changes
 * index. The value is copied because the previous reading goes away. */
static const cJSON *each_id(each_t *e, const cJSON *list, int i)
{
    const char *by = tn_str(e->place, "by", "");
    if (strncmp(by, "$.", 2) != 0) return NULL;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(list, i), by + 2);
    return cJSON_IsString(v) || cJSON_IsNumber(v) ? v : NULL;
}

static int each_fade(each_t *e)
{
    return e->tn->theme.motion ? (int)LV_CLAMP(0, tn_num(e->place, "fade", 0), 5000) : 0;
}

static void each_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first);
static void each_faded(lv_event_t *event) { lv_draw_buf_destroy(lv_event_get_user_data(event)); }

/* Before the children's bindings take on the new reading, keep just the
 * departing marks, with their old text, heading and picture. A shot has no
 * bindings or touches. Its lifetime ends with the fade or the page. */
void tn_each_before(tn_t *tn, const char *key, const cJSON *list)
{
    for (int k = 0; k < tn->binding_count; k++) {
        tn_binding_t *b = &tn->bindings[k];
        if (b->apply != each_apply || strcmp(b->key, key) != 0) continue;
        each_t *e = b->state;
        int ms = each_fade(e);
        if (!ms || e->waiting) continue;
        int n = cJSON_GetArraySize(list);
        if (n > e->max) n = e->max;
        for (int i = 0; i < e->made_count; i++) {
            each_copy_t *copy = &e->made[i];
            lv_obj_t *o = copy->obj;
            if (!copy->identity || !o || !lv_obj_is_visible(o)) continue;
            int j = 0;
            while (j < n && !cJSON_Compare(copy->identity, each_id(e, list, j), true)) j++;
            if (j < n) continue;
            lv_draw_buf_t *shot = lv_snapshot_take(o, LV_COLOR_FORMAT_ARGB8888);
            if (!shot) continue;  /* short of memory: leave without a fade */
            lv_obj_t *ghost = lv_image_create(e->holder);
            lv_obj_remove_flag(ghost, LV_OBJ_FLAG_CLICKABLE);
            lv_image_set_src(ghost, shot);
            lv_obj_add_event_cb(ghost, each_faded, LV_EVENT_DELETE, shot);
            lv_obj_align(ghost, LV_ALIGN_CENTER, lv_obj_get_style_x(o, 0), lv_obj_get_style_y(o, 0));
            e->departing = true;
            lv_obj_fade_out(ghost, ms, 0);
            lv_obj_delete_delayed(ghost, ms + 1);
        }
    }
}

static void each_free(each_copy_t *made, int count)
{
    for (int i = 0; i < count; i++) {
        cJSON_Delete(made[i].node);
        cJSON_Delete(made[i].identity);
    }
    free(made);
}

static void each_build(each_t *e, bool update)
{
    tn_t *tn = e->tn;
    each_copy_t *old = e->made;
    int previous = e->made_count;
    for (int i = 0; i < previous; i++) {
        lv_obj_t *o = old[i].obj;
        if (!o) continue;
        old[i].x = lv_obj_get_style_x(o, 0);
        old[i].y = lv_obj_get_style_y(o, 0);
        lv_obj_delete(o);   /* what was built still reads its node */
    }
    e->made = NULL;
    e->made_count = 0;
    const cJSON *list = tn_value(tn, e->key);
    int n = cJSON_IsArray(list) ? cJSON_GetArraySize(list) : 0;
    if (n > e->max) n = e->max;
    e->shown = n;
    const cJSON *previous_layout = e->layout;
    e->layout = NULL;
    const cJSON *layout;
    cJSON_ArrayForEach(layout, e->layouts) {
        if (n > 0 && n <= tn_num(layout, "max", 0)) { e->layout = layout; break; }
    }
    const cJSON *items = cJSON_GetObjectItemCaseSensitive(e->layout, "items");
    const int copies = n > 0 ? n : e->empty ? 1 : 0;
    const bool moving = update && tn->theme.motion && tn_str(e->place, "by", NULL);
    /* Only wait for a fade that was actually started. A surviving mark can
     * move immediately, while a replacement label waits for the old text. */
    const int delay = e->departing && tn_flag(e->place, "fade_out_first", false) ? each_fade(e) : 0;
    e->departing = false;
    if (copies && !(e->made = calloc((size_t)copies, sizeof *e->made))) {
        each_free(old, previous);
        return;
    }
    /* The copies are not nodes of the scene: an editor asking what is under a
     * point is told of the each itself. */
    const int built = tn->built_count;
    for (int i = 0; i < copies; i++) {
        const cJSON *slot = cJSON_GetArrayItem(items, i);
        if (!cJSON_IsObject(slot) && i) slot = cJSON_GetArrayItem(e->following, i - 1);
        cJSON *copy = cJSON_Duplicate(n == 0 ? e->empty : cJSON_IsObject(slot) ? slot : e->item, true);
        if (!copy) break;
        each_copy_t *made = &e->made[i];
        if (n > 0) {
            char item_key[80];
            snprintf(item_key, sizeof item_key, "%s.%d", e->key, i);
            each_names(copy, item_key);
            made->identity = cJSON_Duplicate(each_id(e, list, i), false);
        }
        made->node = copy;
        made->obj = tn_build_node(tn, e->holder, copy);
        /* Wait until a departing label has cleared the same space. */
        if (moving && made->obj && !n && previous && each_fade(e)) {
            const int ms = each_fade(e);
            lv_obj_fade_in(made->obj, ms / 3 + 1, ms);
        }
        if (moving && made->obj && made->identity) {
            int j = 0;
            while (j < previous && !cJSON_Compare(made->identity, old[j].identity, true)) j++;
            if (j < previous) {
                lv_obj_set_pos(made->obj, old[j].x, old[j].y);
                if (previous_layout != e->layout) each_fit(e, made, &old[j]);
            } else {
                made->entering = true;
                const int ms = each_fade(e);
                if (ms) lv_obj_fade_in(made->obj, ms, delay);
            }
        }
        e->made_count++;
    }
    each_free(old, previous);
    each_place(e, moving);
    tn->built_count = built;
}

static void each_later(void *state)
{
    each_t *e = state;
    e->waiting = false;
    each_build(e, true);
}

/* The rows follow their own values; they are built again when their number
 * or order changes, and then after the values have all been handed round. */
static void each_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn;
    each_t *e = b->state;
    int n = cJSON_IsArray(value) ? cJSON_GetArraySize(value) : 0;
    if (n > e->max) n = e->max;
    if (first) { each_build(e, false); return; }
    bool same = n == e->shown;
    if (same && tn_str(e->place, "by", NULL)) {
        for (int i = 0; i < n && i < e->made_count; i++)
            if (!cJSON_Compare(e->made[i].identity, each_id(e, value, i), true)) { same = false; break; }
    }
    if (same) { each_place(e, true); return; }
    if (e->waiting) return;
    e->waiting = true;
    lv_async_call(each_later, e);
}

static void each_gone(lv_event_t *e)
{
    each_t *each = lv_event_get_user_data(e);
    lv_async_call_cancel(each_later, each);
    lv_obj_clean(each->holder);
    each_free(each->made, each->made_count);
    cJSON_Delete(each->layouts);
    cJSON_Delete(each->following);
    cJSON_Delete(each->item);
    cJSON_Delete(each->empty);
    cJSON_Delete(each->place);
}

static lv_obj_t *build_each(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(node, "item");
    const char *key = tn_str(node, "bind", NULL);
    each_t *e = cJSON_IsObject(item) && key ? calloc(1, sizeof *e) : NULL;
    if (!e) return NULL;
    lv_obj_t *o = box(parent);
    const cJSON *at = cJSON_GetObjectItemCaseSensitive(node, "place");
    if (cJSON_IsObject(at)) e->place = cJSON_Duplicate(at, true);
    bool scroll = false;
    if (e->place) {
        lv_obj_add_flag(o, FREE_BOX | LV_OBJ_FLAG_OVERFLOW_VISIBLE);   /* a mark on the rim */
        int32_t v;
        lv_obj_set_width(o, length_of(tn, node, "w", &v) ? v : lv_pct(100));
        lv_obj_set_height(o, length_of(tn, node, "h", &v) ? v : lv_pct(100));
        const int reach = tn_px(tn, (int32_t)LV_MAX(tn_num(item, "w", 0), tn_num(item, "h", 0)));
        lv_obj_add_event_cb(o, extra_reach, LV_EVENT_REFR_EXT_DRAW_SIZE, (void *)(intptr_t)reach);
        lv_obj_refresh_ext_draw_size(o);
        lv_obj_add_event_cb(o, each_resized, LV_EVENT_SIZE_CHANGED, e);
    } else {
        const bool row = strcmp(tn_str(node, "layout", "col"), "row") == 0;
        lv_obj_set_flex_flow(o, row ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
        const int32_t gap = tn_px(tn, (int32_t)tn_num(node, "gap", 8));
        lv_obj_set_style_pad_row(o, gap, 0);
        lv_obj_set_style_pad_column(o, gap, 0);
        aligned(o, node);
        int32_t v;
        lv_obj_set_width(o, length_of(tn, node, "w", &v) ? v : row ? LV_SIZE_CONTENT : lv_pct(100));
        lv_obj_set_height(o, length_of(tn, node, "h", &v) ? v : row ? lv_pct(100) : LV_SIZE_CONTENT);
        scroll = scrolls(tn, o, node, row);
        /* A window on to its items: as wide or as high as it is told, or what is left where it stands. */
        if (scroll && !cJSON_GetObjectItemCaseSensitive(node, row ? "w" : "h")) {
            if (row) lv_obj_set_width(o, lv_pct(100));
            else lv_obj_set_height(o, lv_pct(100));
            lv_obj_set_flex_grow(o, 1);
        }
    }
    e->tn = tn;
    e->holder = o;
    e->max = (int)tn_num(node, "max", scroll ? 30 : 6);
    e->item = cJSON_Duplicate(item, true);
    if (e->place) e->layouts = cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(node, "layouts"), true);
    e->following = cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(node, "following"), true);
    e->empty = cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(node, "empty"), true);
    snprintf(e->key, sizeof e->key, "%s", key);
    lv_obj_add_event_cb(o, each_gone, LV_EVENT_DELETE, e);   /* before the binding's own, which frees e */
    tn_bind(tn, key, o, each_apply, e);
    return o;
}

/* ---- a page that opens from a card ---------------------------------------------- */

static void back_tap(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    tn_show_page(tn, tn->back_page, true);
}

/* The top of a detail page: the way back, and what the page is. */
lv_obj_t *tn_build_back_header(tn_t *tn, lv_obj_t *parent, const char *title, bool modal)
{
    lv_obj_t *row = flex(parent, true);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, tn_px(tn, 14), 0);
    lv_obj_set_style_pad_bottom(row, tn_px(tn, 10), 0);
    lv_obj_t *back = round_key(tn, row, modal ? "x" : "arrow-left", modal ? 44 : 40, NULL);
    lv_obj_add_event_cb(back, back_tap, LV_EVENT_CLICKED, tn);
    lv_obj_t *l = text(tn, row, title ? title : "", TN_TYPE_TITLE, false);
    lv_obj_set_style_text_color(l, tn->theme.text, 0);
    if (modal) {
        if (STUDIO) {
            lv_obj_move_to_index(l, 0);
            lv_obj_set_style_pad_left(row, tn_px(tn, 6), 0);
        }
        lv_obj_set_flex_grow(l, 1);
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    }
    if (OS7) { /* on the desktop's pattern a title needs a plate of paper */
        lv_obj_set_style_bg_color(l, tn->theme.card, 0);
        lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_hor(l, 4 * tn->theme.unit, 0);
    }
    return row;
}


/* ---- os7: the menu bar ------------------------------------------------------ */

static void menu_tap(lv_event_t *e)
{
    button_t *b = lv_event_get_user_data(e);
    if (b->go != tn_page(b->tn)) tn_show_page(b->tn, b->go, true);
}

extern const lv_font_t *tn_font_menu_clock(tn_t *tn);

lv_obj_t *tn_build_menubar(tn_t *tn, lv_obj_t *screen, int page)
{
    const tn_theme_t *t = &tn->theme;
    const int32_t u = t->unit, bar_h = 13 * u;
    lv_obj_t *bar = box(screen);
    lv_obj_set_size(bar, lv_pct(100), bar_h);
    lv_obj_set_style_bg_color(bar, t->card, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(bar, u, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(bar, t->text, 0);
    lv_obj_set_style_text_color(bar, t->text, 0);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(bar, 6 * u, 0);

    /* Where the apple was: a small square of ink with one corner cut tighter. */
    lv_obj_t *mark = box(bar);
    lv_obj_set_size(mark, 6 * u, 6 * u);
    lv_obj_set_style_radius(mark, 2 * u, 0);
    lv_obj_set_style_bg_color(mark, t->text, 0);
    lv_obj_set_style_bg_opa(mark, LV_OPA_COVER, 0);
    lv_obj_set_style_margin_right(mark, 5 * u, 0);

    /* The pages are the menus, and the one on the glass is the one pulled down. */
    const cJSON *pages = cJSON_GetObjectItemCaseSensitive(tn->scene, "pages");
    int index = 0;
    const cJSON *p;
    cJSON_ArrayForEach(p, pages) {
        if (tn_flag(p, "detail", false)) { index++; continue; }   /* reached from a card, not from here */
        char fallback[16];
        snprintf(fallback, sizeof fallback, "Page %d", index + 1);
        lv_obj_t *item = box(bar);
        lv_obj_set_size(item, LV_SIZE_CONTENT, lv_pct(100));
        lv_obj_set_style_pad_hor(item, 5 * u, 0);
        lv_obj_add_flag(item, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_opa(item, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(item, index == page ? t->text : t->card, 0);
        lv_obj_set_style_text_color(item, index == page ? t->card : t->text, 0);
        lv_obj_t *title = text(tn, item, tn_str(p, "title", fallback), TN_TYPE_LABEL, false);
        lv_obj_align(title, LV_ALIGN_LEFT_MID, 0, 0);
        button_t *go = calloc(1, sizeof *go);
        if (go) {
            go->tn = tn;
            go->go = index;
            lv_obj_add_event_cb(item, menu_tap, LV_EVENT_CLICKED, go);
            lv_obj_add_event_cb(item, button_gone, LV_EVENT_DELETE, go);
        }
        index++;
    }
    spacer(bar);

    clock_face_t *k = calloc(1, sizeof *k);
    if (k) {
        k->minute = -1;
        k->time = lv_label_create(bar);
        lv_obj_remove_style_all(k->time);
        lv_obj_set_style_text_font(k->time, tn_font_menu_clock(tn), 0);
        lv_label_set_text(k->time, "");
        tn_bind(tn, "", bar, clock_apply, k);
    }
    return bar;
}

/* ---- parts: what a card can be put together from ---------------------------------
 *
 * The components above are whole cards with their layout fixed. These are the
 * pieces a scene can lay out itself in a row, a column or a card: an icon, a
 * key, a bar, a line of text, and space. A layout this build has no component
 * for is then a matter of the scene, not of new firmware. */

static bool is_part(const char *type)
{
    static const char *PARTS[] = {"text", "icon", "key", "bar", "space", "box", "line", "arc", "stepper", "segments", "heatmap", "entry", "picker"};
    for (size_t i = 0; i < sizeof PARTS / sizeof *PARTS; i++)
        if (strcmp(type, PARTS[i]) == 0) return true;
    return false;
}

/* "align" along a container's flow and "cross" across it. */
static void aligned(lv_obj_t *o, const cJSON *node)
{
    static const struct { const char *word; lv_flex_align_t how; } WORDS[] = {
        {"start", LV_FLEX_ALIGN_START}, {"center", LV_FLEX_ALIGN_CENTER}, {"end", LV_FLEX_ALIGN_END},
        {"between", LV_FLEX_ALIGN_SPACE_BETWEEN}, {"around", LV_FLEX_ALIGN_SPACE_AROUND},
        {"evenly", LV_FLEX_ALIGN_SPACE_EVENLY},
    };
    const char *main_word = tn_str(node, "align", NULL), *cross_word = tn_str(node, "cross", NULL);
    if (!main_word && !cross_word) return;
    lv_flex_align_t main_how = LV_FLEX_ALIGN_START, cross_how = LV_FLEX_ALIGN_START;
    for (size_t i = 0; i < sizeof WORDS / sizeof *WORDS; i++) {
        if (main_word && strcmp(main_word, WORDS[i].word) == 0) main_how = WORDS[i].how;
        if (cross_word && strcmp(cross_word, WORDS[i].word) == 0) cross_how = WORDS[i].how;
    }
    lv_obj_set_flex_align(o, main_how, cross_how, cross_how);
}

static lv_obj_t *build_icon(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    lv_obj_t *i = icon(tn, parent, tn_str(node, "icon", "info"), (int32_t)tn_num(node, "size", 24));
    if (i && tn_flag(node, "muted", false)) lv_obj_set_style_text_opa(i, MUTED_OPA, 0);
    return i;
}

typedef struct { lv_obj_t *glyph; char off[32], on[32]; } key_face_t;

/* A key whose icon follows a value: play while paused, pause while playing. */
static void key_face_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    key_face_t *k = b->state;
    const bool on = truthy(value) || (cJSON_IsString(value) && strcmp(value->valuestring, "playing") == 0);
    char utf8[5];
    if (k->glyph && tn_icon_utf8(on ? k->on : k->off, utf8)) lv_label_set_text(k->glyph, utf8);
}

static char *do_run(tn_t *tn, const cJSON *node);

/* A key that changes something on the glass ("do"), or that has to be held:
 * what "do" makes is set at once and its last value goes with the action, as
 * on a box, so the house hears what the glass already shows. Held, both wait
 * for the long press: a tap does nothing at all. */
typedef struct { tn_t *tn; const cJSON *node; } key_do_t;

static void key_do(lv_event_t *e)
{
    const key_do_t *k = lv_event_get_user_data(e);
    char *made = cJSON_GetObjectItemCaseSensitive(k->node, "do") ? do_run(k->tn, k->node) : NULL;
    const char *action = tn_str(k->node, "action", "");
    if (action[0]) {
        const cJSON *with = cJSON_GetObjectItemCaseSensitive(k->node, "value");
        char *said = !made && with ? cJSON_PrintUnformatted(with) : NULL;
        tn_emit(k->tn, action, made ? made : said ? said : "null");
        free(said);
    }
    free(made);
}

static lv_obj_t *build_key(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const char *face = tn_str(node, "icon", "power");
    const bool hold = tn_flag(node, "hold", false);
    const bool own = hold || cJSON_GetObjectItemCaseSensitive(node, "do") || cJSON_GetObjectItemCaseSensitive(node, "value");
    const int32_t size = (int32_t)tn_num(node, "size", 44);
    lv_obj_t *key = round_key(tn, parent, face, size, own ? "" : tn_str(node, "action", ""));
    if (key && own) {
        /* Held: not sent by a tap, a finger has to stay on it. For a garage door. */
        key_do_t *k = calloc(1, sizeof *k);
        if (k) {
            k->tn = tn;
            k->node = node;
            lv_obj_add_event_cb(key, key_do, hold ? LV_EVENT_LONG_PRESSED : LV_EVENT_CLICKED, k);
            lv_obj_add_event_cb(key, tap_gone, LV_EVENT_DELETE, k);
        }
    }
    const char *words = tn_str(node, "label", NULL);
    if (key && words) {
        /* With a word under its icon the key is a rounded bar, not a circle. */
        const cJSON *w = cJSON_GetObjectItemCaseSensitive(node, "w");
        lv_obj_set_width(key, cJSON_IsNumber(w) ? tn_px(tn, (int32_t)w->valuedouble) : tn_px(tn, size * 8 / 5));
        lv_obj_set_style_radius(key, OS7 ? 4 * tn->theme.unit : tn_px(tn, 14), 0);
        lv_obj_set_flex_flow(key, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(key, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(key, tn_px(tn, 2), 0);
        text(tn, key, words, TN_TYPE_CAPTION, false);
    }
    const char *key_bind = tn_str(node, "bind", NULL), *on = tn_str(node, "icon_on", NULL);
    if (key && key_bind && on) {
        key_face_t *k = calloc(1, sizeof *k);
        if (k) {
            k->glyph = lv_obj_get_child(key, 0);
            snprintf(k->off, sizeof k->off, "%s", face);
            snprintf(k->on, sizeof k->on, "%s", on);
            tn_bind(tn, key_bind, key, key_face_apply, k);
        }
    }
    return key;
}

/* Colours that are values (below, with the free drawing). */
typedef enum { TINT_FILL, TINT_FILL_TO, TINT_BORDER, TINT_TEXT, TINT_SHADOW, TINT_LINE, TINT_ARC, TINT_TRACK } tint_what_t;
static bool color_of(tn_t *tn, const cJSON *node, const char *key, lv_color_t *out);
static void tint(tn_t *tn, lv_obj_t *o, const cJSON *node, const char *key, tint_what_t what, lv_style_selector_t sel);

/* ---- a bar that goes on by itself --------------------------------------------
 *
 * How far a record has played, a wash has run, a timer has counted: a value
 * that was so much when it was read and has been going on since. The house
 * says it now and then; between its words the bar counts for itself, a second
 * at a time on a lit glass. On paper it stands where it was at the last word.
 *
 *   "bind"     how far it was, in seconds, when read
 *   "of"       a key: the whole, in seconds
 *   "since"    a key: when "bind" was read, as unix seconds or an ISO 8601 time
 *   "running"  a key: it goes on only while this is on (or "playing")
 */
typedef struct { slider_t *s; lv_timer_t *tick; lv_obj_t *times; char of[64], since[64], running[64]; } runs_t;
typedef struct { runs_t *r; } runs_ref_t;

/* Days from 1970-01-01 to a date of the common calendar. */
static int64_t days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const int yoe = (int)(y - era * 400), doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + (int64_t)(yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}

/* Unix seconds from a number or from "2026-12-05T07:15:25.6+00:00". 0: not a time. */
static double when_of(const cJSON *v)
{
    if (cJSON_IsNumber(v)) return v->valuedouble;
    if (!cJSON_IsString(v)) return 0;
    int y, mo, d, h, mi, n = 0;
    double sec = 0;
    if (sscanf(v->valuestring, "%d-%d-%d%*1[T ]%d:%d:%lf%n", &y, &mo, &d, &h, &mi, &sec, &n) < 6) return 0;
    double t = (double)days_from_civil(y, mo, d) * 86400.0 + h * 3600.0 + mi * 60.0 + sec;
    const char *zone = v->valuestring + n;
    int zh = 0, zm = 0;
    if ((*zone == '+' || *zone == '-') && sscanf(zone + 1, "%2d%*1[:]%2d", &zh, &zm) >= 1) t -= (*zone == '-' ? -1 : 1) * (zh * 3600.0 + zm * 60.0);
    return t;
}

static void playback_time(char *out, size_t len, double seconds)
{
    const int t = (int)fmin(INT32_MAX, fmax(0, seconds));
    if (t >= 3600) snprintf(out, len, "%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60);
    else snprintf(out, len, "%d:%02d", t / 60, t % 60);
}

static void runs_update(runs_t *r)
{
    slider_t *s = r->s;
    const tn_t *tn = s->tn;
    const cJSON *at = tn_value(tn, s->key), *of = tn_value(tn, r->of), *going = r->running[0] ? tn_value(tn, r->running) : NULL;
    const bool on = truthy(going) || (cJSON_IsString(going) && strcmp(going->valuestring, "playing") == 0);
    if (r->tick) { if (on) lv_timer_resume(r->tick); else lv_timer_pause(r->tick); }
    if (s->held) return;
    s->min = 0;
    if (cJSON_IsNumber(of) && of->valuedouble > 0) s->max = of->valuedouble;
    double value = cJSON_IsNumber(at) ? at->valuedouble : 0;
    const double since = r->since[0] ? when_of(tn_value(tn, r->since)) : 0, now = (double)time(NULL);
    /* A clock that has not been set, or one behind the house's, adds nothing. */
    if (on && since > 0 && now > 1600000000 && now > since) value += now - since;
    s->value = value < 0 ? 0 : value > s->max ? s->max : value;
    slider_paint(s);
    if (r->times) {
        char label[40] = "";
        if (cJSON_IsNumber(at) && at->valuedouble >= 0 && cJSON_IsNumber(of) && of->valuedouble > 0) {
            char elapsed[16], total[16];
            playback_time(elapsed, sizeof elapsed, s->value);
            playback_time(total, sizeof total, s->max);
            snprintf(label, sizeof label, "%s / %s", elapsed, total);
        }
        const char *shown = lv_label_get_text(r->times);
        if (!shown || strcmp(shown, label) != 0) lv_label_set_text(r->times, label);
    }
}

static void runs_tick(lv_timer_t *t) { runs_update(lv_timer_get_user_data(t)); }
static void runs_tick_gone(lv_event_t *e) { lv_timer_delete(lv_event_get_user_data(e)); }
static void runs_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)value; (void)first;
    runs_update(b->state);
}
static void runs_bar_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)value; (void)first;
    runs_update(((slider_t *)b->state)->runs);
}
static void runs_ref_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)value; (void)first;
    runs_update(((runs_ref_t *)b->state)->r);
}

/* Another key the bar follows: the binding owns the little that points back. */
static void runs_follow(tn_t *tn, lv_obj_t *bar, runs_t *r, const char *key)
{
    runs_ref_t *ref = key[0] ? calloc(1, sizeof *ref) : NULL;
    if (!ref) return;
    ref->r = r;
    tn_bind(tn, key, bar, runs_ref_apply, ref);
}

/* A bar that shows a value, and takes a finger when it has an action. */
static lv_obj_t *build_bar(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    slider_t *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->tn = tn;
    s->min = tn_num(node, "min", 0);
    s->max = tn_num(node, "max", 100);
    s->step = tn_num(node, "step", 1);
    s->value = s->min;
    snprintf(s->action, sizeof s->action, "%s", tn_str(node, "action", ""));
    snprintf(s->key, sizeof s->key, "%s", tn_str(node, "bind", ""));
    lv_obj_t *bar = level_bar(tn, parent, s);
    lv_obj_set_height(bar, tn_px(tn, (int32_t)tn_num(node, "size", s->action[0] ? 16 : 8)));
    if (!s->action[0]) lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);   /* it shows, it is not dragged */
    /* "ends": "square": square ends on the track and the fill alike. Anything
     * else, or none, keeps the look's own (round, or square in os7). "radius"
     * is not read: saved scenes carry it and were drawn without it. */
    if (strcmp(tn_str(node, "ends", ""), "square") == 0) {
        lv_obj_set_style_radius(bar, 0, 0);
        lv_obj_set_style_radius(bar, 0, LV_PART_INDICATOR);
    }
    /* "thumb": {...}: a thumb on the bar where the value is, drawn with a box's
     * look ("fill", "fill_to", "border", "radius", "shadow" ...). "w" and "h"
     * are its size as it lies on the glass; it may be wider than the bar. */
    const cJSON *thumb = cJSON_GetObjectItemCaseSensitive(node, "thumb");
    lv_obj_t *k = cJSON_IsObject(thumb) ? lv_obj_create(bar) : NULL;
    if (k) {
        lv_obj_remove_style_all(k);
        lv_obj_remove_flag(k, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
        s->thumb_w = tn_px(tn, (int32_t)tn_num(thumb, "w", 12));
        s->thumb_h = tn_px(tn, (int32_t)tn_num(thumb, "h", 12));
        lv_obj_set_size(k, s->thumb_w, s->thumb_h);
        lv_obj_set_style_bg_color(k, tn->theme.text, 0);
        lv_obj_set_style_bg_opa(k, LV_OPA_COVER, 0);
        paint(tn, k, thumb, 0);
        lv_obj_add_flag(bar, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
        s->thumb = k;
        lv_obj_add_event_cb(bar, thumb_resized, LV_EVENT_SIZE_CHANGED, s);
        lv_obj_add_event_cb(bar, thumb_reach, LV_EVENT_REFR_EXT_DRAW_SIZE, s);
        lv_obj_refresh_ext_draw_size(bar);
    }
    slider_paint(s);
    /* Its own colours, when the scene gives them: the filled part and the rest. */
    lv_color_t c;
    if (color_of(tn, node, "color", &c)) lv_obj_set_style_bg_color(bar, c, LV_PART_INDICATOR);
    if (color_of(tn, node, "track", &c)) lv_obj_set_style_bg_color(bar, c, 0);
    tint(tn, bar, node, "color", TINT_FILL, LV_PART_INDICATOR);
    tint(tn, bar, node, "track", TINT_FILL, 0);
    part_paint(tn, bar, node, "track_style", 0);
    part_paint(tn, bar, node, "fill_style", LV_PART_INDICATOR);
    const char *of = tn_str(node, "of", NULL);
    runs_t *r = of ? calloc(1, sizeof *r) : NULL;
    if (!r) {
        s->power_key = tn_str(node, "power_key", NULL);
        s->preview = s->key[0] && tn->theme.motion && tn_flag(node, "preview", false);
        if (!tn_bind(tn, s->key, bar, slider_apply, s)) { lv_obj_delete(bar); return NULL; }
        if (s->preview || s->power_key) lv_obj_add_event_cb(bar, slider_touch, LV_EVENT_PRESS_LOST, s);
        if (s->power_key) {
            slider_t **ref = malloc(sizeof *ref);
            if (ref) {
                *ref = s;
                tn_bind(tn, s->power_key, bar, slider_power, ref);
            }
        }
        return bar;
    }
    /* It goes on by itself. Each binding frees its own state when the bar goes:
     * the bar's, this, and one small pointer for each further key. */
    r->s = s;
    s->runs = r;
    if (tn_flag(node, "times", false)) {
        lv_obj_add_flag(bar, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
        r->times = lv_label_create(bar);
        lv_obj_set_style_text_font(r->times, tn_font(tn, TN_TYPE_CAPTION), 0);
        lv_obj_set_style_text_color(r->times, tn->theme.text, 0);
        lv_obj_set_y(r->times, lv_pct(100));
        lv_obj_set_style_translate_y(r->times, tn_px(tn, 8), 0);
        const int32_t reach = tn_px(tn, 8) + lv_font_get_line_height(tn_font(tn, TN_TYPE_CAPTION));
        lv_obj_add_event_cb(bar, extra_reach, LV_EVENT_REFR_EXT_DRAW_SIZE, (void *)(intptr_t)reach);
        lv_obj_refresh_ext_draw_size(bar);
    }
    snprintf(r->of, sizeof r->of, "%s", of);
    snprintf(r->since, sizeof r->since, "%s", tn_str(node, "since", ""));
    snprintf(r->running, sizeof r->running, "%s", tn_str(node, "running", ""));
    if (tn->theme.motion && r->running[0]) {
        r->tick = lv_timer_create(runs_tick, 1000, r);
        if (r->tick) lv_obj_add_event_cb(bar, runs_tick_gone, LV_EVENT_DELETE, r->tick);
    }
    if (!tn_bind(tn, s->key, bar, runs_bar_apply, s)) { lv_obj_delete(bar); free(r); return NULL; }
    if (!tn_bind(tn, r->of, bar, runs_apply, r)) { lv_obj_delete(bar); return NULL; }
    runs_follow(tn, bar, r, r->since);
    runs_follow(tn, bar, r, r->running);
    return bar;
}

/* ---- a graph ------------------------------------------------------------------
 *
 * History as a line or as bars, with a second series behind the first and the
 * range it covers written beside it. Bare, so it goes in a card of the scene's
 * own making as well as in the chart card. */
typedef struct {
    lv_obj_t *chart, *hi, *lo;
    lv_chart_series_t *series[2];
    int32_t *points[2];
    int count[2];
    int precision;
    char unit[12];
} graph_t;

static void graph_range(graph_t *g)
{
    int32_t lo = INT32_MAX, hi = INT32_MIN;
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < g->count[s]; i++) {
            if (g->points[s][i] < lo) lo = g->points[s][i];
            if (g->points[s][i] > hi) hi = g->points[s][i];
        }
    if (lo > hi) return;
    const bool bars = lv_chart_get_type(g->chart) == LV_CHART_TYPE_BAR;
    const int32_t room = (hi - lo) / 8 + 1;
    /* Bars stand on nothing when all of them are above it, so their heights compare. */
    lv_chart_set_axis_range(g->chart, LV_CHART_AXIS_PRIMARY_Y, bars && lo > 0 ? 0 : lo - room, hi + room);
    char number[32], line[48];
    if (g->hi) { format_number(number, sizeof number, hi / 100.0, g->precision); snprintf(line, sizeof line, "%s%s", number, g->unit); lv_label_set_text(g->hi, line); }
    if (g->lo) { format_number(number, sizeof number, lo / 100.0, g->precision); snprintf(line, sizeof line, "%s%s", number, g->unit); lv_label_set_text(g->lo, line); }
}

static void graph_take(graph_t *g, int s, const cJSON *value)
{
    value = history_points(value);
    const int count = cJSON_IsArray(value) ? cJSON_GetArraySize(value) : 0;
    if (count < 2) { g->count[s] = 0; if (s == 0) lv_obj_add_flag(g->chart, LV_OBJ_FLAG_HIDDEN); return; }
    int32_t *points = realloc(g->points[s], (size_t)count * sizeof *points);
    if (!points) return;
    g->points[s] = points;
    g->count[s] = count;
    history_hundredths(value, points, count);
    if (s == 0) {
        lv_obj_remove_flag(g->chart, LV_OBJ_FLAG_HIDDEN);
        lv_chart_set_point_count(g->chart, (uint32_t)count);
    }
    /* The second series is drawn over the first's count: a longer one is cut. */
    if (s == 0 || count >= g->count[0]) lv_chart_set_series_ext_y_array(g->chart, g->series[s], g->points[s]);
    graph_range(g);
    lv_chart_refresh(g->chart);
}

static void graph_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first) { (void)tn; (void)first; graph_take(b->state, 0, value); }

typedef struct { graph_t *g; } graph_second_t;
static void graph_apply_second(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    graph_take(((graph_second_t *)b->state)->g, 1, value);
}

static void graph_gone(lv_event_t *e)
{
    graph_t *g = lv_event_get_user_data(e);
    free(g->points[0]);
    free(g->points[1]);
}

static lv_obj_t *graph_chart(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const tn_theme_t *t = &tn->theme;
    graph_t *g = calloc(1, sizeof *g);
    if (!g) return NULL;
    g->precision = (int)tn_num(node, "precision", -1);
    snprintf(g->unit, sizeof g->unit, "%s", tn_str(node, "unit", ""));
    lv_obj_t *wrap = flex(parent, true);
    lv_obj_set_height(wrap, lv_pct(100));
    lv_obj_set_flex_grow(wrap, 1);
    lv_obj_set_style_pad_column(wrap, tn_px(tn, 8), 0);
    const bool bars = strcmp(tn_str(node, "kind", "line"), "bars") == 0;
    lv_obj_t *c = lv_chart_create(wrap);
    lv_obj_remove_style_all(c);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_height(c, lv_pct(100));
    lv_obj_set_flex_grow(c, 1);
    lv_chart_set_type(c, bars ? LV_CHART_TYPE_BAR : LV_CHART_TYPE_LINE);
    lv_chart_set_div_line_count(c, 0, 0);
    lv_obj_set_style_pad_ver(c, tn_px(tn, 3), 0);
    if (bars) {
        lv_obj_set_style_pad_column(c, tn_px(tn, 3), 0);
        lv_obj_set_style_radius(c, OS7 ? 0 : tn_px(tn, 2), LV_PART_ITEMS);
    } else {
        lv_obj_set_style_line_width(c, OS7 ? 2 * t->unit : tn_px(tn, 3), LV_PART_ITEMS);
        lv_obj_set_style_line_rounded(c, !OS7, LV_PART_ITEMS);
        lv_obj_set_style_width(c, 0, LV_PART_INDICATOR);
        lv_obj_set_style_height(c, 0, LV_PART_INDICATOR);
    }
    if (tn_flag(node, "base", false)) {   /* a line under it to stand on */
        lv_obj_set_style_border_width(c, tn_px(tn, 2), 0);
        lv_obj_set_style_border_side(c, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_color(c, t->text, 0);
    }
    g->chart = c;
    const char *second = tn_str(node, "history2", NULL);
    /* The one behind first, so the main series is drawn over it. */
    if (second) g->series[1] = lv_chart_add_series(c, t->ink ? t->muted : t->line, LV_CHART_AXIS_PRIMARY_Y);
    g->series[0] = lv_chart_add_series(c, t->ink ? t->text : t->accent, LV_CHART_AXIS_PRIMARY_Y);
    if (tn_flag(node, "range", false)) {
        lv_obj_t *col = flex(wrap, false);
        lv_obj_set_width(col, LV_SIZE_CONTENT);
        lv_obj_set_height(col, lv_pct(100));
        lv_obj_set_flex_align(col, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
        g->hi = text(tn, col, "", TN_TYPE_CAPTION, true);
        g->lo = text(tn, col, "", TN_TYPE_CAPTION, true);
    }
    lv_obj_add_event_cb(c, graph_gone, LV_EVENT_DELETE, g);
    tn_bind(tn, tn_str(node, "history", tn_str(node, "bind", "")), c, graph_apply, g);
    if (second) {
        graph_second_t *two = calloc(1, sizeof *two);
        if (two) { two->g = g; tn_bind(tn, second, c, graph_apply_second, two); }
    }
    return wrap;
}

/* ---- a graph that is drawn by itself -------------------------------------------
 *
 * With "series" (or any of "axes", "grid", "legend", "scrub", "stacked", or a
 * kind of "area" or "step") a graph is drawn in one pass on a draw event, like
 * the heat map: lines, areas, steps, bars, a band of each point's range, the
 * mean, the grid, the scales, the times along the foot and a legend. A finger
 * on a lit glass reads it: a line where it is, a dot on each series and their
 * values. Nothing is made per frame; the values are taken when they come. */

#define PLOT_MAX 6          /* series in one graph */
#define PLOT_POINTS 720     /* the most points kept of one series: more are averaged down */
#define PLOT_TEXTS 72       /* words a draw may write */

typedef enum { PLOT_LINE, PLOT_AREA, PLOT_STEP, PLOT_BARS } plot_kind_t;

static bool hex_of(const cJSON *value, const char *field, lv_color_t *out);

typedef struct {
    char key[64], label[32], unit[12], tint[40], field[24];
    lv_color_t color;
    int precision;
    plot_kind_t kind;
    bool right, band, average, binary;
    int32_t dash;           /* paper: a dashed line, so series are told apart in grey */
    bool hollow;            /* paper of two inks: a bar drawn as an outline */
    lv_opa_t fill_opa;      /* an area's or a band's */
    float *v, *lo, *hi;     /* NAN is a gap; lo and hi are each point's range, when given */
    int n, cap;             /* points, and how many v has room for (three floats each) */
    double from, to;        /* epoch seconds of the first and last point; to <= from: no times */
    float mean;
    bool has_mean;
} plot_series_t;

typedef struct { bool used, binary; double lo, hi, tlo, step; int ticks, dec; const char *unit; } plot_axis_t;

typedef struct {
    tn_t *tn;
    lv_obj_t *obj;
    plot_series_t s[PLOT_MAX];
    int count;
    bool stacked, axes, grid, legend, scrub, base, range, bars, own_font;
    int precision;
    char unit[12];
    int zone;               /* seconds east of UTC, when a history says ("tz") */
    bool zone_given;
    float *stack;           /* per slot: what stands under the next bar, above and below zero */
    int stack_cap;
    double stack_lo, stack_hi;
    bool timed;
    double t0, t1;          /* the times at the left and right edges */
    int slots;              /* untimed bars: how many places */
    /* What the last draw worked out, for the finger. */
    lv_area_t area;
    plot_axis_t ax[2];
    lv_area_t box;          /* the content, where the reading's label keeps inside */
    const lv_font_t *font;  /* the words' face and ink, for measuring the reading between draws */
    lv_color_t ink;
    lv_area_t reading;      /* where the reading was drawn last, when read_shown */
    bool read_shown;
    bool down, moved;
    int32_t fx, press_x, press_y;
    char text[PLOT_TEXTS][40];
    int texts;
} plot_t;

typedef struct { plot_t *p; int i; } plot_ref_t;

/* ---- taking the values ---- */

static void plot_frame(plot_t *p)
{
    /* Timed when every series that has points says when they are. */
    p->timed = false;
    p->bars = false;
    p->slots = 0;
    double t0 = 0, t1 = 0, slot = 0;
    bool any = false, all_timed = true;
    for (int k = 0; k < p->count; k++) {
        const plot_series_t *s = &p->s[k];
        if (s->kind == PLOT_BARS) p->bars = true;
        if (s->n == 0) continue;
        if (s->n > p->slots) p->slots = s->n;
        if (!(s->to > s->from)) { all_timed = false; continue; }
        if (!any || s->from < t0) t0 = s->from;
        if (!any || s->to > t1) t1 = s->to;
        if (s->kind == PLOT_BARS && s->n > 1) {
            const double dt = (s->to - s->from) / (s->n - 1);
            if (slot == 0 || dt < slot) slot = dt;
        }
        any = true;
    }
    if (any && all_timed) {
        p->timed = true;
        /* A bar stands on its time, so half of one is room at either end. */
        if (p->bars) { if (slot <= 0) slot = (t1 - t0) > 0 ? (t1 - t0) : 3600; t0 -= slot / 2; t1 += slot / 2; }
        p->t0 = t0;
        p->t1 = t1 > t0 ? t1 : t0 + 1;
    }
    /* Stacked bars: what all of them come to at each place, for the scale. */
    p->stack_lo = p->stack_hi = 0;
    if (p->stacked && p->slots > p->stack_cap) {
        float *grown = realloc(p->stack, (size_t)p->slots * 2 * sizeof *grown);
        if (grown) { p->stack = grown; p->stack_cap = p->slots; }
    }
    if (p->stacked && p->stack && p->slots <= p->stack_cap) {
        for (int i = 0; i < p->slots; i++) {
            float up = 0, down = 0;
            for (int k = 0; k < p->count; k++) {
                const plot_series_t *s = &p->s[k];
                if (s->kind != PLOT_BARS || i >= s->n || isnan(s->v[i])) continue;
                if (s->v[i] >= 0) up += s->v[i]; else down += s->v[i];
            }
            if (up > p->stack_hi) p->stack_hi = up;
            if (down < p->stack_lo) p->stack_lo = down;
        }
    }
}

static float plot_number(const cJSON *v) { return cJSON_IsNumber(v) ? (float)v->valuedouble : NAN; }

static void plot_take(plot_t *p, int k, const cJSON *value)
{
    plot_series_t *s = &p->s[k];
    const cJSON *points = history_points(value), *mins = NULL, *maxes = NULL;
    s->from = s->to = 0;
    if (cJSON_IsObject(value)) {
        s->from = when_of(cJSON_GetObjectItemCaseSensitive(value, "from"));
        s->to = when_of(cJSON_GetObjectItemCaseSensitive(value, "to"));
        mins = cJSON_GetObjectItemCaseSensitive(value, "min");
        maxes = cJSON_GetObjectItemCaseSensitive(value, "max");
        const cJSON *tz = cJSON_GetObjectItemCaseSensitive(value, "tz");
        if (cJSON_IsNumber(tz)) { p->zone = (int)tz->valuedouble; p->zone_given = true; }
    }
    const int count = cJSON_IsArray(points) ? cJSON_GetArraySize(points) : 0;
    const bool ranged = cJSON_GetArraySize(mins) == count && cJSON_GetArraySize(maxes) == count && count > 0;
    const int n = count > PLOT_POINTS ? PLOT_POINTS : count;
    if (n > s->cap || !s->v) {
        float *grown = realloc(s->v, (size_t)(n ? n : 1) * 3 * sizeof *grown);
        if (!grown) { s->n = 0; lv_obj_invalidate(p->obj); return; }
        s->v = grown;
        s->cap = n ? n : 1;
    }
    s->lo = ranged ? s->v + n : NULL;
    s->hi = ranged ? s->v + 2 * n : NULL;
    /* More points than a glass has room for are averaged down; a point's
     * range becomes the range of those it stands for. */
    const cJSON *item = points ? points->child : NULL, *lo = ranged ? mins->child : NULL, *hi = ranged ? maxes->child : NULL;
    double sum = 0;
    int seen = 0;
    s->binary = true;
    for (int i = 0; i < n; i++) {
        const int upto = (int)((int64_t)(i + 1) * count / n);
        int took = 0, at = (int)((int64_t)i * count / n);
        double total = 0;
        float least = NAN, most = NAN;
        for (; at < upto && item; at++, item = item->next) {
            const float v = plot_number(item);
            if (!isnan(v)) { total += v; took++; }
            if (lo) { const float a = plot_number(lo); if (!isnan(a) && (isnan(least) || a < least)) least = a; lo = lo->next; }
            if (hi) { const float b = plot_number(hi); if (!isnan(b) && (isnan(most) || b > most)) most = b; hi = hi->next; }
        }
        s->v[i] = took ? (float)(total / took) : NAN;
        if (ranged) { s->lo[i] = least; s->hi[i] = most; }
        if (took) {
            sum += s->v[i];
            seen++;
            if (s->v[i] != 0.0f && s->v[i] != 1.0f) s->binary = false;
        }
    }
    s->n = seen ? n : 0;
    s->has_mean = seen > 0;
    s->mean = seen ? (float)(sum / seen) : 0;
    if (!seen) s->binary = false;
    plot_frame(p);
    lv_obj_invalidate(p->obj);
}

static void plot_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    const plot_ref_t *r = b->state;
    plot_take(r->p, r->i, value);
}

/* A series' colour held as a value ("@key"): followed as it changes. */
static void plot_tint(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    const plot_ref_t *r = b->state;
    plot_series_t *s = &r->p->s[r->i];
    if (hex_of(value, s->field, &s->color)) lv_obj_invalidate(r->p->obj);
}

static void plot_gone(lv_event_t *e)
{
    plot_t *p = lv_event_get_user_data(e);
    for (int k = 0; k < p->count; k++) free(p->s[k].v);
    free(p->stack);
    free(p);
}

/* ---- words ---- */

/* Somewhere for a word to stay while it is drawn: a draw task reads it later. */
static char *plot_text(plot_t *p)
{
    if (p->texts >= PLOT_TEXTS) return NULL;
    char *t = p->text[p->texts++];
    t[0] = 0;
    return t;
}

static int32_t plot_width_of(const char *s, const lv_font_t *font)
{
    lv_point_t size;
    lv_text_get_size(&size, s, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}

/* A word with its middle (align 0), its left (-1) or its right (1) at x, its middle at y. */
static void plot_word(plot_t *p, lv_layer_t *layer, const char *s, const lv_font_t *font, lv_color_t c, lv_opa_t opa,
                      int32_t x, int32_t y, int align)
{
    if (!s || !s[0]) return;
    char *keep = plot_text(p);
    if (!keep) return;
    snprintf(keep, sizeof p->text[0], "%s", s);
    const int32_t w = plot_width_of(keep, font), h = font->line_height;
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.text = keep;
    d.font = font;
    d.color = c;
    d.opa = opa;
    lv_area_t a;
    a.x1 = align < 0 ? x : align > 0 ? x - w : x - w / 2;
    a.x2 = a.x1 + w;
    a.y1 = y - h / 2;
    a.y2 = a.y1 + h;
    lv_draw_label(layer, &d, &a);
}

/* A unit that is a word stands a space from its figure (500 W, 7 kWh); a sign does not (21°, 55%). */
static bool plot_spaced(const char *unit)
{
    return unit && isalpha((unsigned char)unit[0]);
}

static void plot_format(char *out, size_t len, double v, int precision, const char *unit, bool binary)
{
    if (binary) { snprintf(out, len, "%s", v >= 0.5 ? "on" : "off"); return; }
    char number[32];
    format_number(number, sizeof number, v, precision);
    snprintf(out, len, "%s%s%s", number, plot_spaced(unit) ? " " : "", unit ? unit : "");
}

static const char *WEEKDAY3[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char *MONTH3[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

/* The glass's distance from UTC, in seconds: what the house says, or the
 * host's clock against the chip's, or the C library's. 0 when none of them
 * can be believed (a clock not yet set). */
static int plot_zone(const plot_t *p)
{
    if (p->zone_given) return p->zone;
    const tn_t *tn = p->tn;
    const time_t utc = time(NULL);
    if (utc < 1600000000) return 0;
    struct tm now;
    if (tn->host.local_time) {
        if (!tn->host.local_time(&now, tn->host.ctx)) return 0;
    } else {
        struct tm *lt = localtime(&utc);
        if (!lt) return 0;
        now = *lt;
    }
    const int64_t local = days_from_civil(now.tm_year + 1900, now.tm_mon + 1, now.tm_mday) * 86400 +
                          now.tm_hour * 3600 + now.tm_min * 60 + now.tm_sec;
    int64_t off = local - (int64_t)utc;
    off = (off >= 0 ? off + 450 : off - 450) / 900 * 900;   /* zones go by quarter hours */
    return off > 14 * 3600 || off < -14 * 3600 ? 0 : (int)off;
}

static bool plot_civil(double t, int zone, struct tm *out)
{
    const time_t local = (time_t)floor(t) + zone;
    return gmtime_r(&local, out) != NULL;
}

/* ---- the scale ---- */

static double plot_nice(double raw)
{
    if (!(raw > 0)) return 1;
    const double e = pow(10, floor(log10(raw))), f = raw / e;
    return (f <= 1.0001 ? 1 : f <= 2.0001 ? 2 : f <= 5.0001 ? 5 : 10) * e;
}

static void plot_scale(plot_t *p, int a, int32_t h, int32_t line_h, int intervals)
{
    plot_axis_t *x = &p->ax[a];
    double lo = INFINITY, hi = -INFINITY;
    bool bars = false, binary = true;
    x->used = false;
    x->unit = p->unit;
    int prec = p->precision;
    for (int k = 0; k < p->count; k++) {
        const plot_series_t *s = &p->s[k];
        if ((int)s->right != a) continue;
        if (!x->used) { x->unit = s->unit; prec = s->precision; }
        x->used = true;
        if (s->n == 0) continue;
        binary &= s->binary;
        if (s->kind == PLOT_BARS) bars = true;
        for (int i = 0; i < s->n; i++) {
            float v = s->v[i];
            if (isnan(v)) continue;
            if (v < lo) lo = v;
            if (v > hi) hi = v;
            if (s->band && s->lo && !isnan(s->lo[i]) && s->lo[i] < lo) lo = s->lo[i];
            if (s->band && s->hi && !isnan(s->hi[i]) && s->hi[i] > hi) hi = s->hi[i];
        }
        if (s->kind == PLOT_BARS && p->stacked) { if (p->stack_hi > hi) hi = p->stack_hi; if (p->stack_lo < lo) lo = p->stack_lo; }
    }
    if (!x->used || lo > hi) { x->lo = 0; x->hi = 1; x->tlo = 0; x->step = 1; x->ticks = 1; x->dec = 0; x->binary = false; return; }
    x->binary = binary;
    if (binary) {   /* on and off: two lines, with room for a step on either */
        x->tlo = 0; x->step = 1; x->ticks = 1; x->dec = 0;
        x->lo = -0.18; x->hi = 1.18;
        return;
    }
    if (bars && lo > 0) lo = 0;   /* bars stand on nothing, so their heights compare */
    if (bars && hi < 0) hi = 0;
    double span = hi - lo;
    if (span <= 0) { span = fabs(hi) > 0 ? fabs(hi) * 0.2 : 1; lo -= span / 2; hi += span / 2; }
    if (!p->axes) {   /* bare, as the older graph: a little room above and below */
        const double room = span / 8;
        x->lo = bars && lo >= 0 ? lo : lo - room;
        x->hi = hi + room;
        x->tlo = x->lo; x->step = x->hi - x->lo; x->ticks = 1; x->dec = 0;
        return;
    }
    const double pad = span * 0.08;
    double lo2 = (bars && lo >= 0) ? lo : lo - pad, hi2 = hi + pad;
    if (lo >= 0 && lo2 < 0) lo2 = 0;
    int want = (int)(h / (line_h * 3));
    if (want < 2) want = 2;
    if (want > 6) want = 6;
    double step = plot_nice((hi2 - lo2) / (intervals > 0 ? intervals : want));
    double tlo = floor(lo2 / step + 1e-9) * step;
    int ticks = (int)ceil((hi2 - tlo) / step - 1e-9);
    if (intervals > 0) {   /* the second scale keeps the first's lines */
        while (tlo + intervals * step < hi2 - 1e-9) { step = plot_nice(step * 1.01); tlo = floor(lo2 / step + 1e-9) * step; }
        ticks = intervals;
    }
    if (ticks < 1) ticks = 1;
    x->tlo = tlo;
    x->step = step;
    x->ticks = ticks;
    x->lo = tlo;
    x->hi = tlo + ticks * step;
    (void)prec;   /* a scale needs only the figures its steps need, whatever the series' own */
    x->dec = step >= 1 ? 0 : (int)ceil(-log10(step) - 1e-9);
}

static int32_t plot_y(const plot_t *p, int a, double v)
{
    const plot_axis_t *x = &p->ax[a];
    const double part = (v - x->lo) / (x->hi - x->lo);
    return p->area.y2 - (int32_t)lround(part * (p->area.y2 - p->area.y1));
}

/* Where a series' point i stands across the graph, 0 to 1. */
static double plot_frac(const plot_t *p, const plot_series_t *s, int i)
{
    if (p->timed) {
        const double dt = s->n > 1 ? (s->to - s->from) / (s->n - 1) : 0;
        return (s->from + i * dt - p->t0) / (p->t1 - p->t0);
    }
    if (p->bars) return (i + 0.5) / (s->n > 0 ? s->n : 1);
    return s->n > 1 ? (double)i / (s->n - 1) : 0.5;
}

static int32_t plot_x(const plot_t *p, const plot_series_t *s, int i)
{
    return p->area.x1 + (int32_t)lround(plot_frac(p, s, i) * (p->area.x2 - p->area.x1));
}

/* The point of a series nearest a place across the graph. */
static int plot_nearest(const plot_t *p, const plot_series_t *s, int32_t x)
{
    if (s->n == 0) return -1;
    const double f = (double)(x - p->area.x1) / (double)(p->area.x2 - p->area.x1 > 0 ? p->area.x2 - p->area.x1 : 1);
    double at;
    if (p->timed) {
        const double dt = s->n > 1 ? (s->to - s->from) / (s->n - 1) : 1;
        at = (p->t0 + f * (p->t1 - p->t0) - s->from) / (dt > 0 ? dt : 1);
    } else if (p->bars) at = f * s->n - 0.5;
    else at = f * (s->n - 1);
    int i = (int)lround(at);
    if (i < 0) i = 0;
    if (i >= s->n) i = s->n - 1;
    return i;
}

/* ---- drawing ---- */

/* A stroke from one point to the next; dashed on paper, with the dash carried
 * on from the last stroke so a dashed line does not start afresh at each point. */
static void plot_stroke(lv_layer_t *layer, lv_draw_line_dsc_t *d, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                        int32_t dash, float *phase)
{
    if (dash <= 0) {
        d->p1.x = x0; d->p1.y = y0; d->p2.x = x1; d->p2.y = y1;
        lv_draw_line(layer, d);
        return;
    }
    const float len = sqrtf((float)((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)));
    if (len < 0.5f) return;
    const float period = (float)dash * 2.0f;
    float at = 0;
    while (at < len) {
        const float in = fmodf(*phase + at, period);
        const bool on = in < (float)dash;
        float run = (on ? (float)dash : period) - in;
        if (at + run > len) run = len - at;
        if (on) {
            d->p1.x = x0 + (int32_t)lroundf((x1 - x0) * at / len);
            d->p1.y = y0 + (int32_t)lroundf((y1 - y0) * at / len);
            d->p2.x = x0 + (int32_t)lroundf((x1 - x0) * (at + run) / len);
            d->p2.y = y0 + (int32_t)lroundf((y1 - y0) * (at + run) / len);
            lv_draw_line(layer, d);
        }
        at += run;
    }
    *phase = fmodf(*phase + len, period);
}

static void plot_rect(lv_layer_t *layer, lv_color_t c, lv_opa_t opa, int32_t radius, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    if (x2 < x1 || y2 < y1) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c;
    d.bg_opa = opa;
    d.radius = radius;
    lv_area_t a = {x1, y1, x2, y2};
    lv_draw_rect(layer, &d, &a);
}

/* Between two points, the ground from a to b, filled a column of pixels at a
 * time: flat, with no seam where one piece meets the next (two triangles with
 * soft edges leave a line between them), and its top under the line drawn over
 * it. A run of columns of the same height is one rectangle. */
static void plot_quad(lv_layer_t *layer, lv_color_t c, lv_opa_t opa, int32_t x0, int32_t a0, int32_t b0, int32_t x1, int32_t a1, int32_t b1,
                      bool last)
{
    if (x1 < x0) return;
    const int32_t end = last ? x1 : x1 - 1, span = x1 - x0;
    int32_t run_x = x0, run_top = 0, run_bottom = -1;
    for (int32_t x = x0; x <= end; x++) {
        const int32_t a = span ? a0 + (a1 - a0) * (x - x0) / span : a0, b = span ? b0 + (b1 - b0) * (x - x0) / span : b0;
        const int32_t top = a < b ? a : b, bottom = a < b ? b : a;
        if (x > x0 && top == run_top && bottom == run_bottom) continue;
        if (x > x0) plot_rect(layer, c, opa, 0, run_x, run_top, x - 1, run_bottom);
        run_x = x; run_top = top; run_bottom = bottom;
    }
    plot_rect(layer, c, opa, 0, run_x, run_top, end, run_bottom);
}

static void plot_dot(lv_layer_t *layer, lv_color_t c, lv_color_t ring, int32_t x, int32_t y, int32_t r, int32_t ring_w)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c;
    d.bg_opa = LV_OPA_COVER;
    d.radius = LV_RADIUS_CIRCLE;
    d.border_color = ring;
    d.border_width = ring_w;
    d.border_opa = ring_w ? LV_OPA_COVER : LV_OPA_TRANSP;
    lv_area_t a = {x - r, y - r, x + r, y + r};
    lv_draw_rect(layer, &d, &a);
}

/* The little mark of a series in the legend and the label a finger brings up. */
static void plot_swatch(plot_t *p, lv_layer_t *layer, const plot_series_t *s, int32_t x, int32_t y, int32_t w)
{
    tn_t *tn = p->tn;
    const int32_t h = tn_px(tn, 3) > 2 ? tn_px(tn, 3) : 2;
    if (s->kind == PLOT_BARS || s->kind == PLOT_AREA) {
        const int32_t side = w * 2 / 3;
        lv_draw_rect_dsc_t d;
        lv_draw_rect_dsc_init(&d);
        d.bg_color = s->color;
        d.bg_opa = s->hollow ? LV_OPA_TRANSP : LV_OPA_COVER;
        d.radius = OS7 ? 0 : tn_px(tn, 2);
        d.border_color = s->color;
        d.border_width = s->hollow ? tn_px(tn, 2) : 0;
        lv_area_t a = {x, y - side / 2, x + side - 1, y - side / 2 + side - 1};
        lv_draw_rect(layer, &d, &a);
        return;
    }
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = s->color;
    d.width = h;
    d.round_start = d.round_end = !OS7 && !tn->theme.ink;
    float phase = 0;
    plot_stroke(layer, &d, x, y, x + w, y, s->dash ? tn_px(tn, 4) : 0, &phase);
}

typedef struct {
    tn_t *tn;
    lv_layer_t *layer;
    const lv_font_t *font;
    lv_color_t ink;
    lv_opa_t muted;
} plot_pen_t;

/* The times along the foot. */
static void plot_times(plot_t *p, const plot_pen_t *pen, int32_t y)
{
    const double span = p->t1 - p->t0;
    const int32_t w = p->area.x2 - p->area.x1, gap = tn_px(pen->tn, 14);
    const int zone = plot_zone(p);
    char word[24];
    int32_t last = INT32_MIN;
    struct tm c;
#define PLOT_TIME_AT(t, fmt_block) do { \
        const int32_t x = p->area.x1 + (int32_t)lround(((t) - p->t0) / span * w); \
        if (x < p->area.x1 - 1 || x > p->area.x2 + 1 || !plot_civil((t), zone, &c)) break; \
        fmt_block; \
        const int32_t lw = plot_width_of(word, pen->font); \
        int32_t cx = x; \
        if (cx - lw / 2 < p->area.x1) cx = p->area.x1 + lw / 2; \
        if (cx + lw / 2 > p->area.x2) cx = p->area.x2 - lw / 2; \
        if (cx - lw / 2 < last + gap) break; \
        last = cx + lw / 2; \
        plot_word(p, pen->layer, word, pen->font, pen->ink, pen->muted, cx, y, 0); \
    } while (0)

    /* Bars of a day or more: each bar has its day under it (or every few). */
    const plot_series_t *bars = NULL;
    for (int k = 0; k < p->count && !bars; k++) if (p->s[k].kind == PLOT_BARS && p->s[k].n > 1) bars = &p->s[k];
    if (bars && (bars->to - bars->from) / (bars->n - 1) >= 20 * 3600.0) {
        const double dt = (bars->to - bars->from) / (bars->n - 1);
        const bool week = bars->n * dt <= 8.5 * 86400;
        const int32_t lw = plot_width_of(week ? "Wed" : "30 Sep", pen->font) + gap;
        static const int EVERY[] = {1, 2, 7, 14, 28};
        int every = 0;
        for (size_t j = 0; j < sizeof EVERY / sizeof *EVERY; j++)
            if ((bars->n + EVERY[j] - 1) / EVERY[j] * lw <= w && bars->n > EVERY[j]) { every = EVERY[j]; break; }
        if (!every) return;
        for (int i = 0; i < bars->n; i += every) {
            const double t = bars->from + i * dt + 1;
            PLOT_TIME_AT(t, { if (week) snprintf(word, sizeof word, "%s", WEEKDAY3[c.tm_wday]);
                              else snprintf(word, sizeof word, "%d %s", c.tm_mday, MONTH3[c.tm_mon]); });
        }
        return;
    }
    if (span <= 2.5 * 86400) {   /* hours */
        static const int EVERY[] = {1, 2, 3, 6, 12};
        const int32_t lw = plot_width_of("00:00", pen->font) * 2 + gap;   /* air between them: a few, not a fence */
        int every = 0;
        for (size_t j = 0; j < sizeof EVERY / sizeof *EVERY; j++)
            if ((span / (EVERY[j] * 3600.0)) * lw <= w) { every = EVERY[j]; break; }
        if (!every) return;   /* not two of them: none */
        const double step = every * 3600.0;
        for (double t = ceil((p->t0 + zone) / step) * step - zone; t <= p->t1; t += step)
            PLOT_TIME_AT(t, snprintf(word, sizeof word, "%02d:%02d", c.tm_hour, c.tm_min));
        return;
    }
    if (span <= 15 * 86400) {    /* days: the day's name under its middle, or its date */
        const bool week = span <= 8.5 * 86400;
        const int32_t lw = plot_width_of(week ? "Wed" : "30 Sep", pen->font) + gap;
        const int every = (span / 86400.0) * lw <= w ? 1 : (span / 172800.0) * lw <= w ? 2 : 7;
        const double day = 86400.0;
        for (double t = floor((p->t0 + zone) / day) * day - zone + day / 2; t <= p->t1; t += every * day) {
            if (t < p->t0) continue;
            PLOT_TIME_AT(t, { if (week) snprintf(word, sizeof word, "%s", WEEKDAY3[c.tm_wday]);
                              else snprintf(word, sizeof word, "%d %s", c.tm_mday, MONTH3[c.tm_mon]); });
        }
        return;
    }
    if (span <= 120 * 86400) {   /* dates, at midnight */
        static const int EVERY[] = {1, 2, 7, 14, 28};
        const int32_t lw = plot_width_of("30 Sep", pen->font) + gap;
        int every = 28;
        for (size_t j = 0; j < sizeof EVERY / sizeof *EVERY; j++)
            if ((span / (EVERY[j] * 86400.0) + 1) * lw <= w) { every = EVERY[j]; break; }
        const double step = every * 86400.0;
        /* Weeks start on a Monday: the epoch's first day was a Thursday. */
        const double shift = every % 7 == 0 ? 4 * 86400.0 : 0;
        for (double t = ceil((p->t0 + zone + shift) / step) * step - zone - shift; t <= p->t1; t += step)
            PLOT_TIME_AT(t, snprintf(word, sizeof word, "%d %s", c.tm_mday, MONTH3[c.tm_mon]));
        return;
    }
    /* Months, by their first day. */
    const int32_t lw = plot_width_of("Sep", pen->font) + gap;
    const int months = (int)(span / (30.44 * 86400)) + 1;
    int every = 1;
    while (every < 12 && (months / every + 1) * lw > w) every = every < 3 ? every + 1 : every * 2;
    struct tm first;
    if (!plot_civil(p->t0, zone, &first)) return;
    int y0 = first.tm_year + 1900, m0 = first.tm_mon + 1;
    for (int i = 0; i < months + 2; i++) {
        int m = m0 + i, yy = y0 + (m - 1) / 12;
        m = (m - 1) % 12 + 1;
        if ((m - 1) % every) continue;
        const double t = (double)days_from_civil(yy, m, 1) * 86400.0 - zone;
        if (t < p->t0) continue;
        if (t > p->t1) break;
        PLOT_TIME_AT(t, snprintf(word, sizeof word, "%s", MONTH3[c.tm_mon]));
    }
#undef PLOT_TIME_AT
}

/* When a point was, as the finger's label says it. */
static void plot_when(const plot_t *p, const plot_series_t *s, int i, char *out, size_t len)
{
    out[0] = 0;
    if (!p->timed || s->n == 0) return;
    const double dt = s->n > 1 ? (s->to - s->from) / (s->n - 1) : 0, t = s->from + i * dt, span = p->t1 - p->t0;
    struct tm c;
    if (!plot_civil(t, plot_zone(p), &c)) return;
    if (dt >= 20 * 3600.0) {
        if (span <= 8.5 * 86400) snprintf(out, len, "%s %d %s", WEEKDAY3[c.tm_wday], c.tm_mday, MONTH3[c.tm_mon]);
        else snprintf(out, len, "%d %s %d", c.tm_mday, MONTH3[c.tm_mon], c.tm_year + 1900);
    } else if (span <= 26 * 3600.0) snprintf(out, len, "%02d:%02d", c.tm_hour, c.tm_min);
    else snprintf(out, len, "%s %d %s %02d:%02d", WEEKDAY3[c.tm_wday], c.tm_mday, MONTH3[c.tm_mon], c.tm_hour, c.tm_min);
}

static void plot_series_draw(plot_t *p, const plot_pen_t *pen, plot_series_t *s, int k, int bar_at, int bar_of)
{
    tn_t *tn = p->tn;
    const tn_theme_t *t = &tn->theme;
    lv_layer_t *layer = pen->layer;
    const int a = s->right;
    if (s->n == 0) return;
    /* Only what crosses the part being drawn: a finger's step draws two narrow
     * strips of the graph again, and every point outside them was a draw for
     * nothing. A margin takes in a line's width and its round ends. */
    const int32_t clip_x1 = layer->_clip_area.x1 - tn_px(tn, 8), clip_x2 = layer->_clip_area.x2 + tn_px(tn, 8);
#define PLOT_OUTSIDE(xa, xb) (((xa) < clip_x1 && (xb) < clip_x1) || ((xa) > clip_x2 && (xb) > clip_x2))
    const int32_t zero = plot_y(p, a, p->ax[a].lo < 0 && p->ax[a].hi > 0 ? 0 : p->ax[a].lo);
    (void)k;
    if (s->kind == PLOT_BARS) {
        /* The width of a place: one point's share of the time, or of the count. */
        double slot = (double)(p->area.x2 - p->area.x1) / (p->slots > 0 ? p->slots : 1);
        if (p->timed && s->n > 1) slot = (s->to - s->from) / (s->n - 1) / (p->t1 - p->t0) * (p->area.x2 - p->area.x1);
        const int32_t gap = tn_px(tn, 3) > 1 ? tn_px(tn, 3) : 1;
        int32_t bw = (int32_t)(slot * (p->stacked ? 0.72 : 0.78) / (p->stacked ? 1 : bar_of));
        if (bw > (int32_t)slot - gap) bw = (int32_t)slot - gap;
        if (bw < 1) bw = 1;
        const int32_t radius = OS7 ? 0 : (bw / 4 < tn_px(tn, 3) ? bw / 4 : tn_px(tn, 3));
        for (int i = 0; i < s->n; i++) {
            if (isnan(s->v[i])) continue;
            const int32_t cx = plot_x(p, s, i);
            const int32_t x1 = p->stacked ? cx - bw / 2 : cx - (bw * bar_of) / 2 + bar_at * bw + (bar_of > 1 ? 1 : 0);
            const int32_t x2 = x1 + bw - 1 - (bar_of > 1 && !p->stacked ? 1 : 0);
            double from = 0, to = s->v[i];
            if (p->stacked && p->stack && i < p->stack_cap) {
                float *under = s->v[i] >= 0 ? &p->stack[i] : &p->stack[p->stack_cap + i];
                from = *under;
                to = *under + s->v[i];
                *under = (float)to;
            }
            int32_t ya = plot_y(p, a, from), yb = plot_y(p, a, to);
            if (!p->stacked) ya = zero;
            int32_t top = ya < yb ? ya : yb, bottom = ya < yb ? yb : ya;
            if (p->stacked && from != 0) { if (to >= 0) bottom -= tn_px(tn, 1) > 0 ? tn_px(tn, 1) : 1; else top += 1; }   /* a hair between stacked parts */
            if (bottom - top < 1) bottom = top + 1;
            if (PLOT_OUTSIDE(x1, x2)) continue;
            if (s->hollow) {
                lv_draw_rect_dsc_t d;
                lv_draw_rect_dsc_init(&d);
                d.bg_opa = LV_OPA_TRANSP;
                d.border_color = s->color;
                d.border_width = tn_px(tn, 2) > 1 ? tn_px(tn, 2) : 1;
                lv_area_t r = {x1, top, x2, bottom};
                lv_draw_rect(layer, &d, &r);
            } else {
                plot_rect(layer, s->color, LV_OPA_COVER, p->stacked ? 0 : radius, x1, top, x2, bottom);
            }
        }
        return;
    }
    /* The band of each point's range, behind its line. */
    if (s->band && s->lo && s->hi) {
        int prev = -1;
        for (int i = 0; i < s->n; i++) {
            if (isnan(s->lo[i]) || isnan(s->hi[i])) { prev = -1; continue; }
            if (prev >= 0) {
                if (t->ink && !t->colour && tn->glass == TN_GLASS_INK2) {
                    lv_draw_line_dsc_t d;
                    lv_draw_line_dsc_init(&d);
                    d.color = s->color; d.width = 1;
                    float ph = 0;
                    plot_stroke(layer, &d, plot_x(p, s, prev), plot_y(p, a, s->hi[prev]), plot_x(p, s, i), plot_y(p, a, s->hi[i]), tn_px(tn, 2), &ph);
                    ph = 0;
                    plot_stroke(layer, &d, plot_x(p, s, prev), plot_y(p, a, s->lo[prev]), plot_x(p, s, i), plot_y(p, a, s->lo[i]), tn_px(tn, 2), &ph);
                } else if (!PLOT_OUTSIDE(plot_x(p, s, prev), plot_x(p, s, i))) {
                    const bool last = i + 1 >= s->n || isnan(s->lo[i + 1]) || isnan(s->hi[i + 1]);
                    plot_quad(layer, t->ink && !t->colour ? t->line : s->color, t->ink && !t->colour ? LV_OPA_COVER : s->fill_opa,
                              plot_x(p, s, prev), plot_y(p, a, s->hi[prev]), plot_y(p, a, s->lo[prev]),
                              plot_x(p, s, i), plot_y(p, a, s->hi[i]), plot_y(p, a, s->lo[i]), last);
                }
            }
            prev = i;
        }
    }
    const int32_t width = p->axes ? (OS7 ? 2 * t->unit : tn_px(tn, 2) > 2 ? tn_px(tn, 2) : 2)
                                  : (OS7 ? 2 * t->unit : tn_px(tn, 3));
    /* An area, or a step's own ground, down to zero or the foot. */
    /* With a band there is no ground under the line: the two would read as one
     * pale mass. Grey paper has one grey to fill with, and a dashed series is
     * its outline alone. */
    const bool fills = (s->kind == PLOT_AREA || s->kind == PLOT_STEP) && !(tn->glass == TN_GLASS_INK2 || OS7) &&
                       !(s->band && s->lo) && !(t->ink && !t->colour && s->dash);
    const lv_color_t ground = t->ink && !t->colour ? t->line : s->color;
    const lv_opa_t ground_opa = t->ink && !t->colour ? LV_OPA_COVER
                                : s->kind == PLOT_STEP ? s->fill_opa * 3 / 4 : s->fill_opa;
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = s->color;
    d.width = width;
    d.round_start = d.round_end = !OS7 && !t->ink;
    float phase = 0;
    const int32_t dash = s->dash ? tn_px(tn, 5) : 0;
    int prev = -1;
    for (int i = 0; i < s->n; i++) {
        if (isnan(s->v[i])) {
            /* A point alone between two gaps is a dot, or it would not be seen. */
            if (prev >= 0 && (prev == 0 || isnan(s->v[prev - 1])) && s->kind != PLOT_STEP)
                plot_dot(layer, s->color, s->color, plot_x(p, s, prev), plot_y(p, a, s->v[prev]), width, 0);
            prev = -1;
            phase = 0;
            continue;
        }
        const int32_t x1 = plot_x(p, s, i), y1 = plot_y(p, a, s->v[i]);
        if (prev >= 0) {
            const int32_t x0 = plot_x(p, s, prev), y0 = plot_y(p, a, s->v[prev]);
            if (!dash && PLOT_OUTSIDE(x0, x1)) { prev = i; continue; }   /* a dash's phase runs on from each piece, so a dashed line is drawn whole */
            if (s->kind == PLOT_STEP) {
                if (fills && y0 < zero) plot_rect(layer, ground, ground_opa, 0, x0, y0, x1 - 1, zero);
                plot_stroke(layer, &d, x0, y0, x1, y0, dash, &phase);
                if (y1 != y0) plot_stroke(layer, &d, x1, y0, x1, y1, dash, &phase);
            } else {
                if (fills) plot_quad(layer, ground, ground_opa, x0, y0, zero, x1, y1, zero, i + 1 >= s->n || isnan(s->v[i + 1]));
                plot_stroke(layer, &d, x0, y0, x1, y1, dash, &phase);
            }
        }
        prev = i;
    }
    if (prev >= 0 && (prev == 0 || isnan(s->v[prev - 1])) && s->kind != PLOT_STEP)
        plot_dot(layer, s->color, s->color, plot_x(p, s, prev), plot_y(p, a, s->v[prev]), width, 0);
    /* A step's last value holds to the right edge when it has no time of its own. */
    if (s->kind == PLOT_STEP && prev >= 0 && !p->timed) {
        const int32_t x0 = plot_x(p, s, prev), y0 = plot_y(p, a, s->v[prev]);
        if (x0 < p->area.x2) plot_stroke(layer, &d, x0, y0, p->area.x2, y0, dash, &phase);
    }
#undef PLOT_OUTSIDE
}

/* The finger's reading: a line where it is, a dot on each series, and what
 * they were then. Drawn into `layer`; with none it is only measured. Its
 * rectangle goes in `out`, false when there is nothing to show. A step of the
 * finger draws again only the rectangle it was in and the one it comes to, not
 * the whole graph: on the reTerminal D1001 a step drew the whole graph, 65 ms. */
static bool plot_reading(plot_t *p, lv_layer_t *layer, const plot_pen_t *pen_in, lv_area_t *out)
{
    tn_t *tn = p->tn;
    const tn_theme_t *t = &tn->theme;
    lv_obj_t *obj = p->obj;
    const plot_pen_t pen = *pen_in;
    const lv_area_t area = p->area, box = p->box;
    const int32_t line_h = pen.font->line_height;
    lv_area_t seen = {0};
    bool any = false;
#define READ_ADD(X1, Y1, X2, Y2) do { const lv_area_t r_ = {(X1), (Y1), (X2), (Y2)}; \
        if (!any) seen = r_; else { seen.x1 = LV_MIN(seen.x1, r_.x1); seen.y1 = LV_MIN(seen.y1, r_.y1); \
        seen.x2 = LV_MAX(seen.x2, r_.x2); seen.y2 = LV_MAX(seen.y2, r_.y2); } any = true; } while (0)
    if (!p->down) return false;
    int32_t fx = p->fx < area.x1 ? area.x1 : p->fx > area.x2 ? area.x2 : p->fx;
    const plot_series_t *lead = NULL;
    for (int k = 0; k < p->count && !lead; k++) if (p->s[k].n) lead = &p->s[k];
    if (!lead) return false;
    const int at = plot_nearest(p, lead, fx);
    fx = plot_x(p, lead, at);   /* on the point, not between two */
    {
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        d.color = pen.ink;
        d.opa = LV_OPA_50;
        d.width = tn_px(tn, 1) > 1 ? tn_px(tn, 1) : 1;
        d.p1.x = fx; d.p1.y = area.y1; d.p2.x = fx; d.p2.y = area.y2;
        if (layer) lv_draw_line(layer, &d);
        READ_ADD(fx - d.width - 1, area.y1 - 1, fx + d.width + 1, area.y2 + 1);
    }
    const lv_color_t ground = !layer ? pen.ink : lv_obj_get_style_bg_opa(lv_obj_get_parent(obj), 0) ? lv_obj_get_style_bg_color(lv_obj_get_parent(obj), 0) : t->card;
    char when[40], value[PLOT_MAX][32];
    plot_when(p, lead, at, when, sizeof when);
    int rows = when[0] ? 1 : 0, shown[PLOT_MAX];
    int32_t wide = when[0] ? plot_width_of(when, pen.font) : 0;
    const int32_t dot = tn_px(tn, 4) > 2 ? tn_px(tn, 4) : 2, mark = tn_px(tn, 10);
    int many = 0;
    for (int k = 0; k < p->count; k++) many += p->s[k].n > 0;
    for (int k = 0; k < p->count; k++) {
        const plot_series_t *s = &p->s[k];
        shown[k] = -1;
        if (s->n == 0) continue;
        const int i = p->timed ? plot_nearest(p, s, fx) : (s == lead ? at : plot_nearest(p, s, fx));
        if (isnan(s->v[i])) { snprintf(value[k], sizeof value[k], "%s", "\xE2\x80\x93"); }
        else {
            plot_format(value[k], sizeof value[k], s->v[i], s->precision, s->unit, s->binary);
            double top = s->v[i];
            if (p->stacked && s->kind == PLOT_BARS) {   /* a stacked part's dot sits at its top */
                top = 0;
                for (int j = 0; j <= k; j++)
                    if (p->s[j].kind == PLOT_BARS && i < p->s[j].n && !isnan(p->s[j].v[i]) && (p->s[j].v[i] >= 0) == (s->v[i] >= 0)) top += p->s[j].v[i];
            }
            const int32_t ring = tn_px(tn, 2) > 1 ? tn_px(tn, 2) : 1, dx = plot_x(p, s, i), dy = plot_y(p, s->right, top);
            if (layer) plot_dot(layer, s->color, ground, dx, dy, dot, ring);
            READ_ADD(dx - dot - ring - 1, dy - dot - ring - 1, dx + dot + ring + 1, dy + dot + ring + 1);
        }
        shown[k] = i;
        const int32_t w = plot_width_of(value[k], pen.font) + (many > 1 ? mark + tn_px(tn, 6) : 0);
        if (w > wide) wide = w;
        rows++;
    }
    if (rows == 0) { if (any) *out = seen; return any; }
    /* The label: the ink's colour, with the card's for its words, beside the line. */
    const int32_t pad = tn_px(tn, 8), lh = line_h, bw = wide + 2 * pad, bh = rows * lh + pad;
    int32_t bx = fx + tn_px(tn, 10);
    if (bx + bw > box.x2) bx = fx - tn_px(tn, 10) - bw;
    if (bx < box.x1) bx = box.x1;
    const int32_t by = area.y1;
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.bg_color = pen.ink;
    r.bg_opa = LV_OPA_COVER;
    r.radius = OS7 ? 0 : tn_px(tn, 8);
    lv_area_t ra = {bx, by, bx + bw - 1, by + bh - 1};
    READ_ADD(ra.x1 - 1, ra.y1 - 1, ra.x2 + 1, ra.y2 + 1);
    *out = seen;
    if (!layer) return true;
    lv_draw_rect(layer, &r, &ra);
    int32_t y = by + pad / 2 + lh / 2;
    if (when[0]) { plot_word(p, layer, when, pen.font, ground, LV_OPA_80, bx + pad, y, -1); y += lh; }
    for (int k = 0; k < p->count; k++) {
        if (shown[k] < 0) continue;
        int32_t x = bx + pad;
        if (many > 1) {
            plot_rect(layer, p->s[k].color, LV_OPA_COVER, OS7 ? 0 : LV_RADIUS_CIRCLE, x, y - mark / 2, x + mark - 1, y - mark / 2 + mark - 1);
            x += mark + tn_px(tn, 6);
        }
        plot_word(p, layer, value[k], pen.font, ground, LV_OPA_COVER, x, y, -1);
        y += lh;
    }
    return true;
#undef READ_ADD
}

static void plot_draw(lv_event_t *e)
{
    plot_t *p = lv_event_get_user_data(e);
    tn_t *tn = p->tn;
    const tn_theme_t *t = &tn->theme;
    lv_obj_t *obj = lv_event_get_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    p->texts = 0;
    p->read_shown = false;   /* until the reading is drawn again below */
    lv_area_t box;
    lv_obj_get_content_coords(obj, &box);
    const int32_t W = lv_area_get_width(&box), H = lv_area_get_height(&box);
    if (W < 8 || H < 8) return;
    bool any = false;
    for (int k = 0; k < p->count; k++) any |= p->s[k].n > 0;
    if (!any) return;
    plot_pen_t pen = {.tn = tn, .layer = layer,
                      .font = p->own_font ? lv_obj_get_style_text_font(obj, 0) : tn_font(tn, TN_TYPE_CAPTION),
                      .ink = lv_obj_get_style_text_color(obj, 0), .muted = MUTED_OPA};
    const int32_t line_h = pen.font->line_height, gap = tn_px(tn, 8);

    /* What fits: a small tile keeps the lines and lets the words go. */
    const bool times = p->axes && p->timed && H >= line_h * 5;
    const bool scale = p->axes && W >= line_h * 7 && H >= line_h * 3;
    int labelled = 0;
    for (int k = 0; k < p->count; k++) labelled += p->s[k].label[0] || (p->s[k].average && p->s[k].has_mean);
    const bool legend = p->legend && labelled > 0 && H >= line_h * 4;

    lv_area_t area = box;
    if (legend) area.y1 += line_h + gap;
    if (scale) area.y1 += line_h / 2;   /* the top figure stands over the top line */       /* the top figure stands over the top line */
    if (times) area.y2 -= line_h + gap / 2;
    else if (scale) area.y2 -= line_h / 2;
    const int32_t h = area.y2 - area.y1;
    if (h < 4) return;

    plot_scale(p, 0, h, line_h, 0);
    plot_scale(p, 1, h, line_h, p->ax[0].used && p->axes ? p->ax[0].ticks : 0);   /* on the left's lines, when there is a left */
    const int first = p->ax[0].used ? 0 : 1;   /* the scale the grid and the base follow */

    /* The scales' figures, and the room they take. */
    char tick[2][8][24];
    int32_t widest[2] = {0, 0};
    for (int a = 0; a < 2 && scale; a++) {
        const plot_axis_t *x = &p->ax[a];
        if (!x->used || x->ticks > 7) continue;
        const char *unit = x->unit ? x->unit : "";
        const bool short_unit = unit[0] && !plot_spaced(unit) && unit[0] != ' ';   /* a sign ("°", "%") goes with every figure */
        for (int i = 0; i <= x->ticks && i < 8; i++) {
            const double v = x->tlo + i * x->step;
            if (x->binary) snprintf(tick[a][i], sizeof tick[a][i], "%s", i ? "on" : "off");
            else {
                format_number(tick[a][i], sizeof tick[a][i], fabs(v) < x->step * 1e-6 ? 0 : v, x->dec);
                /* A short unit goes with every figure; a long one only with the top. */
                if (unit[0] && (short_unit || i == x->ticks))
                    snprintf(tick[a][i] + strlen(tick[a][i]), sizeof tick[a][i] - strlen(tick[a][i]), "%s%s", short_unit ? "" : " ", unit);
            }
            const int32_t w = plot_width_of(tick[a][i], pen.font);
            if (w > widest[a]) widest[a] = w;
        }
    }
    if (scale && widest[0]) area.x1 += widest[0] + gap;
    if (scale && widest[1]) area.x2 -= widest[1] + gap;
    /* "range": the highest and lowest written at the right, as the older graph does. */
    char high[32] = "", low[32] = "";
    if (p->range && !scale) {
        double lo = INFINITY, hi = -INFINITY;
        for (int k = 0; k < p->count; k++)
            for (int i = 0; i < p->s[k].n; i++) {
                if (isnan(p->s[k].v[i])) continue;
                if (p->s[k].v[i] < lo) lo = p->s[k].v[i];
                if (p->s[k].v[i] > hi) hi = p->s[k].v[i];
            }
        if (lo <= hi) {
            plot_format(high, sizeof high, hi, p->precision, p->unit, false);
            plot_format(low, sizeof low, lo, p->precision, p->unit, false);
            const int32_t a = plot_width_of(high, pen.font), b = plot_width_of(low, pen.font);
            area.x2 -= (a > b ? a : b) + gap;
        }
    }
    /* Bars need half a bar of room at each end when they have no times. */
    if (area.x2 - area.x1 < 8) return;
    p->area = area;

    /* The grid, at the figures of the scale. */
    if (p->grid && p->ax[first].used) {
        const plot_axis_t *x = &p->ax[first];
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        d.color = t->ink && !t->colour ? t->line : OS7 ? t->text : t->line;
        d.width = 1;
        if (OS7 || tn->glass == TN_GLASS_INK2) { d.dash_width = 1; d.dash_gap = 2; }
        if (t->ink && t->colour) d.color = t->text, d.dash_width = 1, d.dash_gap = 3;
        for (int i = 0; i <= x->ticks && i < 8; i++) {
            const int32_t y = plot_y(p, first, x->tlo + i * x->step);
            d.p1.x = area.x1; d.p1.y = y; d.p2.x = area.x2; d.p2.y = y;
            lv_draw_line(layer, &d);
        }
    }

    /* The series: what is filled first, then bars, then lines over them. */
    if (p->stacked && p->stack) memset(p->stack, 0, (size_t)p->stack_cap * 2 * sizeof *p->stack);
    int bar_of = 0;
    for (int k = 0; k < p->count; k++) bar_of += p->s[k].kind == PLOT_BARS;
    int bar_at = 0;
    for (int k = 0; k < p->count; k++)   /* bars in order, so the first stands at the foot of a stack */
        if (p->s[k].kind == PLOT_BARS) plot_series_draw(p, &pen, &p->s[k], k, bar_at++, bar_of);
    for (int k = p->count - 1; k >= 0; k--)   /* lines last first, so the first is on top */
        if (p->s[k].kind != PLOT_BARS) plot_series_draw(p, &pen, &p->s[k], k, 0, 1);

    /* The base: a line under it to stand on, at zero when zero is in sight. */
    if (p->base && p->ax[first].used) {
        const int a = first;
        const int32_t y = plot_y(p, a, p->ax[a].lo < 0 && p->ax[a].hi > 0 ? 0 : p->ax[a].lo);
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        d.color = t->text;
        d.width = tn_px(tn, 2) > 1 ? tn_px(tn, 2) : 1;
        d.p1.x = area.x1; d.p1.y = y; d.p2.x = area.x2; d.p2.y = y;
        lv_draw_line(layer, &d);
    }

    /* The mean of each that asks, faint and dashed. */
    for (int k = 0; k < p->count; k++) {
        const plot_series_t *s = &p->s[k];
        if (!s->average || !s->has_mean) continue;
        const int32_t y = plot_y(p, s->right, s->mean);
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        d.color = s->color;
        d.opa = t->ink ? LV_OPA_COVER : LV_OPA_70;
        d.width = tn_px(tn, 1) > 1 ? tn_px(tn, 1) : 1;
        d.dash_width = tn_px(tn, 4);
        d.dash_gap = tn_px(tn, 4);
        d.p1.x = area.x1; d.p1.y = y; d.p2.x = area.x2; d.p2.y = y;
        lv_draw_line(layer, &d);
        if (!legend) {   /* no legend to carry it: its figure at the end of its line */
            char word[40];
            plot_format(word, sizeof word, s->mean, s->precision, s->unit, s->binary);
            char line[48];
            snprintf(line, sizeof line, "avg %s", word);
            const int32_t lw = plot_width_of(line, pen.font), pad = tn_px(tn, 6);
            plot_rect(layer, s->color, LV_OPA_COVER, OS7 ? 0 : line_h, area.x2 - lw - 2 * pad, y - line_h / 2, area.x2, y + line_h / 2);
            plot_word(p, layer, line, pen.font, t->ink && !t->colour ? t->card : tn_color_on(s->color), LV_OPA_COVER, area.x2 - pad, y, 1);
        }
    }

    /* The scales. */
    for (int a = 0; a < 2 && scale; a++) {
        const plot_axis_t *x = &p->ax[a];
        if (!x->used || !widest[a] || x->ticks > 7) continue;
        for (int i = 0; i <= x->ticks && i < 8; i++) {
            const int32_t y = plot_y(p, a, x->tlo + i * x->step);
            plot_word(p, layer, tick[a][i], pen.font, pen.ink, pen.muted, a == 0 ? area.x1 - gap : area.x2 + gap, y, a == 0 ? 1 : -1);
        }
    }
    if (high[0]) {
        plot_word(p, layer, high, pen.font, pen.ink, pen.muted, box.x2, area.y1 + line_h / 2, 1);
        plot_word(p, layer, low, pen.font, pen.ink, pen.muted, box.x2, area.y2 - line_h / 2, 1);
    }
    if (times) plot_times(p, &pen, area.y2 + gap / 2 + line_h / 2 + tn_px(tn, 2));

    /* The legend: a mark and a name for each, and the mean of those that ask. */
    if (legend) {
        int32_t x = box.x1;
        const int32_t y = box.y1 + line_h / 2, sw = tn_px(tn, 14);
        for (int k = 0; k < p->count; k++) {
            const plot_series_t *s = &p->s[k];
            char mean[40] = "";
            if (s->average && s->has_mean) {
                char word[32];
                plot_format(word, sizeof word, s->mean, s->precision, s->unit, s->binary);
                snprintf(mean, sizeof mean, "avg %s", word);
            }
            if (!s->label[0] && !mean[0]) continue;
            const int32_t lw = plot_width_of(s->label, pen.font), mw = mean[0] ? plot_width_of(mean, pen.font) : 0;
            const int32_t need = sw + tn_px(tn, 6) + lw + (mw ? tn_px(tn, 6) + mw : 0);
            if (x + need > box.x2 + 1) break;
            plot_swatch(p, layer, s, x, y, sw);
            x += sw + tn_px(tn, 6);
            if (s->label[0]) { plot_word(p, layer, s->label, pen.font, pen.ink, LV_OPA_COVER, x, y, -1); x += lw + tn_px(tn, 6); }
            if (mw) { plot_word(p, layer, mean, pen.font, pen.ink, pen.muted, x, y, -1); x += mw; }
            x += tn_px(tn, 16);
        }
    }

    /* A finger on it: what it reads, and where that lies, for the next step to draw again only there. */
    p->box = box;
    p->font = pen.font;
    p->ink = pen.ink;
    p->read_shown = plot_reading(p, layer, &pen, &p->reading);
}

/* ---- the finger ---- */

/* The finger moved, came or went: the reading is drawn again where it was and
 * where it goes, and the graph under it only there. Before the graph is first
 * drawn nothing is known of where things lie, and all of it is drawn. */
static void plot_reading_moved(plot_t *p)
{
    if (!p->font) { lv_obj_invalidate(p->obj); return; }
    if (p->read_shown) lv_obj_invalidate_area(p->obj, &p->reading);
    tn_t *tn = p->tn;
    const plot_pen_t pen = {.tn = tn, .layer = NULL, .font = p->font, .ink = p->ink, .muted = MUTED_OPA};
    lv_area_t next;
    if (p->down && plot_reading(p, NULL, &pen, &next)) lv_obj_invalidate_area(p->obj, &next);
}

static void plot_touch(lv_event_t *e)
{
    plot_t *p = lv_event_get_user_data(e);
    const lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_active();
    if (code == LV_EVENT_CLICKED || code == LV_EVENT_LONG_PRESSED || code == LV_EVENT_SHORT_CLICKED ||
        code == LV_EVENT_LONG_PRESSED_REPEAT || code == LV_EVENT_SINGLE_CLICKED) {
        /* A finger that read along the graph has not tapped what it stands in. */
        if (p->moved) { lv_event_stop_bubbling(e); lv_event_stop_processing(e); }
        return;
    }
    if (code == LV_EVENT_GESTURE) {   /* up or down is the page's; across is the finger's reading */
        const lv_dir_t dir = indev ? lv_indev_get_gesture_dir(indev) : LV_DIR_NONE;
        lv_event_stop_bubbling(e);   /* it would otherwise climb to the page, which turns on it */
        if (dir == LV_DIR_TOP || dir == LV_DIR_BOTTOM) lv_obj_send_event(lv_obj_get_screen(p->obj), LV_EVENT_GESTURE, lv_event_get_param(e));
        return;
    }
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        if (p->down) { p->down = false; plot_reading_moved(p); }
        return;
    }
    if (!indev) return;
    lv_point_t at;
    lv_indev_get_point(indev, &at);
    if (code == LV_EVENT_PRESSED) { p->press_x = at.x; p->press_y = at.y; p->moved = false; }
    else if (abs(at.x - p->press_x) > tn_touch_reach(p->tn, tn_px(p->tn, 8))) p->moved = true;
    if (p->down && p->fx == at.x) return;
    p->down = true;
    p->fx = at.x;
    plot_reading_moved(p);
}

/* ---- building it ---- */

static plot_kind_t plot_kind_named(const char *s, plot_kind_t fallback)
{
    if (!s) return fallback;
    if (strcmp(s, "bars") == 0) return PLOT_BARS;
    if (strcmp(s, "area") == 0) return PLOT_AREA;
    if (strcmp(s, "step") == 0) return PLOT_STEP;
    if (strcmp(s, "line") == 0) return PLOT_LINE;
    return fallback;
}

/* A series' look when the scene leaves it to the renderer: the accent first,
 * then colours that are told apart on a dark glass and a light one. Paper has
 * its greys and dashes; the old Macintosh its ink alone. */
static void plot_look(tn_t *tn, plot_series_t *s, int k, int bars_before)
{
    const tn_theme_t *t = &tn->theme;
    static const uint32_t LIT[] = {0x4C8DF6, 0x34B67A, 0xA874F0, 0xEC6A8C, 0x2DB3CF, 0xE3B23C};
    static const uint32_t SIX[] = {0x0000FF, 0x00A000, 0x000000, 0xFF0000, 0x0000FF};
    s->fill_opa = 64;
    if (t->ink && !t->colour) {
        /* Grey paper: ink, then dashed ink, then grey, then dashed grey. */
        const int i = s->kind == PLOT_BARS ? bars_before : k;
        if (s->kind == PLOT_BARS) {
            s->color = tn->glass == TN_GLASS_INK2 ? t->text : (i % 3 == 0 ? t->text : i % 3 == 1 ? t->muted : t->line);
            s->hollow = tn->glass == TN_GLASS_INK2 && i % 2 == 1;
        } else {
            s->color = tn->glass == TN_GLASS_INK2 || i % 4 < 2 ? t->text : t->muted;
            s->dash = i % 2;
        }
        return;
    }
    if (OS7) {
        s->color = t->text;
        if (s->kind == PLOT_BARS) s->hollow = bars_before % 2 == 1;
        else s->dash = k % 2;
        return;
    }
    if (k == 0) s->color = t->accent;
    else if (t->colour) s->color = lv_color_hex(SIX[(k - 1) % (sizeof SIX / sizeof *SIX)]);
    else s->color = lv_color_hex(LIT[(k - 1) % (sizeof LIT / sizeof *LIT)]);
}

static plot_series_t *plot_add(plot_t *p, const cJSON *spec, const char *key, plot_kind_t kind)
{
    if (p->count >= PLOT_MAX || !key || !key[0]) return NULL;
    plot_series_t *s = &p->s[p->count++];
    snprintf(s->key, sizeof s->key, "%s", key);
    s->kind = plot_kind_named(tn_str(spec, "kind", NULL), kind);
    s->precision = (int)tn_num(spec, "precision", p->precision);
    snprintf(s->unit, sizeof s->unit, "%s", tn_str(spec, "unit", p->unit));
    snprintf(s->label, sizeof s->label, "%s", tn_str(spec, "label", ""));
    s->right = strcmp(tn_str(spec, "axis", "left"), "right") == 0;
    s->band = tn_flag(spec, "band", false);
    s->average = tn_flag(spec, "average", false);
    return s;
}

static lv_obj_t *build_plot(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const tn_theme_t *t = &tn->theme;
    plot_t *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->tn = tn;
    p->precision = (int)tn_num(node, "precision", -1);
    snprintf(p->unit, sizeof p->unit, "%s", tn_str(node, "unit", ""));
    const cJSON *list = cJSON_GetObjectItemCaseSensitive(node, "series");
    const bool listed = cJSON_IsArray(list);
    const plot_kind_t kind = plot_kind_named(tn_str(node, "kind", NULL), PLOT_LINE);
    if (listed) {
        const cJSON *spec;
        cJSON_ArrayForEach(spec, list) plot_add(p, spec, tn_str(spec, "history", NULL), kind);
    } else {
        /* The older keys: "history2" behind, in a quieter colour, then "history". */
        const char *second = tn_str(node, "history2", NULL);
        plot_series_t *behind = plot_add(p, node, second, kind);
        if (behind) behind->label[0] = 0, behind->band = behind->average = false;
        plot_series_t *main = plot_add(p, node, tn_str(node, "history", tn_str(node, "bind", "")), kind);
        if (main) main->label[0] = 0;
        if (behind && main) { plot_series_t keep = *behind; *behind = *main; *main = keep; }   /* the main one is first, for its colour */
        (void)main;
    }
    p->axes = tn_flag(node, "axes", listed);
    p->grid = tn_flag(node, "grid", p->axes);
    p->legend = tn_flag(node, "legend", p->count >= 2 && listed);
    p->stacked = tn_flag(node, "stacked", false);
    p->base = tn_flag(node, "base", false);
    p->range = tn_flag(node, "range", false);
    p->scrub = tn_flag(node, "scrub", listed) && !t->ink;   /* paper has no touch to read with, and nothing moves on it */
    p->own_font = cJSON_GetObjectItemCaseSensitive(node, "font") || cJSON_GetObjectItemCaseSensitive(node, "font_size");
    /* Colours: the scene's, or the renderer's set. Grey paper and the old
     * Macintosh keep their own, so that series stay apart in ink. */
    int bars = 0;
    for (int k = 0; k < p->count; k++) {
        plot_series_t *s = &p->s[k];
        plot_look(tn, s, k, bars);
        if (s->kind == PLOT_BARS) bars++;
    }
    if (!listed && p->count == 2) {   /* the older second series: behind, and quieter, but seen (the line colour is lost on a card) */
        p->s[1].color = t->muted;
        p->s[1].dash = 0;
        p->s[1].hollow = false;
    }
    lv_obj_t *o = box(parent);
    p->obj = o;
    lv_obj_set_size(o, lv_pct(100), lv_pct(100));
    lv_obj_set_flex_grow(o, 1);   /* in a card it takes the room the card has left */
    if (listed && !(t->ink && !t->colour) && !OS7) {
        const cJSON *spec;
        int k = 0;
        cJSON_ArrayForEach(spec, list) {
            if (k >= p->count) break;
            const char *key = tn_str(spec, "history", NULL);
            if (!key || !key[0]) continue;
            plot_series_t *s = &p->s[k++];
            const char *c = tn_str(spec, "colour", tn_str(spec, "color", NULL));
            if (!c) continue;
            if (c[0] == '@') {   /* a colour held as a value, followed as it changes */
                snprintf(s->tint, sizeof s->tint, "%s", c + 1);
                char *dot = strchr(s->tint, '.');
                if (dot) { *dot = 0; snprintf(s->field, sizeof s->field, "%s", dot + 1); }
            } else if (!color_of(tn, spec, "colour", &s->color)) {
                color_of(tn, spec, "color", &s->color);
            }
        }
    }
    /* Drawn in one pass; the arrays it holds go with it (before the bindings, which point at it). */
    lv_obj_add_event_cb(o, plot_draw, LV_EVENT_DRAW_MAIN, p);
    lv_obj_add_event_cb(o, plot_gone, LV_EVENT_DELETE, p);
    if (p->scrub) {
        lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
        /* A drag across it is the finger's: no page turns under it, and no row scrolls. A pull up or down is left alone. */
        lv_obj_remove_flag(o, LV_OBJ_FLAG_GESTURE_BUBBLE | LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
        static const lv_event_code_t CODES[] = {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST,
                                                LV_EVENT_CLICKED, LV_EVENT_SHORT_CLICKED, LV_EVENT_SINGLE_CLICKED,
                                                LV_EVENT_LONG_PRESSED, LV_EVENT_LONG_PRESSED_REPEAT, LV_EVENT_GESTURE};
        for (size_t i = 0; i < sizeof CODES / sizeof *CODES; i++) lv_obj_add_event_cb(o, plot_touch, CODES[i], p);
    }
    for (int k = 0; k < p->count; k++) {
        plot_ref_t *r = calloc(1, sizeof *r);
        if (r) { r->p = p; r->i = k; tn_bind(tn, p->s[k].key, o, plot_apply, r); }
        if (p->s[k].tint[0]) {
            plot_ref_t *c = calloc(1, sizeof *c);
            if (c) { c->p = p; c->i = k; tn_bind(tn, p->s[k].tint, o, plot_tint, c); }
        }
    }
    return o;
}

/* A graph: the older chart for the older keys, drawn the way it always was;
 * the graph drawn by itself for the newer ones. */
static lv_obj_t *build_graph(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    static const char *NEWER[] = {"series", "axes", "grid", "legend", "scrub", "stacked"};
    bool newer = false;
    for (size_t i = 0; i < sizeof NEWER / sizeof *NEWER; i++) newer |= cJSON_GetObjectItemCaseSensitive(node, NEWER[i]) != NULL;
    const char *kind = tn_str(node, "kind", "line");
    newer |= strcmp(kind, "area") == 0 || strcmp(kind, "step") == 0;
    return newer ? build_plot(tn, parent, node) : graph_chart(tn, parent, node);
}

/* ---- a heat map: a year of days, each a square as dark as it was busy ----------
 *
 * Bound to a list of numbers, or a list of lists (weeks of days), which is
 * read column by column. Each cell takes one of five tones between "empty"
 * and "color" by its share of the largest. Drawn in one pass, not as hundreds
 * of objects. */
typedef struct {
    int32_t *v;
    int count, rows;
    int32_t max, gap, radius;
    lv_color_t lo, hi;
    bool ink;
} heat_t;

static void heat_draw(lv_event_t *e)
{
    heat_t *h = lv_event_get_user_data(e);
    lv_obj_t *obj = lv_event_get_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (!h->v || h->count == 0 || h->rows <= 0) return;
    lv_area_t box;
    lv_obj_get_coords(obj, &box);
    const int cols = (h->count + h->rows - 1) / h->rows;
    const int32_t by_w = (lv_area_get_width(&box) + h->gap) / cols - h->gap;
    const int32_t by_h = (lv_area_get_height(&box) + h->gap) / h->rows - h->gap;
    const int32_t cell = by_w < by_h ? by_w : by_h;
    if (cell < 1) return;
    /* The squares stand in the middle of the room they are given, whichever way it is too large for them. */
    const bool wide = by_w <= by_h;   /* the width is what limits it: the squares then run from one side of the room to the other, exactly */
    const float pitch = wide ? (float)(lv_area_get_width(&box) + h->gap) / (float)cols : (float)(cell + h->gap);
    const int32_t left = wide ? box.x1 : box.x1 + (lv_area_get_width(&box) - (cols * (cell + h->gap) - h->gap)) / 2;
    const int32_t top = box.y1 + (lv_area_get_height(&box) - (h->rows * (cell + h->gap) - h->gap)) / 2;
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.radius = h->radius < cell / 2 ? h->radius : cell / 2;
    dsc.bg_opa = LV_OPA_COVER;
    for (int i = 0; i < h->count; i++) {
        const int col = i / h->rows, row = i % h->rows;
        int level = 0;
        if (h->v[i] > 0 && h->max > 0) {
            /* By the root of its share: one very busy day would otherwise
             * leave every ordinary one in the palest tone. */
            level = 1 + (int)(sqrtf((float)h->v[i] / (float)h->max) * 3.999f);
            if (level > 4) level = 4;
        }
        /* Paper has three inks to tell a day by: none, some, a lot. */
        if (h->ink) dsc.bg_color = level == 0 ? lv_color_make(170, 170, 170) : level <= 2 ? lv_color_make(85, 85, 85) : lv_color_black();
        else dsc.bg_color = lv_color_mix(h->hi, h->lo, (uint8_t)(level * 255 / 4));
        lv_area_t a;
        a.x1 = left + (int32_t)((float)col * pitch + 0.5f);
        a.y1 = top + row * (cell + h->gap);
        a.x2 = a.x1 + cell - 1;
        a.y2 = a.y1 + cell - 1;
        lv_draw_rect(layer, &dsc, &a);
    }
}

static void heat_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    heat_t *h = b->state;
    int count = 0;
    const cJSON *item, *inner;
    cJSON_ArrayForEach(item, value) count += cJSON_IsArray(item) ? cJSON_GetArraySize(item) : 1;
    int32_t *v = realloc(h->v, (size_t)(count ? count : 1) * sizeof *v);
    if (!v) return;
    h->v = v;
    h->count = 0;
    h->max = 0;
    cJSON_ArrayForEach(item, value) {
        if (cJSON_IsArray(item)) {
            cJSON_ArrayForEach(inner, item) h->v[h->count++] = cJSON_IsNumber(inner) ? (int32_t)inner->valuedouble : 0;
        } else {
            h->v[h->count++] = cJSON_IsNumber(item) ? (int32_t)item->valuedouble : 0;
        }
    }
    for (int i = 0; i < h->count; i++) if (h->v[i] > h->max) h->max = h->v[i];
    lv_obj_invalidate(b->obj);
}

static void heat_gone(lv_event_t *e) { free(((heat_t *)lv_event_get_user_data(e))->v); }

static lv_obj_t *build_heatmap(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const tn_theme_t *t = &tn->theme;
    heat_t *h = calloc(1, sizeof *h);
    if (!h) return NULL;
    h->rows = (int)tn_num(node, "rows", 7);
    h->gap = tn_px(tn, (int32_t)tn_num(node, "gap", 2));
    h->radius = tn_px(tn, (int32_t)tn_num(node, "radius", 2));
    h->ink = t->ink;
    h->lo = t->ink ? t->card : t->line;
    h->hi = t->ink ? t->text : t->accent;
    color_of(tn, node, "empty", &h->lo);
    color_of(tn, node, "color", &h->hi);
    lv_obj_t *o = box(parent);
    lv_obj_set_size(o, lv_pct(100), lv_pct(100));
    lv_obj_set_flex_grow(o, 1);   /* in a card it takes the room the card has left, and no more */
    lv_obj_add_event_cb(o, heat_draw, LV_EVENT_DRAW_MAIN, h);
    lv_obj_add_event_cb(o, heat_gone, LV_EVENT_DELETE, h);
    tn_bind(tn, tn_str(node, "bind", ""), o, heat_apply, h);   /* the binding owns h */
    return o;
}

/* ---- a stepper: a number with a large key either side ----------------------- */

typedef struct {
    tn_t *tn;
    double value, min, max, step;
    int precision;
    char unit[12], key[40], action[48];
    lv_obj_t *label;
} stepper_t;

static void stepper_show(stepper_t *s)
{
    char number[32], line[48];
    format_number(number, sizeof number, s->value, s->precision);
    snprintf(line, sizeof line, "%s%s", number, s->unit);
    lv_label_set_text(s->label, line);
}

static void stepper_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    stepper_t *s = b->state;
    if (cJSON_IsNumber(value)) s->value = value->valuedouble;
    stepper_show(s);
}

static void stepper_move(stepper_t *s, double by)
{
    double v = s->value + by;
    if (v < s->min) v = s->min;
    if (v > s->max) v = s->max;
    if (v == s->value) return;
    char json[32];
    snprintf(json, sizeof json, "%.*f", s->precision < 0 ? 2 : s->precision, v);
    /* Shown at once; the host's next value confirms or corrects it. */
    if (s->key[0]) tn_set(s->tn, s->key, json);
    else { s->value = v; stepper_show(s); }
    tn_emit(s->tn, s->action, json);
}

static void stepper_less(lv_event_t *e) { stepper_t *s = lv_event_get_user_data(e); stepper_move(s, -s->step); }
static void stepper_more(lv_event_t *e) { stepper_t *s = lv_event_get_user_data(e); stepper_move(s, s->step); }

static lv_obj_t *build_stepper(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    stepper_t *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->tn = tn;
    s->min = tn_num(node, "min", 0);
    s->max = tn_num(node, "max", 100);
    s->step = tn_num(node, "step", 1);
    s->value = s->min;
    s->precision = (int)tn_num(node, "precision", s->step < 1 ? 1 : 0);
    snprintf(s->unit, sizeof s->unit, "%s", tn_str(node, "unit", ""));
    snprintf(s->key, sizeof s->key, "%s", tn_str(node, "bind", ""));
    snprintf(s->action, sizeof s->action, "%s", tn_str(node, "action", ""));
    const int32_t side = (int32_t)tn_num(node, "size", 64);
    lv_obj_t *row = flex(parent, true);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t *less = round_key(tn, row, "minus", side, "");
    s->label = text(tn, row, "", type_named(tn_str(node, "style", "title")), false);
    lv_obj_set_flex_grow(s->label, 1);
    lv_obj_set_style_text_align(s->label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *more = round_key(tn, row, "plus", side, "");
    if (less) lv_obj_add_event_cb(less, stepper_less, LV_EVENT_CLICKED, s);
    if (more) lv_obj_add_event_cb(more, stepper_more, LV_EVENT_CLICKED, s);
    stepper_show(s);
    tn_bind(tn, s->key, row, stepper_apply, s);   /* the binding owns s */
    return row;
}

/* ---- segments: a few choices side by side, one of them in force -------------- */

#define SEGMENTS_MAX 6
typedef struct {
    tn_t *tn;
    char key[40], action[48];
    int count;
    lv_obj_t *cell[SEGMENTS_MAX];
    const cJSON *value[SEGMENTS_MAX];
} segments_t;

static void segments_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    segments_t *s = b->state;
    for (int i = 0; i < s->count; i++) {
        if (cJSON_Compare(s->value[i], value, true)) lv_obj_add_state(s->cell[i], LV_STATE_CHECKED);
        else lv_obj_remove_state(s->cell[i], LV_STATE_CHECKED);
    }
}

static void segments_tap(lv_event_t *e)
{
    segments_t *s = lv_event_get_user_data(e);
    lv_obj_t *cell = lv_event_get_target_obj(e);
    for (int i = 0; i < s->count; i++) {
        if (s->cell[i] != cell) continue;
        char *json = cJSON_PrintUnformatted(s->value[i]);
        if (!json) return;
        if (s->key[0]) tn_set(s->tn, s->key, json);
        tn_emit(s->tn, s->action, json);
        free(json);
        return;
    }
}

static lv_obj_t *build_segments(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const tn_theme_t *t = &tn->theme;
    segments_t *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->tn = tn;
    snprintf(s->key, sizeof s->key, "%s", tn_str(node, "bind", ""));
    snprintf(s->action, sizeof s->action, "%s", tn_str(node, "action", ""));
    lv_obj_t *row = flex(parent, true);
    lv_obj_set_height(row, tn_px(tn, (int32_t)tn_num(node, "size", 56)));
    const int32_t edge = OS7 ? t->unit : tn_px(tn, 2);
    lv_obj_set_style_radius(row, OS7 ? 4 * t->unit : tn_px(tn, 12), 0);
    tn_round_cut(row, true);
    lv_obj_set_style_border_width(row, edge, 0);
    /* The outline after the cells: drawn before them, a filled cell covered it
     * at the rounded corners and the outline came out cut. */
    lv_obj_set_style_border_post(row, true, 0);
    lv_obj_set_style_border_color(row, t->ink || OS7 ? t->text : t->line, 0);
    lv_obj_set_style_bg_color(row, t->ink || OS7 ? t->card : t->line, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    const cJSON *option;
    cJSON_ArrayForEach(option, cJSON_GetObjectItemCaseSensitive(node, "options")) {
        if (s->count == SEGMENTS_MAX) break;
        const cJSON *value = cJSON_IsObject(option) ? cJSON_GetObjectItemCaseSensitive(option, "value") : option;
        const char *label = cJSON_IsObject(option) ? tn_str(option, "label", NULL) : cJSON_IsString(option) ? option->valuestring : NULL;
        const char *glyph = cJSON_IsObject(option) ? tn_str(option, "icon", NULL) : NULL;
        if (!value) continue;
        lv_obj_t *cell = box(row);
        lv_obj_set_height(cell, lv_pct(100));
        lv_obj_set_flex_grow(cell, 1);
        lv_obj_add_flag(cell, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_flex_flow(cell, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(cell, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(cell, tn_px(tn, 6), 0);
        lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(cell, t->ink || OS7 ? t->card : t->line, 0);
        lv_obj_set_style_text_color(cell, t->text, 0);
        lv_obj_set_style_bg_color(cell, t->ink || OS7 ? t->text : t->accent, LV_STATE_CHECKED);
        lv_obj_set_style_text_color(cell, t->ink || OS7 ? t->card : t->on_accent, LV_STATE_CHECKED);
        if (s->count > 0) {   /* a line between two cells */
            lv_obj_set_style_border_width(cell, edge, 0);
            lv_obj_set_style_border_side(cell, LV_BORDER_SIDE_LEFT, 0);
            lv_obj_set_style_border_color(cell, t->ink || OS7 ? t->text : t->page, 0);
        }
        if (glyph) icon(tn, cell, glyph, 22);
        if (label) text(tn, cell, label, TN_TYPE_STRONG, false);
        lv_obj_add_event_cb(cell, segments_tap, LV_EVENT_CLICKED, s);
        s->cell[s->count] = cell;
        s->value[s->count] = value;
        s->count++;
    }
    tn_bind(tn, s->key, row, segments_apply, s);   /* the binding owns s */
    return row;
}

/* ---- free drawing -----------------------------------------------------------
 *
 * A box is a place with a look of its own: a fill, a border, a radius, a
 * shadow. What stands in it is put where the scene says, in design pixels or
 * in shares of the box. With lines and arcs, and with the colour and the face
 * of any text given by the scene, a page need not look like either of the
 * built-in looks at all. */

/* A colour may be a value: "@cover.accent" is the "accent" of the value held
 * under "cover" (or "@key" a value that is itself a colour). It is read when
 * the node is built, and tint() below follows it as it changes. */
static bool hex_of(const cJSON *value, const char *field, lv_color_t *out)
{
    const cJSON *v = field && field[0] ? cJSON_GetObjectItemCaseSensitive(value, field) : value;
    return cJSON_IsString(v) && tn_hex(v->valuestring, out);
}

static bool color_of(tn_t *tn, const cJSON *node, const char *key, lv_color_t *out)
{
    const tn_theme_t *t = &tn->theme;
    const char *s = tn_str(node, key, NULL);
    if (t->ink) s = tn_str(cJSON_GetObjectItemCaseSensitive(node, "paper"), key, s);
    if (!s) return false;
    if (s[0] == '@') {
        return hex_of(tn_value(tn, s + 1), "", out);
    }
    if (s[0] == '#') return tn_hex(s, out);
    if (strcmp(s, "parchment") == 0) { *out = lv_color_hex(t->ink ? 0xffffff : 0xf7efde); return true; }
    if (strcmp(s, "ink") == 0) { *out = lv_color_hex(t->ink ? 0 : 0x281e15); return true; }
    static const char *NAMES[] = {"page", "card", "card_down", "text", "muted", "line", "accent", "on_accent"};
    const lv_color_t named[] = {t->page, t->card, t->card_down, t->text, t->muted, t->line, t->accent, t->on_accent};
    for (size_t i = 0; i < sizeof NAMES / sizeof *NAMES; i++)
        if (strcmp(s, NAMES[i]) == 0) { *out = named[i]; return true; }
    return false;
}

/* A length: a number is design pixels, "40%" a share of the box around it,
 * "content" as much as what it holds. */
static bool length_of(tn_t *tn, const cJSON *node, const char *key, int32_t *out)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(node, key);
    if (cJSON_IsNumber(v)) { *out = tn_px(tn, (int32_t)v->valuedouble); return true; }
    if (!cJSON_IsString(v)) return false;
    if (strcmp(v->valuestring, "content") == 0) { *out = LV_SIZE_CONTENT; return true; }
    if (strchr(v->valuestring, '%')) { *out = lv_pct(atoi(v->valuestring)); return true; }
    return false;
}

typedef struct { lv_obj_t *obj; tint_what_t what; lv_style_selector_t sel; char field[24]; lv_color_t from, to, now; bool has; } tint_t;

static void tint_put(tint_t *t, lv_color_t c)
{
    t->now = c;
    switch (t->what) {
    case TINT_FILL: lv_obj_set_style_bg_color(t->obj, c, t->sel); break;
    case TINT_FILL_TO: lv_obj_set_style_bg_grad_color(t->obj, c, t->sel); break;
    case TINT_BORDER: lv_obj_set_style_border_color(t->obj, c, t->sel); break;
    case TINT_TEXT: lv_obj_set_style_text_color(t->obj, c, t->sel); break;
    case TINT_SHADOW: lv_obj_set_style_shadow_color(t->obj, c, t->sel); break;
    case TINT_LINE: lv_obj_set_style_line_color(t->obj, c, t->sel); break;
    case TINT_ARC: lv_obj_set_style_arc_color(t->obj, c, t->sel); break;
    case TINT_TRACK: lv_obj_set_style_arc_color(t->obj, c, LV_PART_MAIN); break;
    }
}

static void tint_step(void *var, int32_t v)
{
    tint_t *t = var;
    tint_put(t, lv_color_mix(t->to, t->from, (uint8_t)v));
}

static void tint_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    tint_t *t = b->state;
    lv_color_t c;
    if (!hex_of(value, t->field, &c)) return;
    if (!tn->theme.motion || first || !t->has) { lv_anim_delete(t, tint_step); tint_put(t, c); t->has = true; return; }
    /* One colour fades into the next, as a new record's would. */
    t->from = t->now;
    t->to = c;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, t);
    lv_anim_set_exec_cb(&a, tint_step);
    lv_anim_set_values(&a, 0, 255);
    lv_anim_set_duration(&a, 600);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

static void tint_gone(lv_event_t *e) { lv_anim_delete(lv_event_get_user_data(e), tint_step); }

/* Follow a colour that is a value ("@key" or "@key.field"). */
static void tint(tn_t *tn, lv_obj_t *o, const cJSON *node, const char *key, tint_what_t what, lv_style_selector_t sel)
{
    const char *s = tn_str(node, key, NULL);
    if (!s || s[0] != '@') return;
    tint_t *t = calloc(1, sizeof *t);
    if (!t) return;
    char name[40];
    snprintf(name, sizeof name, "%s", s + 1);
    char *dot = strchr(name, '.');
    if (dot) { *dot = 0; snprintf(t->field, sizeof t->field, "%s", dot + 1); }
    t->obj = o;
    t->what = what;
    t->sel = sel;
    lv_obj_add_event_cb(o, tint_gone, LV_EVENT_DELETE, t);
    tn_bind(tn, name, o, tint_apply, t);
}

static void grad_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }

/* The look a scene gives a node, for one of its states. */
static void paint(tn_t *tn, lv_obj_t *o, const cJSON *style, lv_style_selector_t sel)
{
    lv_color_t c;
    tint(tn, o, style, "fill", TINT_FILL, sel);
    tint(tn, o, style, "fill_to", TINT_FILL_TO, sel);
    tint(tn, o, style, "border", TINT_BORDER, sel);
    tint(tn, o, style, "color", TINT_TEXT, sel);
    tint(tn, o, style, "shadow", TINT_SHADOW, sel);
    if (color_of(tn, style, "fill", &c)) {
        lv_obj_set_style_bg_color(o, c, sel);
        lv_obj_set_style_bg_opa(o, tn_opa(style, "fill_opa", 100), sel);
        lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_NONE, sel);
    }
    if (color_of(tn, style, "fill_to", &c)) {
        const char *grad = tn_str(style, "grad", "v");
        lv_color_t from = c;
        lv_grad_dsc_t *round = strcmp(grad, "radial") == 0 && color_of(tn, style, "fill", &from) ? calloc(1, sizeof *round) : NULL;
        if (round) {
            /* From the middle ("grad_at": [x%, y%] says where that is) out to the nearer side. */
            const lv_color_t stops[2] = {from, c};
            const cJSON *at = cJSON_GetObjectItemCaseSensitive(style, "grad_at");
            const bool placed = cJSON_IsArray(at) && cJSON_GetArraySize(at) == 2;
            const int32_t cx = placed ? (int32_t)cJSON_GetArrayItem(at, 0)->valuedouble : 50;
            const int32_t cy = placed ? (int32_t)cJSON_GetArrayItem(at, 1)->valuedouble : 50;
            lv_grad_init_stops(round, stops, NULL, NULL, 2);
            lv_grad_radial_init(round, lv_pct(cx), lv_pct(cy), lv_pct(cx + (int32_t)tn_num(style, "grad_size", 50)), lv_pct(cy), LV_GRAD_EXTEND_PAD);
            lv_obj_set_style_bg_grad(o, round, sel);
            lv_obj_add_event_cb(o, grad_gone, LV_EVENT_DELETE, round);
        } else {
            lv_obj_set_style_bg_grad_color(o, c, sel);
            lv_obj_set_style_bg_grad_dir(o, strcmp(grad, "h") == 0 ? LV_GRAD_DIR_HOR : LV_GRAD_DIR_VER, sel);
            /* "fill_to_opa": the colour thins or thickens along the way, from
             * "fill" at "fill_opa" to "fill_to" at this. One box shades a
             * picture where a stack of faint ones did, at a twelfth of the
             * drawing (a camera under twelve took 97 ms a frame to draw on an
             * ESP32-S3). */
            if (cJSON_GetObjectItemCaseSensitive(style, "fill_to_opa")) {
                lv_obj_set_style_bg_opa(o, LV_OPA_COVER, sel);
                lv_obj_set_style_bg_main_opa(o, tn_opa(style, "fill_opa", 100), sel);
                lv_obj_set_style_bg_grad_opa(o, tn_opa(style, "fill_to_opa", 100), sel);
            }
        }
    }
    if (color_of(tn, style, "glow", &c)) {
        /* Light around it, as from a lamp or a lit key. */
        lv_obj_set_style_shadow_color(o, c, sel);
        lv_obj_set_style_shadow_opa(o, tn_opa(style, "glow_opa", 70), sel);
        lv_obj_set_style_shadow_width(o, tn_px(tn, (int32_t)tn_num(style, "glow_size", 16)), sel);
        lv_obj_set_style_shadow_spread(o, tn_px(tn, (int32_t)tn_num(style, "glow_spread", 0)), sel);
        lv_obj_set_style_shadow_offset_x(o, 0, sel);
        lv_obj_set_style_shadow_offset_y(o, 0, sel);
    }
    if (color_of(tn, style, "border", &c)) {
        lv_obj_set_style_border_color(o, c, sel);
        lv_obj_set_style_border_width(o, tn_px(tn, (int32_t)tn_num(style, "border_width", 2)), sel);
        lv_obj_set_style_border_opa(o, tn_opa(style, "border_opa", 100), sel);
    }
    const cJSON *radius = cJSON_GetObjectItemCaseSensitive(style, "radius");
    if (cJSON_IsNumber(radius)) lv_obj_set_style_radius(o, tn_px(tn, (int32_t)radius->valuedouble), sel);
    else if (cJSON_IsString(radius)) lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, sel);
    if (color_of(tn, style, "color", &c)) lv_obj_set_style_text_color(o, c, sel);
    if (color_of(tn, style, "shadow", &c)) {
        /* A shadow thrown by x and y, hard unless it is given a blur. */
        lv_obj_set_style_shadow_color(o, c, sel);
        lv_obj_set_style_shadow_opa(o, tn_opa(style, "shadow_opa", 100), sel);
        lv_obj_set_style_shadow_width(o, tn_px(tn, (int32_t)tn_num(style, "shadow_blur", 0)), sel);
        lv_obj_set_style_shadow_offset_x(o, tn_px(tn, (int32_t)tn_num(style, "shadow_x", 0)), sel);
        lv_obj_set_style_shadow_offset_y(o, tn_px(tn, (int32_t)tn_num(style, "shadow_y", 4)), sel);
    }
    const cJSON *move = cJSON_GetObjectItemCaseSensitive(style, "move");   /* a key that goes down when pressed */
    if (cJSON_IsArray(move) && cJSON_GetArraySize(move) == 2) {
        lv_obj_set_style_translate_x(o, tn_px(tn, (int32_t)cJSON_GetArrayItem(move, 0)->valuedouble), sel);
        lv_obj_set_style_translate_y(o, tn_px(tn, (int32_t)cJSON_GetArrayItem(move, 1)->valuedouble), sel);
    }
}

/* The face, size and colour a scene gives the text of a node. */
static void typeset(tn_t *tn, lv_obj_t *o, const cJSON *node)
{
    if (cJSON_GetObjectItemCaseSensitive(node, "text_opa"))
        lv_obj_set_style_text_opa(o, tn_opa(node, "text_opa", 100), 0);
    const char *face = tn_str(node, "font", NULL);
    const cJSON *size = cJSON_GetObjectItemCaseSensitive(node, "font_size");
    if (face || cJSON_IsNumber(size) || tn_flag(node, "tabular", false))
        lv_obj_set_style_text_font(o, tn_font_text(tn, face ? face : "regular", cJSON_IsNumber(size) ? (int32_t)size->valuedouble : 19,
                                                  tn_flag(node, "tabular", false)), 0);
    const cJSON *space = cJSON_GetObjectItemCaseSensitive(node, "letter_space");
    if (cJSON_IsNumber(space)) lv_obj_set_style_text_letter_space(o, tn_px(tn, (int32_t)space->valuedouble), 0);
    lv_color_t c;
    if (color_of(tn, node, "color", &c)) lv_obj_set_style_text_color(o, c, 0);
    if (strcmp(tn_str(node, "type", ""), "box") != 0) tint(tn, o, node, "color", TINT_TEXT, 0);   /* a box's is followed by paint() */
}

/* Where a node stands in a free box. */
static void place(tn_t *tn, lv_obj_t *o, const cJSON *node)
{
    static const struct { const char *word; lv_align_t how; } ANCHORS[] = {
        {"top-left", LV_ALIGN_TOP_LEFT}, {"top", LV_ALIGN_TOP_MID}, {"top-right", LV_ALIGN_TOP_RIGHT},
        {"left", LV_ALIGN_LEFT_MID}, {"center", LV_ALIGN_CENTER}, {"right", LV_ALIGN_RIGHT_MID},
        {"bottom-left", LV_ALIGN_BOTTOM_LEFT}, {"bottom", LV_ALIGN_BOTTOM_MID}, {"bottom-right", LV_ALIGN_BOTTOM_RIGHT},
    };
    const char *type = tn_str(node, "type", "");
    int32_t v;
    if (length_of(tn, node, "w", &v)) lv_obj_set_width(o, v);
    else if (strcmp(type, "text") == 0 || (strcmp(type, "clock") == 0 && strcmp(tn_str(node, "style", ""), "text") == 0))
        lv_obj_set_width(o, LV_SIZE_CONTENT);   /* a text, and a clock that is only its time, as wide as it says */
    if (length_of(tn, node, "h", &v)) lv_obj_set_height(o, v);
    int32_t x = 0, y = 0;
    length_of(tn, node, "x", &x);
    length_of(tn, node, "y", &y);
    lv_align_t how = LV_ALIGN_TOP_LEFT;
    const char *anchor = tn_str(node, "anchor", NULL);
    for (size_t i = 0; anchor && i < sizeof ANCHORS / sizeof *ANCHORS; i++)
        if (strcmp(anchor, ANCHORS[i].word) == 0) how = ANCHORS[i].how;
    lv_obj_align(o, how, x, y);
}

/* Is a value "on", or the one a node names with "is"? */
static bool value_is(const cJSON *node, const cJSON *value)
{
    const cJSON *is = cJSON_GetObjectItemCaseSensitive(node, "is");
    if (!is) return truthy(value) || (cJSON_IsString(value) && strcmp(value->valuestring, "playing") == 0);
    return cJSON_Compare(is, value, true);
}

typedef struct { const cJSON *node; bool invert; } when_t;

static void when_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    const when_t *w = b->state;
    if (value_is(w->node, value) != w->invert) lv_obj_remove_flag(b->obj, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(b->obj, LV_OBJ_FLAG_HIDDEN);
}

/* "when": a key, and the node is there only while its value is on (or is the
 * node's "is"); "unless" is the other way round. */
static void shown_when(tn_t *tn, lv_obj_t *o, const cJSON *node)
{
    const char *key = tn_str(node, "when", NULL), *not_key = tn_str(node, "unless", NULL);
    if (!key && !not_key) return;
    when_t *w = calloc(1, sizeof *w);
    if (!w) return;
    w->node = node;
    w->invert = !key;
    tn_bind(tn, key ? key : not_key, o, when_apply, w);
}

/* ---- a live stack ------------------------------------------------------------------
 *
 * Several tiles in one place, of which one is seen: the first whose "while" key
 * is on (or equals its "is"). A tile with no "while" is always in the running,
 * so the last of them is what the place shows when nothing is going on. A
 * player while music plays, the printer while it prints, and a clock the rest
 * of the time. Nothing around the stack moves when it changes.
 *
 * When more than one tile is in the running, dots at the side say how many, and
 * a tap on them goes to the next. "peek": n shows child n whatever is going on,
 * for an editor. */
#define STACK_MAX 8
typedef struct live_stack {
    tn_t *tn;
    lv_obj_t *box, *dots;
    lv_obj_t *kid[STACK_MAX];
    const cJSON *node[STACK_MAX];
    bool live[STACK_MAX];
    int count, shown, turn, peek;
    /* "settle": seconds a tile stays once shown, so that values coming and going do not
     * make a glass of paper print again and again. A tap on the dots is not kept waiting. */
    uint32_t settle_ms, changed_at;
    lv_timer_t *later;
    bool at_once;
} live_stack_t;
typedef struct { live_stack_t *stack; int index; } stack_cond_t;

static void stack_fade(void *o, int32_t v) { lv_obj_set_style_opa(o, (lv_opa_t)v, 0); }

static void stack_pick(live_stack_t *k);

static void stack_later(lv_timer_t *timer)
{
    live_stack_t *k = lv_timer_get_user_data(timer);
    k->later = NULL;   /* it runs once and deletes itself */
    k->at_once = true;
    stack_pick(k);
    k->at_once = false;
}

static void stack_pick(live_stack_t *k)
{
    tn_t *tn = k->tn;
    if (k->settle_ms && !k->at_once && k->shown >= 0 && k->peek < 0) {
        const uint32_t since = lv_tick_elaps(k->changed_at);
        if (since < k->settle_ms) {
            if (!k->later) {
                k->later = lv_timer_create(stack_later, k->settle_ms - since, k);
                lv_timer_set_repeat_count(k->later, 1);
            }
            return;
        }
    }
    int running[STACK_MAX], n = 0;
    for (int i = 0; i < k->count; i++)
        if (k->kid[i] && k->live[i]) running[n++] = i;
    /* What is going on comes before what is always there; among those, the
     * order they are written in. A tap on the dots turns to the next. */
    int pick = -1, urgent = 0;
    for (int i = 0; i < n; i++) urgent += tn_str(k->node[running[i]], "while", NULL) != NULL;
    if (k->peek >= 0 && k->peek < k->count && k->kid[k->peek]) pick = k->peek;
    else if (n > 0) pick = running[(urgent > 0 ? k->turn % urgent : 0)];
    if (pick < 0)
        for (int i = k->count - 1; i >= 0 && pick < 0; i--)
            if (k->kid[i]) pick = i;
    for (int i = 0; i < k->count; i++) {
        if (!k->kid[i]) continue;
        if (i == pick) lv_obj_remove_flag(k->kid[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(k->kid[i], LV_OBJ_FLAG_HIDDEN);
    }
    if (pick != k->shown && k->shown >= 0 && pick >= 0 && tn->theme.motion) {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, k->kid[pick]);
        lv_anim_set_exec_cb(&a, stack_fade);
        lv_anim_set_values(&a, 0, 255);
        lv_anim_set_duration(&a, 260);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_start(&a);
    }
    if (pick != k->shown) k->changed_at = lv_tick_get();
    k->shown = pick;
    /* The dots: one for each tile that has something going on, when there are several. */
    lv_obj_clean(k->dots);
    if (urgent < 2 || k->peek >= 0) { lv_obj_add_flag(k->dots, LV_OBJ_FLAG_HIDDEN); return; }
    lv_obj_remove_flag(k->dots, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(k->dots);
    const tn_theme_t *t = &tn->theme;
    for (int i = 0; i < urgent; i++) {
        lv_obj_t *dot = box(k->dots);
        lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(dot, tn_px(tn, 6), tn_px(tn, 6));
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, t->text, 0);
        lv_obj_set_style_bg_opa(dot, running[i] == pick ? LV_OPA_COVER : (t->ink ? LV_OPA_TRANSP : LV_OPA_30), 0);
        if (t->ink) {
            lv_obj_set_style_border_width(dot, tn_px(tn, 1), 0);
            lv_obj_set_style_border_color(dot, t->text, 0);
        }
    }
}

static void stack_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn;
    stack_cond_t *c = b->state;
    live_stack_t *k = c->stack;
    const bool live = value_is(k->node[c->index], value);
    if (!first && live == k->live[c->index]) return;
    k->live[c->index] = live;
    k->turn = 0;   /* something began or ended: back to what comes first */
    if (!first) stack_pick(k);
}

static void stack_turn(lv_event_t *e)
{
    live_stack_t *k = lv_event_get_user_data(e);
    k->turn++;
    k->at_once = true;
    stack_pick(k);
    k->at_once = false;
}

static void stack_gone(lv_event_t *e)
{
    live_stack_t *k = lv_event_get_user_data(e);
    if (k->later) lv_timer_delete(k->later);
    free(k);
}

static lv_obj_t *build_stack_of(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    live_stack_t *k = calloc(1, sizeof *k);
    if (!k) return NULL;
    k->tn = tn;
    k->shown = -1;
    k->peek = cJSON_IsNumber(cJSON_GetObjectItemCaseSensitive(node, "peek")) ? (int)tn_num(node, "peek", -1) : -1;
    k->settle_ms = (uint32_t)(tn_num(node, "settle", tn->theme.ink ? 30 : 0) * 1000);
    lv_obj_t *o = box(parent);
    k->box = o;
    lv_obj_set_size(o, lv_pct(100), lv_pct(100));
    lv_obj_add_flag(o, LV_OBJ_FLAG_OVERFLOW_VISIBLE);   /* a card's shadow is not cut off */
    lv_obj_add_event_cb(o, stack_gone, LV_EVENT_DELETE, k);
    const cJSON *child;
    cJSON_ArrayForEach(child, cJSON_GetObjectItemCaseSensitive(node, "children")) {
        if (k->count == STACK_MAX) break;
        lv_obj_t *made = tn_build_node(tn, o, child);
        const int i = k->count++;
        k->kid[i] = made;
        k->node[i] = child;
        if (!made) continue;
        lv_obj_set_pos(made, 0, 0);
        lv_obj_set_size(made, lv_pct(100), lv_pct(100));
        const char *key = tn_str(child, "while", NULL);
        k->live[i] = key == NULL;
        if (key) {
            stack_cond_t *c = calloc(1, sizeof *c);
            if (c) { c->stack = k; c->index = i; tn_bind(tn, key, made, stack_apply, c); }
        }
    }
    /* The dots stand at the far side, half way up, with room around them for a finger. */
    k->dots = box(o);
    lv_obj_add_flag(k->dots, LV_OBJ_FLAG_FLOATING | LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(k->dots, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(k->dots, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(k->dots, tn_px(tn, 5), 0);
    lv_obj_set_ext_click_area(k->dots, tn_px(tn, 16));
    lv_obj_align(k->dots, LV_ALIGN_RIGHT_MID, -tn_px(tn, 8), 0);
    lv_obj_add_event_cb(k->dots, stack_turn, LV_EVENT_CLICKED, k);
    stack_pick(k);
    return o;
}

/* ---- done on the glass itself ----------------------------------------------------
 *
 * "do" on a node: what a tap changes at once, without waiting for a house to
 * answer. One of these, or a list of them, each naming a value with "set":
 *   {"set": key, "to": value}                        that value
 *   {"set": key, "by": n, "min", "max", "wrap"}      a step up or down
 *   {"set": key, "cycle": [a, b, c]}                 the next of a few
 *   {"set": key}                                     on to off, off to on
 * The node's "action", when it has one and no "value" of its own, is sent with
 * the new value, so the house hears what the glass already shows. */
static char *do_one(tn_t *tn, const cJSON *d)
{
    const char *key = tn_str(d, "set", NULL);
    if (!key) return NULL;
    const cJSON *now = tn_value(tn, key);
    const cJSON *to = cJSON_GetObjectItemCaseSensitive(d, "to"), *by = cJSON_GetObjectItemCaseSensitive(d, "by");
    const cJSON *cycle = cJSON_GetObjectItemCaseSensitive(d, "cycle");
    /* The value that locks the glass: a press that turns it on locks it, even
     * when the code has the glass open while the value is still on. */
    const cJSON *lock = tn->scene ? cJSON_GetObjectItemCaseSensitive(tn->scene, "lock") : NULL;
    const char *lock_key = cJSON_IsObject(lock) ? tn_str(lock, "bind", NULL) : NULL;
    const bool locks = lock_key && strcmp(lock_key, key) == 0;
    char *out = NULL;
    if (to) {
        out = cJSON_PrintUnformatted(to);
    } else if (cJSON_IsNumber(by)) {
        const cJSON *min = cJSON_GetObjectItemCaseSensitive(d, "min"), *max = cJSON_GetObjectItemCaseSensitive(d, "max");
        const bool wrap = tn_flag(d, "wrap", false);
        double v = (cJSON_IsNumber(now) ? now->valuedouble : tn_num(d, "min", 0)) + by->valuedouble;
        if (cJSON_IsNumber(max) && v > max->valuedouble + 1e-9) v = wrap && cJSON_IsNumber(min) ? min->valuedouble : max->valuedouble;
        if (cJSON_IsNumber(min) && v < min->valuedouble - 1e-9) v = wrap && cJSON_IsNumber(max) ? max->valuedouble : min->valuedouble;
        out = malloc(32);
        if (out) snprintf(out, 32, "%.10g", v);
    } else if (cJSON_IsArray(cycle) && cJSON_GetArraySize(cycle) > 0) {
        const int n = cJSON_GetArraySize(cycle);
        int at = -1;
        for (int i = 0; i < n; i++)
            if (now && cJSON_Compare(cJSON_GetArrayItem(cycle, i), now, true)) at = i;
        out = cJSON_PrintUnformatted(cJSON_GetArrayItem(cycle, (at + 1) % n));
    } else if (locks && tn->lock_passed && truthy(now)) {
        out = strdup("true");   /* open by the code: this press is to lock it again, not to let it go */
    } else {
        out = strdup(truthy(now) ? "false" : "true");
    }
    if (out) {
        char name[64];
        snprintf(name, sizeof name, "%s", key);
        tn_set(tn, name, out);
        if (locks && truthy(tn_value(tn, name))) {
            tn->lock_passed = false;
            tn_lock_tick(tn);
        }
    }
    return out;
}

/* Everything a node's "do" says; the last value set, for the caller to send and free. */
static char *do_run(tn_t *tn, const cJSON *node)
{
    const cJSON *d = cJSON_GetObjectItemCaseSensitive(node, "do");
    if (cJSON_IsObject(d)) return do_one(tn, d);
    char *last = NULL;
    const cJSON *one;
    cJSON_ArrayForEach(one, d) {
        char *made = do_one(tn, one);
        if (made) { free(last); last = made; }
    }
    return last;
}

typedef struct { tn_t *tn; const cJSON *node; } do_tap_t;

static void do_tap(lv_event_t *e)
{
    const do_tap_t t = *(do_tap_t *)lv_event_get_user_data(e);
    free(do_run(t.tn, t.node));
}

static void do_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }

/* For a node that is not a box (a box does its own, with its action). */
static void does(tn_t *tn, lv_obj_t *made, const cJSON *node)
{
    if (!cJSON_GetObjectItemCaseSensitive(node, "do")) return;
    do_tap_t *t = calloc(1, sizeof *t);
    if (!t) return;
    t->tn = tn;
    t->node = node;
    lv_obj_add_flag(made, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(made, do_tap, LV_EVENT_CLICKED, t);
    lv_obj_add_event_cb(made, do_gone, LV_EVENT_DELETE, t);
}

/* ---- the device's keys ------------------------------------------------------------
 *
 * "keys" on the scene: what a press of each of the device's own keys does.
 * {"left": {...}, "right": {...}, "refresh": {...}}, each one or more of
 *   "page":   "prev", "next", "home", a page's id, or its number
 *   "action": an action id, sent to the host like a button's ("value": what with)
 *   "do":     what it changes at once, as on a node
 * or false for a key that does nothing. A key the scene does not name keeps
 * what it always did: left the page before, right the next. */
bool tn_key(tn_t *tn, const char *name)
{
    if (!tn || !name || !tn->scene) return false;
    const cJSON *keys = cJSON_GetObjectItemCaseSensitive(tn->scene, "keys");
    const cJSON *spec = cJSON_IsObject(keys) ? cJSON_GetObjectItemCaseSensitive(keys, name) : NULL;
    if (!spec) {
        const int step = strcmp(name, "left") == 0 ? -1 : strcmp(name, "right") == 0 ? 1 : 0;
        if (!step || tn_page_count(tn) < 2) return false;
        tn_show_page(tn, tn_page(tn) + step, true);
        return true;
    }
    if (!cJSON_IsObject(spec)) return false;   /* false or null: this key does nothing */

    bool did = false;
    char *made = cJSON_GetObjectItemCaseSensitive(spec, "do") ? do_run(tn, spec) : NULL;
    if (cJSON_GetObjectItemCaseSensitive(spec, "do")) did = true;
    const char *action = tn_str(spec, "action", "");
    if (action[0]) {
        const cJSON *with = cJSON_GetObjectItemCaseSensitive(spec, "value");
        char *said = !made && with ? cJSON_PrintUnformatted(with) : NULL;
        tn_emit(tn, action, made ? made : said ? said : "null");
        free(said);
        did = true;
    }
    free(made);

    const cJSON *page = cJSON_GetObjectItemCaseSensitive(spec, "page");
    int go = -1;
    if (cJSON_IsNumber(page)) go = page->valueint;
    else if (cJSON_IsString(page)) {
        const char *to = page->valuestring;
        if (strcmp(to, "prev") == 0) go = tn_page(tn) > 0 ? tn_page(tn) - 1 : -1;
        else if (strcmp(to, "next") == 0) go = tn_page(tn) + 1 < tn_page_count(tn) ? tn_page(tn) + 1 : -1;
        else if (strcmp(to, "home") == 0) go = 0;
        else go = page_named(tn, to);
    }
    if (go >= 0 && go < tn_page_count(tn) && go != tn_page(tn)) {
        tn_show_page(tn, go, true);
        did = true;
    }
    return did;
}

/* ---- said by a value -------------------------------------------------------------
 *
 * "map" on a node: what it says, shows or is coloured follows a value, looked up
 * in a few words: {"bind": key, "text": {"on": "ON", "off": "OFF"}, "icon":
 * {"playing": "pause", "else": "play"}, "color": {...}, "fill": {...}}. A value
 * is looked up as it is written; failing that as "on" or "off"; failing that
 * under "else". "bind" may be left out where the node has one of its own. */
static const cJSON *mapped(const cJSON *map, const cJSON *value)
{
    if (!cJSON_IsObject(map)) return NULL;
    char word[48] = "";
    if (cJSON_IsString(value)) snprintf(word, sizeof word, "%s", value->valuestring);
    else if (cJSON_IsNumber(value)) snprintf(word, sizeof word, "%.10g", value->valuedouble);
    else if (cJSON_IsBool(value)) snprintf(word, sizeof word, "%s", cJSON_IsTrue(value) ? "true" : "false");
    const cJSON *item = word[0] ? cJSON_GetObjectItemCaseSensitive(map, word) : NULL;
    if (!item && value && !cJSON_IsNull(value)) {
        const bool on = truthy(value) || (cJSON_IsString(value) && strcmp(value->valuestring, "playing") == 0);
        item = cJSON_GetObjectItemCaseSensitive(map, on ? "on" : "off");
    }
    return item ? item : cJSON_GetObjectItemCaseSensitive(map, "else");
}

static bool color_of(tn_t *tn, const cJSON *node, const char *key, lv_color_t *out);

static void map_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)first;
    const cJSON *node = *(const cJSON **)b->state;
    const cJSON *map = cJSON_GetObjectItemCaseSensitive(node, "map");
    const char *type = tn_str(node, "type", "");
    const cJSON *item = mapped(cJSON_GetObjectItemCaseSensitive(map, "text"), value);
    if (cJSON_IsString(item) && strcmp(type, "text") == 0) lv_label_set_text(b->obj, item->valuestring);
    item = mapped(cJSON_GetObjectItemCaseSensitive(map, "icon"), value);
    char utf8[5];
    if (cJSON_IsString(item) && strcmp(type, "icon") == 0 && tn_icon_utf8(item->valuestring, utf8)) lv_label_set_text(b->obj, utf8);
    lv_color_t c;
    const cJSON *colors = cJSON_GetObjectItemCaseSensitive(map, "color");
    item = mapped(colors, value);
    if (item && color_of(tn, colors, item->string, &c)) {
        if (strcmp(type, "line") == 0) lv_obj_set_style_line_color(b->obj, c, 0);
        else if (strcmp(type, "arc") == 0) {
            lv_obj_set_style_arc_color(b->obj, c, lv_obj_get_style_arc_opa(b->obj, LV_PART_INDICATOR) > 0 ? LV_PART_INDICATOR : LV_PART_MAIN);
        } else lv_obj_set_style_text_color(b->obj, c, 0);
    }
    colors = cJSON_GetObjectItemCaseSensitive(map, "fill");
    item = mapped(colors, value);
    if (item && color_of(tn, colors, item->string, &c)) {
        lv_obj_set_style_bg_color(b->obj, c, 0);
        if (lv_obj_get_style_bg_opa(b->obj, 0) == LV_OPA_TRANSP) lv_obj_set_style_bg_opa(b->obj, LV_OPA_COVER, 0);
    }
}

static void maps(tn_t *tn, lv_obj_t *made, const cJSON *node)
{
    const cJSON *map = cJSON_GetObjectItemCaseSensitive(node, "map");
    const char *key = tn_str(map, "bind", tn_str(node, "bind", NULL));
    if (!cJSON_IsObject(map) || !key) return;
    const cJSON **held = calloc(1, sizeof *held);
    if (!held) return;
    *held = node;
    tn_bind(tn, key, made, map_apply, held);
}

typedef struct { tn_t *tn; char action[48]; char *value; char flips[40], picks[40]; const cJSON *node; } free_tap_t;

static void free_tap_send(lv_event_t *e)
{
    /* Copied before anything is done: a value that is set may build what holds this again. */
    const free_tap_t t = *(free_tap_t *)lv_event_get_user_data(e);
    if (t.flips[0]) {
        /* A box that is a switch: it shows its new state at once, as a toggle
         * does, and the host's next value for the key confirms or corrects it. */
        const char *now = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED) ? "false" : "true";
        tn_set(t.tn, t.flips, now);
        if (t.action[0]) tn_emit(t.tn, t.action, now);
        return;
    }
    char *own = t.value ? strdup(t.value) : NULL;
    /* One of a few, lit while the value is its own ("is"): it is lit at once. */
    if (t.picks[0] && own) tn_set(t.tn, t.picks, own);
    char *made = do_run(t.tn, t.node);
    if (t.action[0]) tn_emit(t.tn, t.action, own ? own : made ? made : "null");
    free(own);
    free(made);
}

static void free_tap_gone(lv_event_t *e)
{
    free_tap_t *t = lv_event_get_user_data(e);
    free(t->value);
    free(t);
}

/* What a tap on a box (or a polygon) sends and does. */
static void taps(tn_t *tn, lv_obj_t *o, const cJSON *node)
{
    const char *action = tn_str(node, "action", NULL);
    const bool flips = tn_flag(node, "toggle", false) && tn_str(node, "bind", NULL);
    if (!action && !flips && !cJSON_GetObjectItemCaseSensitive(node, "do")) return;
    free_tap_t *t = calloc(1, sizeof *t);
    if (!t) return;
    t->tn = tn;
    t->node = node;
    snprintf(t->action, sizeof t->action, "%s", action ? action : "");
    const cJSON *value = cJSON_GetObjectItemCaseSensitive(node, "value");
    if (value) t->value = cJSON_PrintUnformatted(value);
    if (flips) snprintf(t->flips, sizeof t->flips, "%s", tn_str(node, "bind", ""));
    /* A box that sends the very value that lights it ("bind", "is" and
     * "value" the same) is one of a set, a key among keys: what a finger
     * picks, the glass shows before the house answers. */
    const cJSON *is = cJSON_GetObjectItemCaseSensitive(node, "is");
    if (!flips && t->value && is && action && tn_str(node, "bind", NULL) && !cJSON_GetObjectItemCaseSensitive(node, "do")) {
        char *own = cJSON_PrintUnformatted(is);
        if (own && strcmp(own, t->value) == 0) snprintf(t->picks, sizeof t->picks, "%s", tn_str(node, "bind", ""));
        free(own);
    }
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o, free_tap_send, cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(node, "hold")) ? LV_EVENT_LONG_PRESSED : LV_EVENT_CLICKED, t);
    lv_obj_add_event_cb(o, free_tap_gone, LV_EVENT_DELETE, t);
}

static void cuts(tn_t *tn, lv_obj_t *o, const cJSON *node);

static void box_on_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    if (value_is(b->state ? ((when_t *)b->state)->node : NULL, value)) lv_obj_add_state(b->obj, LV_STATE_CHECKED);
    else lv_obj_remove_state(b->obj, LV_STATE_CHECKED);
}

static void disabled_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    if (truthy(value)) lv_obj_add_state(b->obj, LV_STATE_DISABLED);
    else lv_obj_remove_state(b->obj, LV_STATE_DISABLED);
}

static void disabled_style(tn_t *tn, lv_obj_t *o, const cJSON *node, lv_part_t part)
{
    const cJSON *style = cJSON_GetObjectItemCaseSensitive(node, "disabled_style");
    if (cJSON_IsObject(style)) paint(tn, o, style, part | LV_STATE_DISABLED);
    if (tn_flag(node, "disabled", false)) lv_obj_add_state(o, LV_STATE_DISABLED);
    const char *key = tn_str(node, "disabled_bind", NULL);
    if (key) tn_bind(tn, key, o, disabled_apply, NULL);
}

static void eased_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }

static lv_obj_t *build_box(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    lv_obj_t *o = box(parent);
    const char *layout = tn_str(node, "layout", "free");
    if (strcmp(layout, "row") == 0 || strcmp(layout, "col") == 0) {
        lv_obj_set_flex_flow(o, layout[0] == 'r' ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
        const int32_t gap = tn_px(tn, (int32_t)tn_num(node, "gap", 8));
        lv_obj_set_style_pad_row(o, gap, 0);
        lv_obj_set_style_pad_column(o, gap, 0);
        aligned(o, node);
    } else {
        lv_obj_add_flag(o, FREE_BOX);
    }
    int32_t v;
    lv_obj_set_width(o, length_of(tn, node, "w", &v) ? v : lv_pct(100));
    lv_obj_set_height(o, length_of(tn, node, "h", &v) ? v : lv_pct(100));
    lv_obj_set_style_pad_all(o, tn_px(tn, (int32_t)tn_num(node, "pad", 0)), 0);
    if (tn_flag(node, "clip", false)) {
        tn_round_cut(o, true);
        lv_obj_set_style_border_post(o, true, 0);   /* its outline over what is clipped to it, not under */
    }
    paint(tn, o, node, 0);
    const cJSON *down = cJSON_GetObjectItemCaseSensitive(node, "down"), *on = cJSON_GetObjectItemCaseSensitive(node, "on");
    if (cJSON_IsObject(down)) paint(tn, o, down, LV_STATE_PRESSED);
    if (cJSON_IsObject(on)) {
        paint(tn, o, on, LV_STATE_CHECKED);
        if (cJSON_IsObject(down)) paint(tn, o, down, LV_STATE_CHECKED | LV_STATE_PRESSED);
    }
    /* "ease": ms. Going on, going off and going down under a finger are then
     * a change over that long and not a jump. Not on paper. */
    const int32_t ease = (int32_t)tn_num(node, "ease", 0);
    if (ease > 0 && tn->theme.motion) {
        static const lv_style_prop_t EASED[] = {LV_STYLE_BG_COLOR, LV_STYLE_BG_OPA, LV_STYLE_TEXT_COLOR, LV_STYLE_BORDER_COLOR, LV_STYLE_SHADOW_COLOR,
                                                LV_STYLE_SHADOW_OPA, LV_STYLE_SHADOW_WIDTH, LV_STYLE_TRANSLATE_X, LV_STYLE_TRANSLATE_Y, 0};
        lv_style_transition_dsc_t *tr = calloc(1, sizeof *tr);
        if (tr) {
            lv_style_transition_dsc_init(tr, EASED, lv_anim_path_ease_out, (uint32_t)ease, 0, NULL);
            static const lv_state_t STATES[] = {0, LV_STATE_PRESSED, LV_STATE_CHECKED, LV_STATE_CHECKED | LV_STATE_PRESSED};
            for (size_t i = 0; i < sizeof STATES / sizeof *STATES; i++) lv_obj_set_style_transition(o, tr, STATES[i]);
            lv_obj_add_event_cb(o, eased_gone, LV_EVENT_DELETE, tr);
        }
    }
    taps(tn, o, node);
    cuts(tn, o, node);
    const char *key = tn_str(node, "bind", NULL);
    if (key && (cJSON_IsObject(on) || tn_flag(node, "toggle", false))) {
        when_t *w = calloc(1, sizeof *w);
        if (w) { w->node = node; tn_bind(tn, key, o, box_on_apply, w); }
    }
    const bool flows = !lv_obj_has_flag(o, FREE_BOX), row = layout[0] == 'r';
    const bool scroll = flows && scrolls(tn, o, node, row);
    const cJSON *child;
    cJSON_ArrayForEach(child, cJSON_GetObjectItemCaseSensitive(node, "children")) {
        lv_obj_t *made = tn_build_node(tn, o, child);
        if (made && scroll) scroll_child(tn, made, child, row);
    }
    return o;
}

/* ---- a hold --------------------------------------------------------------------
 *
 * What a tap does is each component's own business. Any node may also say what
 * a finger that stays on it does: "hold": {"action", "value", "put", "from",
 * "opens"}, done in that order. With "mark": true the node carries a small
 * grip at its foot, so that there is more under it can be seen. */
typedef struct { tn_t *tn; char action[48]; char *value; int go; char put[40], from[72]; const cJSON *does; } hold_t;

static void hold_event(lv_event_t *e)
{
    /* Copied before it is done: a value that is put may build its rows again
     * and a page that opens takes this node away, and the hold with it. */
    const hold_t now = *(hold_t *)lv_event_get_user_data(e);
    char *value = now.value ? strdup(now.value) : NULL;
    lv_indev_t *indev = lv_indev_active();
    if (indev && lv_event_get_code(e) == LV_EVENT_LONG_PRESSED)
        lv_indev_wait_release(indev);   /* the finger lifting is then not a tap as well */
    if (now.put[0]) {
        char *held = cJSON_PrintUnformatted(tn_value(now.tn, now.from));
        if (held) tn_set(now.tn, now.put, held);
        free(held);
    }
    char *made = now.does ? do_run(now.tn, now.does) : NULL;
    if (now.action[0]) tn_emit(now.tn, now.action, value ? value : made ? made : "null");
    free(made);
    free(value);
    if (now.go >= 0) tn_show_page(now.tn, now.go, true);
}

static void hold_gone(lv_event_t *e)
{
    hold_t *h = lv_event_get_user_data(e);
    free(h->value);
    free(h);
}

/* A wider, brighter grip during a press. A short tap on the grip is
 * equivalent to holding the card, only for navigation without side effects. */
static void grip_feedback(lv_event_t *e)
{
    lv_obj_t *grip = lv_event_get_user_data(e);
    const bool down = lv_event_get_code(e) == LV_EVENT_PRESSED;
    lv_obj_set_state(grip, LV_STATE_USER_1, down);
}

static void holds(tn_t *tn, lv_obj_t *made, const cJSON *node)
{
    const cJSON *d = cJSON_GetObjectItemCaseSensitive(node, "hold");
    if (!cJSON_IsObject(d)) return;
    hold_t *h = calloc(1, sizeof *h);
    if (!h) return;
    h->tn = tn;
    snprintf(h->action, sizeof h->action, "%s", tn_str(d, "action", ""));
    const cJSON *value = cJSON_GetObjectItemCaseSensitive(d, "value");
    if (value) h->value = cJSON_PrintUnformatted(value);
    h->go = page_named(tn, tn_str(d, "opens", NULL));
    const char *put = tn_str(d, "put", NULL), *from = tn_str(d, "from", NULL);
    if (put && from) {
        snprintf(h->put, sizeof h->put, "%s", put);
        snprintf(h->from, sizeof h->from, "%s", from);
    }
    if (cJSON_GetObjectItemCaseSensitive(d, "do")) h->does = d;
    lv_obj_add_event_cb(made, hold_gone, LV_EVENT_DELETE, h);
    if (!h->action[0] && h->go < 0 && !h->put[0] && !h->does) return;
    lv_obj_add_flag(made, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(made, hold_event, LV_EVENT_LONG_PRESSED, h);
    if (tn_flag(d, "mark", false)) {
        const tn_theme_t *t = &tn->theme;
        lv_obj_t *grip = box(made);
        lv_obj_add_flag(grip, LV_OBJ_FLAG_FLOATING | LV_OBJ_FLAG_IGNORE_LAYOUT);
        lv_obj_remove_flag(grip, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(grip, tn_px(tn, 28), tn_px(tn, t->ink || STUDIO ? 3 : 4));
        lv_obj_set_style_radius(grip, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(grip, t->ink ? LV_OPA_COVER : LV_OPA_50, 0);
        lv_obj_set_style_bg_color(grip, t->ink ? t->text : t->muted, 0);
        const cJSON *dest = cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(tn->scene, "pages"), h->go);
        if (tn_flag(dest, "modal", false) && !h->action[0] && !h->put[0] && !h->does) {
            lv_obj_add_flag(grip, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_ext_click_area(grip, tn_px(tn, 12));
            lv_obj_add_event_cb(grip, hold_event, LV_EVENT_CLICKED, h);
            lv_obj_add_event_cb(grip, hold_event, LV_EVENT_LONG_PRESSED, h);
            if (t->motion) {
                lv_obj_set_style_width(grip, tn_px(tn, 58), LV_STATE_USER_1);
                lv_obj_set_style_bg_opa(grip, LV_OPA_COVER, LV_STATE_USER_1);
                lv_obj_set_style_bg_color(grip, t->accent, LV_STATE_USER_1);
                static lv_style_transition_dsc_t grow;
                static const lv_style_prop_t props[] = { LV_STYLE_WIDTH, LV_STYLE_BG_OPA, 0 };
                if (!grow.props) lv_style_transition_dsc_init(&grow, props, lv_anim_path_ease_out, 320, 0, NULL);
                lv_obj_set_style_transition(grip, &grow, 0);
                lv_obj_add_event_cb(made, grip_feedback, LV_EVENT_PRESSED, grip);
                lv_obj_add_event_cb(made, grip_feedback, LV_EVENT_RELEASED, grip);
                lv_obj_add_event_cb(made, grip_feedback, LV_EVENT_PRESS_LOST, grip);
            }
        }
        if (t->ink) {   /* ringed in the card's ground, so it shows on a card that is filled as well */
            lv_obj_set_style_outline_width(grip, tn_px(tn, 2), 0);
            lv_obj_set_style_outline_color(grip, t->card, 0);
            lv_obj_set_style_outline_opa(grip, LV_OPA_COVER, 0);
        }
        const int32_t pad = lv_obj_get_style_pad_bottom(made, 0);
        lv_obj_align(grip, LV_ALIGN_BOTTOM_MID, 0, pad - tn_px(tn, 6));
    }
}

/* ---- a strip of colour ----------------------------------------------------------
 *
 * Every hue side by side, or warm light to cool, with a knob where the value
 * is. A finger drags the knob; where it lifts the choice is sent: [hue,
 * saturation] for a hue, a number of kelvin for a warmth. */
typedef struct {
    tn_t *tn;
    lv_obj_t *root, *knob, *wheel;
    bool warmth, held;
    double value, min, max;
    int saturation;
    char action[48], key[64];
} hue_t;

static lv_color_t hue_color(const hue_t *h, double part)
{
    if (part < 0) part = 0;
    if (part > 1) part = 1;
    if (h->warmth) return lv_color_mix(lv_color_make(0xD6, 0xE6, 0xFF), lv_color_make(0xFF, 0xA7, 0x4A), (uint8_t)(part * 255));
    return lv_color_hsv_to_rgb((uint16_t)(part * 359), (uint8_t)h->saturation, 100);
}

static double hue_part(const hue_t *h)
{
    const double span = h->max - h->min;
    return span > 0 ? (h->value - h->min) / span : 0;
}

/* Angle increases counterclockwise from red at the right. Use the same
 * conversion for the disc and the finger, including the white centre. */
static void wheel_hs(float x, float y, float radius, int *hue, int *sat)
{
    /* Even-sided wheels have their centre between four pixels. */
    *sat = x*x + y*y <= .5f ? 0 : (int)roundf(fminf(100, 100 * sqrtf(x*x + y*y) / radius));
    *hue = *sat ? ((int)roundf(atan2f(-y, x) * 57.2957795f) + 360) % 360 : 0;
}

static void wheel_gone(lv_event_t *e) { lv_draw_buf_destroy(lv_event_get_user_data(e)); }

/* Paint once. Transparent corners work over any card. Bound the cost to
 * 144 KiB and try smaller textures if memory is short. */
static lv_obj_t *wheel_image(lv_obj_t *root, int32_t side)
{
    side = LV_CLAMP(32, side, 192);
    lv_draw_buf_t *buf;
    while (!(buf = lv_draw_buf_create(side, side, LV_COLOR_FORMAT_ARGB8888, 0))) {
        side /= 2;
        if (side < 24) return NULL;
    }
    const float r = (side - 1) * .5f;
    for (int32_t y = 0; y < side; y++) {
        lv_color32_t *row = (lv_color32_t *)(buf->data + y * buf->header.stride);
        for (int32_t x = 0; x < side; x++) {
            const float dx = x - r, dy = y - r;
            if (dx*dx + dy*dy > r*r) { row[x] = (lv_color32_t){0}; continue; }
            int hue, sat;
            wheel_hs(dx, dy, r, &hue, &sat);
            const float edge = fminf(1, (r*r - dx*dx - dy*dy) / (2*r));
            row[x] = lv_color_to_32(lv_color_hsv_to_rgb((uint16_t)hue, (uint8_t)sat, 100), (lv_opa_t)(edge * 255));
        }
    }
    lv_obj_t *img = lv_image_create(root);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_image_set_src(img, buf);
    lv_obj_center(img);
    lv_obj_add_event_cb(img, wheel_gone, LV_EVENT_DELETE, buf);
    return img;
}

/* A rectangular placement takes the largest inscribed circle. A swipe
 * beginning in a corner is still the page's gesture. */
static float wheel_point(lv_obj_t *root, const lv_point_t *p, float *x, float *y)
{
    lv_area_t a;
    lv_obj_get_content_coords(root, &a);
    *x = p->x - (a.x1 + a.x2) * .5f;
    *y = p->y - (a.y1 + a.y2) * .5f;
    return (LV_MIN(lv_area_get_width(&a), lv_area_get_height(&a)) - 1) * .5f;
}

static void wheel_hit(lv_event_t *e)
{
    lv_hit_test_info_t *hit = lv_event_get_hit_test_info(e);
    float x, y;
    const float r = wheel_point(lv_event_get_target_obj(e), hit->point, &x, &y);
    if (r <= 0 || x*x + y*y > r*r) hit->res = false;
}

static void hue_paint(hue_t *h)
{
    if (h->wheel) {
        const int32_t w = lv_obj_get_content_width(h->root), height = lv_obj_get_content_height(h->root);
        const int32_t side = LV_MIN(w, height);
        if (side < 2) return;
        const lv_draw_buf_t *buf = lv_image_get_src(h->wheel);
        const uint32_t scale = (uint32_t)side * LV_SCALE_NONE / buf->header.w;
        if ((uint32_t)lv_image_get_scale(h->wheel) != scale) lv_image_set_scale(h->wheel, scale);
        const float a = (float)h->value * .01745329252f;
        const float d = (side - 1) * .005f * h->saturation;
        lv_obj_align(h->knob, LV_ALIGN_CENTER, (int32_t)roundf(d*cosf(a)), (int32_t)roundf(-d*sinf(a)));
        lv_obj_set_style_bg_color(h->knob, lv_color_hsv_to_rgb((uint16_t)h->value, (uint8_t)h->saturation, 100), 0);
        return;
    }
    const int32_t room = lv_obj_get_content_width(h->root) - lv_obj_get_width(h->knob);
    lv_obj_set_x(h->knob, (int32_t)(hue_part(h) * (room > 0 ? room : 0)));
    lv_obj_set_style_bg_color(h->knob, hue_color(h, hue_part(h)), 0);
}

static void hue_draw(lv_event_t *e)
{
    const hue_t *h = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t box;
    lv_obj_get_coords(lv_event_get_target_obj(e), &box);
    const int32_t w = lv_area_get_width(&box);
    const int32_t slice = w > 720 ? w / 360 : 2;
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_opa = LV_OPA_COVER;
    for (int32_t x = 0; x < w; x += slice) {
        dsc.bg_color = hue_color(h, (double)x / (double)(w > 1 ? w - 1 : 1));
        lv_area_t a = {box.x1 + x, box.y1, LV_MIN(box.x1 + x + slice - 1, box.x2), box.y2};
        lv_draw_rect(layer, &dsc, &a);
    }
}

static void hue_read(hue_t *h, const cJSON *value)
{
    if (h->held) return;
    const cJSON *angle = cJSON_IsArray(value) ? cJSON_GetArrayItem(value, 0) : value;
    if (!cJSON_IsNumber(angle)) return;
    if (h->wheel) {
        if (!cJSON_IsArray(value)) return;
        const cJSON *sat = cJSON_GetArrayItem(value, 1);
        if (!cJSON_IsNumber(sat)) return;
        h->saturation = (int)round(fmin(100, fmax(0, sat->valuedouble)));
        h->value = fmin(360, fmax(0, angle->valuedouble));
    } else h->value = angle->valuedouble;
    hue_paint(h);
}

static void hue_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    hue_read(b->state, value);
}

static void hue_touch(lv_event_t *e)
{
    hue_t *h = lv_event_get_user_data(e);
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SIZE_CHANGED) { hue_paint(h); return; }
    if (code == LV_EVENT_PRESS_LOST) {
        h->held = false;
        hue_read(h, tn_value(h->tn, h->key));
        return;
    }
    lv_indev_t *indev = lv_indev_active();
    if (!indev) return;
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    h->held = code != LV_EVENT_RELEASED;
    /* Paper prints once, where the finger lifts; a lit glass follows it. */
    if (code == LV_EVENT_RELEASED || h->tn->theme.motion) {
        if (h->wheel) {
            float x, y;
            const float r = wheel_point(h->root, &p, &x, &y);
            if (r <= 0) return;
            int hue;
            wheel_hs(x, y, r, &hue, &h->saturation);
            h->value = hue;
        } else {
            lv_area_t a;
            lv_obj_get_content_coords(h->root, &a);
            const int32_t half = lv_obj_get_width(h->knob) / 2;
            const int32_t room = lv_area_get_width(&a) - 2 * half;
            const double part = (double)(p.x - a.x1 - half) / (double)(room > 0 ? room : 1);
            h->value = round(h->min + LV_CLAMP(0, part, 1) * (h->max - h->min));
        }
        hue_paint(h);
    }
    if (code == LV_EVENT_RELEASED) {
        /* What was chosen is kept as the value, and not only sent: the knob is then
         * still where the finger left it when the page is built again (as it is
         * when the lamp's tile takes its new colour), before the house has answered. */
        char buf[48], action[48], key[64];
        tn_t *tn = h->tn;
        if (h->warmth) snprintf(buf, sizeof buf, "%.0f", h->value);
        else snprintf(buf, sizeof buf, "[%.0f,%d]", h->value, h->saturation);
        snprintf(action, sizeof action, "%s", h->action);
        snprintf(key, sizeof key, "%s", h->key);
        if (key[0]) tn_set(tn, key, buf);
        if (action[0]) tn_emit(tn, action, buf);
    }
}

static lv_obj_t *build_hue(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    hue_t *h = calloc(1, sizeof *h);
    if (!h) return NULL;
    const tn_theme_t *t = &tn->theme;
    h->tn = tn;
    h->warmth = strcmp(tn_str(node, "kind", "hue"), "warmth") == 0;
    h->min = tn_num(node, "min", h->warmth ? 2000 : 0);
    h->max = tn_num(node, "max", h->warmth ? 6500 : 360);
    h->saturation = (int)tn_num(node, "saturation", 100);
    h->value = h->min;
    snprintf(h->action, sizeof h->action, "%s", tn_str(node, "action", ""));
    snprintf(h->key, sizeof h->key, "%s", tn_str(node, "bind", ""));
    const int32_t size = tn_px(tn, (int32_t)tn_num(node, "size", 28));
    const int32_t knob = size + tn_px(tn, 12);

    lv_obj_t *root = box(parent);
    h->root = root;
    lv_obj_set_size(root, lv_pct(100), knob);
    lv_obj_add_flag(root, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(root, LV_OBJ_FLAG_GESTURE_BUBBLE | LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_CHAIN);
    if (strcmp(tn_str(node, "kind", ""), "wheel") == 0) {
        const double w = tn_num(node, "w", 192), height = tn_num(node, "h", w);
        const int32_t side = tn_px(tn, (int32_t)fmin(4096, fmax(1, fmin(w, height))));
        lv_obj_set_size(root, side, side);
        h->wheel = wheel_image(root, side);
        if (!h->wheel) { lv_obj_delete(root); free(h); return NULL; }
        h->value = 0;
        h->saturation = 0;
        lv_obj_add_flag(root, LV_OBJ_FLAG_OVERFLOW_VISIBLE | LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_add_event_cb(root, extra_reach, LV_EVENT_REFR_EXT_DRAW_SIZE, (void *)(intptr_t)knob);
        lv_obj_refresh_ext_draw_size(root);
        lv_obj_add_event_cb(root, wheel_hit, LV_EVENT_HIT_TEST, NULL);
        lv_obj_add_event_cb(root, hue_touch, LV_EVENT_PRESS_LOST, h);
        /* On paper the disc's pale patches open onto the page, so it gets an
         * edge there, as the strip does. */
        if (t->ink) {
            lv_obj_set_style_radius(root, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_border_width(root, tn_px(tn, 2), 0);
            lv_obj_set_style_border_color(root, t->text, 0);
            lv_obj_set_style_border_post(root, true, 0);
        }
    } else {
        lv_obj_set_ext_click_area(root, tn_px(tn, 10));

        /* The strip is cut to its rounded ends by what holds it. */
        lv_obj_t *ends = box(root);
        lv_obj_set_size(ends, lv_pct(100), size);
        lv_obj_align(ends, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_set_style_radius(ends, LV_RADIUS_CIRCLE, 0);
        tn_round_cut(ends, true);
        if (t->ink) {
            lv_obj_set_style_border_width(ends, tn_px(tn, 2), 0);
            lv_obj_set_style_border_color(ends, t->text, 0);
            lv_obj_set_style_border_post(ends, true, 0);
        }
        lv_obj_t *strip = box(ends);
        lv_obj_set_size(strip, lv_pct(100), lv_pct(100));
        lv_obj_add_event_cb(strip, hue_draw, LV_EVENT_DRAW_MAIN, h);
    }

    lv_obj_t *k = box(root);
    h->knob = k;
    lv_obj_set_size(k, knob, knob);
    lv_obj_set_style_radius(k, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(k, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(k, tn_px(tn, 4), 0);
    lv_obj_set_style_border_color(k, t->ink ? t->text : lv_color_white(), 0);
    if (!t->ink) {
        lv_obj_set_style_shadow_width(k, tn_px(tn, 10), 0);
        lv_obj_set_style_shadow_opa(k, LV_OPA_40, 0);
        lv_obj_set_style_shadow_offset_y(k, tn_px(tn, 2), 0);
    }
    lv_obj_add_event_cb(root, hue_touch, LV_EVENT_PRESSED, h);
    lv_obj_add_event_cb(root, hue_touch, LV_EVENT_PRESSING, h);
    lv_obj_add_event_cb(root, hue_touch, LV_EVENT_RELEASED, h);
    lv_obj_add_event_cb(root, hue_touch, LV_EVENT_SIZE_CHANGED, h);
    if (!tn_bind(tn, h->key, root, hue_apply, h)) { lv_obj_delete(root); return NULL; }
    hue_paint(h);
    return root;
}

/* Something that turns while a value is on: a reel, a fan, a spinner. It
 * stands still on paper. */
typedef struct {
    tn_t *tn;
    const cJSON *node;
    lv_obj_t *obj;
    lv_point_precise_t *base, *turned;   /* a line's points, as given and as turned */
    int count;
    float cx, cy;
    int32_t angle;                       /* tenths of a degree */
    bool running;
    /* "turn": stood at an angle by a value or by the clock, not spun */
    int kind;                            /* 1 a value, 2 the hour, 3 the minute, 4 the second */
    double min, max, from, to;
    bool sweep, wraps, has, whole;
} spin_t;

static void spin_set(void *var, int32_t angle)
{
    spin_t *s = var;
    s->angle = angle;
    if (s->whole) { lv_obj_set_style_transform_rotation(s->obj, angle, 0); return; }
    if (!s->base) { lv_arc_set_rotation(s->obj, (int32_t)(angle / 10)); return; }
    const float a = (float)angle * 3.14159265f / 1800.0f, sn = sinf(a), cs = cosf(a);
    for (int i = 0; i < s->count; i++) {
        const float dx = (float)s->base[i].x - s->cx, dy = (float)s->base[i].y - s->cy;
        s->turned[i].x = (lv_value_precise_t)(s->cx + dx * cs - dy * sn);
        s->turned[i].y = (lv_value_precise_t)(s->cy + dx * sn + dy * cs);
    }
    lv_line_set_points(s->obj, s->turned, (uint32_t)s->count);
}

static void spin_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)first;
    spin_t *s = b->state;
    const cJSON *spin = cJSON_GetObjectItemCaseSensitive(s->node, "spin");
    const bool run = tn->theme.motion && value_is(spin, value);
    if (run == s->running) return;
    s->running = run;
    if (!run) { lv_anim_delete(s, spin_set); return; }
    const int32_t from = s->angle % 3600;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s);
    lv_anim_set_exec_cb(&a, spin_set);
    lv_anim_set_values(&a, from, from + (tn_flag(spin, "reverse", false) ? -3600 : 3600));
    lv_anim_set_duration(&a, (uint32_t)tn_num(spin, "period", 3000));
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);
}

static void spin_gone(lv_event_t *e)
{
    spin_t *s = lv_event_get_user_data(e);
    lv_anim_delete(s, spin_set);
    free(s->base);
    free(s->turned);
    /* the binding frees s itself */
}

static spin_t *spin_make(tn_t *tn, lv_obj_t *o, const cJSON *node, const cJSON *spec, lv_point_precise_t *points, int count)
{
    spin_t *s = calloc(1, sizeof *s);
    if (!s) { free(points); return NULL; }
    s->tn = tn;
    s->node = node;
    s->obj = o;
    s->base = points;
    s->count = count;
    if (points) {
        s->turned = malloc(sizeof *points * (size_t)count);
        const cJSON *origin = cJSON_GetObjectItemCaseSensitive(spec, "origin");
        if (cJSON_IsArray(origin) && cJSON_GetArraySize(origin) == 2) {
            s->cx = (float)tn_px(tn, (int32_t)cJSON_GetArrayItem(origin, 0)->valuedouble);
            s->cy = (float)tn_px(tn, (int32_t)cJSON_GetArrayItem(origin, 1)->valuedouble);
        }
        if (!s->turned) { free(points); free(s); return NULL; }
        memcpy(s->turned, points, sizeof *points * (size_t)count);
        lv_line_set_points(o, s->turned, (uint32_t)count);
    }
    lv_obj_add_event_cb(o, spin_gone, LV_EVENT_DELETE, s);
    return s;
}

static void spins(tn_t *tn, lv_obj_t *o, const cJSON *node, lv_point_precise_t *points, int count)
{
    const cJSON *spin = cJSON_GetObjectItemCaseSensitive(node, "spin");
    const char *key = tn_str(spin, "bind", NULL);
    if (!key) { free(points); return; }
    spin_t *s = spin_make(tn, o, node, spin, points, count);
    if (s) tn_bind(tn, key, o, spin_apply, s);
}

static void turns(tn_t *tn, lv_obj_t *o, const cJSON *node, lv_point_precise_t *points, int count);

static void points_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }

/* A line through points, in design pixels from its own corner. */
static lv_obj_t *build_line(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const cJSON *list = cJSON_GetObjectItemCaseSensitive(node, "points");
    const int count = cJSON_GetArraySize(list);
    if (count < 2) return NULL;
    lv_point_precise_t *points = calloc((size_t)count, sizeof *points);
    if (!points) return NULL;
    for (int i = 0; i < count; i++) {
        const cJSON *p = cJSON_GetArrayItem(list, i);
        if (cJSON_GetArraySize(p) != 2) continue;
        points[i].x = (lv_value_precise_t)tn_px(tn, (int32_t)cJSON_GetArrayItem(p, 0)->valuedouble);
        points[i].y = (lv_value_precise_t)tn_px(tn, (int32_t)cJSON_GetArrayItem(p, 1)->valuedouble);
    }
    lv_obj_t *l = lv_line_create(parent);
    lv_obj_remove_style_all(l);
    lv_color_t c = tn->theme.text;
    color_of(tn, node, "color", &c);
    lv_obj_set_style_line_color(l, c, 0);
    lv_obj_set_style_line_opa(l, tn_opa(node, "line_opa", 100), 0);
    tint(tn, l, node, "color", TINT_LINE, 0);
    lv_obj_set_style_line_width(l, tn_px(tn, (int32_t)tn_num(node, "width", 2)), 0);
    lv_obj_set_style_line_rounded(l, tn_flag(node, "rounded", true), 0);
    if (cJSON_GetObjectItemCaseSensitive(node, "spin")) {
        spins(tn, l, node, points, count);   /* takes the points */
    } else if (cJSON_GetObjectItemCaseSensitive(node, "turn")) {
        turns(tn, l, node, points, count);
    } else {
        lv_line_set_points(l, points, (uint32_t)count);
        lv_obj_add_event_cb(l, points_gone, LV_EVENT_DELETE, points);
    }
    return l;
}

typedef struct { double min, max; } ring_t;

static void ring_swing(void *arc, int32_t v) { lv_arc_set_value(arc, v); }

static void ring_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    const ring_t *r = b->state;
    double v = cJSON_IsNumber(value) ? value->valuedouble : r->min;
    if (v < r->min) v = r->min;
    if (v > r->max) v = r->max;
    const int32_t to = (int32_t)((v - r->min) * 1000 / (r->max > r->min ? r->max - r->min : 1));
    if (!tn->theme.motion || first) { lv_arc_set_value(b->obj, to); return; }
    /* Eased to: the needle of a dial swings, it does not jump. */
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, b->obj);
    lv_anim_set_exec_cb(&a, ring_swing);
    lv_anim_set_values(&a, lv_arc_get_value(b->obj), to);
    lv_anim_set_duration(&a, 350);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

/* Part of a ring, from one angle to another (0 is to the right, clockwise).
 * With a value it fills that far; "track" is the colour of the rest. */
static lv_obj_t *build_arc(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    lv_obj_t *a = lv_arc_create(parent);
    lv_obj_remove_style_all(a);
    lv_obj_remove_flag(a, LV_OBJ_FLAG_CLICKABLE);
    int32_t side;
    lv_obj_set_size(a, length_of(tn, node, "w", &side) ? side : tn_px(tn, 80), length_of(tn, node, "h", &side) ? side : tn_px(tn, 80));
    const int32_t width = tn_px(tn, (int32_t)tn_num(node, "width", 4));
    lv_color_t c = tn->theme.text, track;
    color_of(tn, node, "color", &c);
    const char *key = tn_str(node, "bind", NULL);
    lv_arc_set_bg_angles(a, (uint32_t)tn_num(node, "start", 0), (uint32_t)tn_num(node, "end", 360));
    lv_arc_set_range(a, 0, 1000);
    lv_arc_set_value(a, 0);
    const bool has_track = color_of(tn, node, "track", &track);
    /* Without a value the arc itself is the main part; with one, the main part is the track. */
    lv_obj_set_style_arc_width(a, width, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(a, tn_flag(node, "rounded", false), LV_PART_MAIN);
    lv_obj_set_style_arc_color(a, key ? track : c, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(a, key && !has_track ? LV_OPA_TRANSP : LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_arc_width(a, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(a, tn_flag(node, "rounded", false), LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(a, c, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(a, key ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_INDICATOR);
    tint(tn, a, node, "color", TINT_ARC, key ? LV_PART_INDICATOR : LV_PART_MAIN);
    if (key) tint(tn, a, node, "track", TINT_TRACK, 0);
    if (key) {
        ring_t *r = calloc(1, sizeof *r);
        if (r) { r->min = tn_num(node, "min", 0); r->max = tn_num(node, "max", 100); tn_bind(tn, key, a, ring_apply, r); }
    }
    if (cJSON_GetObjectItemCaseSensitive(node, "spin")) spins(tn, a, node, NULL, 0);
    else if (cJSON_GetObjectItemCaseSensitive(node, "turn")) turns(tn, a, node, NULL, 0);
    return a;
}

/* ---- shapes no rectangle is --------------------------------------------------------
 *
 * A "polygon" is a filled outline through points, in design pixels from its own
 * corner: a pointer, a tab, a chevron, a panel with a corner cut off. "cut" on a
 * box cuts its corners instead of rounding them: a number for all four, or
 * [top-left, top-right, bottom-right, bottom-left]. Either is filled flat (no
 * gradient), and what is in a cut box is not clipped to the cut. */
#define SHAPE_MAX 24
typedef struct {
    tn_t *tn;
    lv_point_precise_t p[SHAPE_MAX];
    int n;
    int32_t cut[4];
    lv_color_t fill, line, fill_down;
    lv_opa_t fill_opa;
    int32_t line_w;
    bool has_fill, has_line, has_down;
} shape_t;

/* Filled a row of pixels at a time: whole pixels as one rectangle (rows alike
 * are one rectangle together), and the pixel an edge crosses as thin as the
 * edge leaves it, so a slanted side is smooth. A shape may turn inward. */
static void shape_span(lv_layer_t *layer, lv_draw_fill_dsc_t *fill, lv_opa_t opa, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    if (x2 < x1 || y2 < y1 || opa <= LV_OPA_MIN) return;
    const lv_area_t area = {x1, y1, x2, y2};
    fill->opa = opa;
    lv_draw_fill(layer, fill, &area);
}

/* A non-square rounded box is a capsule. Draw a true ellipse from
 * horizontal chords instead, without an image or full-size mask. */
static int32_t chord(float rx, float ry, float dy, int32_t width)
{
    if (rx <= 0 || fabsf(dy) >= ry) return width / 2;
    const float t = dy / ry;
    return (int32_t)floorf(width * 0.5f - rx * sqrtf(1 - t * t) + 0.5f);
}

static void ellipse_draw(lv_event_t *e)
{
    lv_obj_t *o = lv_event_get_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    const lv_part_t part = LV_PART_CUSTOM_FIRST;
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    const int32_t w = lv_area_get_width(&a), h = lv_area_get_height(&a);
    const int32_t stroke = lv_obj_get_style_border_width(o, part);
    const lv_opa_t ink = lv_obj_get_style_bg_opa(o, part), edge = lv_obj_get_style_border_opa(o, part);
    lv_draw_fill_dsc_t fill, border;
    lv_draw_fill_dsc_init(&fill);
    lv_draw_fill_dsc_init(&border);
    fill.color = lv_obj_get_style_bg_color(o, part);
    border.color = lv_obj_get_style_border_color(o, part);
    const float rx = w * 0.5f, ry = h * 0.5f;
    const int32_t y2 = LV_MIN(a.y2, layer->_clip_area.y2);
    for (int32_t y = LV_MAX(a.y1, layer->_clip_area.y1); y <= y2; ++y) {
        const float dy = y - a.y1 + 0.5f - ry;
        const int32_t x = chord(rx, ry, dy, w);
        shape_span(layer, &fill, ink, a.x1 + x, y, a.x2 - x, y);
        if (stroke <= 0) continue;
        const int32_t inner = chord(rx - stroke, ry - stroke, dy, w);
        if (inner >= w / 2 && (rx <= stroke || fabsf(dy) >= ry - stroke)) {
            shape_span(layer, &border, edge, a.x1 + x, y, a.x2 - x, y);
        } else {
            shape_span(layer, &border, edge, a.x1 + x, y, a.x1 + inner - 1, y);
            shape_span(layer, &border, edge, a.x2 - inner + 1, y, a.x2 - x, y);
        }
    }
}

static lv_obj_t *build_ellipse(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    lv_obj_t *o = box(parent);
    const lv_part_t part = LV_PART_CUSTOM_FIRST;
    paint(tn, o, node, part);
    part_paint(tn, o, node, "on", part | LV_STATE_CHECKED);
    part_paint(tn, o, node, "down", part | LV_STATE_PRESSED);
    lv_obj_add_event_cb(o, ellipse_draw, LV_EVENT_DRAW_MAIN, NULL);
    taps(tn, o, node);
    const char *key = tn_str(node, "bind", NULL);
    if (key) {
        when_t *w = calloc(1, sizeof *w);
        if (w) { w->node = node; tn_bind(tn, key, o, box_on_apply, w); }
    }
    return o;
}

static void shape_fill(lv_layer_t *layer, const lv_point_precise_t *p, int n, lv_color_t color, lv_opa_t opa)
{
    if (n < 3 || opa <= LV_OPA_MIN) return;
    float top = (float)p[0].y, foot = top;
    for (int i = 1; i < n; i++) {
        if ((float)p[i].y < top) top = (float)p[i].y;
        if ((float)p[i].y > foot) foot = (float)p[i].y;
    }
    lv_draw_fill_dsc_t fill;
    lv_draw_fill_dsc_init(&fill);
    fill.color = color;
    int32_t run_x1 = 0, run_x2 = -1, run_y1 = 0, run_y2 = -1;   /* rows alike, not yet drawn */
    bool run = false;
    for (int32_t y = (int32_t)floorf(top); y < (int32_t)ceilf(foot); y++) {
        const float at = (float)y + 0.5f;
        float xs[SHAPE_MAX];
        int k = 0;
        for (int i = 0; i < n; i++) {
            const float ay = (float)p[i].y, by = (float)p[(i + 1) % n].y, ax = (float)p[i].x, bx = (float)p[(i + 1) % n].x;
            if ((ay <= at) != (by <= at)) xs[k++] = ax + (at - ay) * (bx - ax) / (by - ay);
        }
        for (int i = 1; i < k; i++)
            for (int j = i; j > 0 && xs[j - 1] > xs[j]; j--) { const float t = xs[j]; xs[j] = xs[j - 1]; xs[j - 1] = t; }
        for (int j = 0; j + 1 < k; j += 2) {
            const int32_t x1 = (int32_t)ceilf(xs[j] - 0.01f), x2 = (int32_t)floorf(xs[j + 1] + 0.01f) - 1;
            const float left = (float)x1 - xs[j], right = xs[j + 1] - (float)(x2 + 1);
            const bool plain = k == 2 && left < 0.02f && right < 0.02f;
            if (plain && run && run_x1 == x1 && run_x2 == x2 && run_y2 == y - 1) { run_y2 = y; continue; }
            if (run) shape_span(layer, &fill, opa, run_x1, run_y1, run_x2, run_y2);
            run = plain;
            if (plain) { run_x1 = x1; run_x2 = x2; run_y1 = run_y2 = y; continue; }
            shape_span(layer, &fill, opa, x1, y, x2, y);
            if (left >= 0.02f) shape_span(layer, &fill, (lv_opa_t)((float)opa * left), x1 - 1, y, x1 - 1, y);
            if (right >= 0.02f) shape_span(layer, &fill, (lv_opa_t)((float)opa * right), x2 + 1, y, x2 + 1, y);
        }
    }
    if (run) shape_span(layer, &fill, opa, run_x1, run_y1, run_x2, run_y2);
}

static void shape_outline(lv_layer_t *layer, const lv_point_precise_t *p, int n, lv_color_t color, lv_opa_t opa, int32_t width)
{
    if (n < 2 || width <= 0 || opa <= LV_OPA_MIN) return;
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = color;
    line.opa = opa;
    line.width = width;
    line.round_start = line.round_end = width > 2;
    for (int i = 0; i < n; i++) {
        line.p1 = p[i];
        line.p2 = p[(i + 1) % n];
        lv_draw_line(layer, &line);
    }
}

static void polygon_draw(lv_event_t *e)
{
    const shape_t *s = lv_event_get_user_data(e);
    lv_obj_t *o = lv_event_get_target_obj(e);
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    lv_point_precise_t p[SHAPE_MAX];
    for (int i = 0; i < s->n; i++) {
        p[i].x = s->p[i].x + (lv_value_precise_t)a.x1;
        p[i].y = s->p[i].y + (lv_value_precise_t)a.y1;
    }
    const bool down = s->has_down && lv_obj_has_state(o, LV_STATE_PRESSED);
    if (s->has_fill || down) shape_fill(lv_event_get_layer(e), p, s->n, down ? s->fill_down : s->fill, s->fill_opa);
    if (s->has_line) shape_outline(lv_event_get_layer(e), p, s->n, s->line, LV_OPA_COVER, s->line_w);
}

static void shape_redraw(lv_event_t *e) { lv_obj_invalidate(lv_event_get_target_obj(e)); }
static void shape_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }
static void taps(tn_t *tn, lv_obj_t *o, const cJSON *node);

static lv_obj_t *build_polygon(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const cJSON *list = cJSON_GetObjectItemCaseSensitive(node, "points");
    const int count = cJSON_GetArraySize(list);
    if (count < 3 || count > SHAPE_MAX) return NULL;
    shape_t *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->tn = tn;
    s->n = count;
    int32_t far_x = 0, far_y = 0;
    for (int i = 0; i < count; i++) {
        const cJSON *pt = cJSON_GetArrayItem(list, i);
        if (cJSON_GetArraySize(pt) != 2) continue;
        s->p[i].x = (lv_value_precise_t)tn_px(tn, (int32_t)cJSON_GetArrayItem(pt, 0)->valuedouble);
        s->p[i].y = (lv_value_precise_t)tn_px(tn, (int32_t)cJSON_GetArrayItem(pt, 1)->valuedouble);
        if ((int32_t)s->p[i].x > far_x) far_x = (int32_t)s->p[i].x;
        if (far_y < (int32_t)s->p[i].y) far_y = (int32_t)s->p[i].y;
    }
    s->has_fill = color_of(tn, node, "fill", &s->fill);
    s->fill_opa = tn_opa(node, "fill_opa", 100);
    s->has_line = color_of(tn, node, "border", &s->line);
    s->line_w = tn_px(tn, (int32_t)tn_num(node, "border_width", 2));
    if (!s->has_fill && !s->has_line) { s->has_fill = true; s->fill = tn->theme.text; }
    s->has_down = color_of(tn, cJSON_GetObjectItemCaseSensitive(node, "down"), "fill", &s->fill_down);
    lv_obj_t *o = box(parent);
    lv_obj_set_size(o, far_x + 1, far_y + 1);
    lv_obj_add_event_cb(o, polygon_draw, LV_EVENT_DRAW_MAIN, s);
    lv_obj_add_event_cb(o, shape_gone, LV_EVENT_DELETE, s);
    taps(tn, o, node);
    if (s->has_down) {
        lv_obj_add_event_cb(o, shape_redraw, LV_EVENT_PRESSED, NULL);
        lv_obj_add_event_cb(o, shape_redraw, LV_EVENT_RELEASED, NULL);
        lv_obj_add_event_cb(o, shape_redraw, LV_EVENT_PRESS_LOST, NULL);
    }
    return o;
}

/* A box with its corners cut: the rectangle LVGL would fill and outline is not
 * drawn, and the cut shape is, in whatever colours the box has just then (its
 * look under a finger, its look while on, and the easing between them). */
static void cut_hush(lv_event_t *e)
{
    lv_draw_task_t *task = lv_event_get_draw_task(e);
    const lv_draw_dsc_base_t *base = lv_draw_task_get_draw_dsc(task);
    if (!base || base->part != LV_PART_MAIN) return;
    const lv_draw_task_type_t type = lv_draw_task_get_type(task);
    if (type == LV_DRAW_TASK_TYPE_FILL) lv_draw_task_get_fill_dsc(task)->opa = LV_OPA_TRANSP;
    else if (type == LV_DRAW_TASK_TYPE_BOX_SHADOW) lv_draw_task_get_box_shadow_dsc(task)->opa = LV_OPA_TRANSP;   /* it would be the rectangle's */
    else if (type == LV_DRAW_TASK_TYPE_BORDER) lv_draw_task_get_border_dsc(task)->opa = LV_OPA_TRANSP;
}

static void cut_draw(lv_event_t *e)
{
    const shape_t *s = lv_event_get_user_data(e);
    lv_obj_t *o = lv_event_get_target_obj(e);
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    const int32_t edge = lv_obj_get_style_border_width(o, LV_PART_MAIN);
    for (int pass = 0; pass < 2; pass++) {
        /* The fill to the box's own edge; the outline half its width inside that. */
        const float in = pass ? (float)edge / 2 : 0;
        const float x1 = (float)a.x1 + in, y1 = (float)a.y1 + in, x2 = (float)a.x2 + 1 - in, y2 = (float)a.y2 + 1 - in;
        const float c[4] = {(float)s->cut[0], (float)s->cut[1], (float)s->cut[2], (float)s->cut[3]};
        lv_point_precise_t p[8];
        int n = 0;
#define PT(X, Y) do { p[n].x = (lv_value_precise_t)(X); p[n].y = (lv_value_precise_t)(Y); n++; } while (0)
        if (c[0] > 0) { PT(x1, y1 + c[0]); PT(x1 + c[0], y1); } else PT(x1, y1);
        if (c[1] > 0) { PT(x2 - c[1], y1); PT(x2, y1 + c[1]); } else PT(x2, y1);
        if (c[2] > 0) { PT(x2, y2 - c[2]); PT(x2 - c[2], y2); } else PT(x2, y2);
        if (c[3] > 0) { PT(x1 + c[3], y2); PT(x1, y2 - c[3]); } else PT(x1, y2);
#undef PT
        if (!pass) shape_fill(lv_event_get_layer(e), p, n, lv_obj_get_style_bg_color(o, LV_PART_MAIN), lv_obj_get_style_bg_opa(o, LV_PART_MAIN));
        else if (edge > 0) shape_outline(lv_event_get_layer(e), p, n, lv_obj_get_style_border_color(o, LV_PART_MAIN),
                                         lv_obj_get_style_border_opa(o, LV_PART_MAIN), edge);
    }
}

static void cuts(tn_t *tn, lv_obj_t *o, const cJSON *node)
{
    const cJSON *cut = cJSON_GetObjectItemCaseSensitive(node, "cut");
    if (!cJSON_IsNumber(cut) && !(cJSON_IsArray(cut) && cJSON_GetArraySize(cut) == 4)) return;
    shape_t *s = calloc(1, sizeof *s);
    if (!s) return;
    for (int i = 0; i < 4; i++)
        s->cut[i] = tn_px(tn, (int32_t)(cJSON_IsNumber(cut) ? cut->valuedouble : cJSON_GetArrayItem(cut, i)->valuedouble));
    lv_obj_add_flag(o, LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS);
    lv_obj_add_event_cb(o, cut_hush, LV_EVENT_DRAW_TASK_ADDED, s);
    lv_obj_add_event_cb(o, cut_draw, LV_EVENT_DRAW_MAIN, s);
    lv_obj_add_event_cb(o, shape_gone, LV_EVENT_DELETE, s);
}

/* ---- a dial --------------------------------------------------------------------
 *
 * A ring with a knob that a finger takes round: a thermostat, a volume, a
 * dimmer. What else shows the value follows the finger; where it lifts the
 * number is sent. */
typedef struct { tn_t *tn; lv_obj_t *arc; double min, unit; int precision; bool held; char action[48], key[40]; } dial_t;

static void dial_say(dial_t *d, bool send)
{
    char buf[32];
    snprintf(buf, sizeof buf, "%.*f", d->precision, d->min + lv_arc_get_value(d->arc) * d->unit);
    tn_t *tn = d->tn;
    char action[48], key[40];
    snprintf(action, sizeof action, "%s", d->action);
    snprintf(key, sizeof key, "%s", d->key);
    if (key[0]) tn_set(tn, key, buf);
    if (send && action[0]) tn_emit(tn, action, buf);
}

static void dial_touch(lv_event_t *e)
{
    dial_t *d = lv_event_get_user_data(e);
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        d->held = true;
        if (d->tn->theme.motion) dial_say(d, false);
    } else if (d->held) {   /* the finger has lifted */
        d->held = false;
        dial_say(d, true);
    }
}

static void dial_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    dial_t *d = b->state;
    if (d->held || !cJSON_IsNumber(value)) return;
    lv_arc_set_value(d->arc, (int32_t)lround((value->valuedouble - d->min) / d->unit));
}

static lv_obj_t *build_dial(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const tn_theme_t *t = &tn->theme;
    dial_t *d = calloc(1, sizeof *d);
    if (!d) return NULL;
    d->tn = tn;
    const double min = tn_num(node, "min", 0), max = tn_num(node, "max", 100), step = tn_num(node, "step", 0);
    d->min = min;
    d->unit = step > 0 ? step : (max - min) / 1000.0;
    if (d->unit <= 0) d->unit = 1;
    d->precision = (int)tn_num(node, "precision", step > 0 && step == floor(step) ? 0 : 1);
    snprintf(d->action, sizeof d->action, "%s", tn_str(node, "action", ""));
    snprintf(d->key, sizeof d->key, "%s", tn_str(node, "bind", ""));
    lv_obj_t *a = lv_arc_create(parent);
    d->arc = a;
    lv_obj_remove_style_all(a);
    lv_obj_remove_flag(a, LV_OBJ_FLAG_GESTURE_BUBBLE | LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_CHAIN);
    int32_t side;
    lv_obj_set_size(a, length_of(tn, node, "w", &side) ? side : tn_px(tn, 140), length_of(tn, node, "h", &side) ? side : tn_px(tn, 140));
    const int32_t width = tn_px(tn, (int32_t)tn_num(node, "width", 12));
    lv_color_t c = t->accent, track = t->ink ? t->card : t->line, knob = t->ink ? t->card : lv_color_white();
    color_of(tn, node, "color", &c);
    color_of(tn, node, "track", &track);
    color_of(tn, node, "knob", &knob);
    lv_arc_set_bg_angles(a, (uint32_t)tn_num(node, "start", 135), (uint32_t)tn_num(node, "end", 45));
    lv_arc_set_range(a, 0, (int32_t)lround((max - min) / d->unit));
    lv_obj_set_style_arc_width(a, width, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(a, true, LV_PART_MAIN);
    lv_obj_set_style_arc_color(a, track, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_arc_width(a, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(a, true, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(a, c, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_INDICATOR);
    /* The knob stands proud of the ring, so there is something to take hold of. */
    lv_obj_set_style_bg_color(a, knob, LV_PART_KNOB);
    lv_obj_set_style_bg_opa(a, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_radius(a, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_pad_all(a, tn_px(tn, 5), LV_PART_KNOB);
    lv_obj_set_style_border_width(a, tn_px(tn, t->ink ? 2 : 1), LV_PART_KNOB);
    lv_obj_set_style_border_color(a, t->ink ? t->text : t->line, LV_PART_KNOB);
    if (!t->ink) {
        lv_obj_set_style_shadow_width(a, tn_px(tn, 8), LV_PART_KNOB);
        lv_obj_set_style_shadow_offset_y(a, tn_px(tn, 2), LV_PART_KNOB);
        lv_obj_set_style_shadow_opa(a, LV_OPA_30, LV_PART_KNOB);
    } else {
        lv_obj_set_style_border_width(a, tn_px(tn, 2), LV_PART_MAIN);
    }
    lv_obj_set_ext_click_area(a, tn_px(tn, 10));
    tint(tn, a, node, "color", TINT_ARC, LV_PART_INDICATOR);
    lv_obj_add_event_cb(a, dial_touch, LV_EVENT_VALUE_CHANGED, d);
    lv_obj_add_event_cb(a, dial_touch, LV_EVENT_RELEASED, d);
    lv_obj_add_event_cb(a, dial_touch, LV_EVENT_PRESS_LOST, d);
    tn_bind(tn, d->key, a, dial_apply, d);
    return a;
}

/* ---- turned to a value, or by the clock ---------------------------------------------
 *
 * "turn" on a line, an arc, or any other node: it stands at an angle a value
 * gives it ({"bind", "min", "max", "from", "to"}: degrees, clockwise, added to
 * how it is drawn), or the clock does ({"time": "hour" | "minute" | "second"},
 * for a hand drawn pointing at twelve; "sweep": true and the second hand glides).
 * A line turns about "origin", anything else about its middle. On paper it is
 * set and does not swing. */
static bool time_now(tn_t *tn, struct tm *now)
{
    if (tn->host.local_time) return tn->host.local_time(now, tn->host.ctx);
    time_t t = time(NULL);
    struct tm *lt = localtime(&t);
    if (!lt) return false;
    *now = *lt;
    return true;
}

static void turn_to(spin_t *s, int32_t target, uint32_t ms, bool linear)
{
    if (!s->tn->theme.motion || !s->has || ms == 0) {
        lv_anim_delete(s, spin_set);
        spin_set(s, target);
        s->has = true;
        return;
    }
    if (target == s->angle) return;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s);
    lv_anim_set_exec_cb(&a, spin_set);
    lv_anim_set_values(&a, s->angle, target);
    lv_anim_set_duration(&a, ms);
    lv_anim_set_path_cb(&a, linear ? lv_anim_path_linear : lv_anim_path_ease_out);
    lv_anim_start(&a);
}

static void turn_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn;
    spin_t *s = b->state;
    double v = cJSON_IsNumber(value) ? value->valuedouble : s->min;
    if (!s->wraps) {
        if (v < s->min) v = s->min;
        if (v > s->max) v = s->max;
    }
    const double part = (v - s->min) / (s->max > s->min ? s->max - s->min : 1);
    int32_t target = (int32_t)lround((s->from + part * (s->to - s->from)) * 10);
    if (s->wraps && s->has) {   /* a compass goes the short way round */
        while (target - s->angle > 1800) target -= 3600;
        while (s->angle - target > 1800) target += 3600;
    }
    turn_to(s, target, first ? 0 : 350, false);
}

static void turn_time_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)value; (void)first;
    spin_t *s = b->state;
    struct tm now;
    if (!time_now(tn, &now)) return;
    const double deg = s->kind == 2 ? (now.tm_hour % 12 + now.tm_min / 60.0 + now.tm_sec / 3600.0) * 30
                     : s->kind == 3 ? (now.tm_min + now.tm_sec / 60.0) * 6 : now.tm_sec * 6.0;
    int32_t target = (int32_t)lround(deg * 10);
    if (s->has) {
        const int32_t at = ((s->angle % 3600) + 3600) % 3600;
        if (target < at - 5) target += 3600;          /* on past twelve, not back round */
        if (target - at > 1800) { s->has = false; }   /* the clock was set: no swing */
        else if (at != s->angle) { lv_anim_delete(s, spin_set); s->angle = at; }
    }
    turn_to(s, target, s->kind == 4 ? (s->sweep ? 1000 : 160) : 300, s->kind == 4 && s->sweep);
}

static void turns(tn_t *tn, lv_obj_t *o, const cJSON *node, lv_point_precise_t *points, int count)
{
    const cJSON *spec = cJSON_GetObjectItemCaseSensitive(node, "turn");
    spin_t *s = spin_make(tn, o, node, spec, points, count);
    if (!s) return;
    const char *type = tn_str(node, "type", "");
    s->whole = strcmp(type, "line") != 0 && strcmp(type, "arc") != 0;
    if (s->whole) {
        lv_obj_set_style_transform_pivot_x(o, lv_pct(50), 0);
        lv_obj_set_style_transform_pivot_y(o, lv_pct(50), 0);
    }
    const char *by = tn_str(spec, "time", NULL), *key = tn_str(spec, "bind", NULL);
    if (by) {
        s->kind = strcmp(by, "hour") == 0 ? 2 : strcmp(by, "minute") == 0 ? 3 : 4;
        s->sweep = tn_flag(spec, "sweep", false);
        tn_bind(tn, "", o, turn_time_apply, s);
    } else if (key) {
        s->kind = 1;
        s->min = tn_num(spec, "min", 0);
        s->max = tn_num(spec, "max", 100);
        s->from = tn_num(spec, "from", 0);
        s->to = tn_num(spec, "to", 360);
        s->wraps = tn_flag(spec, "wrap", false);
        tn_bind(tn, key, o, turn_apply, s);
    } else {
        tn_bind(tn, "", o, NULL, s);   /* nothing to follow; the binding still owns it */
    }
}

/* ---- over every page ----------------------------------------------------------------
 *
 * "alerts" on the scene: each is shown over whatever page is on the glass while
 * a value is on (or is its "is"), and wakes a glass that is resting: the door
 * bell, the washing done, an alarm. {"while": key, "icon", "title", "text" or
 * "text_bind", "accent", "for": seconds, "kind": "banner" | "page", "action",
 * "opens", "node"}. A tap puts it away (and sends "action", and turns to
 * "opens"); it comes back when the value has been off and is on again. "node"
 * draws the alert as the scene likes instead of the icon and the words.
 * "close" says which touch puts it away: "tap" (as above), "double" (two taps
 * within ALERT_DOUBLE_MS; one alone does nothing) or "none" (only its time
 * does). "bare": true on a "page" leaves out the margin, for a picture that
 * fills the glass.
 *
 * The touch that puts an alert away is the alert's alone: for ALERT_QUIET_MS
 * afterwards, and until the finger has lifted, nothing under it answers, so a
 * tap meant for the alert does not also press the page it was covering (which
 * may be built again in that moment, when the host answers the alert's action
 * with a new scene). Paper is given longer: the glass takes a second or more
 * to show that the alert has gone, and a second tap in that time is still
 * meant for the alert.
 *
 * One that was put away, by a touch or by its time, stays away while its value
 * stays on, over a scene loaded again that carries it too: a scene the server
 * sends again, the same one saved, another panel with the same alert. Until now
 * each of those built the alerts afresh and showed again every one whose value
 * was on, so a "print finished" whose printer went on saying "finished" all day
 * came back with every change. The glass knows it by its "while", "is" and
 * "title" (alert_name), until the value is seen off, or a scene without it is
 * loaded (alerts_away_keep_carried says why). A host that starts again has
 * forgotten, and shows it once. */
#define ALERT_DOUBLE_MS 600
#define ALERT_QUIET_MS 700
#define ALERT_QUIET_INK_MS 2500
#define ALERTS_AWAY_MOST 32   /* names kept; past it, the oldest is let go */
typedef struct { tn_t *tn; const cJSON *spec; lv_obj_t *holder, *shown; lv_timer_t *leave; bool on; uint32_t tapped; bool tapped_once; } alert_t;

static void alert_name(const cJSON *spec, char *out, size_t n)
{
    const cJSON *is = cJSON_GetObjectItemCaseSensitive(spec, "is");
    char *said = is ? cJSON_PrintUnformatted(is) : NULL;
    snprintf(out, n, "%s\x1f%s\x1f%s", tn_str(spec, "while", ""), said ? said : "", tn_str(spec, "title", ""));
    if (said) cJSON_free(said);
}

static int alert_away_at(const tn_t *tn, const char *name)
{
    int i = 0;
    const cJSON *one;
    cJSON_ArrayForEach(one, tn->alerts_away) {
        if (cJSON_IsString(one) && strcmp(one->valuestring, name) == 0) return i;
        i++;
    }
    return -1;
}

static bool alert_is_away(const tn_t *tn, const cJSON *spec)
{
    if (!tn->alerts_away) return false;
    char name[160];
    alert_name(spec, name, sizeof name);
    return alert_away_at(tn, name) >= 0;
}

static void alert_away(tn_t *tn, const cJSON *spec, bool away)
{
    if (!tn->alerts_away) return;
    char name[160];
    alert_name(spec, name, sizeof name);
    const int at = alert_away_at(tn, name);
    if (away && at < 0) {
        if (cJSON_GetArraySize(tn->alerts_away) >= ALERTS_AWAY_MOST) cJSON_DeleteItemFromArray(tn->alerts_away, 0);
        cJSON_AddItemToArray(tn->alerts_away, cJSON_CreateString(name));
    } else if (!away && at >= 0) {
        cJSON_DeleteItemFromArray(tn->alerts_away, at);
    }
}

static void alert_hide(alert_t *a)
{
    if (a->leave) { lv_timer_delete(a->leave); a->leave = NULL; }
    if (a->shown) lv_obj_add_flag(a->shown, LV_OBJ_FLAG_HIDDEN);
}

static void alert_tap(lv_event_t *e)
{
    alert_t *a = lv_event_get_user_data(e);
    tn_t *tn = a->tn;
    const cJSON *spec = a->spec;
    const char *close = tn_str(spec, "close", "tap");
    if (strcmp(close, "none") == 0) return;   /* it takes the touch, and stays */
    if (strcmp(close, "double") == 0) {
        const uint32_t now = lv_tick_get();
        const bool second = a->tapped_once && now - a->tapped <= ALERT_DOUBLE_MS;
        a->tapped = now;
        a->tapped_once = !second;
        if (!second) return;
    }
    alert_hide(a);
    alert_away(tn, spec, true);
    {
        lv_indev_t *finger = lv_indev_active();
        if (finger) lv_indev_wait_release(finger);
        /* On the system layer, above every page and whatever a new scene
         * builds: it takes the touches and is gone by itself. */
        lv_obj_t *quiet = lv_obj_create(lv_display_get_layer_sys(tn->display));
        lv_obj_remove_style_all(quiet);
        lv_obj_set_size(quiet, lv_pct(100), lv_pct(100));
        lv_obj_remove_flag(quiet, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(quiet, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_delete_delayed(quiet, tn->theme.ink ? ALERT_QUIET_INK_MS : ALERT_QUIET_MS);
    }
    const char *action = tn_str(spec, "action", NULL);
    if (action) tn_emit(tn, action, "null");
    const int go = page_named(tn, tn_str(spec, "opens", NULL));
    if (go >= 0) tn_show_page(tn, go, true);
}

static void alert_leave(lv_timer_t *timer)
{
    alert_t *a = lv_timer_get_user_data(timer);
    a->leave = NULL;   /* it runs once and deletes itself */
    alert_hide(a);
    alert_away(a->tn, a->spec, true);
}

static void alert_drop(void *o, int32_t v) { lv_obj_set_style_translate_y(o, v, 0); }
static void alert_fade(void *o, int32_t v) { lv_obj_set_style_opa(o, (lv_opa_t)v, 0); }

static void alert_words(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)tn; (void)first;
    if (cJSON_IsString(value)) lv_label_set_text(b->obj, value->valuestring);
}

static void alert_show(alert_t *a)
{
    tn_t *tn = a->tn;
    const cJSON *spec = a->spec;
    if (a->leave) { lv_timer_delete(a->leave); a->leave = NULL; }
    if (a->shown) { lv_obj_delete(a->shown); a->shown = NULL; }
    a->tapped_once = false;
    const lv_color_t accent = tn->theme.accent, on_accent = tn->theme.on_accent;
    lv_color_t own;
    if ((!tn->theme.ink || tn->theme.colour || tn->glass == TN_GLASS_INK16) && hex_of(cJSON_GetObjectItemCaseSensitive(spec, "accent"), NULL, &own)) {
        tn->theme.accent = own;
        tn->theme.on_accent = tn_color_on(own);
    }
    const tn_theme_t *t = &tn->theme;
    const bool whole = strcmp(tn_str(spec, "kind", "banner"), "page") == 0;
    const int32_t glass_w = lv_display_get_horizontal_resolution(tn->display);
    lv_obj_t *o = box(a->holder);
    a->shown = o;
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o, alert_tap, LV_EVENT_CLICKED, a);
    lv_obj_set_style_text_color(o, t->text, 0);
    lv_obj_set_style_text_font(o, tn_font(tn, TN_TYPE_BODY), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    if (whole) {
        lv_obj_set_size(o, lv_pct(100), lv_pct(100));
        lv_obj_set_style_bg_color(o, t->page, 0);
        lv_obj_set_flex_flow(o, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(o, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        const bool bare = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(spec, "bare"));
        lv_obj_set_style_pad_all(o, bare ? 0 : tn_px(tn, 24), 0);
        lv_obj_set_style_pad_row(o, tn_px(tn, 14), 0);
    } else {
        int32_t w = glass_w - tn_px(tn, 32);
        if (w > tn_px(tn, 560)) w = tn_px(tn, 560);
        lv_obj_set_size(o, w, LV_SIZE_CONTENT);
        lv_obj_align(o, LV_ALIGN_TOP_MID, 0, tn_px(tn, 12));
        lv_obj_set_style_bg_color(o, t->card, 0);
        lv_obj_set_style_radius(o, OS7 ? 0 : tn_px(tn, 18), 0);
        lv_obj_set_style_pad_all(o, tn_px(tn, 14), 0);
        lv_obj_set_style_pad_column(o, tn_px(tn, 14), 0);
        lv_obj_set_flex_flow(o, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(o, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        if (t->ink || OS7) {
            lv_obj_set_style_border_width(o, tn_px(tn, 2), 0);
            lv_obj_set_style_border_color(o, t->text, 0);
        } else {
            lv_obj_set_style_border_width(o, tn_px(tn, 1), 0);
            lv_obj_set_style_border_color(o, t->line, 0);
            lv_obj_set_style_shadow_width(o, tn_px(tn, 28), 0);
            lv_obj_set_style_shadow_offset_y(o, tn_px(tn, 10), 0);
            lv_obj_set_style_shadow_color(o, lv_color_black(), 0);
            lv_obj_set_style_shadow_opa(o, LV_OPA_40, 0);
        }
    }
    const cJSON *node = cJSON_GetObjectItemCaseSensitive(spec, "node");
    if (cJSON_IsObject(node)) {
        lv_obj_t *made = tn_build_node(tn, o, node);
        if (made && !whole) lv_obj_set_flex_grow(made, 1);
    } else {
        const int32_t disc = whole ? 96 : 44;
        lv_obj_t *round = box(o);
        lv_obj_set_size(round, tn_px(tn, disc), tn_px(tn, disc));
        lv_obj_set_style_radius(round, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(round, t->ink ? t->text : t->accent, 0);
        lv_obj_set_style_bg_opa(round, LV_OPA_COVER, 0);
        lv_obj_t *glyph = icon(tn, round, tn_str(spec, "icon", "bell"), disc / 2);
        if (glyph) {
            lv_obj_set_style_text_color(glyph, t->ink ? t->card : t->on_accent, 0);
            lv_obj_center(glyph);
        }
        lv_obj_t *words = flex(o, false);
        if (whole) lv_obj_set_flex_align(words, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        else { lv_obj_set_width(words, 1); lv_obj_set_flex_grow(words, 1); }
        lv_obj_set_style_pad_row(words, tn_px(tn, 2), 0);
        lv_obj_t *title = text(tn, words, tn_str(spec, "title", ""), whole ? TN_TYPE_TITLE : TN_TYPE_STRONG, false);
        const char *said = tn_str(spec, "text", NULL), *bound = tn_str(spec, "text_bind", NULL);
        if (said || bound) {
            lv_obj_t *line = text(tn, words, said ? said : "", TN_TYPE_BODY, true);
            if (!whole) { lv_obj_set_width(line, lv_pct(100)); lv_label_set_long_mode(line, LV_LABEL_LONG_MODE_DOTS); }
            if (bound) tn_bind(tn, bound, line, alert_words, NULL);
        }
        if (!whole) { lv_obj_set_width(title, lv_pct(100)); lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS); }
    }
    tn->theme.accent = accent;
    tn->theme.on_accent = on_accent;
    if (tn->theme.motion) {
        lv_anim_t m;
        lv_anim_init(&m);
        lv_anim_set_var(&m, o);
        lv_anim_set_duration(&m, whole ? 220 : 340);
        lv_anim_set_path_cb(&m, lv_anim_path_ease_out);
        lv_anim_set_early_apply(&m, true);
        if (whole) { lv_anim_set_values(&m, 0, 255); lv_anim_set_exec_cb(&m, alert_fade); }
        else { lv_anim_set_values(&m, -tn_px(tn, 140), 0); lv_anim_set_exec_cb(&m, alert_drop); }
        lv_anim_start(&m);
    }
    lv_display_trigger_activity(tn->display);   /* a glass that was resting wakes for it */
    const double stays = tn_num(spec, "for", 0);
    if (stays > 0) {
        a->leave = lv_timer_create(alert_leave, (uint32_t)(stays * 1000), a);
        lv_timer_set_repeat_count(a->leave, 1);
    }
    if (tn->veil) lv_obj_move_foreground(tn->veil);
}

static void alert_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)first;
    alert_t *a = b->state;
    const bool on = value_is(a->spec, value);
    if (on == a->on) return;
    a->on = on;
    if (on) alert_show(a);
    else {
        alert_hide(a);
        alert_away(tn, a->spec, false);   /* off: the next time it is on, it is shown */
    }
}

static void alert_gone(lv_event_t *e)
{
    alert_t *a = lv_event_get_user_data(e);
    if (a->leave) lv_timer_delete(a->leave);
    a->leave = NULL;
}

/* Lets go of each alert put away that this scene does not carry. Its value is
 * not watched while such a scene is up (a server sends only the values its
 * scene reads), so it may go off and on again unseen: a second print finished.
 * Kept, that one would not be shown; let go, the first may be shown once more
 * when a scene with it comes back. */
static void alerts_away_keep_carried(tn_t *tn, const cJSON *list)
{
    if (!tn->alerts_away) return;
    for (int i = cJSON_GetArraySize(tn->alerts_away) - 1; i >= 0; i--) {
        const cJSON *one = cJSON_GetArrayItem(tn->alerts_away, i);
        bool carried = false;
        const cJSON *spec;
        char name[160];
        cJSON_ArrayForEach(spec, list) {
            alert_name(spec, name, sizeof name);
            if (cJSON_IsString(one) && strcmp(one->valuestring, name) == 0) { carried = true; break; }
        }
        if (!carried) cJSON_DeleteItemFromArray(tn->alerts_away, i);
    }
}

void tn_build_alerts(tn_t *tn)
{
    if (tn->alerts) { lv_obj_delete(tn->alerts); tn->alerts = NULL; }
    const cJSON *list = tn->scene ? cJSON_GetObjectItemCaseSensitive(tn->scene, "alerts") : NULL;
    alerts_away_keep_carried(tn, cJSON_IsArray(list) ? list : NULL);
    if (!cJSON_IsArray(list) || cJSON_GetArraySize(list) == 0) return;
    lv_obj_t *holder = box(lv_display_get_layer_top(tn->display));
    tn->alerts = holder;
    lv_obj_set_size(holder, lv_pct(100), lv_pct(100));
    const cJSON *spec;
    cJSON_ArrayForEach(spec, list) {
        const char *key = tn_str(spec, "while", NULL);
        alert_t *a = key ? calloc(1, sizeof *a) : NULL;
        if (!a) continue;
        a->tn = tn;
        a->spec = spec;
        a->holder = holder;
        a->on = alert_is_away(tn, spec);   /* put away and still on: its value, when it comes, changes nothing */
        lv_obj_t *pin = box(holder);   /* nothing to see: it is what the alert's binding lives and dies with */
        lv_obj_add_flag(pin, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_event_cb(pin, alert_gone, LV_EVENT_DELETE, a);
        tn_bind(tn, key, pin, alert_apply, a);
    }
    if (tn->veil) lv_obj_move_foreground(tn->veil);
}

/* ---- an icon that moves ----------------------------------------------------------
 *
 * "motion" on any node, an icon most of all: "spin" (a fan, a wait), "pulse"
 * (it swells and settles), "beat" (twice, as a heart), "swing" (to and fro
 * about its middle), "shake" (a bell: a rattle, then still), "bounce" (up and
 * down again, then still) or "float" (a slow rise and fall). As a word it
 * runs always; as {"kind", "bind", "is", "period", "delay"} it runs while the
 * value is on (or is "is"), and stands as it was drawn while it is not.
 * Nothing moves on paper. */
enum { LIVELY_SPIN = 0, LIVELY_PULSE, LIVELY_BEAT, LIVELY_SWING, LIVELY_SHAKE, LIVELY_BOUNCE, LIVELY_FLOAT, LIVELY_KINDS };
typedef struct { lv_obj_t *obj; const cJSON *spec; int kind; int32_t period, delay, reach; bool running; } lively_t;

/* The sine of a turn of which v is so many thousandths, in thousandths. */
static int32_t lively_sin(int32_t v) { return lv_trigo_sin((int16_t)(v * 360 / 1000 % 360)) * 1000 / 32767; }

static void lively_rest(lively_t *m)
{
    lv_obj_set_style_transform_rotation(m->obj, 0, 0);
    lv_obj_set_style_transform_scale(m->obj, LV_SCALE_NONE, 0);
    lv_obj_set_style_translate_y(m->obj, 0, 0);
}

static void lively_step(void *var, int32_t v)   /* v: thousandths of the period */
{
    lively_t *m = var;
    switch (m->kind) {
    case LIVELY_SPIN: lv_obj_set_style_transform_rotation(m->obj, v * 36 / 10, 0); break;
    case LIVELY_PULSE: lv_obj_set_style_transform_scale(m->obj, LV_SCALE_NONE + 36 * lively_sin(v / 2) / 1000, 0); break;
    case LIVELY_BEAT: {   /* two swells in the first two fifths, the second the smaller, then a rest */
        const int32_t swell = v < 200 ? lively_sin(v * 5 / 2) : v < 400 ? lively_sin((v - 200) * 5 / 2) * 6 / 10 : 0;
        lv_obj_set_style_transform_scale(m->obj, LV_SCALE_NONE + 48 * swell / 1000, 0);
        break;
    }
    case LIVELY_SWING: lv_obj_set_style_transform_rotation(m->obj, 140 * lively_sin(v) / 1000, 0); break;
    case LIVELY_SHAKE:    /* four quick swings that die away over the first half */
        lv_obj_set_style_transform_rotation(m->obj, v < 500 ? 200 * lively_sin(v * 8 % 1000) / 1000 * (500 - v) / 500 : 0, 0);
        break;
    case LIVELY_BOUNCE: { /* thrown up and fallen back in the first three fifths */
        const int32_t t = v < 600 ? v * 1000 / 600 : 0;
        lv_obj_set_style_translate_y(m->obj, -m->reach * 4 * t / 1000 * (1000 - t) / 1000, 0);
        break;
    }
    default: lv_obj_set_style_translate_y(m->obj, m->reach * lively_sin(v) / 1000, 0); break;
    }
}

/* The on/off binding and the speed change independently. Keep the angle
 * and any outstanding delay when the period changes during a turn. */
static void lively_update(tn_t *tn, lively_t *m)
{
    const char *gate = tn_str(m->spec, "bind", "");
    const bool run = tn->theme.motion && (!gate[0] || value_is(m->spec, tn_value(tn, gate)));
    int32_t period = m->period;
    const char *speed = m->kind == LIVELY_SPIN ? tn_str(m->spec, "speed_key", NULL) : NULL;
    if (speed && run) {
        const cJSON *v = tn_value(tn, speed);
        if (cJSON_IsNumber(v)) {
            const double end = tn_num(m->spec, "period_at_100", period);
            const double fraction = LV_CLAMP(0., v->valuedouble / 100., 1.);
            period = (int32_t)fmin(INT32_MAX, fmax(100, period + fraction * (end - period)));
        }
        if (m->running) {
            lv_anim_t *a = lv_anim_get(m, lively_step);
            if (a && a->duration > 0 && a->duration != period) {
                if (a->act_time > 0)
                    a->act_time = (int32_t)((int64_t)LV_MIN(a->act_time, a->duration) * period / a->duration);
                lv_anim_set_duration(a, (uint32_t)period);
            }
        }
    }
    if (run == m->running) return;
    m->running = run;
    lv_anim_delete(m, lively_step);
    if (!run) { lively_rest(m); return; }
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, m);
    lv_anim_set_exec_cb(&a, lively_step);
    lv_anim_set_values(&a, 0, 1000);
    lv_anim_set_duration(&a, (uint32_t)period);
    lv_anim_set_delay(&a, (uint32_t)m->delay);
    lv_anim_set_path_cb(&a, lv_anim_path_linear);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);
}

static void lively_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)value; (void)first;
    lively_update(tn, b->state);
}

static void lively_speed(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)value;
    if (!first) lively_update(tn, *(lively_t **)b->state);
}

static void lively(tn_t *tn, lv_obj_t *o, const cJSON *node)
{
    static const struct { const char *word; int32_t period; } KINDS[LIVELY_KINDS] = {
        [LIVELY_SPIN] = {"spin", 1600}, [LIVELY_PULSE] = {"pulse", 1800}, [LIVELY_BEAT] = {"beat", 1200},
        [LIVELY_SWING] = {"swing", 2400}, [LIVELY_SHAKE] = {"shake", 2200}, [LIVELY_BOUNCE] = {"bounce", 1500},
        [LIVELY_FLOAT] = {"float", 3200},
    };
    const cJSON *spec = cJSON_GetObjectItemCaseSensitive(node, "motion");
    const char *word = cJSON_IsString(spec) ? spec->valuestring : tn_str(spec, "kind", NULL);
    if (!word || !tn->theme.motion) return;
    int kind = -1;
    for (int i = 0; i < LIVELY_KINDS; i++)
        if (strcmp(word, KINDS[i].word) == 0) kind = i;
    lively_t *m = kind >= 0 ? calloc(1, sizeof *m) : NULL;
    if (!m) return;
    m->obj = o;
    m->spec = spec;
    m->kind = kind;
    m->period = (int32_t)fmin(INT32_MAX, fmax(100, tn_num(spec, "period", KINDS[kind].period)));
    m->delay = (int32_t)tn_num(spec, "delay", 0);
    m->reach = tn_px(tn, kind == LIVELY_BOUNCE ? 10 : 4);
    /* It turns and swells about its middle. */
    lv_obj_set_style_transform_pivot_x(o, lv_pct(50), 0);
    lv_obj_set_style_transform_pivot_y(o, lv_pct(50), 0);
    /* Only the first binding owns m and ends its animation. */
    if (!tn_bind(tn, tn_str(spec, "bind", ""), o, lively_apply, m)) return;
    const char *speed = kind == LIVELY_SPIN ? tn_str(spec, "speed_key", NULL) : NULL;
    if (speed) {
        lively_t **ref = malloc(sizeof *ref);
        if (ref) {
            *ref = m;
            tn_bind(tn, speed, o, lively_speed, ref);
        }
    }
}

/* ---- entry: a field, and the keys that fill it ----------------------------------
 *
 * {"type": "entry", "bind", "action", "kind": "text" | "number" | "pin",
 * "hint", "title", "icon", "max"}. The field shows the value under "bind", or
 * its hint. A tap brings the keys up over the page: letters with figures and
 * signs behind them, a pad of figures for a number, the same for a pin. The
 * key with the tick sends "action" with what was typed (a string, or a number
 * for "number") and writes it under "bind" first, so the field shows it at
 * once. A pin is sent and never kept: it is in no value, and so in nothing a
 * host stores over a sleep. A touch beside the keys, or their cross, puts them
 * away with nothing sent. */
enum { ENTRY_TEXT = 0, ENTRY_NUMBER, ENTRY_PIN };
#define ENTRY_BYTES 96   /* of what is typed, as UTF-8 */

typedef struct { tn_t *tn; lv_obj_t *shown; int kind, max; char key[64], action[48], hint[48], title[48]; } entry_t;

typedef struct {
    tn_t *tn;
    lv_obj_t *sheet, *panel, *well, *line, *caret, *dots, *pad;
    int kind, max, mode;   /* mode: 0 small letters, 1 capitals, 2 figures and signs */
    char key[64], action[48];
    char typed[ENTRY_BYTES + 1];
    char shift[5], back[5], done[5];
    char caps[40][2];      /* a key of one letter, as a string */
    const char *map[48];
    uint32_t done_id;
    /* A pad that asks for a code the scene holds: nothing is sent, and what
     * the right code does is to press `target` or to open the lock. */
    char code[24];
    lv_obj_t *target;
    bool unlocks;
} keys_t;

static void lock_opened(tn_t *tn);

/* \1 shift, \2 back, \3 done, \4 to the figures and back. */
static const char *const KEY_ROWS[3][4] = {
    {"qwertyuiop", "asdfghjkl", "\1zxcvbnm\2", "\4, .\3"},
    {"QWERTYUIOP", "ASDFGHJKL", "\1ZXCVBNM\2", "\4, .\3"},
    {"1234567890", "@#&_-+()/", "=*\"':;!?\2", "\4, .\3"},
};
static const char *const KEY_NUMBER[] = {"123", "456", "789", "-0.", "\2\3"};
static const char *const KEY_PIN[] = {"123", "456", "789", ("\2" "0\3")};

static void keys_map(keys_t *k)
{
    const char *const *rows = k->kind == ENTRY_TEXT ? KEY_ROWS[k->mode] : k->kind == ENTRY_NUMBER ? KEY_NUMBER : KEY_PIN;
    const int row_count = k->kind == ENTRY_TEXT ? 4 : k->kind == ENTRY_NUMBER ? 5 : 4;
    uint8_t widths[48];
    int n = 0, id = 0, cap = 0;
    k->done_id = LV_BUTTONMATRIX_BUTTON_NONE;
    for (int r = 0; r < row_count; r++) {
        for (const char *c = rows[r]; *c; c++) {
            uint8_t w = 2;
            const char *label;
            if (*c == '\1') { label = k->shift; w = 3; }
            else if (*c == '\2') { label = k->back; w = k->kind == ENTRY_TEXT ? 3 : 2; }
            else if (*c == '\3') { label = k->done; w = k->kind == ENTRY_TEXT ? 4 : 2; k->done_id = (uint32_t)id; }
            else if (*c == '\4') { label = k->mode == 2 ? "abc" : "123"; w = 4; }
            else {
                k->caps[cap][0] = *c;
                k->caps[cap][1] = 0;
                label = k->caps[cap++];
                if (*c == ' ') w = 8;
            }
            widths[id++] = w;
            k->map[n++] = label;
        }
        k->map[n++] = r + 1 < row_count ? "\n" : "";
    }
    lv_buttonmatrix_set_map(k->pad, k->map);
    for (int i = 0; i < id; i++) lv_buttonmatrix_set_button_width(k->pad, (uint32_t)i, widths[i]);
}

/* How many letters are typed, a letter of several bytes counted once. */
static int keys_count(const keys_t *k)
{
    int n = 0;
    for (const char *c = k->typed; *c; c++) n += ((unsigned char)*c & 0xC0) != 0x80;
    return n;
}

static void keys_show(keys_t *k)
{
    tn_t *tn = k->tn;
    if (k->dots) {
        /* A pin is shown as a row of rounds, one filled for each figure typed:
         * as many as it may have, or as many as there are. */
        lv_obj_clean(k->dots);
        const int typed = keys_count(k), all = k->max > 0 ? k->max : typed;
        for (int i = 0; i < all; i++) {
            lv_obj_t *dot = box(k->dots);
            lv_obj_set_size(dot, tn_px(tn, 16), tn_px(tn, 16));
            lv_obj_set_style_radius(dot, OS7 ? 0 : LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_border_width(dot, tn_px(tn, 2), 0);
            lv_obj_set_style_border_color(dot, tn->theme.text, 0);
            lv_obj_set_style_bg_color(dot, tn->theme.text, 0);
            lv_obj_set_style_bg_opa(dot, i < typed ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        }
        return;
    }
    /* The line is held at its left until it is too long for its well, and at
     * its right from then on, so what was typed last is what is seen. */
    lv_label_set_text(k->line, k->typed);
    lv_obj_update_layout(k->well);
    const int32_t gap = tn_px(tn, 3), caret = lv_obj_get_width(k->caret);
    const int32_t room = lv_obj_get_content_width(k->well) - caret - gap, w = k->typed[0] ? lv_obj_get_width(k->line) : 0;
    const int32_t x = w > room ? room - w : 0;
    lv_obj_set_x(k->line, x);
    lv_obj_set_x(k->caret, x + w + (w ? gap : 0));
}

void tn_keys_close(tn_t *tn)
{
    lv_obj_t *sheet = tn->keys;
    if (!sheet) return;
    tn->keys = NULL;
    lv_obj_add_flag(sheet, LV_OBJ_FLAG_HIDDEN);
    lv_obj_delete_async(sheet);   /* it may be one of its own keys that is asking */
}

/* The keys hold the words on them, and LVGL reads those once more after it
 * has said the keys are going (a key that is still down is let up as it is
 * deleted). So they are freed a moment later, not as the sheet goes. */
static void keys_free(void *k) { free(k); }
static void keys_gone(lv_event_t *e) { lv_async_call(keys_free, lv_event_get_user_data(e)); }

static void keys_away(lv_event_t *e)
{
    keys_t *k = lv_event_get_user_data(e);
    if (k->tn->keys == k->sheet) tn_keys_close(k->tn);
}

static void keys_wrong(void *o, int32_t v) { lv_obj_set_style_translate_x(o, v, 0); }

static void keys_done(keys_t *k)
{
    tn_t *tn = k->tn;
    if (k->code[0]) {
        if (strcmp(k->typed, k->code) != 0) {
            /* Not it: the figures go, and on a lit glass the row shakes its head. */
            k->typed[0] = 0;
            keys_show(k);
            if (tn->theme.motion && k->dots) {
                lv_anim_t a;
                lv_anim_init(&a);
                lv_anim_set_var(&a, k->dots);
                lv_anim_set_exec_cb(&a, keys_wrong);
                lv_anim_set_values(&a, tn_px(tn, 12), 0);
                lv_anim_set_duration(&a, 320);
                lv_anim_set_path_cb(&a, lv_anim_path_bounce);
                lv_anim_start(&a);
            }
            return;
        }
        lv_obj_t *target = k->target;
        const bool unlocks = k->unlocks;
        if (tn->keys == k->sheet) tn_keys_close(tn);
        if (unlocks) lock_opened(tn);
        else if (target && lv_obj_is_valid(target)) lv_obj_send_event(target, LV_EVENT_CLICKED, NULL);
        return;
    }
    char *json = NULL;
    if (k->kind == ENTRY_NUMBER) {
        char *end;
        const double v = strtod(k->typed, &end);
        if (k->typed[0] && !*end) {
            cJSON *n = cJSON_CreateNumber(v);
            json = n ? cJSON_PrintUnformatted(n) : NULL;
            cJSON_Delete(n);
        }
    } else {
        cJSON *s = cJSON_CreateString(k->typed);
        json = s ? cJSON_PrintUnformatted(s) : NULL;
        cJSON_Delete(s);
    }
    /* Copied, and the keys put away, before anything is said: the host may
     * answer with a new scene, and that takes these keys with it. */
    char key[64], action[48];
    snprintf(key, sizeof key, "%s", k->kind == ENTRY_PIN ? "" : k->key);
    snprintf(action, sizeof action, "%s", k->action);
    if (tn->keys == k->sheet) tn_keys_close(tn);
    if (!json) return;   /* "-" alone is not a number: nothing is sent */
    if (key[0]) tn_set(tn, key, json);
    if (action[0]) tn_emit(tn, action, json);
    free(json);
}

static void keys_press(lv_event_t *e)
{
    keys_t *k = lv_event_get_user_data(e);
    const uint32_t id = lv_buttonmatrix_get_selected_button(k->pad);
    if (id == LV_BUTTONMATRIX_BUTTON_NONE) return;
    const char *t = lv_buttonmatrix_get_button_text(k->pad, id);
    if (!t) return;
    size_t len = strlen(k->typed);
    if (t == k->done) { keys_done(k); return; }
    if (t == k->back) {
        while (len > 0 && ((unsigned char)k->typed[len - 1] & 0xC0) == 0x80) len--;   /* the tail of a letter of several bytes */
        if (len > 0) len--;
        k->typed[len] = 0;
    } else if (t == k->shift) {
        k->mode = k->mode == 1 ? 0 : 1;
        keys_map(k);
    } else if (strcmp(t, "123") == 0 || strcmp(t, "abc") == 0) {
        k->mode = k->mode == 2 ? 0 : 2;
        keys_map(k);
    } else {
        const size_t add = strlen(t);
        if (len + add <= ENTRY_BYTES && (k->max <= 0 || keys_count(k) < k->max)) memcpy(k->typed + len, t, add + 1);
        if (k->mode == 1) { k->mode = 0; keys_map(k); }   /* one capital, then small letters again */
        /* A pin of a set length is sent as its last figure goes in. */
        if (k->kind == ENTRY_PIN && k->max > 0 && keys_count(k) == k->max) { keys_show(k); keys_done(k); return; }
    }
    keys_show(k);
}

/* The key with the tick is in the accent; the rest are styled as one. */
static void keys_draw(lv_event_t *e)
{
    keys_t *k = lv_event_get_user_data(e);
    lv_draw_task_t *task = lv_event_get_draw_task(e);
    const lv_draw_dsc_base_t *base = lv_draw_task_get_draw_dsc(task);
    if (!base || base->part != LV_PART_ITEMS || base->id1 != k->done_id) return;
    const tn_theme_t *t = &k->tn->theme;
    lv_draw_fill_dsc_t *fill = lv_draw_task_get_fill_dsc(task);
    if (fill) fill->color = t->ink ? t->text : t->accent;
    lv_draw_label_dsc_t *label = lv_draw_task_get_label_dsc(task);
    if (label) label->color = t->ink ? t->card : t->on_accent;
}

static void keys_rise(void *o, int32_t v) { lv_obj_set_style_translate_y(o, v, 0); }
static void keys_fade(void *o, int32_t v) { lv_obj_set_style_bg_opa(o, (lv_opa_t)v, 0); }
static void keys_blink(void *o, int32_t v) { lv_obj_set_style_opa(o, v < 550 ? LV_OPA_COVER : LV_OPA_TRANSP, 0); }

static keys_t *keys_open(entry_t *en)
{
    tn_t *tn = en->tn;
    const tn_theme_t *t = &tn->theme;
    tn_keys_close(tn);
    keys_t *k = calloc(1, sizeof *k);
    if (!k) return NULL;
    k->tn = tn;
    k->kind = en->kind;
    k->max = en->max;
    snprintf(k->key, sizeof k->key, "%s", en->key);
    snprintf(k->action, sizeof k->action, "%s", en->action);
    if (!tn_icon_utf8("arrow-fat-up", k->shift)) snprintf(k->shift, sizeof k->shift, "^");
    if (!tn_icon_utf8("backspace", k->back)) snprintf(k->back, sizeof k->back, "<");
    if (!tn_icon_utf8("check", k->done)) snprintf(k->done, sizeof k->done, "OK");
    /* A field of text or of a number starts from what it holds. */
    const cJSON *held = en->kind == ENTRY_PIN ? NULL : tn_value(tn, en->key);
    if (cJSON_IsString(held)) snprintf(k->typed, sizeof k->typed, "%s", held->valuestring);
    else if (cJSON_IsNumber(held)) snprintf(k->typed, sizeof k->typed, "%g", held->valuedouble);

    const int32_t W = lv_display_get_horizontal_resolution(tn->display), H = lv_display_get_vertical_resolution(tn->display);
    const bool wide = en->kind == ENTRY_TEXT;
    lv_obj_t *sheet = box(lv_display_get_layer_top(tn->display));
    k->sheet = sheet;
    tn->keys = sheet;
    lv_obj_set_size(sheet, W, H);
    lv_obj_add_flag(sheet, LV_OBJ_FLAG_CLICKABLE);   /* a touch beside the keys puts them away, and reaches nothing under them */
    lv_obj_set_style_bg_color(sheet, lv_color_black(), 0);
    lv_obj_set_style_text_color(sheet, t->text, 0);
    lv_obj_add_event_cb(sheet, keys_away, LV_EVENT_CLICKED, k);
    lv_obj_add_event_cb(sheet, keys_gone, LV_EVENT_DELETE, k);

    lv_obj_t *panel = box(sheet);
    k->panel = panel;
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);   /* a touch between two keys is not one beside them */
    lv_obj_set_style_bg_color(panel, t->card, 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(panel, tn_px(tn, wide ? 10 : 18), 0);
    lv_obj_set_style_pad_row(panel, tn_px(tn, wide ? 8 : 12), 0);
    const int32_t rule = OS7 ? t->unit : tn_px(tn, 2);
    if (wide) {
        /* Letters: across the foot of the glass, as much of it as the keys need to be hit. */
        int32_t h = H * 64 / 100;
        if (h > tn_px(tn, 330)) h = tn_px(tn, 330);
        lv_obj_set_size(panel, W, h);
        lv_obj_align(panel, LV_ALIGN_BOTTOM_MID, 0, 0);
        if (t->ink || OS7) {
            lv_obj_set_style_border_width(panel, rule, 0);
            lv_obj_set_style_border_side(panel, LV_BORDER_SIDE_TOP, 0);
            lv_obj_set_style_border_color(panel, t->text, 0);
        }
    } else {
        /* Figures: a pad in the middle, its keys large. */
        int32_t w = tn_px(tn, 340), h = tn_px(tn, 440);
        if (w > W - tn_px(tn, 24)) w = W - tn_px(tn, 24);
        if (h > H - tn_px(tn, 24)) h = H - tn_px(tn, 24);
        lv_obj_set_size(panel, w, h);
        lv_obj_center(panel);
        lv_obj_set_style_radius(panel, OS7 ? 0 : tn_px(tn, 22), 0);
        if (t->ink || OS7) {
            lv_obj_set_style_border_width(panel, rule, 0);
            lv_obj_set_style_border_color(panel, t->text, 0);
        }
    }

    /* The head: what is asked for, what is typed, and the way out. */
    lv_obj_t *head = flex(panel, true);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(head, tn_px(tn, 10), 0);
    lv_obj_set_style_pad_hor(head, tn_px(tn, wide ? 6 : 0), 0);
    lv_obj_t *words = flex(head, false);
    lv_obj_set_flex_grow(words, 1);
    lv_obj_set_style_pad_row(words, tn_px(tn, 4), 0);
    const char *title = en->title[0] ? en->title : en->hint;
    if (title[0]) {
        lv_obj_t *l = text(tn, words, title, TN_TYPE_CAPTION, true);
        lv_obj_set_width(l, lv_pct(100));
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(l, lv_font_get_line_height(tn_font(tn, TN_TYPE_CAPTION)));
    }
    const lv_font_t *face = tn_font(tn, TN_TYPE_TITLE);
    const int32_t line_h = lv_font_get_line_height(face);
    if (en->kind == ENTRY_PIN) {
        k->dots = flex(words, true);
        lv_obj_set_height(k->dots, line_h);
        lv_obj_set_flex_align(k->dots, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(k->dots, tn_px(tn, 12), 0);
    } else {
        k->well = box(words);
        lv_obj_set_size(k->well, lv_pct(100), line_h);
        k->line = text(tn, k->well, "", TN_TYPE_TITLE, false);
        lv_obj_set_width(k->line, LV_SIZE_CONTENT);
        k->caret = box(k->well);
        lv_obj_set_size(k->caret, tn_px(tn, 2), line_h * 8 / 10);
        lv_obj_set_y(k->caret, line_h / 10);
        lv_obj_set_style_bg_color(k->caret, t->ink ? t->text : t->accent, 0);
        lv_obj_set_style_bg_opa(k->caret, LV_OPA_COVER, 0);
        if (t->motion) {
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, k->caret);
            lv_anim_set_exec_cb(&a, keys_blink);
            lv_anim_set_values(&a, 0, 1100);
            lv_anim_set_duration(&a, 1100);
            lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
            lv_anim_start(&a);
        }
    }
    lv_obj_t *out = box(head);
    lv_obj_set_size(out, tn_px(tn, 44), tn_px(tn, 44));
    lv_obj_add_flag(out, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(out, keys_away, LV_EVENT_CLICKED, k);
    lv_obj_t *cross = icon(tn, out, "x", 22);
    if (cross) { lv_obj_set_style_text_opa(cross, MUTED_OPA, 0); lv_obj_center(cross); }

    /* The keys: one object for all of them, which is what a small board has room for. */
    lv_obj_t *pad = lv_buttonmatrix_create(panel);
    k->pad = pad;
    lv_obj_remove_style_all(pad);
    lv_obj_remove_flag(pad, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_width(pad, lv_pct(100));
    lv_obj_set_flex_grow(pad, 1);
    const int32_t gap = tn_px(tn, wide ? 6 : 10);
    lv_obj_set_style_pad_row(pad, gap, 0);
    lv_obj_set_style_pad_column(pad, gap, 0);
    /* The letters are in the text's own face, and what it has no glyph for
     * (the arrow, the tick) it finds in the icons. */
    lv_font_t *letters = (lv_font_t *)tn_font(tn, wide ? TN_TYPE_STRONG : TN_TYPE_TITLE);
    if (letters != LV_FONT_DEFAULT && !letters->fallback) letters->fallback = tn_icon_font(tn, wide ? 22 : 26);
    lv_obj_set_style_text_font(pad, letters, LV_PART_ITEMS);
    lv_obj_set_style_text_color(pad, t->text, LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(pad, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(pad, t->ink ? t->card : t->page, LV_PART_ITEMS);
    lv_obj_set_style_radius(pad, OS7 ? 0 : tn_px(tn, wide ? 8 : 16), LV_PART_ITEMS);
    if (t->ink || OS7) {
        lv_obj_set_style_border_width(pad, OS7 ? t->unit : tn_px(tn, 1), LV_PART_ITEMS);
        lv_obj_set_style_border_color(pad, t->text, LV_PART_ITEMS);
    } else {
        /* Under a finger. Paper is not told: it would print the key twice for every letter. */
        lv_obj_set_style_bg_color(pad, t->line, LV_PART_ITEMS | LV_STATE_PRESSED);
    }
    lv_obj_add_flag(pad, LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS);
    lv_obj_add_event_cb(pad, keys_draw, LV_EVENT_DRAW_TASK_ADDED, k);
    lv_obj_add_event_cb(pad, keys_press, LV_EVENT_VALUE_CHANGED, k);
    keys_map(k);
    keys_show(k);

    if (tn->alerts) lv_obj_move_foreground(tn->alerts);   /* the door bell is still seen over them */
    if (tn->veil) lv_obj_move_foreground(tn->veil);
    if (t->ink) return k;   /* paper: no shade over the page, and nothing rises */
    lv_obj_set_style_bg_opa(sheet, 120, 0);
    if (!t->motion) return k;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, panel);
    lv_anim_set_exec_cb(&a, keys_rise);
    lv_anim_set_values(&a, wide ? lv_obj_get_height(panel) : tn_px(tn, 40), 0);
    lv_anim_set_duration(&a, 240);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_early_apply(&a, true);
    lv_anim_start(&a);
    lv_anim_set_var(&a, sheet);
    lv_anim_set_exec_cb(&a, keys_fade);
    lv_anim_set_values(&a, 0, 120);
    lv_anim_start(&a);
    return k;
}

static void entry_tap(lv_event_t *e) { keys_open(lv_event_get_user_data(e)); }

/* The pad, asking for a code the scene holds. */
static keys_t *keys_ask(tn_t *tn, const char *code, const char *title)
{
    entry_t ask = {.tn = tn, .kind = ENTRY_PIN, .max = (int)strlen(code)};
    snprintf(ask.title, sizeof ask.title, "%s", title);
    keys_t *k = keys_open(&ask);
    if (k) snprintf(k->code, sizeof k->code, "%s", code);
    return k;
}

/* The scene's code: "pin" on the document, a string or a number. */
static bool scene_pin(const tn_t *tn, const cJSON *own, char *out, size_t len)
{
    const cJSON *v = own ? own : cJSON_GetObjectItemCaseSensitive(tn->scene, "pin");
    if (cJSON_IsString(v) && v->valuestring[0]) { snprintf(out, len, "%s", v->valuestring); return true; }
    if (cJSON_IsNumber(v)) { snprintf(out, len, "%.0f", v->valuedouble); return true; }
    return false;
}

/* ---- a guard: a tap that is asked about before it counts ---------------------------
 *
 * "guard" on a node that a tap acts on (a toggle, a button, a key, a box with
 * an action, anything with "do" or "opens"): "confirm" asks first, with two
 * keys; "pin" asks for the scene's code ("pin" on the document, or "code" in
 * the guard). As an object: {"kind", "title", "text", "yes", "no", "code"}.
 * Only when the answer is yes, or the code is right, does the node get its
 * tap. A guard covers the whole node, so it is for things that are tapped: a
 * bar or a dial under one cannot be dragged, and a hold does nothing.
 *
 * The code is in the scene, which the device and the server both keep as it
 * is written. That makes a guard a fence against a child's finger or a slip,
 * not a safe: what must be secret (an alarm's own code) is typed into an
 * "entry" and checked by the house. */
typedef struct { tn_t *tn; lv_obj_t *target, *sheet; } confirm_t;

static void confirm_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }
static void confirm_no(lv_event_t *e)
{
    confirm_t *c = lv_event_get_user_data(e);
    if (c->tn->keys == c->sheet) tn_keys_close(c->tn);
}
static void confirm_yes(lv_event_t *e)
{
    confirm_t *c = lv_event_get_user_data(e);
    tn_t *tn = c->tn;
    lv_obj_t *target = c->target;
    if (tn->keys == c->sheet) tn_keys_close(tn);
    if (target && lv_obj_is_valid(target)) lv_obj_send_event(target, LV_EVENT_CLICKED, NULL);
}

static lv_obj_t *confirm_key(tn_t *tn, lv_obj_t *row, const char *word, bool strong)
{
    const tn_theme_t *t = &tn->theme;
    const bool grey = t->ink && !t->colour;   /* paper with no colour: the strong key is ink */
    lv_obj_t *key = box(row);
    lv_obj_set_height(key, tn_px(tn, 56));
    lv_obj_set_flex_grow(key, 1);
    lv_obj_add_flag(key, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(key, OS7 ? 0 : tn_px(tn, 16), 0);
    lv_obj_set_style_bg_opa(key, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(key, strong ? (grey ? t->text : t->accent) : (t->ink ? t->card : t->page), 0);
    if (!strong && (t->ink || OS7)) {
        lv_obj_set_style_border_width(key, OS7 ? t->unit : tn_px(tn, 2), 0);
        lv_obj_set_style_border_color(key, t->text, 0);
    }
    lv_obj_t *l = text(tn, key, word, TN_TYPE_STRONG, false);
    lv_obj_set_style_text_color(l, strong ? (grey ? t->card : t->on_accent) : t->text, 0);
    lv_obj_center(l);
    return key;
}

static void confirm_open(tn_t *tn, lv_obj_t *target, const cJSON *spec)
{
    const tn_theme_t *t = &tn->theme;
    tn_keys_close(tn);
    confirm_t *c = calloc(1, sizeof *c);
    if (!c) return;
    c->tn = tn;
    c->target = target;
    const int32_t W = lv_display_get_horizontal_resolution(tn->display), H = lv_display_get_vertical_resolution(tn->display);
    lv_obj_t *sheet = box(lv_display_get_layer_top(tn->display));
    c->sheet = sheet;
    tn->keys = sheet;
    lv_obj_set_size(sheet, W, H);
    lv_obj_add_flag(sheet, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(sheet, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(sheet, t->ink ? LV_OPA_TRANSP : 120, 0);
    lv_obj_set_style_text_color(sheet, t->text, 0);
    lv_obj_add_event_cb(sheet, confirm_no, LV_EVENT_CLICKED, c);
    lv_obj_add_event_cb(sheet, confirm_gone, LV_EVENT_DELETE, c);
    lv_obj_t *panel = box(sheet);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);
    int32_t w = tn_px(tn, 380);
    if (w > W - tn_px(tn, 24)) w = W - tn_px(tn, 24);
    lv_obj_set_size(panel, w, LV_SIZE_CONTENT);
    lv_obj_center(panel);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(panel, tn_px(tn, 22), 0);
    lv_obj_set_style_pad_row(panel, tn_px(tn, 10), 0);
    lv_obj_set_style_radius(panel, OS7 ? 0 : tn_px(tn, 22), 0);
    lv_obj_set_style_bg_color(panel, t->card, 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    if (t->ink || OS7) {
        lv_obj_set_style_border_width(panel, OS7 ? t->unit : tn_px(tn, 2), 0);
        lv_obj_set_style_border_color(panel, t->text, 0);
    }
    lv_obj_t *title = text(tn, panel, tn_str(spec, "title", "Are you sure?"), TN_TYPE_TITLE, false);
    lv_obj_set_width(title, lv_pct(100));
    const char *more = tn_str(spec, "text", NULL);
    if (more) {
        lv_obj_t *l = text(tn, panel, more, TN_TYPE_BODY, true);
        lv_obj_set_width(l, lv_pct(100));
    }
    lv_obj_t *row = flex(panel, true);
    lv_obj_set_style_pad_column(row, tn_px(tn, 12), 0);
    lv_obj_set_style_pad_top(row, tn_px(tn, 10), 0);
    lv_obj_add_event_cb(confirm_key(tn, row, tn_str(spec, "no", "Cancel"), false), confirm_no, LV_EVENT_CLICKED, c);
    lv_obj_add_event_cb(confirm_key(tn, row, tn_str(spec, "yes", "Yes"), true), confirm_yes, LV_EVENT_CLICKED, c);
    /* An alert is still seen over a question asked from the page. One asked
     * from the alert itself (the key that opens the door, on the door bell)
     * stands over it: under it, nobody could answer. */
    bool from_alert = false;
    for (lv_obj_t *o = target; o && tn->alerts; o = lv_obj_get_parent(o)) from_alert |= o == tn->alerts;
    if (tn->alerts && !from_alert) lv_obj_move_foreground(tn->alerts);
    if (tn->veil) lv_obj_move_foreground(tn->veil);
}

typedef struct { tn_t *tn; lv_obj_t *target; const cJSON *spec; } guard_t;

static void guard_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }
static void guard_tap(lv_event_t *e)
{
    guard_t *g = lv_event_get_user_data(e);
    tn_t *tn = g->tn;
    const char *kind = cJSON_IsString(g->spec) ? g->spec->valuestring : tn_str(g->spec, "kind", "confirm");
    char code[24];
    if (strcmp(kind, "pin") == 0 && scene_pin(tn, cJSON_GetObjectItemCaseSensitive(g->spec, "code"), code, sizeof code)) {
        keys_t *k = keys_ask(tn, code, tn_str(g->spec, "title", "Code"));
        if (k) k->target = g->target;
        return;
    }
    confirm_open(tn, g->target, g->spec);   /* a pin with no code to check is asked about instead */
}

static void guards(tn_t *tn, lv_obj_t *o, const cJSON *node)
{
    const cJSON *spec = cJSON_GetObjectItemCaseSensitive(node, "guard");
    if (!cJSON_IsString(spec) && !cJSON_IsObject(spec)) return;
    guard_t *g = calloc(1, sizeof *g);
    if (!g) return;
    g->tn = tn;
    g->target = o;
    g->spec = spec;
    /* A sheet of nothing over the node: it takes the tap the node would have had. */
    lv_obj_t *over = box(o);
    lv_obj_add_flag(over, LV_OBJ_FLAG_FLOATING | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(over, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(over, -lv_obj_get_style_pad_left(o, 0), -lv_obj_get_style_pad_top(o, 0));
    lv_obj_add_event_cb(over, guard_tap, LV_EVENT_CLICKED, g);
    lv_obj_add_event_cb(over, guard_gone, LV_EVENT_DELETE, g);
}

/* ---- the lock ------------------------------------------------------------------------
 *
 * "lock" on the document: {"after": seconds, "bind": key, "pin": code}. The
 * glass locks when nobody has touched it for "after" seconds, and while the
 * value under "bind" is on (the house says so: somebody is cleaning, the
 * children are up). Locked, the page is still seen and still follows its
 * values, and no touch reaches it; a small lock at the corner says why. With
 * a code (the lock's own "pin", or the document's) a touch brings the pad and
 * the right code opens it, until it is next left alone, or the value has been
 * off and comes on again. Without a code only the value opens it, and being
 * left alone does not lock it: there would be no way back in. */
static void lock_tap(lv_event_t *e)
{
    tn_t *tn = lv_event_get_user_data(e);
    const cJSON *spec = cJSON_GetObjectItemCaseSensitive(tn->scene, "lock");
    char code[24];
    if (!scene_pin(tn, cJSON_GetObjectItemCaseSensitive(spec, "pin"), code, sizeof code)) return;
    keys_t *k = keys_ask(tn, code, tn_str(spec, "title", "Locked"));
    if (k) k->unlocks = true;
}

static void lock_opened(tn_t *tn)
{
    tn->locked = false;
    tn->lock_passed = true;   /* until the value that locked it has been off */
    lv_display_trigger_activity(tn->display);
    if (tn->lock) { lv_obj_delete(tn->lock); tn->lock = NULL; }
}

void tn_lock_tick(tn_t *tn)
{
    const cJSON *spec = tn->scene ? cJSON_GetObjectItemCaseSensitive(tn->scene, "lock") : NULL;
    bool want = false;
    if (cJSON_IsObject(spec)) {
        char code[24];
        const bool has_code = scene_pin(tn, cJSON_GetObjectItemCaseSensitive(spec, "pin"), code, sizeof code);
        const char *key = tn_str(spec, "bind", NULL);
        const bool told = key && truthy(tn_value(tn, key));
        if (!told) tn->lock_passed = false;
        const double after = tn_num(spec, "after", 0);
        const bool idle = has_code && after > 0 && lv_display_get_inactive_time(tn->display) >= (uint32_t)(after * 1000);
        if (!tn->locked) want = idle || (told && !tn->lock_passed);
        else if (has_code) want = told || after > 0;   /* it stays locked until the code, unless the value was its only lock and let go */
        else want = told;
    }
    tn->locked = want;
    if (want == (tn->lock != NULL)) return;
    if (!want) { lv_obj_delete(tn->lock); tn->lock = NULL; return; }
    tn_keys_close(tn);
    lv_obj_t *over = box(lv_display_get_layer_top(tn->display));
    tn->lock = over;
    lv_obj_set_size(over, lv_pct(100), lv_pct(100));
    lv_obj_add_flag(over, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(over, lock_tap, LV_EVENT_CLICKED, tn);
    const tn_theme_t *t = &tn->theme;
    lv_obj_t *badge = box(over);
    lv_obj_set_size(badge, tn_px(tn, 40), tn_px(tn, 40));
    lv_obj_align(badge, LV_ALIGN_TOP_RIGHT, -tn_px(tn, 10), tn_px(tn, 10));
    lv_obj_set_style_radius(badge, OS7 ? 0 : LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(badge, t->text, 0);
    lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
    lv_obj_t *glyph = icon(tn, badge, "lock", 22);
    if (glyph) { lv_obj_set_style_text_color(glyph, t->card, 0); lv_obj_center(glyph); }
    lv_obj_move_background(over);   /* under an alert and under the keys: the door bell is still answered */
}


static void entry_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)first;
    entry_t *en = b->state;
    char figure[32];
    const char *says = NULL;
    if (en->kind != ENTRY_PIN) {
        if (cJSON_IsString(value) && value->valuestring[0]) says = value->valuestring;
        else if (cJSON_IsNumber(value)) { snprintf(figure, sizeof figure, "%g", value->valuedouble); says = figure; }
    }
    lv_label_set_text(en->shown, says ? says : en->hint);
    lv_obj_set_style_text_opa(en->shown, says ? LV_OPA_COVER : MUTED_OPA, 0);
}

static lv_obj_t *build_entry(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const tn_theme_t *t = &tn->theme;
    entry_t *en = calloc(1, sizeof *en);
    if (!en) return NULL;
    en->tn = tn;
    const char *kind = tn_str(node, "kind", "text");
    en->kind = strcmp(kind, "pin") == 0 ? ENTRY_PIN : strcmp(kind, "number") == 0 ? ENTRY_NUMBER : ENTRY_TEXT;
    en->max = (int)tn_num(node, "max", 0);
    snprintf(en->key, sizeof en->key, "%s", tn_str(node, "bind", ""));
    snprintf(en->action, sizeof en->action, "%s", tn_str(node, "action", ""));
    snprintf(en->hint, sizeof en->hint, "%s", tn_str(node, "hint", en->kind == ENTRY_PIN ? "Code" : ""));
    snprintf(en->title, sizeof en->title, "%s", tn_str(node, "title", ""));

    lv_obj_t *o = flex(parent, true);
    int32_t v;
    lv_obj_set_width(o, length_of(tn, node, "w", &v) ? v : lv_pct(100));
    lv_obj_set_height(o, tn_px(tn, (int32_t)tn_num(node, "size", 52)));
    lv_obj_set_flex_align(o, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(o, tn_px(tn, 16), 0);
    lv_obj_set_style_pad_column(o, tn_px(tn, 10), 0);
    lv_obj_set_style_radius(o, OS7 ? 0 : tn_px(tn, 14), 0);
    lv_obj_set_style_text_color(o, t->text, 0);
    lv_obj_set_style_border_width(o, OS7 ? t->unit : t->ink ? tn_px(tn, 2) : tn_px(tn, 1), 0);
    lv_obj_set_style_border_color(o, t->ink || OS7 ? t->text : t->line, 0);
    if (!t->ink) {
        lv_obj_set_style_bg_color(o, t->page, 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(o, t->accent, LV_STATE_PRESSED);
    }
    lv_obj_t *glyph = icon(tn, o, tn_str(node, "icon", NULL), 20);
    if (glyph) lv_obj_set_style_text_opa(glyph, MUTED_OPA, 0);
    en->shown = text(tn, o, en->hint, TN_TYPE_BODY, true);
    lv_obj_set_flex_grow(en->shown, 1);
    lv_label_set_long_mode(en->shown, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(en->shown, lv_font_get_line_height(tn_font(tn, TN_TYPE_BODY)));
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o, entry_tap, LV_EVENT_CLICKED, en);
    tn_bind(tn, en->key, o, entry_apply, en);   /* the binding owns en */
    return o;
}

/* ---- a timer that counts down on the glass ----------------------------------------
 *
 * {"type": "timer", "key", "label", "icon", "presets": [1, 5, 10], "action",
 * "action_done"}. A kitchen timer: the keys add minutes, the round key starts
 * and holds it, the cross clears it. It is kept as a value under "key"
 * ({"left": seconds, "running", "done"}), so it goes on counting whatever page
 * is up, a scene can show "<key>.left" anywhere, and an alert with
 * "while": "<key>.done" tells the whole house it has run out. "action" is sent
 * with the seconds it was started with (0 when cleared), "action_done" when it
 * runs out. It counts by the glass's own clock and does not outlast a restart. */
#define TIMER_SLOTS 4

static double timer_num(const cJSON *state, const char *field) { return tn_num(state, field, 0); }

/* Write the timer's value: what is left, whether it runs, whether it has run out. */
static void timer_put(tn_t *tn, const char *key, double left, bool running, bool done, double ends)
{
    char json[160];
    snprintf(json, sizeof json, "{\"left\":%d,\"running\":%s,\"done\":%s,\"ends\":%.0f}", (int)(left + 0.5), running ? "true" : "false",
             done ? "true" : "false", ends);
    tn_set(tn, key, json);
}

/* Once a second, for every timer the scene has shown: count, and say so when one runs out. */
static void timers_tick(tn_t *tn)
{
    for (int i = 0; i < TIMER_SLOTS; i++) {
        if (!tn->timers[i].key[0]) continue;
        const cJSON *state = tn_value(tn, tn->timers[i].key);
        if (!cJSON_IsObject(state) || !tn_flag(state, "running", false)) continue;
        const double left = (timer_num(state, "ends") - (double)lv_tick_get()) / 1000.0;
        if (left > 0) { timer_put(tn, tn->timers[i].key, left, true, false, timer_num(state, "ends")); continue; }
        timer_put(tn, tn->timers[i].key, 0, false, true, 0);
        if (tn->timers[i].done[0]) tn_emit(tn, tn->timers[i].done, "null");
    }
}

typedef struct { tn_t *tn; lv_obj_t *card, *figure, *word, *go, *top, *keys; char key[40], action[48]; int presets[4], preset_count; } countdown_t;

/* A narrow card: the time goes down a size before it would run under the key
 * that starts it, and the largest of the keys that add go, one by one, before
 * any key would leave the card. */
static void timer_fit(lv_event_t *e)
{
    countdown_t *t = lv_event_get_user_data(e);
    lv_obj_t *row = lv_event_get_current_target_obj(e);
    const int32_t room = lv_obj_get_content_width(row);
    if (room <= 0) return;
    if (row == t->top) {
        const int32_t need = lv_obj_get_width(t->figure) + lv_obj_get_style_pad_column(row, 0) + lv_obj_get_width(t->go);
        if (need <= room) return;
        const lv_font_t *now = lv_obj_get_style_text_font(t->figure, 0);
        const lv_font_t *smaller = now == tn_font(t->tn, TN_TYPE_NUMBER) ? tn_font(t->tn, TN_TYPE_TITLE)
                                 : now == tn_font(t->tn, TN_TYPE_TITLE) ? tn_font(t->tn, TN_TYPE_STRONG) : NULL;
        if (smaller) lv_obj_set_style_text_font(t->figure, smaller, 0);
        else if (lv_obj_get_width(t->go) > tn_px(t->tn, 40)) lv_obj_set_size(t->go, tn_px(t->tn, 40), tn_px(t->tn, 40));   /* and last, the key */
        return;
    }
    const int32_t gap = lv_obj_get_style_pad_column(row, 0);
    int32_t need = 0;
    const int n = (int)lv_obj_get_child_count(row);
    for (int i = 0; i < n; i++) {
        lv_obj_t *k = lv_obj_get_child(row, i);
        if (!lv_obj_has_flag(k, LV_OBJ_FLAG_HIDDEN)) need += lv_obj_get_width(k) + (need ? gap : 0);
    }
    for (int i = t->preset_count - 1; i >= 1 && need > room; i--) {
        lv_obj_t *k = lv_obj_get_child(row, i);
        if (lv_obj_has_flag(k, LV_OBJ_FLAG_HIDDEN)) continue;
        need -= lv_obj_get_width(k) + gap;
        lv_obj_add_flag(k, LV_OBJ_FLAG_HIDDEN);
    }
}

static void timer_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)first;
    countdown_t *t = b->state;
    const int left = (int)timer_num(value, "left");
    const bool running = tn_flag(value, "running", false), done = tn_flag(value, "done", false);
    lv_label_set_text_fmt(t->figure, "%02d:%02d", left / 60, left % 60);
    lv_label_set_text(t->word, done ? "Time is up" : running ? "Running" : left > 0 ? "Held" : "Ready");
    char glyph[5];
    if (tn_icon_utf8(running ? "pause" : "play", glyph)) lv_label_set_text(lv_obj_get_child(t->go, 0), glyph);
    /* Run out: the card turns to the accent until it is touched. */
    const tn_theme_t *th = &tn->theme;
    const bool grey = th->ink && !th->colour;
    lv_obj_set_style_bg_color(t->card, done ? (grey ? th->text : th->accent) : th->card, 0);
    lv_obj_set_style_text_color(t->card, done ? (grey ? th->card : th->on_accent) : th->text, 0);
}

static void timer_add(lv_event_t *e)
{
    countdown_t *t = lv_event_get_user_data(e);
    tn_t *tn = t->tn;
    const cJSON *state = tn_value(tn, t->key);
    const bool running = tn_flag(state, "running", false);
    const int minutes = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target_obj(e));
    double left = running ? (timer_num(state, "ends") - (double)lv_tick_get()) / 1000.0 : tn_flag(state, "done", false) ? 0 : timer_num(state, "left");
    if (left < 0) left = 0;
    left += minutes * 60;
    if (left > 99 * 60 + 59) left = 99 * 60 + 59;
    timer_put(tn, t->key, left, running, false, running ? (double)lv_tick_get() + left * 1000 : 0);
}

static void timer_go(lv_event_t *e)
{
    countdown_t *t = lv_event_get_user_data(e);
    tn_t *tn = t->tn;
    const cJSON *state = tn_value(tn, t->key);
    if (tn_flag(state, "running", false)) {   /* hold it where it is */
        double left = (timer_num(state, "ends") - (double)lv_tick_get()) / 1000.0;
        timer_put(tn, t->key, left < 0 ? 0 : left, false, false, 0);
        return;
    }
    const double left = tn_flag(state, "done", false) ? 0 : timer_num(state, "left");
    if (left <= 0) { timer_put(tn, t->key, 0, false, false, 0); return; }   /* nothing to count: a touch only puts "time is up" away */
    timer_put(tn, t->key, left, true, false, (double)lv_tick_get() + left * 1000);
    if (t->action[0]) {
        char seconds[16];
        snprintf(seconds, sizeof seconds, "%d", (int)(left + 0.5));
        tn_emit(tn, t->action, seconds);
    }
}

static void timer_clear(lv_event_t *e)
{
    countdown_t *t = lv_event_get_user_data(e);
    timer_put(t->tn, t->key, 0, false, false, 0);
    if (t->action[0]) tn_emit(t->tn, t->action, "0");
}

static lv_obj_t *build_timer(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const tn_theme_t *th = &tn->theme;
    countdown_t *t = calloc(1, sizeof *t);
    if (!t) return NULL;
    t->tn = tn;
    snprintf(t->key, sizeof t->key, "%s", tn_str(node, "key", "timer"));
    snprintf(t->action, sizeof t->action, "%s", tn_str(node, "action", ""));
    const cJSON *presets = cJSON_GetObjectItemCaseSensitive(node, "presets"), *p;
    cJSON_ArrayForEach(p, presets) if (t->preset_count < 4 && cJSON_IsNumber(p) && p->valuedouble > 0) t->presets[t->preset_count++] = (int)p->valuedouble;
    if (t->preset_count == 0) { t->presets[0] = 1; t->presets[1] = 5; t->presets[2] = 10; t->preset_count = 3; }
    /* The scene's timers are counted whatever page is up: this one is told to the glass. */
    int slot = -1;
    for (int i = 0; i < TIMER_SLOTS; i++) {
        if (strcmp(tn->timers[i].key, t->key) == 0) { slot = i; break; }
        if (slot < 0 && !tn->timers[i].key[0]) slot = i;
    }
    if (slot >= 0) {
        snprintf(tn->timers[slot].key, sizeof tn->timers[slot].key, "%s", t->key);
        snprintf(tn->timers[slot].done, sizeof tn->timers[slot].done, "%s", tn_str(node, "action_done", ""));
    }
    if (!cJSON_IsObject(tn_value(tn, t->key))) timer_put(tn, t->key, 0, false, false, 0);

    lv_obj_t *c = card(tn, parent);
    t->card = c;
    header(tn, c, node);
    lv_obj_t *top = flex(c, true);
    lv_obj_set_flex_grow(top, 1);
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_t *words = flex(top, false);
    lv_obj_set_flex_grow(words, 1);
    t->figure = text(tn, words, "00:00", TN_TYPE_NUMBER, false);
    t->word = text(tn, words, "", TN_TYPE_CAPTION, true);
    /* The key that starts it stands by the time it starts, where there is
     * always room for it; the keys that add and clear go under it in one
     * close row, which fits a card a third of a wide glass across. */
    t->go = round_key(tn, top, "play", 52, NULL);
    lv_obj_add_event_cb(t->go, timer_go, LV_EVENT_CLICKED, t);
    lv_obj_t *keys = flex(c, true);
    lv_obj_set_flex_align(keys, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(keys, tn_px(tn, 6), 0);
    lv_obj_set_style_pad_top(keys, tn_px(tn, 8), 0);
    for (int i = 0; i < t->preset_count; i++) {
        lv_obj_t *k = box(keys);
        lv_obj_set_size(k, LV_SIZE_CONTENT, tn_px(tn, 44));
        lv_obj_set_style_min_width(k, tn_px(tn, 44), 0);
        lv_obj_set_style_pad_hor(k, tn_px(tn, 8), 0);
        lv_obj_add_flag(k, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(k, OS7 ? 0 : LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(k, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(k, th->ink || OS7 ? th->card : th->line, 0);   /* System 7's line is its ink */
        lv_obj_set_style_text_color(k, th->text, 0);
        if (th->ink || OS7) {
            lv_obj_set_style_border_width(k, OS7 ? th->unit : tn_px(tn, 2), 0);
            lv_obj_set_style_border_color(k, th->text, 0);
        }
        char word[12];
        snprintf(word, sizeof word, "+%d", t->presets[i]);
        lv_obj_center(text(tn, k, word, TN_TYPE_STRONG, false));
        lv_obj_set_user_data(k, (void *)(intptr_t)t->presets[i]);
        lv_obj_add_event_cb(k, timer_add, LV_EVENT_CLICKED, t);
    }
    lv_obj_add_event_cb(round_key(tn, keys, "x", 40, NULL), timer_clear, LV_EVENT_CLICKED, t);
    t->top = top;
    t->keys = keys;
    lv_obj_add_event_cb(top, timer_fit, LV_EVENT_LAYOUT_CHANGED, t);
    lv_obj_add_event_cb(keys, timer_fit, LV_EVENT_LAYOUT_CHANGED, t);
    tn_bind(tn, t->key, c, timer_apply, t);
    return c;
}

/* ---- picker: a time, set an hour and a few minutes at a touch ----------------------
 *
 * {"type": "picker", "bind", "action", "step": 5}. The value under "bind" is a
 * time of day, "07:30" (seconds after it are kept off). A key above and below
 * each of the two figures moves it; the new time is written at once and sent
 * with "action", as "HH:MM". */
typedef struct { tn_t *tn; lv_obj_t *hour, *minute; char key[64], action[48]; int step; } picker_t;

static void picker_read(const tn_t *tn, const picker_t *p, int *h, int *m)
{
    const cJSON *v = tn_value(tn, p->key);
    *h = 7; *m = 0;
    if (cJSON_IsString(v)) sscanf(v->valuestring, "%d:%d", h, m);
    *h = ((*h % 24) + 24) % 24;
    *m = ((*m % 60) + 60) % 60;
}

static void picker_apply(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)value; (void)first;
    picker_t *p = b->state;
    int h, m;
    picker_read(tn, p, &h, &m);
    lv_label_set_text_fmt(p->hour, "%02d", h);
    lv_label_set_text_fmt(p->minute, "%02d", m);
}

static void picker_tap(lv_event_t *e)
{
    picker_t *p = lv_event_get_user_data(e);
    const int by = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target_obj(e));   /* 1, -1 an hour; 2, -2 the minutes */
    int h, m;
    picker_read(p->tn, p, &h, &m);
    if (by == 1 || by == -1) h = (h + by + 24) % 24;
    else {
        /* To the next step up or down, so 07:32 goes to 07:35 and not 07:37. */
        m = by > 0 ? (m / p->step + 1) * p->step : ((m + p->step - 1) / p->step - 1) * p->step;
        m = ((m % 60) + 60) % 60;
    }
    char json[16];
    snprintf(json, sizeof json, "\"%02d:%02d\"", h, m);
    tn_set(p->tn, p->key, json);
    if (p->action[0]) tn_emit(p->tn, p->action, json);
}

static lv_obj_t *picker_column(tn_t *tn, lv_obj_t *row, picker_t *p, int by, int32_t size, lv_obj_t **figure_out)
{
    lv_obj_t *col = box(row);
    lv_obj_set_size(col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(col, tn_px(tn, 4), 0);
    lv_obj_t *up = round_key(tn, col, "plus", size, NULL);
    lv_obj_set_user_data(up, (void *)(intptr_t)by);
    lv_obj_add_event_cb(up, picker_tap, LV_EVENT_CLICKED, p);
    *figure_out = text(tn, col, "00", TN_TYPE_NUMBER, false);
    lv_obj_t *down = round_key(tn, col, "minus", size, NULL);
    lv_obj_set_user_data(down, (void *)(intptr_t)-by);
    lv_obj_add_event_cb(down, picker_tap, LV_EVENT_CLICKED, p);
    return col;
}

static lv_obj_t *build_picker(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    picker_t *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->tn = tn;
    snprintf(p->key, sizeof p->key, "%s", tn_str(node, "bind", "time"));
    snprintf(p->action, sizeof p->action, "%s", tn_str(node, "action", ""));
    p->step = (int)tn_num(node, "step", 5);
    if (p->step < 1 || p->step > 30) p->step = 5;
    lv_obj_t *row = box(parent);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, tn_px(tn, 10), 0);
    lv_obj_set_style_text_color(row, tn->theme.text, 0);
    const int32_t size = (int32_t)tn_num(node, "size", 44);
    picker_column(tn, row, p, 1, size, &p->hour);
    text(tn, row, ":", TN_TYPE_NUMBER, true);
    picker_column(tn, row, p, 2, size, &p->minute);
    tn_bind(tn, p->key, row, picker_apply, p);
    return row;
}

/* ---- the alarm ------------------------------------------------------------------------
 *
 * "alarm" on the document: {"at": key, "on": key, "title", "action",
 * "snooze": minutes}. When the glass's clock reaches the time held under "at"
 * ("07:30") and the value under "on" is on (or there is no "on"), the glass
 * rings: over every page and over a locked glass, the time large, and two
 * keys. "Stop" puts it away; "Snooze" brings it back in "snooze" minutes (9).
 * "action" is sent with "ringing", "snoozed" or "stopped", so the house can
 * make the noise. A glass that sleeps between its wakes does not ring. */
static void ring_close(tn_t *tn, const char *why, bool snooze)
{
    const cJSON *spec = cJSON_GetObjectItemCaseSensitive(tn->scene, "alarm");
    if (tn->ringing) { lv_obj_delete_async(tn->ringing); tn->ringing = NULL; }
    struct tm now;
    if (snooze && time_now(tn, &now)) tn->alarm_again = (now.tm_hour * 60 + now.tm_min + (int)tn_num(spec, "snooze", 9)) % 1440;
    else tn->alarm_again = -1;
    const char *action = tn_str(spec, "action", NULL);
    if (action) {
        char json[16];
        snprintf(json, sizeof json, "\"%s\"", why);
        tn_emit(tn, action, json);
    }
}
static void ring_stop(lv_event_t *e) { ring_close(lv_event_get_user_data(e), "stopped", false); }
static void ring_snooze(lv_event_t *e) { ring_close(lv_event_get_user_data(e), "snoozed", true); }
static void ring_blink(void *o, int32_t v) { lv_obj_set_style_opa(o, (lv_opa_t)v, 0); }

static void ring_open(tn_t *tn, const cJSON *spec, const struct tm *now)
{
    if (tn->ringing) return;
    const tn_theme_t *t = &tn->theme;
    const bool grey = t->ink && !t->colour;
    tn_keys_close(tn);
    lv_obj_t *sheet = box(lv_display_get_layer_top(tn->display));
    tn->ringing = sheet;
    lv_obj_set_size(sheet, lv_pct(100), lv_pct(100));
    lv_obj_add_flag(sheet, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(sheet, grey ? t->card : t->accent, 0);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(sheet, grey ? t->text : t->on_accent, 0);
    lv_obj_set_flex_flow(sheet, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(sheet, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(sheet, tn_px(tn, 14), 0);
    lv_obj_t *bell = icon(tn, sheet, "alarm", 56);
    if (bell && t->motion) {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, bell);
        lv_anim_set_exec_cb(&a, ring_blink);
        lv_anim_set_values(&a, 255, 70);
        lv_anim_set_duration(&a, 500);
        lv_anim_set_playback_duration(&a, 500);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);
    }
    text(tn, sheet, tn_str(spec, "title", "Alarm"), TN_TYPE_TITLE, false);
    lv_obj_t *figure = text(tn, sheet, "", TN_TYPE_HERO, false);
    lv_label_set_text_fmt(figure, "%02d:%02d", now->tm_hour, now->tm_min);
    lv_obj_t *row = box(sheet);
    lv_obj_set_size(row, tn_px(tn, 420) < lv_display_get_horizontal_resolution(tn->display) - tn_px(tn, 32) ? tn_px(tn, 420) : lv_pct(90), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, tn_px(tn, 14), 0);
    lv_obj_set_style_pad_top(row, tn_px(tn, 10), 0);
    const struct { const char *word; lv_event_cb_t does; bool strong; } KEYS[2] = {{"Snooze", ring_snooze, false}, {"Stop", ring_stop, true}};
    for (int i = 0; i < 2; i++) {
        lv_obj_t *key = box(row);
        lv_obj_set_height(key, tn_px(tn, 64));
        lv_obj_set_flex_grow(key, 1);
        lv_obj_add_flag(key, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(key, OS7 ? 0 : tn_px(tn, 18), 0);
        lv_obj_set_style_bg_opa(key, LV_OPA_COVER, 0);
        /* On the accent the keys are the page's own two tones; on grey paper, ink and paper. */
        lv_obj_set_style_bg_color(key, KEYS[i].strong ? (grey ? t->text : t->on_accent) : (grey ? t->card : t->accent), 0);
        lv_obj_set_style_border_width(key, tn_px(tn, 2), 0);
        lv_obj_set_style_border_color(key, grey ? t->text : t->on_accent, 0);
        lv_obj_t *l = text(tn, key, KEYS[i].word, TN_TYPE_STRONG, false);
        lv_obj_set_style_text_color(l, KEYS[i].strong ? (grey ? t->card : t->accent) : (grey ? t->text : t->on_accent), 0);
        lv_obj_center(l);
        lv_obj_add_event_cb(key, KEYS[i].does, LV_EVENT_CLICKED, tn);
    }
    if (tn->veil) lv_obj_move_foreground(tn->veil);
    lv_display_trigger_activity(tn->display);   /* a resting glass wakes to ring */
    const char *action = tn_str(spec, "action", NULL);
    if (action) tn_emit(tn, action, "\"ringing\"");
}

static void alarm_tick(tn_t *tn)
{
    const cJSON *spec = tn->scene ? cJSON_GetObjectItemCaseSensitive(tn->scene, "alarm") : NULL;
    struct tm now;
    if (!cJSON_IsObject(spec) || !time_now(tn, &now)) return;
    const int minute = now.tm_hour * 60 + now.tm_min;
    if (minute == tn->alarm_rang) return;   /* this minute has had its ring */
    const char *on_key = tn_str(spec, "on", NULL);
    int h = -1, m = 0;
    const cJSON *at = tn_value(tn, tn_str(spec, "at", NULL));
    if (cJSON_IsString(at)) sscanf(at->valuestring, "%d:%d", &h, &m);
    const bool due = h >= 0 && h * 60 + m == minute && (!on_key || truthy(tn_value(tn, on_key)));
    if (!due && minute != tn->alarm_again) return;
    tn->alarm_rang = minute;
    tn->alarm_again = -1;
    ring_open(tn, spec, &now);
}

/* ---- containers ----------------------------------------------------------- */

static void grid_gone(lv_event_t *e) { free(lv_event_get_user_data(e)); }

static lv_obj_t *build_grid(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    int cols = (int)tn_num(node, "cols", 2), rows = (int)tn_num(node, "rows", 2);
    if (cols < 1) cols = 1;
    if (rows < 1) rows = 1;
    if (cols > 12) cols = 12;
    if (rows > 12) rows = 12;
    /* LVGL keeps the pointers, so the two templates live as long as the grid. */
    int32_t *dsc = malloc((size_t)(cols + rows + 2) * sizeof *dsc);
    if (!dsc) return NULL;
    for (int i = 0; i < cols; i++) dsc[i] = LV_GRID_FR(1);
    dsc[cols] = LV_GRID_TEMPLATE_LAST;
    for (int i = 0; i < rows; i++) dsc[cols + 1 + i] = LV_GRID_FR(1);
    dsc[cols + 1 + rows] = LV_GRID_TEMPLATE_LAST;

    lv_obj_t *g = box(parent);
    lv_obj_set_size(g, lv_pct(100), lv_pct(100));
    lv_obj_set_grid_dsc_array(g, dsc, dsc + cols + 1);
    lv_obj_add_event_cb(g, grid_gone, LV_EVENT_DELETE, dsc);
    int32_t gap = tn_px(tn, (int32_t)tn_num(node, "gap", 14));
    lv_obj_set_style_pad_row(g, gap, 0);
    lv_obj_set_style_pad_column(g, gap, 0);

    /* A child takes the first free cells its span fits, row by row. */
    bool taken[12][12] = {{false}};
    int index = 0;
    const cJSON *child;
    cJSON_ArrayForEach(child, cJSON_GetObjectItemCaseSensitive(node, "children")) {
        int cs = 1, rs = 1;
        const cJSON *span = cJSON_GetObjectItemCaseSensitive(child, "span");
        if (cJSON_IsArray(span) && cJSON_GetArraySize(span) == 2) {
            cs = (int)cJSON_GetArrayItem(span, 0)->valuedouble;
            rs = (int)cJSON_GetArrayItem(span, 1)->valuedouble;
        }
        if (cs < 1) cs = 1;
        if (rs < 1) rs = 1;
        if (cs > cols) cs = cols;
        if (rs > rows) rs = rows;
        int at_c = -1, at_r = -1;
        /* "at": [column, row] names the cells; a node without it takes the
         * first free ones. An editor writes "at", a hand-written scene need not. */
        const cJSON *at = cJSON_GetObjectItemCaseSensitive(child, "at");
        if (cJSON_IsArray(at) && cJSON_GetArraySize(at) == 2) {
            at_c = (int)cJSON_GetArrayItem(at, 0)->valuedouble;
            at_r = (int)cJSON_GetArrayItem(at, 1)->valuedouble;
            if (at_c < 0) at_c = 0;
            if (at_r < 0) at_r = 0;
            if (at_c + cs > cols) at_c = cols - cs;
            if (at_r + rs > rows) at_r = rows - rs;
        }
        for (int r = 0; r + rs <= rows && at_c < 0; r++) {
            for (int c = 0; c + cs <= cols && at_c < 0; c++) {
                bool free_here = true;
                for (int y = r; y < r + rs && free_here; y++)
                    for (int x = c; x < c + cs && free_here; x++) free_here = !taken[y][x];
                if (free_here) { at_c = c; at_r = r; }
            }
        }
        index++;
        if (at_c < 0) continue; /* the grid is full: the node is left out */
        for (int y = at_r; y < at_r + rs; y++)
            for (int x = at_c; x < at_c + cs; x++) taken[y][x] = true;
        lv_obj_t *made = tn_build_node(tn, g, child);
        if (!made) continue;
        lv_obj_set_grid_cell(made, LV_GRID_ALIGN_STRETCH, at_c, cs, LV_GRID_ALIGN_STRETCH, at_r, rs);
        lv_obj_set_user_data(made, (void *)(intptr_t)index); /* its place in "children", from 1 */
    }
    return g;
}

/* A child of something that scrolls. Nothing is squeezed to fit: it is as long
 * as it says ("w" in a row, "h" in a column). In a row a card that says
 * nothing takes two fifths of the window, so the third shows there is more. */
static void scroll_child(tn_t *tn, lv_obj_t *made, const cJSON *child, bool row)
{
    const char *kind = tn_str(child, "type", "");
    if (strcmp(kind, "box") == 0) return;   /* a box has sized itself */
    const bool part = is_part(kind);
    int32_t v;
    if (row) {
        if (!part) lv_obj_set_height(made, lv_pct(100));
        if (length_of(tn, child, "w", &v)) lv_obj_set_width(made, v);
        else if (!part) lv_obj_set_width(made, lv_pct(40));
    } else {
        if (!part || strcmp(kind, "text") == 0 || strcmp(kind, "bar") == 0) lv_obj_set_width(made, lv_pct(100));
        if (length_of(tn, child, "h", &v)) lv_obj_set_height(made, v);
    }
}

static lv_obj_t *build_stack(tn_t *tn, lv_obj_t *parent, const cJSON *node, bool row)
{
    lv_obj_t *s = flex(parent, row);
    lv_obj_set_size(s, lv_pct(100), lv_pct(100));
    int32_t gap = tn_px(tn, (int32_t)tn_num(node, "gap", 14));
    lv_obj_set_style_pad_row(s, gap, 0);
    lv_obj_set_style_pad_column(s, gap, 0);
    aligned(s, node);
    const bool scroll = scrolls(tn, s, node, row);
    int index = 0;
    const cJSON *child;
    cJSON_ArrayForEach(child, cJSON_GetObjectItemCaseSensitive(node, "children")) {
        index++;
        lv_obj_t *made = tn_build_node(tn, s, child);
        if (!made) continue;
        lv_obj_set_user_data(made, (void *)(intptr_t)index);
        const char *kind = tn_str(child, "type", "");
        const bool part = is_part(kind), stretchy = strcmp(kind, "bar") == 0 || strcmp(kind, "space") == 0 || strcmp(kind, "entry") == 0;
        if (scroll) { scroll_child(tn, made, child, row); continue; }
        int grow = (int)tn_num(child, "grow", row ? (part ? stretchy : 1) : (strcmp(kind, "space") == 0));
        /* A whole card fills the stack across; a part keeps its own size, but
         * for text and a bar in a column, which take its width. */
        if (row && !part) lv_obj_set_height(made, lv_pct(100));
        if (row && strcmp(kind, "text") == 0 && grow <= 0) lv_obj_set_width(made, LV_SIZE_CONTENT);
        if (!row && (!part || strcmp(kind, "text") == 0 || strcmp(kind, "bar") == 0)) lv_obj_set_width(made, lv_pct(100));
        if (grow > 0) lv_obj_set_flex_grow(made, (uint8_t)grow);
    }
    return s;
}

static lv_obj_t *build_card(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    lv_obj_t *c = card(tn, parent);
    header(tn, c, node);
    aligned(c, node);
    if (cJSON_GetObjectItemCaseSensitive(node, "gap")) lv_obj_set_style_pad_row(c, tn_px(tn, (int32_t)tn_num(node, "gap", 6)), 0);
    const cJSON *child;
    cJSON_ArrayForEach(child, cJSON_GetObjectItemCaseSensitive(node, "children")) {
        lv_obj_t *made = tn_build_node(tn, c, child);
        if (!made) continue;
        const char *kind = tn_str(child, "type", "");
        /* A row or a column in a card is as high as what it holds, unless it is told to grow. */
        if (strcmp(kind, "row") == 0 || strcmp(kind, "col") == 0) lv_obj_set_height(made, LV_SIZE_CONTENT);
        const int grow = (int)tn_num(child, "grow", strcmp(kind, "space") == 0);
        if (grow > 0) lv_obj_set_flex_grow(made, (uint8_t)grow);
    }
    return c;
}

static lv_obj_t *build_one(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    const char *type = tn_str(node, "type", "");
    if (strcmp(type, "grid") == 0) return build_grid(tn, parent, node);
    if (strcmp(type, "row") == 0) return build_stack(tn, parent, node, true);
    if (strcmp(type, "col") == 0) return build_stack(tn, parent, node, false);
    if (strcmp(type, "card") == 0) return build_card(tn, parent, node);
    if (strcmp(type, "print") == 0) return build_print(tn, parent, node);
    if (strcmp(type, "stack") == 0) return build_stack_of(tn, parent, node);
    if (strcmp(type, "value") == 0) return build_value(tn, parent, node);
    if (strcmp(type, "gauge") == 0) return build_gauge(tn, parent, node);
    if (strcmp(type, "toggle") == 0) return build_toggle(tn, parent, node);
    if (strcmp(type, "clock") == 0) return build_clock(tn, parent, node);
    if (strcmp(type, "list") == 0) return build_list(tn, parent, node);
    if (strcmp(type, "each") == 0) return build_each(tn, parent, node);
    if (strcmp(type, "chart") == 0) return build_chart(tn, parent, node);
    if (strcmp(type, "text") == 0) return build_text(tn, parent, node);
    if (strcmp(type, "button") == 0) return build_button(tn, parent, node);
    if (strcmp(type, "slider") == 0) return build_slider(tn, parent, node);
    if (strcmp(type, "climate") == 0) return build_climate(tn, parent, node);
    if (strcmp(type, "media") == 0) return build_media(tn, parent, node);
    if (strcmp(type, "weather") == 0) return build_weather(tn, parent, node);
    if (strcmp(type, "image") == 0) return build_image(tn, parent, node);
    if (strcmp(type, "state") == 0) return build_state(tn, parent, node);
    if (strcmp(type, "light") == 0) return build_light(tn, parent, node);
    if (strcmp(type, "actions") == 0) return build_actions(tn, parent, node);
    if (strcmp(type, "chips") == 0) return build_chips(tn, parent, node);
    if (strcmp(type, "icon") == 0) return build_icon(tn, parent, node);
    if (strcmp(type, "key") == 0) return build_key(tn, parent, node);
    if (strcmp(type, "bar") == 0) return build_bar(tn, parent, node);
    if (strcmp(type, "space") == 0) return spacer(parent);
    if (strcmp(type, "graph") == 0) return build_graph(tn, parent, node);
    if (strcmp(type, "heatmap") == 0) return build_heatmap(tn, parent, node);
    if (strcmp(type, "stepper") == 0) return build_stepper(tn, parent, node);
    if (strcmp(type, "segments") == 0) return build_segments(tn, parent, node);
    if (strcmp(type, "hue") == 0) return build_hue(tn, parent, node);
    if (strcmp(type, "box") == 0) return build_box(tn, parent, node);
    if (strcmp(type, "line") == 0) return build_line(tn, parent, node);
    if (strcmp(type, "arc") == 0) return build_arc(tn, parent, node);
    if (strcmp(type, "ellipse") == 0) return build_ellipse(tn, parent, node);
    if (strcmp(type, "polygon") == 0) return build_polygon(tn, parent, node);
    if (strcmp(type, "dial") == 0) return build_dial(tn, parent, node);
    if (strcmp(type, "entry") == 0) return build_entry(tn, parent, node);
    if (strcmp(type, "timer") == 0) return build_timer(tn, parent, node);
    if (strcmp(type, "picker") == 0) return build_picker(tn, parent, node);
    /* A type this build does not know is left out, so an older device still
     * draws the rest of a newer scene. */
    return NULL;
}

static void accent_changed(tn_t *tn, tn_binding_t *b, const cJSON *value, bool first)
{
    (void)b; (void)value;
    if (!first) tn_rebuild_soon(tn);
}

lv_obj_t *tn_build_node(tn_t *tn, lv_obj_t *parent, const cJSON *node)
{
    /* "accent": "#RRGGBB" on a node: it and what is in it are built with that
     * accent, and the page's own is back for what follows. Mono and ink4 keep their defaults. */
    const char *own = tn_str(node, "accent", NULL);
    const tn_theme_t outer = tn->theme;
    /* "@key": the colour held under that value, a lamp's own say. The tile is
     * built in it, and the page is built again when it changes; with no colour
     * there (the lamp is off) the page's accent stands. */
    const bool inked = tn->glass == TN_GLASS_INK2 || tn->glass == TN_GLASS_INK4;
    const bool follows = own && own[0] == '@' && !inked;
    lv_color_t held = outer.accent;
    const bool tinted = !inked && own &&
                        (own[0] == '#' ? hex_of(cJSON_GetObjectItemCaseSensitive(node, "accent"), NULL, &held)
                                       : follows && hex_of(tn_value(tn, own + 1), NULL, &held));
    if (tinted) {
        tn->theme.accent_set = true;
        tn->theme.accent = held;
        tn->theme.on_accent = tn_color_on(held);
    }
    if (STUDIO) tn_studio_card(&tn->theme, tn_str(node, "type", ""));
    lv_obj_t *made = build_one(tn, parent, node);
    if (made && follows) tn_bind(tn, own + 1, made, accent_changed, NULL);
    tn->theme = outer;
    if (!made) return NULL;
    if (tn->built_count == tn->built_cap) {
        const int cap = tn->built_cap ? tn->built_cap * 2 : 64;
        void *grown = realloc(tn->built, (size_t)cap * sizeof *tn->built);
        if (grown) { tn->built = grown; tn->built_cap = cap; }
    }
    if (tn->built_count < tn->built_cap) {
        tn->built[tn->built_count].node = node;
        tn->built[tn->built_count].obj = made;
        tn->built_count++;
    }
    {   /* on a list with "put" it is the rows that are tapped, not the card */
        const char *put = tn_str(node, "put", NULL);
        if (!(put && strcmp(tn_str(node, "type", ""), "list") == 0))
            goes(tn, made, tn_str(node, "opens", NULL), put, tn_str(node, "from", NULL));
    }
    holds(tn, made, node);
    {
        const char *kind = tn_str(node, "type", "");
        const bool drawn = strcmp(kind, "line") == 0 || strcmp(kind, "arc") == 0;
        if (strcmp(kind, "box") != 0 && strcmp(kind, "polygon") != 0 && strcmp(kind, "ellipse") != 0 && strcmp(kind, "key") != 0) does(tn, made, node);
        if (!drawn && cJSON_GetObjectItemCaseSensitive(node, "turn")) turns(tn, made, node, NULL, 0);
    }
    /* What a scene may say of any node: its text's face and colour, when it is
     * there at all, and, in a free box, where it stands. */
    const char *type = tn_str(node, "type", "");
    if (strcmp(type, "box") != 0 && strcmp(type, "line") != 0 && strcmp(type, "arc") != 0) typeset(tn, made, node);
    else if (strcmp(type, "box") == 0) {
        const char *face = tn_str(node, "font", NULL);
        if (face || cJSON_GetObjectItemCaseSensitive(node, "font_size")) typeset(tn, made, node);
    }
    if (!strcmp(type, "box") || !strcmp(type, "button") || !strcmp(type, "bar") || !strcmp(type, "toggle"))
        disabled_style(tn, made, node, LV_PART_MAIN);
    else if (!strcmp(type, "ellipse")) disabled_style(tn, made, node, LV_PART_CUSTOM_FIRST);
    if (lv_obj_has_flag(parent, FREE_BOX)) place(tn, made, node);
    shown_when(tn, made, node);
    moves(tn, made, node);
    lively(tn, made, node);
    maps(tn, made, node);
    guards(tn, made, node);   /* after its own colour is set: what a value says of it has the last word */
    return made;
}
