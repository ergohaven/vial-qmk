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
    uint8_t r,c;
    if (row >= first && row < 4 && col < columns) {
        r = row;
        c = left ? columns - 1U - col : col;
    } else if (row == 4 && (left ? col >= 1 : col <= 5)) {
        static const uint8_t left_thumbs[6][2] = {{4,3},{4,2},{2,7},{1,7},{0,7},{4,7}};
        static const uint8_t right_thumbs[6][2] = {{4,7},{0,7},{1,7},{2,7},{4,2},{4,3}};
        const uint8_t *thumb = left ? left_thumbs[col-1] : right_thumbs[col];
        r = thumb[0]; c = thumb[1];
    } else return false;
    *matrix_row = r + (left ? 0 : 5);
    *matrix_col = c;
    return true;
}

uint8_t phenom_sm62_first_row(void) { return 1; }
