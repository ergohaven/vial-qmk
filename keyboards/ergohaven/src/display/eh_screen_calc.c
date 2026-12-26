// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#include "eh_calc_mode.h"
#ifdef PHENOM_LCD_SM62_ENABLE
#    include "src/phenom_sm62/bridge.h"
#else
#    include "eh_display.h"
#endif

#include <string.h>

#ifdef SPLIT_KEYBOARD
LV_FONT_DECLARE(sm62_font_zen_medium_20);
#    define CALC_VALUE_FONT sm62_font_zen_medium_20
#else
// Reuse the Macropad's linked font: rev3 reserves four free flash sectors.
LV_FONT_DECLARE(eh_font_montserrat_20);
#    define CALC_VALUE_FONT eh_font_montserrat_20
#endif

static lv_obj_t *screen, *value, *operation;
static eh_calc_view_t painted;

static lv_obj_t *label(int16_t y, uint32_t color, const lv_font_t *font, lv_text_align_t align) {
    lv_obj_t *obj = lv_label_create(screen);
    lv_obj_set_pos(obj, 20, y);
    lv_obj_set_width(obj, 200);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_align(obj, align, 0);
    return obj;
}

static void init(void) {
    screen = display_view_create();
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x12161d), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(screen, 0, 0);
    lv_label_set_text_static(label(28, 0x9ec9ff, LV_FONT_DEFAULT, LV_TEXT_ALIGN_LEFT), "CALCULATOR");
    value = label(81, 0xffffff, &CALC_VALUE_FONT, LV_TEXT_ALIGN_RIGHT);
    operation = label(123, 0x9ec9ff, LV_FONT_DEFAULT, LV_TEXT_ALIGN_RIGHT);
    lv_obj_t *rule = lv_obj_create(screen);
    lv_obj_remove_style_all(rule);
    lv_obj_set_pos(rule, 20, 109);
    lv_obj_set_size(rule, 200, 1);
    lv_obj_set_style_bg_color(rule, lv_color_hex(0x384353), 0);
    lv_obj_set_style_bg_opa(rule, LV_OPA_COVER, 0);
    lv_obj_t *help = label(159, 0xd1d8e1, LV_FONT_DEFAULT, LV_TEXT_ALIGN_CENTER);
    lv_obj_set_style_text_line_space(help, 5, 0);
#ifdef SPLIT_KEYBOARD
    lv_label_set_text_static(help, "0-9   .   -   /\nP: +   X: *   S: +/-\nC: clear   B: delete\nEnter: =   Esc: exit");
#else
    lv_label_set_text_static(help, "7   8   9\n4   5   6\n1   2   3\n.   0   =\nTurn to select / press to apply");
#endif
}

bool eh_screen_calc_due(void) {
    eh_calc_view_t view = eh_calc_mode_view();
    return memcmp(&view, &painted, sizeof(view)) != 0;
}

static void update(eh_calc_view_t view) {
    static const char *const operators[] = {"+", "-", "*", "/"};
    const char *op = view.op >= CALC_ADD && view.op <= CALC_DIV ? operators[view.op - CALC_ADD] : "";
    const char *text = view.error == CALC_DIV_ZERO ? "Divide by zero" :
                       view.error == CALC_OVERFLOW ? "Out of range" : view.text;
    lv_label_set_text(value, text);
#ifdef SPLIT_KEYBOARD
    lv_label_set_text_static(operation, op);
#else
    static const char *const items[] = {"+", "-", "*", "/", "Clear", "Delete", "+/-", "Exit"};
    const char *item = view.menu < sizeof(items) / sizeof(items[0]) ? items[view.menu] : "";
    lv_label_set_text_fmt(operation, "%s  [%s]", op, item);
#endif
    painted = view;
}

static void load(void) {
    update(eh_calc_mode_view());
    display_show_view(screen);
}

static void housekeep(void) {
    eh_calc_view_t view = eh_calc_mode_view();
    if (memcmp(&view, &painted, sizeof(view))) update(view);
}

const eh_screen_t eh_screen_calc = {.init = init, .load = load, .housekeep = housekeep};