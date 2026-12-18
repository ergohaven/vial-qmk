#!/usr/bin/env python3
"""Real SM62 guard + Phenom QMK matrix post-scan; synthetic serial and GPIO."""
from pathlib import Path
import subprocess, tempfile
import sys

ROOT = Path(__file__).resolve().parents[2]

def function(text, sig):
    start = text.index(sig)
    i = text.index('{', start) + 1
    depth = 1
    while depth:
        depth += (text[i] == '{') - (text[i] == '}')
        i += 1
    return text[start:i]

pre = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#define PHENOM_LCD_SM62_INPUT_SERVICE
#define ROWS_PER_HAND 2
typedef uint8_t matrix_row_t;
static matrix_row_t matrix[4];
static unsigned thisHand, thatHand=2, polls, slave_publications, local_passes;
static bool master=true, drop_link, lcd_context;
static uint32_t us;
static bool is_keyboard_master(void) { return master; }
static bool transport_master_if_connected(matrix_row_t *local,matrix_row_t *remote) {
    (void)local; ++polls;
    if(drop_link) {us+=204000;return false;}
    remote[0]=1; return true;
}
static void transport_slave(matrix_row_t *remote,matrix_row_t *local) {
    (void)remote; assert(local==matrix+thisHand); ++slave_publications;
}
static void matrix_scan_kb(void);
static void matrix_slave_scan_kb(void) {++local_passes;}
static bool matrix_task(void);
static void last_matrix_activity_trigger(void) {}
void keyboard_task(void);
void qp_lvgl_flush_input_service(void);
'''
qmk = (ROOT/'quantum/keyboard.c').read_text()
local = ''
if 'void phenom_lcd_matrix_service(void)' in qmk:
    local = 'static bool phenom_lcd_local_scan;\n' + '\n'.join(function(qmk, sig) for sig in (
        'bool phenom_lcd_local_scan_active(void)', 'void phenom_lcd_matrix_service(void)'))
    local += '\nvoid phenom_lcd_matrix_service(void);\n'
post = function((ROOT/'quantum/matrix_common.c').read_text(), 'bool matrix_post_scan(void)')
guard = (ROOT/'keyboards/ergohaven/sm62/display_input.c').read_text().replace('#include "keyboard.h"','')
kb = r'''
static bool is_alt_tab_active, swap_pending;
static unsigned alt_tab_timer, swaps;
static struct { bool swap_lctl_lgui; } keymap_config;
enum { KC_LGUI, KC_LALT };
static unsigned timer_elapsed(unsigned t) {return t;}
static void unregister_code(int c) {(void)c;}
static void matrix_scan_user(void) {++local_passes;}
static void eh_dual_host_task(void) {if (swap_pending) {++swaps;swap_pending=false;}}
''' + function((ROOT/'keyboards/ergohaven/ergohaven_main.c').read_text(), 'void matrix_scan_kb(void)').replace('void matrix_scan_kb(void)', 'static void matrix_scan_kb(void)', 1)
main = r'''
static bool matrix_task(void) {
    matrix[thisHand] ^= 1;
    return matrix_post_scan();
}
void keyboard_task(void) { (void)matrix_task(); }
int main(void) {
    protocol_keyboard_task(); assert(polls==1 && matrix[2]==1);
    drop_link=true;
    swap_pending=true;
    lcd_context=true;
    qp_lvgl_flush_input_service();
    lcd_context=false;
    assert(polls==1 && us==0 && matrix[2]==1 && matrix[0]==0 && local_passes==2);
    assert(!swaps && swap_pending && "must not consume a pending Dual Host role swap inside LVGL");
    protocol_keyboard_task(); assert(polls==2 && us==204000 && matrix[2]==0);
    assert(swaps==1 && !swap_pending);
    master=false; thisHand=2;thatHand=0;
    qp_lvgl_flush_input_service();
#ifdef KEYBOARD_ergohaven_phenom_micro_rev1
    assert(slave_publications==0 && matrix[2]==0 && local_passes==3 && "Micro peripheral must not scan/publish inside LVGL");
    protocol_keyboard_task();
#endif
    assert(slave_publications==1 && matrix[2]==1 && local_passes==4);
}
'''
with tempfile.TemporaryDirectory() as td:
    d=Path(td)
    (d/'test.c').write_text(pre+local+post+guard+kb+main)
    flags = ['-DKEYBOARD_ergohaven_phenom_micro_rev1', '-DPHENOM_LCD_QP_REFRESH'] if '--micro' in sys.argv else []
    subprocess.run(['gcc','-std=c11','-Wall','-Werror','-Wno-unused-function','-DEH_DUAL_HOST_ENABLE',*flags,str(d/'test.c'),'-o',str(d/'test')],check=True)
    subprocess.run([str(d/'test')],check=True)
print('PASS: post-flush preserves held peer keys and skips the initiator poll; peripheral publication remains live' + (' only from ordinary scan on Micro' if flags else ''))
