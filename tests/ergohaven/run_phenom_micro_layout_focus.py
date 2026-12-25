#!/usr/bin/env python3
"""Phenom Micro LCD viewport regression: real geometry, matrix scan and focus.

The fixture injects matrix bits and a timer, with no display or keyboard I/O.
Run from the QMK source root through agent-storage.
"""
import json
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
BOARD = ROOT / 'keyboards/ergohaven'
SCENE = BOARD / 'src/phenom_sm62'


def function(source, name):
    start = re.search(r'^\w[^\n;]*\b' + name + r'\([^;\n]*\)\s*\{', source, re.M)
    assert start, name
    depth = 1
    end = start.end()
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start.start():end] + '\n'


def main():
    layout = (SCENE / 'layout.c').read_text()
    geometry = (SCENE / 'geometry.c').read_text().replace('#include "modes.h"', '')
    descriptor = json.loads((BOARD / 'phenom_micro/rev1/keyboard.json').read_text())
    contacts = {tuple(key['matrix']) for key in descriptor['layouts']['LAYOUT']['layout']}
    assert len(contacts) == 42
    expected = 'static const bool expected[10][8] = {' + ','.join(
        '{' + ','.join(str(int((row, col) in contacts)) for col in range(8)) + '}'
        for row in range(10)
    ) + '};\n'
    head = r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s: %s (view starts at %u,%u)\n", \
            __func__, #expr, first_row, first_visual_col); exit(1); } } while (0)
static bool matrix[10][8];
static uint8_t get_current_layer(void) { return 0; }
static bool phenom_sm62_matrix_on(uint8_t row, uint8_t col) { return matrix[row][col]; }
static uint16_t phenom_sm62_keycode(uint8_t layer, uint8_t row, uint8_t col) {
    (void)layer; (void)row; (void)col; return 4;
}
static bool keycode_is_layer_switch(uint16_t code) { (void)code; return false; }
'''
    fields = layout[layout.index('static bool old_pressed'):layout.index('static uint8_t visual_col_from_matrix')]
    names = ('matrix_col_from_visual', 'visual_col_from_matrix', 'visual_row_from_matrix',
             'physical_key_exists', 'visual_key_exists', 'reset_focus', 'focus_key',
             'scan_keys', 'phenom_sm62_keyevent', 'phenom_sm62_layout_observe')
    production = ''.join(function(layout, name) for name in names)
    tests = r'''
