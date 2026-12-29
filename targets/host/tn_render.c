/* Headless render: a scene to PNG, with simulated time, values and taps.
 *
 *   tn-render scene.json out.png [--glass lcd|ink16|ink4|ink2|ink6] [--size 800x480]
 *             [--at ms] [--time HH:MM[:SS]] [--date YYYY-MM-DD] [--set key=json@ms]... [--tap x,y@ms]...
 *             [--hold x,y@ms]... [--swipe x,y,x2,y2@ms]... [--flick x,y,x2,y2@ms]...
 *             [--drag x,y,x2,y2,ms@ms]... [--key name@ms]... [--reload ms] [--load scene.json@ms]...
 *             [--frames n --every ms] [--image key=picture.ppm]... [--mark]
 *
 * --at is how long the scene runs before the picture is taken (animations
 * included). With --frames, out.png becomes out-000.png, out-001.png, ...
 * taken every --every ms from the start. --flick is a swipe as a glass that is
 * slow to draw reads it: down at the first place, then lifted at the second,
 * with nothing seen between. --drag is a finger that comes down at the first
 * place, goes to the second over the given milliseconds and lifts there: a
 * picture taken before it lifts shows what a finger that is still down does
 * (reading a graph, dragging a dial). This is also the server's render for
 * devices that cannot run the renderer themselves.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tn.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

typedef struct { uint32_t at; int kind; char key[64]; const char *json; int x, y, x2, y2, ms; } event_t;   /* kind: 0 set, 1 tap, 2 hold, 4 swipe, 8 key, 16 flick, 32 drag, 64 load */

static uint32_t now_ms;
static uint32_t tick(void) { return now_ms; }

static int W = 800, H = 480;
static int greys = 4;   /* of a paper glass with greys */
static tn_glass_t glass = TN_GLASS_LCD;
static uint8_t *frame;
static int fixed_hour = -1, fixed_minute, fixed_second;
static int fixed_year = 2026, fixed_month = 12, fixed_day = 2;   /* --date: Wednesday 2 December 2026 unless told */
static bool finger_down;
static int finger_x, finger_y;

/* TN_KEEP=n in the environment: pages kept (tn_keep_pages), and a glass of
 * its own that what is flushed and what is written past LVGL (glass_rows) go
 * onto, checked against LVGL's buffer as the run goes: for the sanitizer, and
 * for the pictures that stand for pages and the sheet written straight on. */
static uint16_t *panel;
static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    if (panel)
        for (int32_t y = a->y1; y <= a->y2; y++)
            memcpy(panel + (size_t)y * W + a->x1, (uint16_t *)(void *)px + (size_t)y * W + a->x1, (size_t)lv_area_get_width(a) * 2);
    lv_display_flush_ready(d);
}

static void glass_rows(int32_t x, int32_t y, int32_t w, int32_t rows, const uint16_t *px, int32_t stride, void *ctx)
{
    (void)ctx;
    if (x < 0 || y < 0 || w < 1 || rows < 1 || x + w > W || y + rows > H) {
        fprintf(stderr, "glass_rows off the glass: %d,%d %dx%d\n", (int)x, (int)y, (int)w, (int)rows);
        abort();
    }
    for (int32_t r = 0; r < rows; r++) memcpy(panel + (size_t)(y + r) * W + x, px + (size_t)r * stride, (size_t)w * 2);
}

/* TN_SLIDE=1 as well as TN_KEEP: the host moves a page's slide itself
 * (host.slide_begin and the rest), as the reTerminal D1001 does. The two pages
 * are kept side by side, the leaving one as the glass showed it, and each
 * step writes the glass from where it says along them. */
static uint16_t *strip;   /* the left page then the right, row by row: 2W x H */
static int32_t coming_at;
static int slide_steps;
static bool slide_begin(const uint16_t *coming, int32_t stride, bool forward, void *ctx)
{
    (void)ctx;
    if (!strip) strip = malloc((size_t)W * 2 * H * 2);
    if (!strip) return false;
    const int32_t leaving_at = forward ? 0 : W;
    coming_at = forward ? W : 0;
    for (int32_t y = 0; y < H; y++) {
        memcpy(strip + (size_t)y * 2 * W + leaving_at, panel + (size_t)y * W, (size_t)W * 2);
        memcpy(strip + (size_t)y * 2 * W + coming_at, coming + (size_t)y * stride, (size_t)W * 2);
    }
    slide_steps = 0;
    return true;
}

