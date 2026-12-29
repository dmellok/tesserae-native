/* Shared between the core's own files. Not for hosts. */
#pragma once

#include "tn.h"
#include "cJSON.h"

/* Both literal paint and bound values must consume the entire hex triplet. */
bool tn_hex(const char *s, lv_color_t *out);

/* ---- theme --------------------------------------------------------------- */

/* How the parts are drawn. The soft look is rounded cards; os7 is the classic
 * Macintosh System 7 of Mosaic's look of that name: windows with pinstriped
 * title bars and hard shadows on the 50% desktop, under a menu bar. */
typedef enum { TN_LOOK_SOFT = 0, TN_LOOK_OS7, TN_LOOK_STUDIO } tn_look_t;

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
    bool accent_set;      /* Honour an accent inherited from the scene or a container. */
    bool studio_tones;    /* Built-in card colours, unless a custom palette is in use. */
    bool fine_icons;      /* icons in the regular weight, not bold: "icons": "regular" on the scene */
} tn_theme_t;

void tn_studio_base(tn_theme_t *t, bool light);
void tn_studio_card(tn_theme_t *t, const char *type);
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
#define TN_LEAVING 6

/* A picture handed over for a key, at one size. A key shown at two sizes (a
 * cover in a tile and on the page it opens) has a picture for each. */
typedef struct {
    char key[40];
    lv_image_dsc_t dsc;
    uint8_t *px;
    uint32_t made;       /* how many pictures had come when it came: the newest has the most */
} tn_image_t;

struct tn {
    lv_display_t *display;
    tn_glass_t glass;
    tn_host_t host;
    tn_theme_t theme;
    int32_t scale_10k;   /* design pixel to glass pixel, in ten-thousandths */

    cJSON *scene;        /* the loaded document */
    cJSON *data;         /* key -> current value */
    cJSON *alerts_away;  /* the alerts put away while their value is still on, by name (alert_name):
                          * a scene loaded again does not bring them back */
    int page;
    int back_page;       /* where the way back from a detail page leads */
    bool shown;          /* a page has been put on the glass */
    lv_obj_t *root;      /* the page's root node, or NULL */

    tn_binding_t *bindings;
    int binding_count, binding_cap;

    struct { int face; int32_t px; lv_font_t *font; } fonts[TN_FONT_SLOTS];
    int font_count;
    /* The faces of the scene before this one, set aside as it loaded: a size
     * the new scene asks for again is taken back from here, and the rest are
     * freed a moment after it is up (fonts_spare_free). Without this every
     * size a screen had ever shown was kept, and once the slots were full a
     * new size came out at LVGL's default, a few pixels high, until restart. */
    struct { int face; int32_t px; lv_font_t *font; } spare_fonts[TN_FONT_SLOTS];
    int spare_font_count;
    lv_timer_t *spare_timer;

    lv_timer_t *clock_timer;
    lv_timer_t *retheme_timer;   /* a palette arrived: the page is built again once the fade is over */

    /* Which object each node of the page became, for an editor that asks where
     * a node is and which node is under a point. */
    struct { const cJSON *node; lv_obj_t *obj; } *built;
    int built_count, built_cap;

