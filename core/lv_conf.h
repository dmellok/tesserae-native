/* LVGL configuration shared by every target (device, WebAssembly, host render).
 * One file on purpose: the three builds must draw the same pixels. Anything not
 * set here takes LVGL's default from lv_conf_internal.h. */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16

#define LV_USE_STDLIB_MALLOC  LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING  LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

#define LV_DEF_REFR_PERIOD 16
#define LV_USE_OS LV_OS_NONE

#define LV_USE_DRAW_SW 1
#define LV_DRAW_SW_COMPLEX 1
#define LV_USE_DRAW_SW_ASM LV_DRAW_SW_ASM_NONE
#define LV_DRAW_SW_SUPPORT_L8 1
/* A fill that spreads from a point ("grad": "radial"). */
#define LV_USE_DRAW_SW_COMPLEX_GRADIENTS 1
#define LV_DRAW_LAYER_SIMPLE_BUF_SIZE (48 * 1024)
/* No kept shadow blur. LVGL 9.4 copies a kept blur into a buffer of exactly
 * corner x corner bytes, then reads a whole row of it from wherever the clip
 * starts (lv_draw_sw_box_shadow.c: lv_memcpy(mask_buf, sh_buf_tmp,
 * corner_size)), so the last row of a corner that is cut on its left runs up
 * to a corner's width past the end of the buffer. A blur worked out afresh
 * sits in a buffer twice that size and the same read stays inside it. Any
 * card narrower than two corners is enough to set it off, so there is nothing
 * the renderer can hold back. Turn this on again only with an LVGL that copies
 * no more than the clipped width. */
#define LV_DRAW_SW_SHADOW_CACHE_SIZE 0

/* Each object remembers which style properties it sets at all, so reading one
 * it never sets (most of the thirty or so a draw asks for) skips the scan of
 * its styles and its parents'. Eight bytes an object. LVGL 9.6 has it on by
 * default. The one catch, a shared style changed after it is added, cannot
 * happen here: every style is local to its object. */
#define LV_OBJ_STYLE_CACHE 1

/* A change LVGL is told of on a screen that is not on the glass, which it
 * otherwise forgets: the renderer keeps pages built, with a picture of each,
 * and draws again only what changed on one while it was away (tn_core.c,
 * "Pages that are kept"). It is called from LVGL's lv_obj_invalidate_area,
 * the one change to LVGL, put in as each build copies that file
 * (tools/lvgl_hooks.cmake): the submodule stays upstream's own. */
#if !defined(__ASSEMBLY__)
void tn_offscreen_change(const void *obj, const void *area);
#endif
#define LV_OBJ_OFFSCREEN_CHANGE(obj, area) tn_offscreen_change(obj, area)

#define LV_USE_LOG 0
#define LV_USE_ASSERT_NULL 1
#define LV_USE_ASSERT_MALLOC 1

/* Text is Inter through TinyTTF (core/fonts); one built-in face stays as the
 * fallback LVGL needs for LV_FONT_DEFAULT. */
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14
#define LV_USE_TINY_TTF 1
#define LV_TINY_TTF_FILE_SUPPORT 0
#define LV_TINY_TTF_CACHE_GLYPH_CNT 256
/* No advance-width cache. LVGL 9.4 compares its keys through an int8_t
 * (lv_cache_compare_res_t), so two glyphs whose indices differ by 256 share an
 * entry: in Inter that is S (83) and the space (339), and one took the other's
 * width. With the count at 0 TinyTTF works each width out directly. */
#define LV_TINY_TTF_CACHE_KERNING_CNT 0

/* Every part is styled by tn_theme.c, so no LVGL theme is built. */
#define LV_USE_THEME_DEFAULT 0
#define LV_USE_THEME_SIMPLE 0
#define LV_USE_THEME_MONO 0

/* Widgets the components are made of; the rest stay out of the image. */
#define LV_USE_ARC 1
#define LV_USE_BAR 1
#define LV_USE_LABEL 1
#define LV_USE_LINE 1
#define LV_USE_CHART 1
#define LV_USE_IMAGE 1
#define LV_USE_ANIMIMG 0
#define LV_USE_ARCLABEL 0
#define LV_USE_BUTTON 0
#define LV_USE_BUTTONMATRIX 1 /* the keys of an entry */
#define LV_USE_CALENDAR 0
#define LV_USE_CANVAS 0
#define LV_USE_CHECKBOX 0
#define LV_USE_DROPDOWN 0
#define LV_USE_IMAGEBUTTON 0
#define LV_USE_KEYBOARD 0
#define LV_USE_LED 0
#define LV_USE_LIST 0
#define LV_USE_MENU 0
#define LV_USE_MSGBOX 0
#define LV_USE_ROLLER 0
#define LV_USE_SCALE 0
#define LV_USE_SLIDER 0
#define LV_USE_SPAN 0
#define LV_USE_SPINBOX 0
#define LV_USE_SPINNER 0
#define LV_USE_SWITCH 0
#define LV_USE_TABLE 0
#define LV_USE_TABVIEW 0
#define LV_USE_TEXTAREA 0
#define LV_USE_TILEVIEW 0
#define LV_USE_WIN 0

#define LV_USE_FLEX 1
#define LV_USE_GRID 1

#define LV_USE_OBSERVER 0
#define LV_USE_SYSMON 0
#define LV_USE_SNAPSHOT 1   /* a slide moves a picture of the page, not the page */
#define LV_BUILD_EXAMPLES 0
#define LV_BUILD_DEMOS 0

#endif /* LV_CONF_H */