static void slide_step(int32_t at, void *ctx)
{
    (void)ctx;
    if (at < 0 || at > W) {
        fprintf(stderr, "slide_step off the pages: %d\n", (int)at);
        abort();
    }
    for (int32_t y = 0; y < H; y++) memcpy(panel + (size_t)y * W, strip + (size_t)y * 2 * W + at, (size_t)W * 2);
    slide_steps++;
}

static void slide_end(void *ctx)
{
    slide_step(coming_at, ctx);   /* the page that came, whole, also when the slide went before it was over */
    printf("slide moved by the host in %d steps\n", slide_steps - 1);
}

/* Where the glass is not what LVGL's buffer holds, between pictures: how many pixels. */
static int glass_differs(void)
{
    int n = 0;
    for (size_t i = 0; panel && i < (size_t)W * H; i++) n += panel[i] != ((uint16_t *)(void *)frame)[i];
    return n;
}

static void pointer(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    data->point.x = finger_x;
    data->point.y = finger_y;
    data->state = finger_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static bool local_time(struct tm *out, void *ctx)
{
    (void)ctx;
    if (fixed_hour < 0) return false;
    memset(out, 0, sizeof *out);
    /* The clock runs on from the time given, so a second hand moves in a run of frames. */
    const uint32_t run = (uint32_t)fixed_hour * 3600u + (uint32_t)fixed_minute * 60u + (uint32_t)fixed_second + now_ms / 1000u;
    out->tm_hour = (int)(run / 3600u % 24u);
    out->tm_min = (int)(run / 60u % 60u);
    out->tm_sec = (int)(run % 60u);
    /* The day of the given date (or the one after, once the clock has run past midnight). */
    int y = fixed_year, m = fixed_month;
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const long yoe = y - era * 400, doy = (153L * (m + (m > 2 ? -3 : 9)) + 2) / 5 + fixed_day - 1;
    const time_t days = (time_t)(era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468) + (time_t)(run / 86400u);
    const time_t at = days * 86400;
    struct tm day;
    if (!gmtime_r(&at, &day)) return false;
    out->tm_mday = day.tm_mday; out->tm_mon = day.tm_mon; out->tm_year = day.tm_year;
    out->tm_wday = day.tm_wday; out->tm_yday = day.tm_yday;
    return true;
}

/* Pictures given on the command line (--image key=file.ppm, a binary PPM):
 * the host render has no server to ask, so a mock-up brings its own. */
typedef struct { char key[64]; int w, h; uint8_t *rgb; } given_t;
static given_t given[16];
static int given_count;

static void give(const char *arg)
{
    const char *eq = strchr(arg, '=');
    if (!eq || given_count == 16) return;
    FILE *f = fopen(eq + 1, "rb");
    int w = 0, h = 0, max = 0;
    if (!f || fscanf(f, "P6 %d %d %d", &w, &h, &max) != 3 || max != 255 || w < 1 || h < 1) { fprintf(stderr, "--image wants key=file.ppm (binary, 8 bit): %s\n", arg); if (f) fclose(f); return; }
    fgetc(f);
    given_t *g = &given[given_count];
    g->rgb = malloc((size_t)w * h * 3);
    if (g->rgb && fread(g->rgb, 3, (size_t)w * h, f) == (size_t)w * h) {
        snprintf(g->key, sizeof g->key, "%.*s", (int)(eq - arg), arg);
        g->w = w; g->h = h;
        given_count++;
    }
    fclose(f);
}

/* Without one, a picture is a ramp, so its place and size can be seen. No
 * border: a rounded frame would cut it at the corners. */
static tn_t *the_tn;
static bool tell_asks;   /* --asks: each picture asked for, and when */
static void image_wanted(const char *key, int32_t w, int32_t h, void *ctx)
{
    (void)ctx;
    if (tell_asks) fprintf(stderr, "asked %s %dx%d (at %u ms)\n", key, (int)w, (int)h, (unsigned)now_ms);
    const int bytes = tn_image_bytes_per_pixel(the_tn);
    uint8_t *px = malloc((size_t)w * h * bytes);
    if (!px) return;
    for (int i = 0; i < given_count; i++) {
        const given_t *g = &given[i];
        if (strcmp(g->key, key) != 0) continue;
        /* Filled and cropped to the place, each pixel the mean of what it covers. */
        const double scale = (double)g->w / w < (double)g->h / h ? (double)g->w / w : (double)g->h / h;
        const double ox = (g->w - w * scale) / 2, oy = (g->h - h * scale) / 2;
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                int x0 = (int)(ox + x * scale), x1 = (int)(ox + (x + 1) * scale), y0 = (int)(oy + y * scale), y1 = (int)(oy + (y + 1) * scale);
                if (x1 <= x0) x1 = x0 + 1;
                if (y1 <= y0) y1 = y0 + 1;
                if (x1 > g->w) x1 = g->w;
                if (y1 > g->h) y1 = g->h;
                long r = 0, gr = 0, b = 0, n = 0;
                for (int sy = y0; sy < y1; sy++)
                    for (int sx = x0; sx < x1; sx++) { const uint8_t *q = g->rgb + ((size_t)sy * g->w + sx) * 3; r += q[0]; gr += q[1]; b += q[2]; n++; }
                if (n == 0) n = 1;
                r /= n; gr /= n; b /= n;
                if (bytes == 1) px[y * w + x] = (uint8_t)((r * 299 + gr * 587 + b * 114) / 1000);
                else {
                    const uint16_t c = (uint16_t)(((r >> 3) << 11) | ((gr >> 2) << 5) | (b >> 3));
                    memcpy(px + (size_t)(y * w + x) * 2, &c, 2);
                }
            }
        }
        tn_set_image(the_tn, key, w, h, px);
        free(px);
        return;
    }
    /* A picture that is asked for again (a live one) carries a dark band that
     * has moved on with every ask, so that it is being asked for can be seen. */
    static struct { char key[64]; int asks; } asked[16];
    static int asked_count;
    int asks = 1;
    for (int i = 0; i <= asked_count && i < 16; i++) {
        if (i == asked_count) { snprintf(asked[i].key, sizeof asked[i].key, "%s", key); asked[i].asks = 0; asked_count++; }
        if (strcmp(asked[i].key, key) == 0) { asks = ++asked[i].asks; break; }
    }
    const int band = asks > 1 ? ((asks - 1) * 24) % (w > 24 ? w - 24 : 1) : -100;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint8_t luma = (uint8_t)(60 + 180 * (x + y) / (w + h));
            if (x >= band && x < band + 12) luma = 20;
            if (bytes == 1) px[y * w + x] = luma;
            else {
                const uint16_t c = (uint16_t)(((luma >> 3) << 11) | ((luma >> 2) << 5) | (luma >> 3));
                memcpy(px + (size_t)(y * w + x) * 2, &c, 2);
            }
        }
    }
    tn_set_image(the_tn, key, w, h, px);
    free(px);
}