    tn_image_t images[TN_IMAGE_SLOTS];
    int image_count;
    uint32_t images_made;
    /* Pictures a place still shows under the one that takes their place, while
     * it fades in: freed when the fade is over, if their slot has let them go. */
    struct { uint8_t *px; uint32_t until; bool let_go; } leaving[TN_LEAVING];
    lv_timer_t *leaving_timer;
    /* While the places are told of a new picture: the slot it went into, and
     * what that slot held before it. */
    const lv_image_dsc_t *was_for;
    lv_image_dsc_t was;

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
    uint32_t hush_at;            /* when a finger, a scroll or a page change was last seen (tn_hushed) */
    bool hushing;
    bool hush_off;               /* tn_hush(tn, false): cameras play through gestures, for measuring the difference */
    bool asleep;                 /* nobody is looking: the glass is dark, or rests on the page that was up. Pictures ask for nothing */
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
    lv_draw_buf_t *sheet_page;   /* the page as it was when the sheet came down, for the slide back up, or NULL */
    bool page_kept;              /* the display's buffer holds the page as shown (tn_page_kept) */
    bool moved;                  /* a scroll's pixels were moved (host.glass_moved): LVGL's next... */
    lv_area_t moved_whole;       /* ...redraw of all of this... */
    lv_area_t moved_shown;       /* ...is only of this, what came into view */
    /* While a picture stands over the page (a slide, the sheet), what changes
     * under it is noted here, so that when the picture goes without the page
     * being drawn again, only that is (tn_core.c, "Pictures that go quietly"). */
    bool watching, stale_all;
    int stale_n;
    lv_area_t stale[8];
    lv_obj_t *slide_img;         /* the picture of a page slide while it is up, or NULL */
    bool slide_over;             /* ...and it has come to rest */
    lv_draw_buf_t *closing_page; /* the page as it is under a sheet going away, for its last picture */
    lv_obj_t *closing_over;      /* that sheet, once it has slid away, until it goes */
    lv_timer_t *quiet_timer;     /* the one-shot that lets a picture go once its last step is drawn, or NULL */
    /* The sheet sliding straight onto the glass (tn_core.c, "The sheet straight onto the glass"). */
    lv_obj_t *sheet_sliding;     /* what holds it while it does, or NULL */
    lv_draw_buf_t *sheet_dim;    /* the dimmed page under it */
    lv_area_t sheet_at;          /* where its picture is on the glass at rest */
    int32_t sheet_v;             /* how far it is from there */
    bool sheet_first;            /* the first step: the dimmed page goes on all of the glass */
    /* A page's slide written straight onto the glass: the two pages, read
     * where they are. `slide_held` is a kept page's picture it reads, which is
     * not to go while it slides (picture_drop). */
    const lv_draw_buf_t *slide_left, *slide_right, *slide_held;
    bool slide_by_host;          /* the host moves the slide (host.slide_begin said yes) */
    bool sheet_lvgl;             /* tn_sheet_straight(tn, false): LVGL draws each step, for measuring the difference */
    /* Pages kept built while another is up, each with a picture of itself as
     * it was last shown, and where it has changed since (tn_core.c, "Pages
     * that are kept"). The page that is up is among them. */
    struct tn_kept {
        int page;                /* -1: a free place */
        lv_obj_t *screen, *root;
        void *built;             /* its part of tn->built, for an editor, while it is not up */
        int built_count;
        lv_draw_buf_t *picture;  /* the page as the glass showed it, or NULL */
        bool all;                /* ...all of which is stale */
        int dirty_n;
        lv_area_t dirty[8];      /* ...or these places of it */
        uint32_t used;           /* when it was last up, for which one goes */
    } kept[8];
    int keep_n;                  /* how many the host has room for (tn_keep_pages); 0: none */
    lv_timer_t *prep_timer;      /* builds and draws the pages a swipe lands on while the glass is idle */
    int light;                   /* how bright a hand has set the glass on that sheet, percent of what "rest" allows */
    int touch;                   /* how firm a touch is taken, as set on that sheet: TN_TOUCH_NORMAL, _LIGHT or _FIRM */
    lv_indev_t *touch_indev;     /* the finger whose own settings are below, as the host made it */
    uint8_t touch_scroll;        /* its own: how far it goes before a scroll, */
    uint8_t touch_gesture;       /* ...and before a swipe, */
    uint16_t touch_hold;         /* ...and how long it stays before a hold (ms) */
    bool mark_host;              /* the host, or its server's Demo ("_touch_mark"), has the ring shown */
    bool mark_own;               /* a hand has it shown, on that sheet (the scene's "touch_ring") */
    bool saving;                 /* the page a resting glass shows is up */
    int save_back;               /* the page that was up before it */
};

/* Build the page again in a moment (once, however often it is asked). */
void tn_rebuild_soon(tn_t *tn);
/* Black or white, whichever reads on a colour. */
lv_color_t tn_color_on(lv_color_t c);

/* Design pixels to glass pixels. */
int32_t tn_px(const tn_t *tn, int32_t design);

/* Cut what an object holds to its rounded corners, or stop cutting it (in
 * place of lv_obj_set_style_clip_corner, so a redraw clear of the corners
 * can still start at the object or at what it holds). */
void tn_round_cut(lv_obj_t *o, bool on);

/* The display's LV_EVENT_INVALIDATE_AREA: after a scroll's pixels were moved
 * (host.glass_moved), LVGL's redraw of the whole scroll becomes a redraw of
 * what came into view. */
