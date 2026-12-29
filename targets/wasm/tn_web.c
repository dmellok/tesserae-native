/* The renderer for a browser: the editor's preview.
 *
 * One module instance is one glass. JavaScript owns time (it calls tnw_step
 * from requestAnimationFrame) and the pointer, and paints tnw_pixels() into a
 * canvas. The picture goes through the same formats a device uses, RGB565 on a
 * lit glass and luma cut to inks on paper, so the preview shows what the panel
 * will.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tn.h"

static lv_display_t *display;
static tn_t *tn;
static tn_glass_t glass;
static int W, H;
static uint8_t *frame;   /* what LVGL draws into */
static uint8_t *rgba;    /* what the canvas takes */
static bool dirty;
static uint32_t now_ms;
static char last_error[160];

static bool finger_down;
static int finger_x, finger_y;

static bool time_fixed;
static struct tm fixed_time;

#define ACTIONS 16
static char actions[ACTIONS][160];
static int action_head, action_count;
static char action_out[160];

/* Pictures the renderer asked for and JavaScript has not yet taken. */
#define WANTS 16
static char wants[WANTS][96];
static int want_head, want_count;
static char want_out[96];

static uint32_t tick(void) { return now_ms; }

static void on_image_wanted(const char *key, int32_t w, int32_t h, void *ctx)
{
    (void)ctx;
    if (want_count == WANTS) { want_head = (want_head + 1) % WANTS; want_count--; }
    snprintf(wants[(want_head + want_count) % WANTS], sizeof wants[0], "%s\n%d\n%d", key, (int)w, (int)h);
    want_count++;
}

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    (void)a; (void)px;
    dirty = true;
    lv_display_flush_ready(d);
}

static void pointer(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    data->point.x = finger_x;
    data->point.y = finger_y;
    data->state = finger_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void on_action(const char *id, const char *value, void *ctx)
{
    (void)ctx;
    if (action_count == ACTIONS) { action_head = (action_head + 1) % ACTIONS; action_count--; }
    snprintf(actions[(action_head + action_count) % ACTIONS], sizeof actions[0], "%s\n%s", id, value);
    action_count++;
}

static bool local_time(struct tm *out, void *ctx)
{
    (void)ctx;
    if (time_fixed) { *out = fixed_time; return true; }
    time_t t = time(NULL);
    struct tm *lt = localtime(&t);
    if (!lt) return false;
    *out = *lt;
    return true;
}

/* glass: 0 lit, 1 four greys, 2 black and white, 3 six inks, 4 sixteen greys. */
int tnw_create(int w, int h, int glass_kind)
{
    if (display || glass_kind < 0 || glass_kind > TN_GLASS_INK16) return 0; /* one glass a module */
    W = w; H = h;
    glass = (tn_glass_t)glass_kind;
    const bool colour = glass == TN_GLASS_LCD || glass == TN_GLASS_INK6;   /* drawn in RGB565 */
    size_t bytes = (size_t)W * H * (colour ? 2 : 1);
    frame = calloc(1, bytes);
    rgba = calloc(4, (size_t)W * H);
    if (!frame || !rgba) return 0;
    lv_init();
    lv_tick_set_cb(tick);
    display = lv_display_create(W, H);
    if (!colour) lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, frame, NULL, (uint32_t)bytes, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, flush);
    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, pointer);
    tn_host_t host = {.action = on_action, .local_time = local_time, .image_wanted = on_image_wanted};
    tn = tn_create(display, glass, &host);
    return tn != NULL;
}

int tnw_load(const char *json)
{
    last_error[0] = 0;
    return tn && tn_load(tn, json, last_error, sizeof last_error);
}

const char *tnw_error(void) { return last_error; }
int tnw_set(const char *key, const char *json) { return tn && tn_set(tn, key, json); }
int tnw_page(void) { return tn ? tn_page(tn) : 0; }
int tnw_page_count(void) { return tn ? tn_page_count(tn) : 0; }
void tnw_show_page(int index) { if (tn) tn_show_page(tn, index, true); }
int tnw_key(const char *name) { return tn && tn_key(tn, name); }
void tnw_pointer(int x, int y, int down) { finger_x = x; finger_y = y; finger_down = down != 0; }