static void action(const char *id, const char *value, void *ctx)
{
    (void)ctx;
    fprintf(stderr, "action %s %s (at %u ms)\n", id, value, (unsigned)now_ms);
}

/* --restart: a host that can start again, so the sheet has the key for it.
 * Asked, it says so and goes on drawing. */
static void restart(void *ctx)
{
    (void)ctx;
    fprintf(stderr, "restart (at %u ms)\n", (unsigned)now_ms);
}

static void save(const char *path)
{
    /* TN_SHOW_GLASS=1 with TN_KEEP: the glass the host keeps, not LVGL's
     * buffer; the two differ while something is written straight on. */
    const uint8_t *px = panel && getenv("TN_SHOW_GLASS") ? (const uint8_t *)panel : frame;
    uint8_t *rgb = malloc((size_t)W * H * 3);
    for (int i = 0; i < W * H; i++) {
        uint8_t r, g, b;
        if (glass == TN_GLASS_LCD || glass == TN_GLASS_INK6) {
            uint16_t p = (uint16_t)(px[2 * i] | px[2 * i + 1] << 8);
            r = (uint8_t)(((p >> 11) & 31) * 255 / 31);
            g = (uint8_t)(((p >> 5) & 63) * 255 / 63);
            b = (uint8_t)((p & 31) * 255 / 31);
            if (glass == TN_GLASS_INK6) {   /* as the paper prints it */
                uint8_t ink[3];
                g = (uint8_t)(((p >> 6) & 31) * 255 / 31);   /* green at five bits, as tn_ink6_pack_row reads it */
                tn_ink6_rgb(tn_ink6(r, g, b, i % W, i / W), ink);
                r = ink[0]; g = ink[1]; b = ink[2];
            }
        } else {
            int inks = glass == TN_GLASS_INK4 ? greys : 2;
            const uint8_t level = inks == 16 ? tn_ink_dither(px[i], 16, i % W, i / W) : tn_ink_level(px[i], inks);
            r = g = b = (uint8_t)(level * 255 / (inks - 1));
        }
        rgb[3 * i] = r; rgb[3 * i + 1] = g; rgb[3 * i + 2] = b;
    }
    stbi_write_png(path, W, H, 3, rgb, W * 3);
    free(rgb);
}

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *s = malloc((size_t)n + 1);
    if (fread(s, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(s); return NULL; }
    s[n] = 0;
    fclose(f);
    return s;
}

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "usage: tn-render scene.json out.png [options]\n"); return 2; }
    uint32_t at = 2000, every = 0, reload_every = 0;
    bool mark = false, can_restart = false;
    int frames = 0, event_count = 0;
    static event_t events[64];
    for (int i = 3; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : "";
        if (!strcmp(a, "--glass")) {
            /* ink16: paper that prints sixteen greys. The renderer draws it as it does four; only what comes out differs. */
            glass = !strcmp(v, "ink4") || !strcmp(v, "ink16") ? TN_GLASS_INK4 : !strcmp(v, "ink2") ? TN_GLASS_INK2 : !strcmp(v, "ink6") ? TN_GLASS_INK6 : TN_GLASS_LCD;
            greys = !strcmp(v, "ink16") ? 16 : 4;
            i++;
        }
        else if (!strcmp(a, "--size")) { sscanf(v, "%dx%d", &W, &H); i++; }
        else if (!strcmp(a, "--at")) { at = (uint32_t)atoi(v); i++; }
        else if (!strcmp(a, "--time")) { sscanf(v, "%d:%d:%d", &fixed_hour, &fixed_minute, &fixed_second); i++; }
        else if (!strcmp(a, "--date")) { sscanf(v, "%d-%d-%d", &fixed_year, &fixed_month, &fixed_day); i++; }   /* the day --time is on */
        else if (!strcmp(a, "--frames")) { frames = atoi(v); i++; }
        else if (!strcmp(a, "--every")) { every = (uint32_t)atoi(v); i++; }
        else if (!strcmp(a, "--image")) { give(v); i++; }
        else if (!strcmp(a, "--mark")) mark = true;   /* show where the glass is touched */
        else if (!strcmp(a, "--restart")) can_restart = true;   /* the host can start again: the sheet has a key for it */
        else if (!strcmp(a, "--asks")) tell_asks = true;   /* say each picture asked for: what a resting glass costs */
        else if (!strcmp(a, "--reload")) { reload_every = (uint32_t)atoi(v); i++; }   /* load the scene again every so many ms: for finding what a page leaves behind */
        else if ((!strcmp(a, "--set") || !strcmp(a, "--tap") || !strcmp(a, "--hold") || !strcmp(a, "--swipe") || !strcmp(a, "--flick") || !strcmp(a, "--drag") || !strcmp(a, "--key") || !strcmp(a, "--load")) && event_count < 64) {
            event_t *e = &events[event_count++];
            /* Keep the complete value in argv, which lives through the replay.
             * A widget list can be several KiB. Split only a numeric time suffix. */
            char *when = i + 1 < argc ? strrchr(argv[i + 1], '@') : NULL;
            if (when && (!when[1] || when[1 + strspn(when + 1, "0123456789")])) when = NULL;
            e->at = when ? (uint32_t)atoi(when + 1) : 0;
            if (when) *when = '\0';
            if (!strcmp(a, "--load")) { e->kind = 64; e->json = v; }   /* another scene, as a panel changed on the screen */
            else if (!strcmp(a, "--tap")) { e->kind = 1; sscanf(v, "%d,%d", &e->x, &e->y); }
            else if (!strcmp(a, "--hold")) { e->kind = 2; sscanf(v, "%d,%d", &e->x, &e->y); }
            else if (!strcmp(a, "--swipe")) { e->kind = 4; sscanf(v, "%d,%d,%d,%d", &e->x, &e->y, &e->x2, &e->y2); }
            else if (!strcmp(a, "--flick")) { e->kind = 16; sscanf(v, "%d,%d,%d,%d", &e->x, &e->y, &e->x2, &e->y2); }
            else if (!strcmp(a, "--drag")) { e->kind = 32; e->ms = 600; sscanf(v, "%d,%d,%d,%d,%d", &e->x, &e->y, &e->x2, &e->y2, &e->ms); if (e->ms < 8) e->ms = 8; }
            else if (!strcmp(a, "--key")) { e->kind = 8; snprintf(e->key, sizeof e->key, "%s", v); }
            else {
                const char *eq = strchr(v, '=');
                if (!eq) { fprintf(stderr, "--set wants key=json@ms\n"); return 2; }
                snprintf(e->key, sizeof e->key, "%.*s", (int)(eq - v), v);
                e->json = eq + 1;
            }
            i++;
        }
    }
    char *json = slurp(argv[1]);
    if (!json) { fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }

    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *display = lv_display_create(W, H);
    const bool colour = glass == TN_GLASS_LCD || glass == TN_GLASS_INK6;   /* drawn in RGB565 */
    size_t bytes = (size_t)W * H * (colour ? 2 : 1);
    frame = calloc(1, bytes);
    if (!colour) lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, frame, NULL, (uint32_t)bytes, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, flush);
    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, pointer);

    const char *keep = colour ? getenv("TN_KEEP") : NULL;
    if (keep) panel = calloc((size_t)W * H, 2);
    const bool slide = keep && getenv("TN_SLIDE");
    tn_host_t host = {.action = action, .local_time = fixed_hour >= 0 ? local_time : NULL, .image_wanted = image_wanted,
                      .glass_rows = keep ? glass_rows : NULL, .restart = can_restart ? restart : NULL,
                      .slide_begin = slide ? slide_begin : NULL, .slide_step = slide ? slide_step : NULL,
                      .slide_end = slide ? slide_end : NULL};
    tn_t *tn = tn_create(display, glass, &host);
    if (keep) { tn_page_kept(tn, true); tn_keep_pages(tn, atoi(keep)); }
    the_tn = tn;
    tn_touch_mark(tn, mark);
    char err[128];
    if (!tn_load(tn, json, err, sizeof err)) { fprintf(stderr, "%s\n", err); return 1; }

    uint32_t end = frames > 0 ? (uint32_t)(frames - 1) * every : at;
    int shot = 0;
    uint32_t tap_up = 0, stroke_from = 0, stroke_ms = 160;
    int stroke[4] = {0};
    bool flick = false;
    for (;; now_ms += 8) {
        for (int i = 0; i < event_count; i++) {
            event_t *e = &events[i];
            if (e->kind < 0 || e->at > now_ms) continue;
            if (e->kind == 8) tn_key(tn, e->key);
            else if (e->kind == 64) {
                char *other = slurp(e->json);
                if (!other) fprintf(stderr, "--load: cannot read %s\n", e->json);
                else { if (!tn_load(tn, other, err, sizeof err)) fprintf(stderr, "--load %s: %s\n", e->json, err); free(other); }
            }
            else if (e->kind == 16) {
                finger_x = e->x; finger_y = e->y; finger_down = true;
                tap_up = now_ms + 160; flick = true; stroke[2] = e->x2; stroke[3] = e->y2;
            }
            else if (e->kind >= 1) {
                finger_x = e->x; finger_y = e->y; finger_down = true;
                stroke_ms = e->kind == 32 ? (uint32_t)e->ms : 160;
                tap_up = now_ms + (e->kind == 2 ? 700 : e->kind == 4 || e->kind == 32 ? stroke_ms : 80);
                if (e->kind == 4 || e->kind == 32) { stroke_from = now_ms; stroke[0] = e->x; stroke[1] = e->y; stroke[2] = e->x2; stroke[3] = e->y2; }
            }
            else if (!tn_set(tn, e->key, e->json)) fprintf(stderr, "--set %s: not JSON: %s\n", e->key, e->json);
            e->kind = -1;
        }
        if (reload_every && now_ms && now_ms % reload_every == 0 && !tn_load(tn, json, err, sizeof err)) fprintf(stderr, "%s\n", err);
        if (finger_down && stroke_from && now_ms < tap_up) {
            const int done = (int)(now_ms - stroke_from);
            finger_x = stroke[0] + (stroke[2] - stroke[0]) * done / (int)stroke_ms;
            finger_y = stroke[1] + (stroke[3] - stroke[1]) * done / (int)stroke_ms;
        }
        if (finger_down && now_ms >= tap_up) {
            finger_down = false; stroke_from = 0;
            if (flick) { finger_x = stroke[2]; finger_y = stroke[3]; flick = false; }
        }
        lv_timer_handler();
        if (panel && now_ms % 400 == 0) {
            const int off = glass_differs();
            if (off) printf("glass differs at %u ms: %d pixels\n", (unsigned)now_ms, off);
        }
        if (frames > 0 && every > 0 && now_ms % every == 0 && shot < frames) {
            char path[512];
            const char *dot = strrchr(argv[2], '.');
            snprintf(path, sizeof path, "%.*s-%03d.png", (int)(dot ? dot - argv[2] : (long)strlen(argv[2])), argv[2], shot++);
            save(path);
        }
        if (now_ms >= end) break;
    }
    if (frames == 0) save(argv[2]);
    tn_destroy(tn);
    free(strip);
    free(json);
    return 0;
}
