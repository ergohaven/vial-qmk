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
static void matrix_slave_scan_kb(void);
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
static bool reset_pending, is_left=false;
static uint32_t reset_pending_since, now;
static unsigned resets, edges;
#define MATRIX_ROWS 4
#define MATRIX_COLS 1
static bool is_keyboard_left(void) {return is_left;}
static matrix_row_t matrix_get_row(unsigned row) {return matrix[row];}
static uint32_t timer_read32(void) {return now;}
static uint32_t timer_elapsed32(uint32_t t) {return now-t;}
static void mcu_reset(void) {++resets;reset_pending=false;}
static void phenom_sm62_keyevent(bool left,uint8_t row,uint8_t col,bool down,uint32_t t) {
    (void)left;(void)row;(void)col;(void)down;(void)t;++edges;
}
'''
board = (ROOT/'keyboards/ergohaven/ergohaven_main.c').read_text()
dual = (ROOT/'keyboards/ergohaven/src/eh_dual_host.c').read_text()
kb += '\n'.join(function(dual,s) for s in ('static void dual_host_reset_rpc(', 'void matrix_slave_scan_user(void)'))
kb += '\n' + '\n'.join('static '+function(board,s) for s in ('void matrix_scan_kb(void)', 'void matrix_slave_scan_kb(void)'))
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
    uint8_t ack=0;
    dual_host_reset_rpc(0,NULL,1,&ack); assert(ack==1 && reset_pending);
    now=101;
    qp_lvgl_flush_input_service();
    assert(!resets && reset_pending && "must not reset a slave inside LVGL");
#ifdef KEYBOARD_ergohaven_phenom_micro_rev1
    assert(!slave_publications && !matrix[2] && !edges);
#else
    assert(slave_publications==1 && matrix[2]==1 && edges==1);
#endif
    protocol_keyboard_task();
    assert(resets==1 && !reset_pending);
}
'''
with tempfile.TemporaryDirectory() as td:
    d=Path(td)
    (d/'test.c').write_text(pre+local+post+guard+kb+main)
    flags = ['-DKEYBOARD_ergohaven_phenom_micro_rev1', '-DPHENOM_LCD_QP_REFRESH'] if '--micro' in sys.argv else []
    subprocess.run(['gcc','-std=c11','-Wall','-Werror','-Wno-unused-function','-DEH_DUAL_HOST_ENABLE','-DPHENOM_LCD_SM62_MODES',*flags,str(d/'test.c'),'-o',str(d/'test')],check=True)
    subprocess.run([str(d/'test')],check=True)
print('PASS: post-flush preserves held peer keys, defers Dual Host swap/reset until ordinary scan and preserves peripheral publication policy')
