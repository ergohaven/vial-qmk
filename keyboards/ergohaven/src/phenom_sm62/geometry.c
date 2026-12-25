// SPDX-License-Identifier: GPL-2.0-or-later
#include "modes.h"

// Matrix contacts from the Phenom rev1 LAYOUT definitions. Project the
// staggered physical grid into SM62's focused 3x3 view. Two switches with
// identical x/y in keyboard.json occupy adjacent slots, not one shared tile.
bool phenom_sm62_position(bool left, uint8_t row, uint8_t col, uint8_t *matrix_row, uint8_t *matrix_col) {
#if defined(KEYBOARD_ergohaven_phenom_micro_rev1) || defined(KEYBOARD_ergohaven_phenom_micro)
    const uint8_t columns = 5, first = 1;
#elif defined(KEYBOARD_ergohaven_phenom_mini_rev1) || defined(KEYBOARD_ergohaven_phenom_mini)
    const uint8_t columns = 6, first = 1;
#else
    const uint8_t columns = 6, first = 0;
#endif
    if (row >= 5 || col >= 7) return false;
    // The inboard column sits outside the finger grid on each half. The
    // encoder press is above the innermost thumb switch (Space/Enter), not
    // an extra slot in the thumb row. On the left the five thumb switches
    // therefore end at the inboard edge for either finger-grid width.
    const uint8_t finger_start = left ? 0 : 1;
    const uint8_t inboard_col = left ? columns : 0;
    const uint8_t left_thumb_start = columns - 4;
    uint8_t r,c;
    if (row >= first && row < 4 && col >= finger_start && col - finger_start < columns) {
        r = row;
        c = left ? columns - 1 - col : col - finger_start;
    } else if (row == 3 && col == inboard_col) {
        r = 4; c = 7;
    } else if (row == 4 && (left ? col >= left_thumb_start && col <= inboard_col : col <= 4)) {
        static const uint8_t left_thumbs[5][2] = {{4,3},{4,2},{2,7},{1,7},{0,7}};
        static const uint8_t right_thumbs[5][2] = {{0,7},{1,7},{2,7},{4,2},{4,3}};
        const uint8_t *thumb = left ? left_thumbs[col - left_thumb_start] : right_thumbs[col];
        r = thumb[0]; c = thumb[1];
    } else return false;
    *matrix_row = r + (left ? 0 : 5);
    *matrix_col = c;
    return true;
}

uint8_t phenom_sm62_first_row(void) { return 1; }
