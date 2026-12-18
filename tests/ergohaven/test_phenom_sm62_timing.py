#!/usr/bin/env python3
"""Differential native timing: pinned shipping SM62 policy vs real Phenom LCD/LVGL."""
import os
from pathlib import Path
import re
import subprocess
import sys

import test_phenom_sm62_modes as modes

REF = '0e5c606d31b5917aa0015d0ddb8be221a789d019'
BOARD = 'keyboards/ergohaven/sm62/'


def blob(path):
    return repo_blob(BOARD + path)


def repo_blob(path):
    return subprocess.check_output(['git', 'show', f'{REF}:{path}'], cwd=modes.root, text=True)


def function(source, name):
    start = re.search(r'^.*\b' + name + r'\([^\n]*\) \{\n', source, re.M).start()
    return source[start:source.index('\n}', start) + 2]


def main():
    cache = Path(os.environ['AGENT_BUILD_CACHE'])
    ref = cache / 'sm62-shipping-timing.c'
    keymap = blob('screen_keymap.c')
    settings = blob('sm62_settings.c')
    config = blob('config.h')
    qp = repo_blob('quantum/painter/lvgl/qp_lvgl.c')
    if not re.search(r'^#define SM62_OLD_RENDERER 1$', config, re.M) or 'SM62_DUALCORE_RENDER' in blob('rules.mk'):
        raise ValueError('Oracle requires the shipping synchronous SM62 path')
    ref.write_text('''
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#define eh_screen_clock ref_clock
#define eh_screen_player ref_player
#define eh_screen_keymap ref_keymap
#define eh_screen_orbit ref_orbit
#define sm62_main_frame_completed ref_main_frame_completed
#define sm62_player_frame_completed ref_player_frame_completed
#define sm62_orbit_frame_completed ref_orbit_frame_completed
#define sm62_orbit_restart ref_orbit_restart
#define sm62_diag_frame ref_diag_frame
#define sm62_fps_frame ref_fps_frame
typedef struct {void (*init)(void), (*load)(void), (*housekeep)(void);} eh_screen_t;
typedef struct {uint8_t mode, keymap_enabled, ship_enabled, ship_timeout_s;} sm62_side_settings_t;
static sm62_side_settings_t settings;
static uint32_t now, local_orbit_restart_at;
static bool edge, pressed, local_orbit_restart_valid;
static uint16_t hold;
static uint32_t timer_read32(void) {return now;}
static uint32_t timer_elapsed32(uint32_t start) {return now-start;}
static const sm62_side_settings_t *sm62_local_display_settings(void) {return &settings;}
static uint16_t sm62_local_keymap_hold_ms(void) {return hold;}
static bool released_fading[1][1];
static uint32_t released_at[1][1];
static bool sm62_keymap_observe_matrix(void) {return edge;}
static void noop(void) {}
const eh_screen_t eh_screen_clock={noop,noop,noop}, eh_screen_player={noop,noop,noop},
    eh_screen_keymap={noop,noop,noop}, eh_screen_orbit={noop,noop,noop};
void sm62_main_frame_completed(void) {} void sm62_player_frame_completed(void) {}
void sm62_orbit_frame_completed(void) {} void sm62_orbit_restart(void) {}
void sm62_diag_frame(void) {} void sm62_fps_frame(uint8_t screen) {(void)screen;}
uint32_t sm62_display_boot_elapsed(void) {return now;}
#define SM62_DISPLAY_SYNC_DELAY_MS 2500U
#define hid_housekeeping_task noop
#define display_turn_off noop
#define display_turn_on noop
#define display_load_root noop
#define display_refresh noop
static bool is_display_enabled(void) {return true;}
static bool display_init_kb(void) {assert(false);return false;}
static bool sm62_local_screens_off(void) {return false;}
static bool sm62_local_mode_transition_pending(void) {return false;}
static bool is_keyboard_master(void) {return true;}
static uint32_t get_split_lcd_timeout_ms(void) {return 0;}
static uint32_t last_matrix_activity_elapsed(void) {return 0;}
''' + blob('sm62_effect_config.h').replace('#pragma once\n', '') + '\n' +
        keymap[keymap.index('#define KEYMAP_RELEASE_FADE_MS'):keymap.index('#define KEYMAP_GRID_LINE_SIZE')] +
        function(keymap, 'keymap_release_view_ms') + '\n' + function(keymap, 'keymap_release_pending') + '\n' +
        function(settings, 'sm62_local_orbit_idle_ms') + '''
bool sm62_keymap_visual_active(void) {return pressed || keymap_release_pending(0,0);}
''' + re.sub(r'^#include .*\n', '', blob('display_modes.c'), flags=re.M) + '''
void ref_init(uint32_t time) {now=time;display_init_screens_kb();}
void ref_restart_idle(uint32_t time) {local_orbit_restart_at=time;local_orbit_restart_valid=true;}
unsigned ref_turn(uint32_t time, const uint8_t s[22], bool key, bool frame) {
    now=time;
    settings=(sm62_side_settings_t){s[0],s[3],s[1],s[2]};
    hold=s[12] | (uint16_t)s[13]<<8;
    edge=key!=pressed;
    if (edge) {
        released_fading[0][0]=!key;
        released_at[0][0]=now;
    }
    pressed=key;
    display_housekeeping_task();
    if (frame) display_frame_completed();
    return sm62_diag_screen();
}
typedef struct {unsigned fnc_id, delay_ms;} lvgl_state_t;
static uint32_t elapsed;
static void lv_tick_inc(uint32_t step) {elapsed=step;}
static void lv_task_handler(void) {}
#define TIMER_DIFF_32(a,b) ((uint32_t)((a)-(b)))
''' + function(qp, 'tick_task_callback') + '''
uint32_t ref_tick(uint32_t time) {
    lvgl_state_t tick={0,1};
    now=time;
    tick_task_callback(time,&tick);
    return elapsed;
}
''')
    prod = modes.prod
    prod.C = prod.C[:prod.C.index('extern void phenom_lcd_set_display_settings')] + Path(__file__).with_name('phenom_sm62_timing_native.c').read_text()

    def run(command, *args, **kwargs):
        if command[0] == 'gcc' and str(modes.scenes / 'bridge.c') in command:
            command = [*command, str(ref)]
        return modes.run_with_modes(command, *args, **kwargs)

    prod.subprocess.run = run
    try:
        return prod.main()
    finally:
        prod.subprocess.run = modes.run


if __name__ == '__main__':
    sys.exit(main())
