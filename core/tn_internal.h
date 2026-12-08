/* Shared between the core's own files. Not for hosts. */
#pragma once

#include "tn.h"
#include "cJSON.h"

/* ---- theme --------------------------------------------------------------- */

/* How the parts are drawn. The soft look is rounded cards; os7 is the classic
 * Macintosh System 7 of Mosaic's look of that name: windows with pinstriped
 * title bars and hard shadows on the 50% desktop, under a menu bar. */
typedef enum { TN_LOOK_SOFT = 0, TN_LOOK_OS7 } tn_look_t;

typedef struct {
    lv_color_t page;      /* behind everything */
    lv_color_t card;      /* a card's ground */
    lv_color_t card_down; /* a card under a finger */
    lv_color_t text;
    lv_color_t muted;     /* labels, units, captions */
    lv_color_t line;      /* hairlines and tracks */
    lv_color_t accent;
    lv_color_t on_accent; /* text on the accent */
    int32_t border;       /* card outline width, 0 for none */
    lv_color_t border_color;
    int32_t shadow;       /* card shadow blur, 0 for none */
    lv_opa_t shadow_opa;
    tn_look_t look;
    int32_t unit;         /* os7: one pixel of the old Mac on this glass (short side / 240) */
    bool ink;             /* a paper glass */
    bool colour;          /* a paper glass that prints colour: a scene's palette and accents hold on it */
    bool motion;          /* things may animate */
    bool plain_type;      /* os7 without its pixel faces: "pixel_type": false on the scene */
    bool fine_icons;      /* icons in the regular weight, not bold: "icons": "regular" on the scene */
} tn_theme_t;

void tn_theme_pick(tn_theme_t *out, const char *name, tn_glass_t glass);
/* After the palette: what a look changes about the colours. */
void tn_theme_look(tn_theme_t *t, tn_look_t look, int32_t short_side);

/* Type roles. Sizes are design pixels at scale 1 (a 480-pixel-high glass). */
typedef enum {
    TN_TYPE_CAPTION = 0, /* 15 regular  */
    TN_TYPE_LABEL,       /* 15 semibold, letter-spaced, upper case by convention */
    TN_TYPE_BODY,        /* 19 regular  */
    TN_TYPE_STRONG,      /* 19 semibold */
    TN_TYPE_TITLE,       /* 26 semibold */
    TN_TYPE_NUMBER,      /* 54 display  */
    TN_TYPE_HERO,        /* 112 display */
    TN_TYPE_COUNT
} tn_type_t;

/* ---- icons --------------------------------------------------------------- */

typedef struct { const char *name; uint32_t cp; } tn_icon_t;
extern const tn_icon_t tn_icons[];
extern const size_t tn_icons_count;
extern const unsigned char tn_icons_ttf[];
extern const size_t tn_icons_ttf_len;
extern const unsigned char tn_icons_regular_ttf[];
extern const size_t tn_icons_regular_ttf_len;

/* ---- the instance -------------------------------------------------------- */

struct tn_binding;
typedef void (*tn_apply_fn)(tn_t *tn, struct tn_binding *b, const cJSON *value, bool first);

typedef struct tn_binding {
    char key[64];        /* a value's key, or a path into it: "picked.title", "events.2.text" */
    lv_obj_t *obj;       /* the component's root; the binding dies with it */
    tn_apply_fn apply;
    void *state;         /* component-owned, freed with the binding */
} tn_binding_t;

#define TN_FONT_SLOTS 48
#define TN_IMAGE_SLOTS 12

typedef struct {
    char key[40];
    lv_image_dsc_t dsc;
    uint8_t *px;
} tn_image_t;

struct tn {
    lv_display_t *display;
    tn_glass_t glass;
    tn_host_t host;
    tn_theme_t theme;
    int32_t scale_pct;   /* design pixel to glass pixel, percent */

    cJSON *scene;        /* the loaded document */
    cJSON *data;         /* key -> current value */
    int page;
    int back_page;       /* where the way back from a detail page leads */
    bool shown;          /* a page has been put on the glass */
    lv_obj_t *root;      /* the page's root node, or NULL */

    tn_binding_t *bindings;
    int binding_count, binding_cap;

    struct { int face; int32_t px; lv_font_t *font; } fonts[TN_FONT_SLOTS];
    int font_count;

    lv_timer_t *clock_timer;
    lv_timer_t *retheme_timer;   /* a palette arrived: the page is built again once the fade is over */

    /* Which object each node of the page became, for an editor that asks where
     * a node is and which node is under a point. */
    struct { const cJSON *node; lv_obj_t *obj; } *built;
    int built_count, built_cap;

