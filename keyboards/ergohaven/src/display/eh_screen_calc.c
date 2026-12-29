// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#include "eh_calc_mode.h"
#ifdef PHENOM_LCD_SM62_ENABLE
#    include "src/phenom_sm62/bridge.h"
#else
#    include "eh_display.h"
#endif
#ifdef SPLIT_KEYBOARD
#    include "split_display_palette.h"
#endif

#include <string.h>

#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ >= 12
#    pragma GCC optimize ("Oz")
#endif

#ifdef SPLIT_KEYBOARD
LV_FONT_DECLARE(sm62_font_unbounded_48);
LV_FONT_DECLARE(sm62_font_zen_medium_28);
LV_FONT_DECLARE(sm62_font_zen_medium_20);
LV_FONT_DECLARE(sm62_font_zen_medium_16);
#    define CALC_DISPLAY_FONT sm62_font_unbounded_48
#    define CALC_VALUE_FONT sm62_font_zen_medium_28
#    define CALC_SMALL_FONT sm62_font_zen_medium_20
#    define CALC_HINT_FONT sm62_font_zen_medium_16
#else
LV_FONT_DECLARE(eh_font_montserrat_28);
LV_FONT_DECLARE(eh_font_montserrat_20);
#    define CALC_VALUE_FONT eh_font_montserrat_28
#    define CALC_SMALL_FONT eh_font_montserrat_20
#    define CALC_HINT_FONT eh_font_montserrat_20
#endif

enum { VALUE_WIDTH = 200 };
static const char *const controls[][2] = {
    {"+", "Add"}, {"-", "Sub"}, {"*", "Mul"}, {"/", "Div"},
    {"Bksp", "Del"}, {"Del", "Clear"}, {"Enter", "="}, {"Esc", "Exit"},
};
static struct { lv_obj_t *tile, *key, *action; } hints[sizeof(controls) / sizeof(*controls)];
static lv_obj_t *screen, *title, *value, *readout, *indicator, *chip, *chip_text;
static eh_calc_view_t painted;

typedef struct { lv_color_t background, accent, text, muted; } calc_colors_t;
static calc_colors_t painted_colors;
static bool palette_ready;

static calc_colors_t display_colors(void) {
#ifdef SPLIT_KEYBOARD
    const split_display_palette_t *p = split_display_palette();
    return (calc_colors_t){lv_color_hex(p->background), lv_color_hex(p->accent), lv_color_hex(p->text), lv_color_hex(p->secondary)};
#else
    lv_color_t background = display_background_color;
    lv_color_t text = lv_color_brightness(background) < 128 ? lv_color_white() : lv_color_black();
    return (calc_colors_t){background, accent_color_blue, text, lv_color_mix(text, background, 188)};
#endif
}

static bool palette_changed(calc_colors_t colors) {
    return !palette_ready || colors.background.full != painted_colors.background.full ||
           colors.accent.full != painted_colors.accent.full || colors.text.full != painted_colors.text.full ||
           colors.muted.full != painted_colors.muted.full;
}

static lv_obj_t *surface(lv_obj_t *parent, int x, int y, int w, int h, int radius) {
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    return obj;
}

static lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font) {
    lv_obj_t *obj = lv_label_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_style_text_font(obj, font, 0);
    if (text) lv_label_set_text_static(obj, text);
    return obj;
}

static void apply_palette(calc_colors_t colors) {
    lv_color_t tile = lv_color_mix(colors.accent, colors.background, 20);
    lv_obj_set_style_bg_color(screen, colors.background, 0);
    lv_obj_set_style_bg_color(readout, lv_color_mix(colors.accent, colors.background, 34), 0);
    lv_obj_set_style_border_color(readout, lv_color_mix(colors.accent, colors.background, 68), 0);
    lv_obj_set_style_bg_color(indicator, colors.accent, 0);
    lv_obj_set_style_bg_color(chip, tile, 0);
    lv_obj_set_style_text_color(title, colors.text, 0);
    lv_obj_set_style_text_color(chip_text, colors.muted, 0);
    for (unsigned i = 0; i < sizeof(hints) / sizeof(*hints); ++i) {
        lv_obj_set_style_bg_color(hints[i].tile, tile, 0);
        lv_obj_set_style_text_color(hints[i].key, colors.accent, 0);
        lv_obj_set_style_text_color(hints[i].action, colors.muted, 0);
    }
    painted_colors = colors;
    palette_ready = true;
}

