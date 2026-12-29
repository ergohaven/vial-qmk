// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "dynamic_keymap.h"
#include "src/display/eh_keycode_str.h"
#include "modes.h"
#include "src/phenom_lcd.h"
#include <string.h>

_Static_assert(MATRIX_ROWS == 10 && MATRIX_COLS == 8, "Update Phenom LCD geometry for this matrix");

bool phenom_sm62_matrix_on(uint8_t row, uint8_t col) { return matrix_is_on(row,col); }

#ifdef EH_APP_LAYOUT_MATRIX_ENABLE
static uint8_t layout_bindings[2 * MATRIX_ROWS * MATRIX_COLS];
static bool layout_bindings_active;
static uint8_t layout_bindings_layer;

void phenom_lcd_set_layout_bindings(uint8_t layer, const uint8_t *bindings) {
    if (layout_bindings_active == (bindings != NULL) &&
        (!bindings || (layout_bindings_layer == layer && !memcmp(layout_bindings, bindings, sizeof(layout_bindings))))) return;
    layout_bindings_active = bindings != NULL;
    layout_bindings_layer = layer;
    if (bindings) memcpy(layout_bindings, bindings, sizeof(layout_bindings));
    phenom_sm62_layout_bindings_changed();
}
#endif

uint16_t phenom_sm62_keycode(uint8_t layer, uint8_t row, uint8_t col) {
    if (layer >= DYNAMIC_KEYMAP_LAYER_COUNT || row >= MATRIX_ROWS || col >= MATRIX_COLS) return KC_NO;
#ifdef EH_APP_LAYOUT_MATRIX_ENABLE
    if (layout_bindings_active && layout_bindings_layer == layer) {
        const uint8_t *binding = &layout_bindings[2 * (row * MATRIX_COLS + col)];
        uint16_t code = binding[0] | ((uint16_t)binding[1] << 8);
        if (code != UINT16_MAX) return code;
    }
#endif
    // Same transparent fallback convention as the SM62 visual keymap;
    // KC_NO is explicit and never inherits.
    for (;;) {
        uint16_t keycode = dynamic_keymap_get_keycode(layer,row,col);
        if (keycode != KC_TRNS || layer == 0) return keycode;
        --layer;
    }
}

void phenom_sm62_keycode_str(char *text, uint16_t keycode) { get_keycode_str(text,keycode); }
