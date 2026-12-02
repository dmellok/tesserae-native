/* Headless render: a scene to PNG, with simulated time, values and taps.
 *
 *   tn-render scene.json out.png [--glass lcd|ink16|ink4|ink2] [--size 800x480]
 *             [--at ms] [--time HH:MM] [--set key=json@ms]... [--tap x,y@ms]...
 *             [--frames n --every ms]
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

typedef struct { uint32_t at; int kind; char key[64]; char json[512]; int x, y; } event_t;

static uint32_t now_ms;
static uint32_t tick(void) { return now_ms; }

static int W = 800, H = 480;
static int greys = 4;   /* of a paper glass with greys */
static tn_glass_t glass = TN_GLASS_LCD;
static uint8_t *frame;
static int fixed_hour = -1, fixed_minute;
static bool finger_down;
static int finger_x, finger_y;

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px) { (void)a; (void)px; lv_display_flush_ready(d); }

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
    out->tm_hour = fixed_hour;
    out->tm_min = fixed_minute;
    out->tm_mday = 2; out->tm_mon = 11; out->tm_year = 126; out->tm_wday = 3;
    return true;
}

/* The host render has no server to ask: a picture is a ramp, so its place
 * and size can be seen. No border: a rounded frame would cut it at the corners. */
static tn_t *the_tn;
static void image_wanted(const char *key, int32_t w, int32_t h, void *ctx)
{
    (void)ctx;
    const int bytes = tn_image_bytes_per_pixel(the_tn);
    uint8_t *px = malloc((size_t)w * h * bytes);
    if (!px) return;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const uint8_t luma = (uint8_t)(60 + 180 * (x + y) / (w + h));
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

static void save(const char *path)
{
    uint8_t *rgb = malloc((size_t)W * H * 3);
    for (int i = 0; i < W * H; i++) {
        uint8_t r, g, b;
        if (glass == TN_GLASS_LCD) {
            uint16_t p = (uint16_t)(frame[2 * i] | frame[2 * i + 1] << 8);
            r = (uint8_t)(((p >> 11) & 31) * 255 / 31);
            g = (uint8_t)(((p >> 5) & 63) * 255 / 63);
            b = (uint8_t)((p & 31) * 255 / 31);
        } else {
            int inks = glass == TN_GLASS_INK4 ? greys : 2;
            const uint8_t level = inks == 16 ? tn_ink_dither(frame[i], 16, i % W, i / W) : tn_ink_level(frame[i], inks);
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
    uint32_t at = 2000, every = 0;
    int frames = 0, event_count = 0;
    static event_t events[64];
    for (int i = 3; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : "";
        if (!strcmp(a, "--glass")) {
            /* ink16: paper that prints sixteen greys. The renderer draws it as it does four; only what comes out differs. */
            glass = !strcmp(v, "ink4") || !strcmp(v, "ink16") ? TN_GLASS_INK4 : !strcmp(v, "ink2") ? TN_GLASS_INK2 : TN_GLASS_LCD;
            greys = !strcmp(v, "ink16") ? 16 : 4;
            i++;
        }
        else if (!strcmp(a, "--size")) { sscanf(v, "%dx%d", &W, &H); i++; }
        else if (!strcmp(a, "--at")) { at = (uint32_t)atoi(v); i++; }
        else if (!strcmp(a, "--time")) { sscanf(v, "%d:%d", &fixed_hour, &fixed_minute); i++; }
        else if (!strcmp(a, "--frames")) { frames = atoi(v); i++; }
        else if (!strcmp(a, "--every")) { every = (uint32_t)atoi(v); i++; }
        else if ((!strcmp(a, "--set") || !strcmp(a, "--tap")) && event_count < 64) {
            event_t *e = &events[event_count++];
            const char *when = strrchr(v, '@');
            e->at = when ? (uint32_t)atoi(when + 1) : 0;
            if (!strcmp(a, "--tap")) { e->kind = 1; sscanf(v, "%d,%d", &e->x, &e->y); }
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
    size_t bytes = (size_t)W * H * (glass == TN_GLASS_LCD ? 2 : 1);
    frame = calloc(1, bytes);
    if (glass != TN_GLASS_LCD) lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, frame, NULL, (uint32_t)bytes, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, flush);
    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, pointer);

    tn_host_t host = {.action = action, .local_time = fixed_hour >= 0 ? local_time : NULL, .image_wanted = image_wanted};
    tn_t *tn = tn_create(display, glass, &host);
    the_tn = tn;
    char err[128];
    if (!tn_load(tn, json, err, sizeof err)) { fprintf(stderr, "%s\n", err); return 1; }

    uint32_t end = frames > 0 ? (uint32_t)(frames - 1) * every : at;
    int shot = 0;
    uint32_t tap_up = 0;
    for (;; now_ms += 8) {
        for (int i = 0; i < event_count; i++) {
            event_t *e = &events[i];
            if (e->kind < 0 || e->at > now_ms) continue;
            if (e->kind == 1) { finger_x = e->x; finger_y = e->y; finger_down = true; tap_up = now_ms + 80; }
            else if (!tn_set(tn, e->key, e->json)) fprintf(stderr, "--set %s: not JSON: %s\n", e->key, e->json);
            e->kind = -1;
        }
        if (finger_down && now_ms >= tap_up) finger_down = false;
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
    tn_destroy(tn);
    free(json);
    return 0;
}