void tn_scroll_redraw(lv_event_t *e);

/* How firm a touch is taken (the scene's "touch", set on the screen's sheet). */
enum { TN_TOUCH_NORMAL = 0, TN_TOUCH_LIGHT, TN_TOUCH_FIRM };
/* How far a finger goes before it is moving and not tapping, for the
 * renderer's own measures of that (`px` at Normal): less at Light, more at
 * Firm. Normal is `px` itself. */
int32_t tn_touch_reach(const tn_t *tn, int32_t px);
const lv_font_t *tn_font(tn_t *tn, tn_type_t type);
const lv_font_t *tn_icon_font(tn_t *tn, int32_t design_px);
const lv_font_t *tn_font_text(tn_t *tn, const char *name, int32_t design_px, bool tabular);
const lv_font_t *tn_font_named(tn_t *tn, const char *name, int32_t design_px);
const lv_font_t *tn_font_figure(tn_t *tn, int32_t design_px);
/* UTF-8 for a named icon into buf (at least 5 bytes); false if unknown. */
bool tn_icon_utf8(const char *name, char *buf);

/* The value a key names. A key may be a path into a value: "picked.title",
 * "events.2.text" (a number is a place in a list). NULL if there is none. */
const cJSON *tn_value(const tn_t *tn, const char *key);
void tn_each_before(tn_t *tn, const char *key, const cJSON *list);
tn_binding_t *tn_bind(tn_t *tn, const char *key, lv_obj_t *obj, tn_apply_fn apply, void *state);
void tn_emit(tn_t *tn, const char *action, const char *value_json);

/* The picture handed over for a key last, at whatever size, or NULL. */
const lv_image_dsc_t *tn_image(const tn_t *tn, const char *key);
/* The picture handed over for a key at this size, or NULL. */
const lv_image_dsc_t *tn_image_at(const tn_t *tn, const char *key, int32_t w, int32_t h);
/* The picture a place showing `dsc` showed until now: the one `dsc` held before,
 * while the places are told of a new one put in its slot, or `dsc` itself. */
const lv_image_dsc_t *tn_image_before(const tn_t *tn, const lv_image_dsc_t *dsc);
/* Keep a picture's pixels for `ms` more, freed or not by its slot: a place
 * draws it under its successor. False when no more can be kept. */
bool tn_image_keep(tn_t *tn, const void *px, uint32_t ms);

/* tn_components.c */
int tn_picture_ground(const tn_t *tn, const char *key);
void tn_images_changed(tn_t *tn, const char *key, const lv_image_dsc_t *changed);
/* Whether a picture kept is still wanted: a place asked for it at its size, or shows it. */
bool tn_image_held(const tn_t *tn, const char *key, const lv_image_dsc_t *dsc);
/* The glass is looked at again: a picture that let an ask go by while it slept asks now. */
void tn_pictures_woke(tn_t *tn);
lv_obj_t *tn_build_picture(tn_t *tn, lv_obj_t *parent, const char *key);
/* os7: the menu bar across the top of a page, with the pages as its titles. */
lv_obj_t *tn_build_menubar(tn_t *tn, lv_obj_t *screen, int page);
lv_obj_t *tn_build_back_header(tn_t *tn, lv_obj_t *parent, const char *title, bool modal);
lv_obj_t *tn_build_node(tn_t *tn, lv_obj_t *parent, const cJSON *node);
void tn_clock_tick(tn_t *tn);
/* Lock or open the glass as the scene's "lock" says; called a few times a second. */
void tn_lock_tick(tn_t *tn);
/* A camera that writes to the glass itself lets go of it, and is drawn the usual way. */
void tn_glass_let_go(tn_t *tn);
/* Put the keys of an entry away, with nothing sent. */
void tn_keys_close(tn_t *tn);
/* The scene's "alerts", built over every page; called when a scene is loaded. */
void tn_build_alerts(tn_t *tn);

/* JSON helpers. */
const char *tn_str(const cJSON *node, const char *key, const char *fallback);
double tn_num(const cJSON *node, const char *key, double fallback);
bool tn_flag(const cJSON *node, const char *key, bool fallback);
/* An opacity the scene gives in percent, held to 0..100. */
lv_opa_t tn_opa(const cJSON *node, const char *key, double fallback);
