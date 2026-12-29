/* Tesserae native renderer: a scene document drawn with LVGL.
 *
 * The same code runs on a device, in the editor as WebAssembly, and on the
 * server as a headless render. A scene is JSON (docs/SCENE.md): pages of
 * components, with values bound by key. The host owns the display, the input
 * device and the clock; this library owns everything drawn.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* What the panel can show. It picks the palette and whether anything moves. */
typedef enum {
    TN_GLASS_LCD = 0, /* lit, colour, animated */
    TN_GLASS_INK4,    /* e-paper, four greys, nothing moves */
    TN_GLASS_INK2,    /* e-paper, black and white, nothing moves */
    TN_GLASS_INK6,    /* e-paper, six inks (black, white, yellow, red, blue, green): colour, and nothing moves.
                       * It is drawn in RGB565 like a lit glass; the host prints it with tn_ink6(). */
    TN_GLASS_INK16,   /* L8 compositing, 4-bit grayscale output */
} tn_glass_t;

static inline int tn_gray_levels(tn_glass_t glass)
{
    return glass == TN_GLASS_INK16 ? 16 : glass == TN_GLASS_INK4 ? 4 : glass == TN_GLASS_INK2 ? 2 : 0;
}

typedef struct tn tn_t;

typedef struct {
    /* A component asked for something: `id` is the scene's action id, `value`
     * a JSON value (the new state of a toggle, null for a button). */
    void (*action)(const char *id, const char *value_json, void *ctx);
    /* Local time for the clock. NULL uses the C library's localtime(). */
    bool (*local_time)(struct tm *out, void *ctx);
    /* A picture is wanted: the one named `key`, at this many pixels. The host
     * gets it (from its server, usually) and hands it over with
     * tn_set_image(). Called when a picture's place is laid out or resized,
     * and when the value bound to `key` changes, which is how a host says a
     * picture is a new one. NULL: no pictures. */
    void (*image_wanted)(const char *key, int32_t w, int32_t h, void *ctx);
    /* How bright the glass should be, 0 to 100: a scene with "rest" dims a
     * glass nobody is touching and darkens it at night. A host with a
     * backlight sets it. NULL: the renderer darkens the picture itself, which
     * looks the same and saves no power. */
    void (*brightness)(int percent, void *ctx);
    /* A lit glass the host can write to itself: `rows` rows of `w` pixels
     * (RGB565), to go on the glass with their first pixel at x, y; from one
     * row's first pixel to the next's is `stride` pixels. With it, a
     * camera that plays is written to the glass as its frames come, past the
     * drawing everything else has, which is several times quicker on a small
     * processor. A host that gives this leaves out of what it flushes the
     * part tn_glass_rect() names. NULL: a camera is drawn like everything
     * else. */
    void (*glass_rows)(int32_t x, int32_t y, int32_t w, int32_t rows, const uint16_t *pixels, int32_t stride, void *ctx);
    /* For a host that hands a camera's frames over a band at a time
     * (tn_glass_frame): the camera named `key` is about to be drawn like
     * everything else, and its last frame is wanted whole. The host hands it
     * over with tn_take_image() or tn_set_image() before it returns. NULL, or
     * a host that cannot: the camera shows an older frame until its next. */
    void (*glass_frame)(const char *key, void *ctx);
    /* Start the host again: asked from the screen's sheet, by a key there
     * that has to be tapped twice. For a board that comes right with a
     * restart, so that nobody has to reach for its power. The key says
     * "Restarting" by then, and a host that lets the next frame reach the
     * glass first shows it. NULL: the sheet has no such key. */
    void (*restart)(void *ctx);
    /* A page's slide moved by the glass itself, for a host that can show the
     * two pages side by side from anywhere along them (the reTerminal D1001
     * has its panel read each frame from further along, so a step costs
     * nothing and no frame is half one step and half the next). Only for a
     * slide straight onto the glass (glass_rows). `slide_begin`: `coming` is
     * the page that slides in (RGB565, the display's size, `stride` pixels a
     * row), from the right when `forward`; the glass shows the page that
     * leaves. False: the host cannot this time, and the slide is written onto
     * the glass a step at a time as without these. `slide_step`: the glass
     * shows columns `at` to `at` + width - 1 of the two side by side, the
     * left page's then the right's. `slide_end`: the slide is over, or went
     * before it was; the glass shows the page that came, whole, and what is
     * drawn after goes onto it. All three or none. */
    bool (*slide_begin)(const uint16_t *coming, int32_t stride, bool forward, void *ctx);
    void (*slide_step)(int32_t at, void *ctx);
    void (*slide_end)(void *ctx);
    /* For a host that keeps the page as shown (tn_page_kept): the pixels of
     * the rectangle at x, y, `w` by `h`, are to move `dx` across and `dy`
     * down within it, in the page and on the glass, as a step of a scroll.
     * What comes into view is drawn after, and the rest of the rectangle is
     * not drawn again. False: the host cannot this time, and the whole
     * rectangle is drawn. NULL: a scroll is drawn whole. */
    bool (*glass_moved)(int32_t x, int32_t y, int32_t w, int32_t h, int32_t dx, int32_t dy, void *ctx);
    void *ctx;
} tn_host_t;