void tnw_set_time(int hour, int minute, int wday, int mday, int month)
{
    time_fixed = hour >= 0;
    memset(&fixed_time, 0, sizeof fixed_time);
    fixed_time.tm_hour = hour; fixed_time.tm_min = minute;
    fixed_time.tm_wday = wday; fixed_time.tm_mday = mday; fixed_time.tm_mon = month;
}

/* Run `ms` of the glass's time. 1 when the picture changed. */
int tnw_step(int ms)
{
    if (!tn) return 0;
    /* In steps a device would take, so a long pause of the tab does not skip an
     * animation's frames in one jump. */
    if (ms > 250) ms = 250;
    while (ms > 0) {
        int step = ms > 16 ? 16 : ms;
        now_ms += (uint32_t)step;
        ms -= step;
        lv_timer_handler();
    }
    if (!dirty) return 0;
    dirty = false;
    size_t n = (size_t)W * H;
    if (glass == TN_GLASS_LCD || glass == TN_GLASS_INK6) {
        for (size_t i = 0; i < n; i++) {
            uint16_t p = (uint16_t)(frame[2 * i] | frame[2 * i + 1] << 8);
            rgba[4 * i] = (uint8_t)(((p >> 11) & 31) * 255 / 31);
            rgba[4 * i + 1] = (uint8_t)(((p >> 5) & 63) * 255 / 63);
            rgba[4 * i + 2] = (uint8_t)((p & 31) * 255 / 31);
            rgba[4 * i + 3] = 255;
            if (glass == TN_GLASS_INK6)   /* as the paper prints it */
                tn_ink6_rgb(tn_ink6(rgba[4 * i], (uint8_t)(((p >> 6) & 31) * 255 / 31), rgba[4 * i + 2], (int)(i % (size_t)W), (int)(i / (size_t)W)), rgba + 4 * i);
        }
    } else {
        int inks = tn_gray_levels(glass);
        for (size_t i = 0; i < n; i++) {
            uint8_t v = (uint8_t)(tn_ink_level(frame[i], inks) * 255 / (inks - 1));
            rgba[4 * i] = rgba[4 * i + 1] = rgba[4 * i + 2] = v;
            rgba[4 * i + 3] = 255;
        }
    }
    return 1;
}

const uint8_t *tnw_pixels(void) { return rgba; }

/* For the editor: {x, y, width, height} of the page's root node (index -1) or
 * of one of its children, or NULL when it is not on the glass. */
const int32_t *tnw_rect(int index)
{
    static int32_t out[4];
    if (!tn) return NULL;
    bool ok = index < 0 ? tn_root_rect(tn, out) : tn_child_rect(tn, index, out);
    return ok ? out : NULL;
}

/* A node by its path from the page's root ("" the root, "2/0" ...): where it
 * is, or NULL; and the path of the innermost node under a point, or NULL. */
const int32_t *tnw_node_rect(const char *path)
{
    static int32_t out[4];
    return tn && tn_node_rect(tn, path, out) ? out : NULL;
}

const char *tnw_node_at(int x, int y)
{
    static char path[96];
    return tn && tn_node_at(tn, x, y, path, sizeof path) ? path : NULL;
}

int tnw_scale_pct(void) { return tn ? tn_scale_pct(tn) : 100; }

/* The oldest picture asked for and not yet taken, as "key\nwidth\nheight", or
 * NULL. JavaScript fetches it and hands it over with tnw_set_image: `pixels`
 * is width x height in the glass's format, tnw_image_bpp() bytes a pixel. */
const char *tnw_take_image_request(void)
{
    if (want_count == 0) return NULL;
    snprintf(want_out, sizeof want_out, "%s", wants[want_head]);
    want_head = (want_head + 1) % WANTS;
    want_count--;
    return want_out;
}

int tnw_image_bpp(void) { return tn ? tn_image_bytes_per_pixel(tn) : 2; }
int tnw_set_image(const char *key, int w, int h, const uint8_t *pixels) { return tn && tn_set_image(tn, key, w, h, pixels); }
int tnw_glass(void) { return (int)glass; }

/* The oldest action not yet taken, as "id\nvalue", or NULL. */
const char *tnw_take_action(void)
{
    if (action_count == 0) return NULL;
    snprintf(action_out, sizeof action_out, "%s", actions[action_head]);
    action_head = (action_head + 1) % ACTIONS;
    action_count--;
    return action_out;
}

int main(void) { return 0; }