static void init(void) {
    screen = display_view_create();
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, 240, 280);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    title = label(screen, "Calculator", &CALC_SMALL_FONT);
    lv_obj_set_pos(title, 16, 23);
    chip = surface(screen, 146, 23, 78, 22, 7);
    chip_text = label(chip, "0-9   .", &CALC_HINT_FONT);
    lv_obj_center(chip_text);

    readout = surface(screen, 12, 52, 216, 90, 12);
    lv_obj_set_style_border_width(readout, 1, 0);
    lv_obj_set_style_border_post(readout, true, 0);
    indicator = surface(readout, 8, 12, 10, 3, 1);
    value = label(readout, NULL, &CALC_VALUE_FONT);
    lv_obj_set_width(value, VALUE_WIDTH);
    lv_label_set_long_mode(value, LV_LABEL_LONG_SCROLL);
    lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(value, LV_ALIGN_CENTER, 0, 4);

    for (unsigned i = 0; i < sizeof(hints) / sizeof(*hints); ++i) {
        lv_obj_t *tile = surface(screen, 16 + 108 * (i % 2), 150 + 25 * (i / 2), 100, 23, 6);
        hints[i].tile = tile;
        hints[i].key = label(tile, controls[i][0], &CALC_HINT_FONT);
        hints[i].action = label(tile, controls[i][1], &CALC_HINT_FONT);
        lv_obj_align(hints[i].key, LV_ALIGN_LEFT_MID, 7, 0);
        lv_obj_align(hints[i].action, LV_ALIGN_RIGHT_MID, -7, 0);
    }
    palette_ready = false;
}

bool eh_screen_calc_due(void) {
    eh_calc_view_t view = eh_calc_mode_view();
    return palette_changed(display_colors()) || memcmp(&view, &painted, sizeof(view)) != 0;
}

static const lv_font_t *value_font(const char *text) {
    const size_t len = strlen(text);
#ifdef SPLIT_KEYBOARD
    // The clock font has digits only for our purposes; decimal points and
    // signs use the regular number face.
    if (len <= 6 && strspn(text, "0123456789") == len &&
        lv_txt_get_width(text, len, &CALC_DISPLAY_FONT, 0, LV_TEXT_FLAG_NONE) <= VALUE_WIDTH) return &CALC_DISPLAY_FONT;
#endif
    if (lv_txt_get_width(text, len, &CALC_VALUE_FONT, 0, LV_TEXT_FLAG_NONE) <= VALUE_WIDTH) return &CALC_VALUE_FONT;
#ifdef SPLIT_KEYBOARD
    if (lv_txt_get_width(text, len, &CALC_SMALL_FONT, 0, LV_TEXT_FLAG_NONE) <= VALUE_WIDTH) return &CALC_SMALL_FONT;
#endif
    return &CALC_HINT_FONT;
}

static void housekeep(void) {
    eh_calc_view_t view = eh_calc_mode_view();
    calc_colors_t colors = display_colors();
    bool palette_dirty = palette_changed(colors);
    if (palette_dirty) apply_palette(colors);
    if (palette_dirty || painted.error != view.error) {
        lv_obj_set_style_text_color(value, view.error ? colors.accent : colors.text, 0);
    }
    if (!memcmp(&view, &painted, sizeof(view))) return;
    painted = view;
    const char *text = painted.error == CALC_DIV_ZERO ? "DIVIDE BY ZERO" : painted.error ? "OUT OF RANGE" : painted.text;
    const lv_font_t *font = value_font(text);
    if (lv_obj_get_style_text_font(value, 0) != font) lv_obj_set_style_text_font(value, font, 0);
    lv_label_set_text_static(value, text);
}

static void load(void) {
    housekeep();
    display_show_view(screen);
}

const eh_screen_t eh_screen_calc = {.init = init, .load = load, .housekeep = housekeep};