    tn_image_t images[TN_IMAGE_SLOTS];
    int image_count;

    /* os7: the desktop's 50% pattern and a title bar's pinstripes, as tiles. */
    lv_image_dsc_t checker, stripes;
    uint8_t *checker_px, *stripes_px;

    lv_obj_t *keys;              /* over the page: the keys of the entry that is being filled, or NULL */
    lv_obj_t *lock;              /* over the page while the glass is locked: it takes every touch */
    bool locked, lock_passed;    /* locked; and opened with the code while the value that locks it is still on */
    lv_obj_t *alerts;            /* over every page: what the scene's "alerts" are built in */
    lv_obj_t *veil;              /* over that: the dark of a glass that is resting */
    lv_timer_t *rest_timer;
    int rest_level;              /* how bright the glass is meant to be, percent */
    int rest_shown;              /* ...and how bright it is on its way there */
    char panel[24];              /* the scene's "_panel": which of a screen's panels this is, so a change of panel is known from a save */
    lv_obj_t *opened;            /* over the page: a picture that was tapped open to the whole glass */
    /* The scene's timers, counted whatever page is up: the value each is kept under, and what is sent when it runs out. */
    struct { char key[40], done[48]; } timers[4];
    lv_obj_t *ringing;           /* over everything: the alarm, while it rings */
    int alarm_rang, alarm_again; /* the minute of the day that has had its ring, and the one a snooze comes back at (-1: none) */
    lv_obj_t *mark;              /* over everything: where the glass is being touched, when a host asks to have it shown */
    lv_timer_t *mark_timer;
    bool mark_down;
    lv_timer_t *pull_timer;      /* watches for the pull that brings the sheet */
    lv_indev_t *pull_indev;      /* the finger it is told of */
    bool pull_live;              /* a finger came down at the top edge and may yet be a pull */
    lv_point_t pull_from;        /* where it came down */
    lv_obj_t *sheet;             /* over the page: the screen's own sheet, pulled down from the top edge, or NULL */
    int light;                   /* how bright a hand has set the glass on that sheet, percent of what "rest" allows */
    bool saving;                 /* the page a resting glass shows is up */
    int save_back;               /* the page that was up before it */
};

/* Build the page again in a moment (once, however often it is asked). */
void tn_rebuild_soon(tn_t *tn);
/* Black or white, whichever reads on a colour. */
lv_color_t tn_color_on(lv_color_t c);

/* Design pixels to glass pixels. */
int32_t tn_px(const tn_t *tn, int32_t design);
const lv_font_t *tn_font(tn_t *tn, tn_type_t type);
const lv_font_t *tn_icon_font(tn_t *tn, int32_t design_px);
const lv_font_t *tn_font_named(tn_t *tn, const char *name, int32_t design_px);
const lv_font_t *tn_font_figure(tn_t *tn, int32_t design_px);
/* UTF-8 for a named icon into buf (at least 5 bytes); false if unknown. */
bool tn_icon_utf8(const char *name, char *buf);

/* The value a key names. A key may be a path into a value: "picked.title",
 * "events.2.text" (a number is a place in a list). NULL if there is none. */
const cJSON *tn_value(const tn_t *tn, const char *key);
tn_binding_t *tn_bind(tn_t *tn, const char *key, lv_obj_t *obj, tn_apply_fn apply, void *state);
void tn_emit(tn_t *tn, const char *action, const char *value_json);

/* The picture handed over for a key, or NULL. */
const lv_image_dsc_t *tn_image(const tn_t *tn, const char *key);

/* tn_components.c */
void tn_images_changed(tn_t *tn, const char *key);
lv_obj_t *tn_build_picture(tn_t *tn, lv_obj_t *parent, const char *key);
/* os7: the menu bar across the top of a page, with the pages as its titles. */
lv_obj_t *tn_build_menubar(tn_t *tn, lv_obj_t *screen, int page);
lv_obj_t *tn_build_back_header(tn_t *tn, lv_obj_t *parent, const char *title);
lv_obj_t *tn_build_node(tn_t *tn, lv_obj_t *parent, const cJSON *node);
void tn_clock_tick(tn_t *tn);
/* Lock or open the glass as the scene's "lock" says; called a few times a second. */
void tn_lock_tick(tn_t *tn);
/* Put the keys of an entry away, with nothing sent. */
void tn_keys_close(tn_t *tn);
/* The scene's "alerts", built over every page; called when a scene is loaded. */
void tn_build_alerts(tn_t *tn);

/* JSON helpers. */
const char *tn_str(const cJSON *node, const char *key, const char *fallback);
double tn_num(const cJSON *node, const char *key, double fallback);
bool tn_flag(const cJSON *node, const char *key, bool fallback);
