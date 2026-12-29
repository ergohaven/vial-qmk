// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#include "ergohaven.h"
#include "timer.h"
#include "eh_doom_mode.h"
#include "eh_doom_platform.h"
#include "i_platform.h"

#define DOOM_EXIT 0xffu
#define DOOM_UNUSED 0xfeu

// Macropad v3's physical 3×4 key grid. No dynamic map or HID mapping is modified.
static const uint8_t controls[5][3] = {
    {DOOM_UNUSED, DOOM_UNUSED, DOOM_UNUSED},
    {KEYD_LEFT, KEYD_UP, KEYD_RIGHT},
    {KEYD_L, KEYD_DOWN, KEYD_R},
    {KEYD_A, KEYD_B, KEYD_SELECT},
    {DOOM_UNUSED, DOOM_UNUSED, DOOM_EXIT},
};

_Static_assert(MATRIX_ROWS == 5 && MATRIX_COLS == 3, "DOOM trial requires Macropad v3 matrix");
_Static_assert(SCREEN_WIDTH == 120 && SCREEN_HEIGHT == 80, "DOOM scene's 2× preview geometry changed");

static bool active;
static uint32_t captured;
static uint32_t last_step_at;
static uint8_t tick_remainder;

// Release ownership follows the press, including the activation and exit keys.
static uint32_t event_bit(keyevent_t event) {
    if (IS_KEYEVENT(event) && event.key.row < MATRIX_ROWS && event.key.col < MATRIX_COLS) {
        return (uint32_t)1 << (event.key.row * MATRIX_COLS + event.key.col);
    }
    if (IS_ENCODEREVENT(event) && event.key.col == 0) {
        return (uint32_t)1 << (MATRIX_ROWS * MATRIX_COLS + (event.key.row == KEYLOC_ENCODER_CW));
    }
    return 0;
}

bool eh_doom_mode_active(void) { return active; }

void eh_doom_mode_exit(void) {
    if (!active) return;
    active = false;
    eh_doom_clear_input();
}

bool eh_doom_capture(uint16_t keycode, keyevent_t event) {
    uint32_t bit = event_bit(event);
    if (!bit) return false;
    if (!event.pressed) {
        if (!(captured & bit)) return false;
        captured &= ~bit;
        if (active && IS_KEYEVENT(event)) {
            uint8_t key = controls[event.key.row][event.key.col];
            if (key <= KEYD_PLUS) eh_doom_input(key, false);
        }
        return true;
    }
    if (!active) return false;
    captured |= bit;
    if (!IS_KEYEVENT(event)) return true;
    uint8_t key = controls[event.key.row][event.key.col];
    if (key == DOOM_EXIT || keycode == EH_DOOM) {
        eh_doom_mode_exit();
    } else if (key == KEYD_A && eh_doom_level_done()) {
        eh_doom_restart_level();
    } else if (key <= KEYD_PLUS) {
        eh_doom_input(key, true);
    }
    return true;
}

bool eh_doom_toggle_key(uint16_t keycode, keyevent_t event) {
    if (keycode != EH_DOOM) return false;
    if (event.pressed && is_display_enabled()) {
        captured |= event_bit(event);
        active = true;
        last_step_at = timer_read32();
        tick_remainder = 0;
    }
    return true;
}

static lv_obj_t *view, *image, *status;
static lv_color_t palette_rgb[256];
static lv_color_t pixels_rgb[SCREEN_WIDTH * SCREEN_HEIGHT];
static uint32_t shown_frame;
static const char *shown_status;
static const lv_img_dsc_t descriptor = {
    .header = {.cf = LV_IMG_CF_TRUE_COLOR, .w = SCREEN_WIDTH, .h = SCREEN_HEIGHT},
    .data_size = sizeof(pixels_rgb),
    .data = (const uint8_t *)pixels_rgb,
};

static void init(void) {
    view = display_view_create();
    lv_obj_set_style_bg_opa(view, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(view, lv_color_black(), 0);
    image = lv_img_create(view);
    lv_img_set_src(image, &descriptor);
    lv_img_set_zoom(image, 512);
    lv_img_set_antialias(image, false);
    // The image expands 40 px above and below its unscaled box.
    lv_obj_align(image, LV_ALIGN_TOP_MID, 0, 76);

    static const char *const legend[] = {"Turn L\nStrafe L\nUse\n ", "Forward\nBack\nFire\n ", "Turn R\nStrafe R\nMap\nExit"};
    for (uint8_t col = 0; col < 3; ++col) {
        lv_obj_t *help = lv_label_create(view);
        lv_label_set_text_static(help, legend[col]);
        lv_obj_set_width(help, 80);
        lv_obj_set_style_text_align(help, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(help, LV_ALIGN_BOTTOM_LEFT, col * 80, -12);
    }
    status = lv_label_create(view);
    lv_obj_align(status, LV_ALIGN_TOP_MID, 0, 12);
}

static void load(void) {
    display_show_view(view);
    // Macropad's standalone layout can still own the active LVGL screen.
    display_load_root();
}

static void show_status(const char *text) {
    if (shown_status == text) return;
    lv_label_set_text_static(status, text);
    shown_status = text;
}

static void housekeep(void) {
    // Schedule one game tick per visit, even after a slow flush. No catch-up
    // loop in QMK foreground: the matrix and USB get a chance every time.
    uint32_t now = timer_read32();
    uint8_t interval = 1000 / TIC_RATE + (tick_remainder + 1000 % TIC_RATE >= TIC_RATE);
    if (now - last_step_at < interval) return;
    tick_remainder = (tick_remainder + 1000 % TIC_RATE) % TIC_RATE;
    last_step_at = now;
    if (!eh_doom_tick()) {
        show_status("DOOM unavailable");
        return;
    }
    show_status(eh_doom_level_done() ? "Complete! Use: restart" : "DOOM");
    uint32_t new_frame = eh_doom_frame();
    if (new_frame == shown_frame) return;
    shown_frame = new_frame;
    const uint8_t *palette = eh_doom_palette();
    if (!palette) return;
    for (uint16_t i = 0; i < 256; ++i) palette_rgb[i] = lv_color_make(palette[3*i], palette[3*i+1], palette[3*i+2]);
    const uint8_t *pixels = eh_doom_pixels();
    for (uint16_t i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; ++i) pixels_rgb[i] = palette_rgb[pixels[i]];
    lv_obj_invalidate(image);
}

const eh_screen_t eh_screen_doom = {.init = init, .load = load, .housekeep = housekeep};
