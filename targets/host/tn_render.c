/* Headless render: a scene to PNG, with simulated time, values and taps.
 *
 *   tn-render scene.json out.png [--glass lcd|ink16|ink4|ink2|ink6] [--size 800x480]
 *             [--at ms] [--time HH:MM] [--set key=json@ms]... [--tap x,y@ms]...
 *             [--hold x,y@ms]... [--swipe x,y,x2,y2@ms]... [--key name@ms]... [--reload ms]
 *             [--frames n --every ms] [--image key=picture.ppm]... [--mark]
 *             [--camera ms [--camera-rows n]]
 *
 * --camera makes the host one that writes a playing camera to its glass
 * itself (host.glass_rows), as a device with a lit glass does: a picture that
 * is asked for comes `ms` later, through tn_glass_frame() and tn_glass_lay()
 * when the camera has the glass (the whole frame at once, or `n` rows at a
 * time with --camera-rows) and as any picture when it has not. What LVGL
 * draws where the camera is, is then left out of the picture taken. A lit
 * glass only.
 *
 * --at is how long the scene runs before the picture is taken (animations
 * included). With --frames, out.png becomes out-000.png, out-001.png, ...
 * taken every --every ms from the start. This is also the server's render for
 * devices that cannot run the renderer themselves.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tn.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

typedef struct { uint32_t at; int kind; char key[64]; char json[512]; int x, y, x2, y2; } event_t;   /* kind: 0 set, 1 tap, 2 hold, 4 swipe, 8 key */

static uint32_t now_ms;
static uint32_t tick(void) { return now_ms; }

static int W = 800, H = 480;
static int greys = 4;   /* of a paper glass with greys */
static tn_glass_t glass = TN_GLASS_LCD;
static uint8_t *frame;
static int fixed_hour = -1, fixed_minute, fixed_second;
static bool finger_down;
static int finger_x, finger_y;

static tn_t *the_tn;

/* With --camera: the glass itself, which is then not what LVGL draws into.
 * What LVGL flushes goes onto it but for the part a playing camera has, and
 * the camera's rows are written to it as they come. */
static uint8_t *glass_px;
static int camera_ms = -1, camera_rows;
static struct { bool waits; uint32_t due; char key[64]; int w, h; } camera_asked[8];
static int camera_to_glass, camera_whole;   /* how its pictures went, said at the end */

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    (void)px;
    if (glass_px) {   /* drawn straight into `frame`, so the place flushed is read from there */
        int32_t cam[4] = {0, 0, 0, 0};
        const bool has = the_tn && tn_glass_rect(the_tn, cam);
        for (int y = a->y1; y <= a->y2; y++) {
            const bool in = has && y >= cam[1] && y < cam[1] + cam[3];
            for (int x = a->x1; x <= a->x2; x++) {
                if (in && x >= cam[0] && x < cam[0] + cam[2]) continue;
                memcpy(glass_px + ((size_t)y * W + x) * 2, frame + ((size_t)y * W + x) * 2, 2);
            }
        }
    }
    lv_display_flush_ready(d);
}