tn_t *tn_create(lv_display_t *display, tn_glass_t glass, const tn_host_t *host);
void tn_destroy(tn_t *tn);

/* Replace the scene. On failure the old scene stays and `err` says why. */
bool tn_load(tn_t *tn, const char *scene_json, char *err, size_t err_len);

/* Set one bound value; every component bound to `key` updates (and, on a lit
 * glass, animates). `value_json` is any JSON value. False if it did not parse. */
bool tn_set(tn_t *tn, const char *key, const char *value_json);

/* Every value set so far, as one JSON object, for a host that keeps them over
 * a sleep; the caller frees it. And the way back: set every key of such an
 * object. A value equal to the one held is not applied again, so setting what
 * a glass already shows draws nothing. */
char *tn_values_json(const tn_t *tn);
bool tn_set_values_json(tn_t *tn, const char *object_json);

/* Hand over a picture: `w` x `h` pixels in the glass's own format, one byte of
 * luma a pixel on paper and RGB565 (low byte first) on a lit glass. Copied.
 * False if there is no room for it. */
bool tn_set_image(tn_t *tn, const char *key, int32_t w, int32_t h, const uint8_t *pixels);
/* The same, and the memory with it: `pixels` came from malloc() and is the
 * renderer's from here on, whether or not this returns true. Nothing is
 * copied, which is worth having for a camera's frames. */
bool tn_take_image(tn_t *tn, const char *key, int32_t w, int32_t h, uint8_t *pixels);
/* The part of the glass a playing camera is being written to through
 * host.glass_rows: x, y, width, height. What LVGL flushes there is not to be
 * shown. False when there is none. It changes only between one refresh and
 * the next, never during one. */
bool tn_glass_rect(const tn_t *tn, int32_t out[4]);
/* The key of the camera that has the glass, or NULL when none has it. Like
 * tn_glass_rect, it changes only between one refresh and the next. */
const char *tn_glass_key(const tn_t *tn);
/* A frame of the camera that has the glass, for a host that decodes it a
 * band of rows at a time and would rather not hold it whole: a frame of `w` x
 * `h` pixels for the picture named `key` is about to come. True when it can
 * be taken so: the host then hands over every row from the top with
 * tn_glass_lay(), `rows` rows of `w` pixels (RGB565) starting at row `y` of
 * the frame. What lies over the camera is laid onto them where they are, and
 * they go to the glass through host.glass_rows. False (the camera has not
 * the glass, or the frame is not the size it has): the host hands the frame
 * over whole, as any picture. */
bool tn_glass_frame(tn_t *tn, const char *key, int32_t w, int32_t h);
void tn_glass_lay(tn_t *tn, int32_t y, int32_t rows, uint16_t *pixels);
/* Asked after tn_glass_frame() has said true: nothing at all lies over rows
 * `y` to `y + rows - 1` of the frame where they are on the glass, not even
 * something faint. A host that can put those rows there itself (a chip that
 * scales and turns pictures as it copies them, in one pass) may then do
 * that, and need not hand them over with tn_glass_lay(); the rest it hands
 * over as before. False when anything lies over them, or no frame is coming
 * a band at a time. */
bool tn_glass_bare(const tn_t *tn, int32_t y, int32_t rows);
/* A playing camera's frame has come for `key`: true when it is to be let go
 * unseen, because a finger is on the glass, something is scrolling or the
 * page is changing (and for a moment after). The ask counts as answered, and
 * the next is made when the glass is still again. A host checks this before it
 * decodes anything, so a gesture never waits on a camera. */
bool tn_frame_unwanted(tn_t *tn, const char *key);
/* Whether cameras hush during gestures (on unless turned off): a switch for
 * measuring what it is worth. */
void tn_hush(tn_t *tn, bool on);
/* The host says its display buffer holds the whole page as last drawn (one
 * full-screen buffer, LVGL's direct mode). A picture of the page is then a
 * copy of that buffer, not a second drawing of the page. */
void tn_page_kept(tn_t *tn, bool kept);
/* Up to `n` pages (at most 8) are kept built while another is up, with a
 * picture of each as it was last shown: turning to one is then the picture,
 * and what changed on the page while it was away, drawn again; not the whole
 * page built and drawn. The pages either side of the one that is up are
 * built and drawn ahead, while nobody touches the glass. Each costs the
 * page's objects, and a picture the size of the glass. 0, the default: a
 * page is built when it is turned to, and goes when it is left. */
