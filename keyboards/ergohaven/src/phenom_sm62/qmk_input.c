// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "dynamic_keymap.h"
#include "src/display/eh_keycode_str.h"

_Static_assert(MATRIX_ROWS == 10 && MATRIX_COLS == 8, "Update Phenom LCD geometry for this matrix");

bool phenom_sm62_matrix_on(uint8_t row, uint8_t col) { return matrix_is_on(row,col); }

uint16_t phenom_sm62_keycode(uint8_t layer, uint8_t row, uint8_t col) {
    if (layer >= DYNAMIC_KEYMAP_LAYER_COUNT) return KC_NO;
    // Same transparent fallback convention as the SM62 visual keymap;
    // KC_NO is explicit and never inherits.
    for (;;) {
        uint16_t keycode = dynamic_keymap_get_keycode(layer,row,col);
        if (keycode != KC_TRNS || layer == 0) return keycode;
        --layer;
    }
}

void phenom_sm62_keycode_str(char *text, uint16_t keycode) { get_keycode_str(text,keycode); }
