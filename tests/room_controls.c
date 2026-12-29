/* Drive the example through the real LVGL input path without a server. */
#include "tn_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

static tn_t *tn;
static lv_indev_t *finger;
static lv_point_t point;
static bool down;
static uint32_t now;
static int sent;
static char action[64], payload[64];
static uint16_t pixels[768 * 480];

static uint32_t tick(void) { return now; }
static void flush(lv_display_t *d, const lv_area_t *area, uint8_t *px)
{
    (void)area; (void)px;
    lv_display_flush_ready(d);
}

static void pointer(lv_indev_t *input, lv_indev_data_t *data)
{
    (void)input;
    data->point = point;
    data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void capture(const char *id, const char *value, void *ctx)
{
    (void)ctx;
    sent++;
    snprintf(action, sizeof action, "%s", id);
    snprintf(payload, sizeof payload, "%s", value);
}

static void step(unsigned ms)
{
    for (unsigned i = 0; i < ms; i += 8) { now += 8; lv_timer_handler(); }
}

static void touch(int x, int y, bool hold)
{
    point = (lv_point_t){x, y};
    down = hold;
    lv_indev_read(finger);
    step(32);
}

static lv_obj_t *bound(const char *key, const lv_obj_class_t *type)
{
    for (int i = 0; i < tn->binding_count; i++) {
        tn_binding_t *b = &tn->bindings[i];
        if (!strcmp(b->key, key) && lv_obj_check_type(b->obj, type)) return b->obj;
    }
    fprintf(stderr, "Missing binding %s\n", key);
    exit(1);
}

static lv_anim_t *spin(void)
{
    for (int i = 0; i < tn->binding_count; i++) {
        tn_binding_t *b = &tn->bindings[i];
        if (strcmp(b->key, "fan") || !b->state) continue;
        lv_anim_t *a = lv_anim_get(b->state, NULL);
        if (a) return a;
    }
    return NULL;
}

static void test_wheel(void)
{
    const int before = sent;
    touch(90, 150, true); touch(90, 150, false);  /* transparent corner */
    CHECK(sent == before);
    touch(198, 256, true);
    CHECK(sent == before);
    touch(198, 256, false);
    CHECK(sent == before + 1 && !strcmp(action, "colour.set") && !strcmp(payload, "[0,0]"));
    touch(198, 256, true); touch(198, 120, true); /* clamp outside */
    CHECK(sent == before + 1);
    touch(198, 120, false);
    CHECK(sent == before + 2 && !strcmp(payload, "[90,100]"));
    lv_obj_t *disc = bound("colour", &lv_obj_class);
    lv_obj_t *knob = lv_obj_get_child(disc, -1);
    tn_set(tn, "colour", "[180,50]");
    step(32);
    CHECK(abs(lv_obj_get_x(knob) + lv_obj_get_width(knob)/2 - 55) <= 1);
    touch(277, 256, true);
    lv_indev_reset(finger, disc);
    lv_obj_send_event(disc, LV_EVENT_PRESS_LOST, NULL);
    touch(277, 256, false);
    CHECK(sent == before + 2);
    CHECK(abs(lv_obj_get_x(knob) + lv_obj_get_width(knob)/2 - 55) <= 1);
    tn_set(tn, "colour", "[180,null]");
    step(32);
    CHECK(abs(lv_obj_get_x(knob) + lv_obj_get_width(knob)/2 - 55) <= 1);
    lv_obj_set_width(disc, 260);
    step(32);
    touch(218, 256, true); touch(218, 256, false);
    CHECK(sent == before + 3 && !strcmp(payload, "[0,0]"));
}

static void test_bars(void)
{
    const int before = sent;
    lv_obj_t *label = bound("brightness", &lv_label_class);
    lv_obj_t *bar = bound("brightness", &lv_bar_class);
    touch(130, 420, true); touch(198, 420, true);
    CHECK(!strcmp(lv_label_get_text(label), "50%"));
    CHECK(sent == before && tn_value(tn, "brightness")->valueint == 65);
    touch(198, 420, false);
    CHECK(sent == before + 1 && !strcmp(action, "brightness.set") && !strcmp(payload, "50"));
    CHECK(tn_value(tn, "brightness")->valueint == 50);
    touch(132, 420, true);
    lv_indev_reset(finger, bar);
    lv_obj_send_event(bar, LV_EVENT_PRESS_LOST, NULL);
    touch(132, 420, false);
    CHECK(sent == before + 1 && !strcmp(lv_label_get_text(label), "50%"));
    tn_set(tn, "lamp", "false");
    tn_set(tn, "brightness", "78");
    step(400);
    CHECK(lv_obj_get_x(lv_obj_get_child(bar, 0)) == 0);
    CHECK(tn_value(tn, "brightness")->valueint == 78);
    tn_set(tn, "lamp", "true");
    step(400);
    CHECK(abs(lv_obj_get_x(lv_obj_get_child(bar, 0)) - 223) <= 1);
    CHECK(sent == before + 1);
}

static void test_speed(void)
{
    lv_anim_t *a = spin();
    CHECK(a && a->duration == 2040);
    const int32_t phase = a->act_time;
    tn_set(tn, "speed", "120");
    CHECK(spin() == a && a->duration == 600 && a->act_time == phase * 600 / 2040);
    tn_set(tn, "fan", "false");
    CHECK(!spin());
    tn_set(tn, "speed", "50");
    CHECK(!spin());
    tn_set(tn, "fan", "true");
    CHECK(spin() && spin()->duration == 1800);
    tn_set(tn, "speed", "null");
    CHECK(spin() && spin()->duration == 3000);
}

static void test_times(void)
{
    lv_obj_t *bar = bound("position", &lv_bar_class);
    lv_obj_t *label = lv_obj_get_child(bar, 0);
    CHECK(label && !strcmp(lv_label_get_text(label), "1:32 / 3:48"));
    /* The caption must fit outside the rail even when the bar has no thumb. */
    bool visible = false;
    for (int y = 392; y < 414; y++) for (int x = 412; x < 530; x++)
        if (pixels[768*y+x] != pixels[768*y+405]) visible = true;
    CHECK(visible);
    tn_set(tn, "duration", "null");
    CHECK(!strcmp(lv_label_get_text(label), ""));
    tn_set(tn, "duration", "3661");
    tn_set(tn, "position", "4321");
    CHECK(!strcmp(lv_label_get_text(label), "1:01:01 / 1:01:01"));
    tn_set(tn, "position", "null");
    CHECK(!strcmp(lv_label_get_text(label), ""));
}

/* Older scenes still update readouts only on release and keep the hue strip. */
static void test_defaults(void)
{
    const char *plain =
        "{\"scene\":0,\"slide\":false,\"pad\":0,\"data\":{\"level\":20,\"hue\":90},"
        "\"pages\":[{\"id\":\"plain\",\"root\":{\"type\":\"box\",\"children\":["
        "{\"type\":\"text\",\"bind\":\"level\",\"unit\":\"%\",\"x\":60,\"y\":40,\"w\":140},"
        "{\"type\":\"bar\",\"bind\":\"level\",\"x\":60,\"y\":100,\"w\":301,\"h\":10,\"action\":\"set\"},"
        "{\"type\":\"hue\",\"bind\":\"hue\",\"x\":60,\"y\":220,\"w\":301,\"h\":40,"
        "\"saturation\":60,\"action\":\"colour\"}]}}]}";
    char error[128];
    const int before = sent;
    CHECK(tn_load(tn, plain, error, sizeof error));
    step(800);
    lv_obj_t *label = bound("level", &lv_label_class);
    touch(210, 105, true);
    CHECK(!strcmp(lv_label_get_text(label), "20%") && sent == before);
    touch(210, 105, false);
    CHECK(sent == before + 1 && !strcmp(action, "set") && !strcmp(payload, "50"));
    touch(60, 240, true); touch(60, 240, false);
    CHECK(sent == before + 2 && !strcmp(action, "colour") && !strcmp(payload, "[0,60]"));
}

static void test_device_window(void)
{
    const char *scene =
        "{\"scene\":0,\"look\":\"studio\",\"pad\":16,\"data\":{\"lamp\":false},\"pages\":["
        "{\"id\":\"home\",\"root\":{\"type\":\"grid\",\"cols\":1,\"rows\":1,\"children\":["
        "{\"type\":\"toggle\",\"bind\":\"lamp\",\"label\":\"Desk lamp\",\"action\":\"tap\","
        "\"at\":[0,0],\"hold\":{\"opens\":\"options\",\"mark\":true}}]}},"
        "{\"id\":\"options\",\"title\":\"Desk lamp\",\"detail\":true,\"modal\":true,"
        "\"root\":{\"type\":\"grid\",\"cols\":1,\"rows\":1,\"children\":["
        "{\"type\":\"toggle\",\"label\":\"Power\",\"action\":\"power\",\"bind\":\"lamp\",\"at\":[0,0]}]}}]}";
    char error[128];
    const int before = sent;
    CHECK(tn_load(tn, scene, error, sizeof error));
    step(800);
    CHECK(tn->theme.look == TN_LOOK_STUDIO && tn->theme.studio_tones);
    for (int i = 0; i < 3; i++) {
        if (i == 1) {
            touch(384, 456, true); touch(384, 456, false);   /* the grip */
        } else {
            touch(160, 180, true); step(600);
            touch(160, 180, true); touch(160, 180, false);
        }
        step(350);
        CHECK(tn_page(tn) == 1 && sent == before);
        lv_area_t area;
        lv_obj_get_coords(lv_obj_get_parent(tn->root), &area);
        CHECK(area.x1 > 0 && area.y1 > 0);
        CHECK(area.x1 + area.x2 == 767 && area.y1 + area.y2 == 479);
        if (i == 1) {
            touch(area.x2 - 38, area.y1 + 38, true); /* top right close */
            touch(area.x2 - 38, area.y1 + 38, false);
        } else {
            touch(60, 300, true); touch(60, 300, false); /* backdrop */
        }
        step(400);
        CHECK(tn_page(tn) == 0 && sent == before);
    }
    touch(160, 180, true); touch(160, 180, false);
    CHECK(sent == before + 1 && !strcmp(action, "tap"));
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    FILE *input = fopen(argv[1], "rb");
    CHECK(input);
    char scene[8192] = {0}, error[128];
    CHECK(fread(scene, 1, sizeof scene, input) < sizeof scene && feof(input));
    fclose(input);
    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *display = lv_display_create(768, 480);
    lv_display_set_buffers(display, pixels, NULL, sizeof pixels, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, flush);
    finger = lv_indev_create();
    lv_indev_set_type(finger, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(finger, pointer);
    lv_indev_set_mode(finger, LV_INDEV_MODE_EVENT);
    tn_host_t host = {.action = capture};
    tn = tn_create(display, TN_GLASS_LCD, &host);
    CHECK(tn_load(tn, scene, error, sizeof error));
    step(800);
    test_wheel();
    test_bars();
    test_speed();
    test_times();
    CHECK(sent == 4);  /* Three wheel releases, one brightness change. */
    for (int i = 0; i < 4; i++) {
        CHECK(tn_load(tn, scene, error, sizeof error));
        step(128);
    }
    test_defaults();
    test_device_window();
    const char *dense =
        "{\"scene\":0,\"look\":\"studio\",\"pages\":["
        "{\"id\":\"home\",\"root\":{\"type\":\"grid\",\"cols\":6,\"rows\":2,\"children\":[]}},"
        "{\"id\":\"more\",\"detail\":true,\"modal\":true,\"root\":{\"type\":\"grid\",\"cols\":1,\"rows\":1,\"children\":[]}}]}";
    CHECK(tn_load(tn, dense, error, sizeof error));
    CHECK(tn_scale_pct(tn) == 67);
    tn_show_page(tn, 1, false);
    CHECK(tn_scale_pct(tn) == 100);
    tn_show_page(tn, 0, false);
    CHECK(tn_scale_pct(tn) == 67);
    tn_destroy(tn);
    lv_indev_delete(finger);
    lv_display_delete(display);
    lv_deinit();
    return 0;
}