static void cold(bool left) {
    memset(old_pressed, 0, sizeof(old_pressed));
    memset(matrix, 0, sizeof(matrix));
    reset_focus(left);
}
static void press(bool left, uint8_t mr, uint8_t mc) {
    matrix[mr][mc] = true;
    phenom_sm62_keyevent(left, mr, mc, true, 10);
    CHECK(phenom_sm62_layout_observe(left, 10));
    CHECK(recent_press_valid);
    CHECK(recent_press_row >= first_row && recent_press_row < first_row + 3);
    CHECK(recent_press_col >= first_visual_col && recent_press_col < first_visual_col + 3);
    CHECK(old_pressed[recent_press_row][recent_press_col]);
    matrix[mr][mc] = false;
    phenom_sm62_keyevent(left, mr, mc, false, 11);
    CHECK(phenom_sm62_layout_observe(left, 11));
}
static void empty_right_column(void) {
    cold(false);
    press(false, 6, 4); /* P / З, first press on the outside edge */
    for (uint8_t row = first_row; row < first_row + 3; ++row)
        for (uint8_t col = first_visual_col; col < first_visual_col + 3; ++col)
            CHECK(visual_key_exists(false, row, matrix_col_from_visual(false, col)));
}
static void brackets_stay_below_their_column(void) {
    cold(false);
    /* Right bottom finger row -> the staggered row shown in the video.
     * Vial puts these two lower switches under I/O, not O/P. */
    press(false, 8, 2); /* , / Б */
    const uint8_t comma = recent_press_col;
    press(false, 8, 3); /* . / Ю */
    const uint8_t period = recent_press_col;
    press(false, 8, 4); /* ' / Э */
    const uint8_t outer = recent_press_col;
    const uint8_t edge = first_visual_col;
    press(false, 9, 3); /* ] / Ъ: one column left of the outside key. */
    CHECK(recent_press_row == 4 && recent_press_col == period);
    CHECK(recent_press_col + 1U == outer);
    CHECK(first_row == 2 && first_visual_col == edge);
    press(false, 9, 2); /* [ / Х next to it, under comma. */
    CHECK(recent_press_row == 4 && recent_press_col == comma);
    CHECK(first_row == 2 && first_visual_col == edge);
}
static void encoder_above_inboard_thumb(void) {
    for (unsigned side = 0; side < 2; ++side) {
        bool left = side == 0;
        cold(left);
        press(left, left ? 3 : 8, 0); /* B/N, then SPACE/ENTER. */
        press(left, left ? 0 : 5, 7);
        const uint8_t thumb_row = recent_press_row;
        const uint8_t thumb_col = recent_press_col;
        CHECK(thumb_row == 4);
        CHECK(first_row <= thumb_row - 1);
        uint8_t mr, mc;
        CHECK(phenom_sm62_position(left, thumb_row - 1, thumb_col, &mr, &mc));
        CHECK(mr == (left ? 4 : 9) && mc == 7); /* The actual encoder press, not another binding. */
        const uint8_t edge = first_visual_col;
        press(left, mr, mc);
        CHECK(recent_press_row + 1U == thumb_row && recent_press_col == thumb_col);
        CHECK(first_visual_col == edge);
    }
}
static void inside_is_stable_and_all_contacts_visible(void) {
    cold(false);
    press(false, 6, 0);
    uint8_t first = first_visual_col;
    press(false, 7, 1);
    press(false, 8, 2);
    CHECK(first_row == 1 && first_visual_col == first);
    bool seen[10][8] = {0};
    for (unsigned side = 0; side < 2; ++side) {
        bool left = side == 0;
        for (uint8_t row = 0; row < 5; ++row) {
            for (uint8_t col = 0; col < 7; ++col) {
                uint8_t mr, mc;
                if (!phenom_sm62_position(left, row, col, &mr, &mc)) continue;
                CHECK(mr < 10 && mc < 8 && !seen[mr][mc]);
                CHECK(expected[mr][mc]);
                seen[mr][mc] = true;
                cold(left);
                press(left, mr, mc);
                CHECK(recent_press_row == row && recent_press_col == col);
            }
        }
    }
    CHECK(!memcmp(seen, expected, sizeof(seen)));
}
int main(int argc, char **argv) {
    if (argc != 2) return 2;
    if (!strcmp(argv[1], "edge")) empty_right_column();
    else if (!strcmp(argv[1], "brackets")) brackets_stay_below_their_column();
    else if (!strcmp(argv[1], "encoder")) encoder_above_inboard_thumb();
    else if (!strcmp(argv[1], "contacts")) inside_is_stable_and_all_contacts_visible();
    else return 2;
    printf("PASS Phenom Micro LCD %s\n", argv[1]);
}
'''
    with tempfile.TemporaryDirectory(prefix='phenom-micro-focus-') as tmp:
        probe = Path(tmp) / 'probe.c'
        exe = probe.with_suffix('')
        probe.write_text(head + expected + fields + geometry + production + tests)
        subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-Wno-unused-variable', '-DKEYBOARD_ergohaven_phenom_micro_rev1',
                        str(probe), '-o', str(exe)], check=True)
        results = [subprocess.run([str(exe), case], timeout=5).returncode
                   for case in ('edge', 'brackets', 'encoder', 'contacts')]
        print(f'{len(results)-sum(code != 0 for code in results)}/{len(results)} cases passed')
        return int(any(results))


if __name__ == '__main__':
    raise SystemExit(main())