void tn_keep_pages(tn_t *tn, int n);
/* Whether the sheet slides straight onto the glass where the host can write
 * to it (glass_rows) and keeps the page in its buffer (on unless turned off):
 * a switch for measuring what it is worth. */
void tn_sheet_straight(tn_t *tn, bool on);
/* 1 for a glass that takes luma, 2 for one that takes RGB565. */
int tn_image_bytes_per_pixel(const tn_t *tn);

/* How bright the scene's "rest" has the glass just now, 0 to 100. */
int tn_brightness(const tn_t *tn);

/* Show where the glass is touched: a ring under the finger while it is down,
 * gone a moment after it lifts. For a host whose touches are played to it (a
 * demonstration being filmed, with no hand in the picture), so that a page
 * which answers a touch is seen to have been touched. Off unless asked for;
 * a paper glass has none. This is the host's own say (the value "_touch_mark"
 * is the same); a person may also turn the ring on from the screen's sheet
 * (the scene's "touch_ring"), and it shows while either is on. */
void tn_touch_mark(tn_t *tn, bool on);

/* Pages. */
int tn_page_count(const tn_t *tn);
int tn_page(const tn_t *tn);
void tn_show_page(tn_t *tn, int index, bool animate);
/* A key on the device was pressed: "left", "right", "refresh", or whatever
 * name a host gives one of its own. The scene says what each does ("keys",
 * docs/SCENE.md); a key it does not name does what it always did: "left" the
 * page before, "right" the next, any other nothing. False when the press did
 * nothing. */
bool tn_key(tn_t *tn, const char *name);

/* ---- for an editor ---------------------------------------------------------
 * Where the nodes of the page on the glass are, in glass pixels, so an editor
 * can draw its handles over the renderer's own picture. */

/* The page's root node: out = {x, y, width, height}. False without a page. */
bool tn_root_rect(tn_t *tn, int32_t out[4]);
/* Child `index` (from 0) of the root node's "children". False if it is not on
 * the glass (a type this build does not know, or a grid with no room for it). */
bool tn_child_rect(tn_t *tn, int index, int32_t out[4]);
/* Design pixels to glass pixels, in percent. */
/* For an editor. A node is named by its path from the page's root: "" is the
 * root, "2" its third child, "2/0" that child's first. tn_node_rect gives where
 * it is on the glass; tn_node_at writes the path of the innermost node under a
 * point and returns false when there is none. */
bool tn_node_rect(tn_t *tn, const char *path, int32_t out[4]);
bool tn_node_at(tn_t *tn, int32_t x, int32_t y, char *path, size_t len);

int32_t tn_scale_pct(const tn_t *tn);

/* ---- ink (tn_ink.c; free of LVGL) ---------------------------------------
 * A paper glass renders in 8-bit luma and prints in inks. Level 0 is black,
 * the highest level white. */
uint8_t tn_ink_level(uint8_t luma, int inks);
/* Legacy API for older hosts. Native grayscale output uses tn_ink_level. */
uint8_t tn_ink_dither(uint8_t luma, int inks, int x, int y);
/* One row of luma to the 2bpp wire layout (4 px a byte, first pixel highest,
 * 0 black to 3 white). `w` must be a multiple of 4. */
void tn_ink4_pack_row(const uint8_t *luma, uint8_t *out, int w);
/* One row of luma to 1bpp (8 px a byte, first pixel highest, 1 white). */
void tn_ink2_pack_row(const uint8_t *luma, uint8_t *out, int w);

/* Six-colour paper prints six inks and nothing between them. An ink is named
 * by its place in this list: 0 black, 1 white, 2 yellow, 3 red, 4 blue,
 * 5 green. */
#define TN_INK6_COUNT 6
/* The ink for the pixel at x, y. A colour that is one of the inks prints as
 * itself everywhere; any other is a regular weave of the inks around it, the
 * same on every row, so a glass may be printed a band at a time. */
uint8_t tn_ink6(uint8_t r, uint8_t g, uint8_t b, int x, int y);
/* What an ink is taken to be, for a picture of the glass: out = {r, g, b}. */
void tn_ink6_rgb(uint8_t ink, uint8_t out[3]);
/* The number a Spectra 6 panel knows an ink by: 0, 1, 2, 3, 5, 6. */
uint8_t tn_ink6_wire(uint8_t ink);
/* One row of RGB565 (low byte first) to the panel's 4 bits a pixel, two
 * pixels a byte, the first in the high half. `y` is the row's place on the
 * glass. `w` must be even. */
void tn_ink6_pack_row(const uint8_t *rgb565, uint8_t *out, int w, int y);

#ifdef __cplusplus
}
#endif