static void glass_rows(int32_t x, int32_t y, int32_t w, int32_t rows, const uint16_t *pixels, int32_t stride, void *ctx)
{
    (void)ctx;
    for (int32_t r = 0; r < rows; r++) {
        if (y + r < 0 || y + r >= H || x < 0 || x + w > W) continue;
        memcpy(glass_px + ((size_t)(y + r) * W + x) * 2, pixels + (size_t)r * stride, (size_t)w * 2);
    }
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
    out->tm_mday = 2; out->tm_mon = 11; out->tm_year = 126; out->tm_wday = 3;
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
static void picture_made(const char *key, int32_t w, int32_t h);

static void image_wanted(const char *key, int32_t w, int32_t h, void *ctx)
{
    (void)ctx;
    if (camera_ms < 0) { picture_made(key, w, h); return; }
    /* As from a device's server: the picture comes later, from the loop. */
    int at = -1;
    for (int i = 0; i < 8 && at < 0; i++)
        if (camera_asked[i].waits && strcmp(camera_asked[i].key, key) == 0) at = i;
    for (int i = 0; i < 8 && at < 0; i++)
        if (!camera_asked[i].waits) at = i;
    if (at < 0) return;
    if (!camera_asked[at].waits) camera_asked[at].due = now_ms + (uint32_t)camera_ms;
    camera_asked[at].waits = true;
    snprintf(camera_asked[at].key, sizeof camera_asked[at].key, "%s", key);
    camera_asked[at].w = w;
    camera_asked[at].h = h;
}

/* A picture handed over the way a device hands a camera's frame over: onto
 * the glass through the renderer when the camera has it, whole when not. */
static void picture_hand(const char *key, int32_t w, int32_t h, uint8_t *px)
{
    if (glass_px && tn_glass_frame(the_tn, key, w, h)) {
        const int32_t step = camera_rows > 0 ? camera_rows : h;
        for (int32_t y = 0; y < h; y += step) tn_glass_lay(the_tn, y, y + step > h ? h - y : step, (uint16_t *)(void *)(px + (size_t)y * w * 2));
        camera_to_glass++;
        return;
    }
    if (glass_px) camera_whole++;
    tn_set_image(the_tn, key, w, h, px);
}

static void picture_made(const char *key, int32_t w, int32_t h)
{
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
        picture_hand(key, w, h, px);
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
    picture_hand(key, w, h, px);
    free(px);
}

static void action(const char *id, const char *value, void *ctx)
{
    (void)ctx;
    fprintf(stderr, "action %s %s (at %u ms)\n", id, value, (unsigned)now_ms);
}

static void save(const char *path)
{
    uint8_t *const drawn = frame;
    if (glass_px) frame = glass_px;   /* the picture taken is the glass's */
    uint8_t *rgb = malloc((size_t)W * H * 3);
    for (int i = 0; i < W * H; i++) {
        uint8_t r, g, b;
        if (glass == TN_GLASS_LCD || glass == TN_GLASS_INK6) {
            uint16_t p = (uint16_t)(frame[2 * i] | frame[2 * i + 1] << 8);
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
            const uint8_t level = inks == 16 ? tn_ink_dither(frame[i], 16, i % W, i / W) : tn_ink_level(frame[i], inks);
            r = g = b = (uint8_t)(level * 255 / (inks - 1));
        }
        rgb[3 * i] = r; rgb[3 * i + 1] = g; rgb[3 * i + 2] = b;
    }
    stbi_write_png(path, W, H, 3, rgb, W * 3);
    free(rgb);
    frame = drawn;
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
    bool mark = false;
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
        else if (!strcmp(a, "--frames")) { frames = atoi(v); i++; }
        else if (!strcmp(a, "--every")) { every = (uint32_t)atoi(v); i++; }
        else if (!strcmp(a, "--image")) { give(v); i++; }
        else if (!strcmp(a, "--camera")) { camera_ms = atoi(v); i++; }
        else if (!strcmp(a, "--camera-rows")) { camera_rows = atoi(v); i++; }
        else if (!strcmp(a, "--mark")) mark = true;   /* show where the glass is touched */
        else if (!strcmp(a, "--reload")) { reload_every = (uint32_t)atoi(v); i++; }   /* load the scene again every so many ms: for finding what a page leaves behind */
        else if ((!strcmp(a, "--set") || !strcmp(a, "--tap") || !strcmp(a, "--hold") || !strcmp(a, "--swipe") || !strcmp(a, "--key")) && event_count < 64) {
            event_t *e = &events[event_count++];
            const char *when = strrchr(v, '@');
            e->at = when ? (uint32_t)atoi(when + 1) : 0;
            if (!strcmp(a, "--tap")) { e->kind = 1; sscanf(v, "%d,%d", &e->x, &e->y); }
            else if (!strcmp(a, "--hold")) { e->kind = 2; sscanf(v, "%d,%d", &e->x, &e->y); }
            else if (!strcmp(a, "--swipe")) { e->kind = 4; sscanf(v, "%d,%d,%d,%d", &e->x, &e->y, &e->x2, &e->y2); }
            else if (!strcmp(a, "--key")) { e->kind = 8; snprintf(e->key, sizeof e->key, "%.*s", (int)((when ? when : v + strlen(v)) - v), v); }
            else {
                const char *eq = strchr(v, '=');
                if (!eq) { fprintf(stderr, "--set wants key=json@ms\n"); return 2; }
                snprintf(e->key, sizeof e->key, "%.*s", (int)(eq - v), v);
                snprintf(e->json, sizeof e->json, "%.*s", (int)((when ? when : v + strlen(v)) - eq - 1), eq + 1);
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

    tn_host_t host = {.action = action, .local_time = fixed_hour >= 0 ? local_time : NULL, .image_wanted = image_wanted};
    if (camera_ms >= 0 && glass == TN_GLASS_LCD && (glass_px = calloc(1, bytes)) != NULL) host.glass_rows = glass_rows;
    else camera_ms = -1;
    tn_t *tn = tn_create(display, glass, &host);
    the_tn = tn;
    tn_touch_mark(tn, mark);
    char err[128];
    if (!tn_load(tn, json, err, sizeof err)) { fprintf(stderr, "%s\n", err); return 1; }

    uint32_t end = frames > 0 ? (uint32_t)(frames - 1) * every : at;
    int shot = 0;
    uint32_t tap_up = 0, stroke_from = 0;
    int stroke[4] = {0};
    for (;; now_ms += 8) {
        for (int i = 0; i < event_count; i++) {
            event_t *e = &events[i];
            if (e->kind < 0 || e->at > now_ms) continue;
            if (e->kind == 8) tn_key(tn, e->key);
            else if (e->kind >= 1) {
                finger_x = e->x; finger_y = e->y; finger_down = true;
                tap_up = now_ms + (e->kind == 2 ? 700 : e->kind == 4 ? 160 : 80);
                if (e->kind == 4) { stroke_from = now_ms; stroke[0] = e->x; stroke[1] = e->y; stroke[2] = e->x2; stroke[3] = e->y2; }
            }
            else if (!tn_set(tn, e->key, e->json)) fprintf(stderr, "--set %s: not JSON: %s\n", e->key, e->json);
            e->kind = -1;
        }
        if (reload_every && now_ms && now_ms % reload_every == 0 && !tn_load(tn, json, err, sizeof err)) fprintf(stderr, "%s\n", err);
        if (finger_down && stroke_from && now_ms < tap_up) {
            const int done = (int)(now_ms - stroke_from);
            finger_x = stroke[0] + (stroke[2] - stroke[0]) * done / 160;
            finger_y = stroke[1] + (stroke[3] - stroke[1]) * done / 160;
        }
        if (finger_down && now_ms >= tap_up) { finger_down = false; stroke_from = 0; }
        for (int i = 0; i < 8; i++) {
            if (!camera_asked[i].waits || camera_asked[i].due > now_ms) continue;
            camera_asked[i].waits = false;
            picture_made(camera_asked[i].key, camera_asked[i].w, camera_asked[i].h);
        }
        lv_timer_handler();
        if (frames > 0 && every > 0 && now_ms % every == 0 && shot < frames) {
            char path[512];
            const char *dot = strrchr(argv[2], '.');
            snprintf(path, sizeof path, "%.*s-%03d.png", (int)(dot ? dot - argv[2] : (long)strlen(argv[2])), argv[2], shot++);
            save(path);
        }
        if (now_ms >= end) break;
    }
    if (frames == 0) save(argv[2]);
    if (glass_px) fprintf(stderr, "camera: %d pictures to the glass through the renderer, %d handed over whole\n", camera_to_glass, camera_whole);
    tn_destroy(tn);
    free(json);
    return 0;
}
