#!/usr/bin/env python3
"""Exercise shared resolved calculator input and split display routing."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
src = root / 'keyboards/ergohaven/src/display'

with tempfile.TemporaryDirectory() as work:
    work = Path(work)
    files = {
        'action.h': '#include "ergohaven.h"\n',
        'ergohaven.h': '''#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "modifiers.h"
#include "quantum_keycodes.h"
#define MATRIX_ROWS 10
#define MATRIX_COLS 8
#define EH_CALC (QK_KB + 55)
#define EH_CALC_TYPE (QK_KB + 85)
#define LAYER_NEXT (QK_KB + 48)
#define LAYER_PREV (QK_KB + 49)
#define KEYLOC_ENCODER_CW 252
#define KEYLOC_ENCODER_CCW 253
#define NUM_ENCODERS 1
#define IS_ENCODEREVENT(e) ((e).key.row == KEYLOC_ENCODER_CW || (e).key.row == KEYLOC_ENCODER_CCW)
#define IS_KEYEVENT(e) (!(e).synthetic && !IS_ENCODEREVENT(e))
typedef struct { uint8_t row, col; } keypos_t;
typedef struct { keypos_t key; bool pressed, synthetic; } keyevent_t;
typedef struct { keyevent_t event; struct { uint8_t count; } tap; } keyrecord_t;
''',
        'timer.h': 'uint32_t timer_read32(void); uint32_t timer_elapsed32(uint32_t);\n',
        'action_util.h': 'uint8_t get_mods(void), get_weak_mods(void), get_oneshot_mods(void);\nvoid tap_code16(uint16_t code);\n',
        'src/eh_ruen.h': '''enum { LANG_EN, LANG_RU };
enum { LG_DOT = 0x7e02, LG_COMMA, LG_SLASH, LG_MINUS, LG_PLUS, LG_ASTR, LG_EQUAL };
uint8_t get_cur_lang(void);
bool get_ruen_mac_layout(void);
''',
        'split_util.h': 'bool is_keyboard_master(void); bool is_transport_connected(void);\n',
        'transactions.h': '''#define RPC_EH_CALC 1
#define RPC_M2S_BUFFER_SIZE 255
void transaction_register_rpc(int id, void (*fn)(uint8_t,const void*,uint8_t,void*));
bool transaction_rpc_send(int id, unsigned len, const void *buf);
''',
        'synchronization_util.h': '''static inline void split_shared_memory_lock(void) {}
static inline void split_shared_memory_unlock(void) {}
''',
        'test.c': '''#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ergohaven.h"
#include "eh_calc_mode.h"
static uint32_t now = 100;
static bool master = true, connected = true, has_panel = true, ack = true;
static unsigned sends;
static uint8_t host_mods, host_lang;
static bool mac_layout;
static uint16_t typed[24];
static unsigned typed_len;
static eh_calc_view_t packet;
static void (*receive)(uint8_t,const void*,uint8_t,void*);
uint32_t timer_read32(void) { return now; }
uint32_t timer_elapsed32(uint32_t t) { return timer_read32() - t; }
bool is_keyboard_master(void) { return master; }
bool is_transport_connected(void) { return connected; }
bool phenom_lcd_owned(void) { return has_panel; }
uint8_t get_mods(void) { return host_mods; }
uint8_t get_weak_mods(void) { return 0; }
uint8_t get_oneshot_mods(void) { return 0; }
uint8_t get_cur_lang(void) { return host_lang; }
bool get_ruen_mac_layout(void) { return mac_layout; }
void tap_code16(uint16_t code) { assert(typed_len < 24); typed[typed_len++] = code; }
void transaction_register_rpc(int id, void(*fn)(uint8_t,const void*,uint8_t,void*)) {assert(id == 1); receive = fn;}
bool transaction_rpc_send(int id,unsigned len,const void *buf) {
    assert(id == 1 && len == sizeof(packet));
    memcpy(&packet, buf, len);
    sends++;
    return ack;
}
static bool send(uint16_t code, uint8_t pos, bool pressed, uint8_t taps) {
    keyrecord_t record = {.event={{pos / 8, pos % 8},pressed,false},.tap={taps}};
    return eh_calc_process_record(code, &record);
}
static void key(uint16_t code, uint8_t pos, uint8_t taps, bool passthrough) {
    assert(send(code, pos, true, taps) == passthrough);
    assert(send(code, pos, false, taps) == passthrough);
}
static void value(const char *text) { assert(!strcmp(eh_calc_mode_view().text, text)); }
static void enter(const char *text) {
    for (; *text; ++text) {
        uint16_t code = *text == '0' ? KC_0 : *text == '.' ? KC_DOT : *text == '*' ? KC_ASTR :
                        *text == '+' ? KC_PLUS : *text == '/' ? KC_SLSH : *text == '-' ? KC_MINS : KC_1 + *text - '1';
        key(code, 23, 0, false);
    }
}
static void check_expression(void) {
    key(EH_CALC, 14, 0, false);
    enter("10*");
    value("10*");
    enter("5");
    value("10*5");
    key(KC_ENT, 20, 0, false);
    value("50");
    key(KC_ESC, 14, 0, false);
    puts("PASS expression and result share one readout");
}
static void check_range(void) {
    key(EH_CALC, 14, 0, false);
    enter("999999999999.999998");
    value("999999999999.999998");
    enter("+0.000001");
    key(KC_ENT, 20, 0, false);
    value("999999999999.999999");
    enter("+0.000001");
    key(KC_ENT, 20, 0, false);
    assert(eh_calc_mode_view().error == CALC_OVERFLOW);
    struct { const char *expression, *result; } cases[] = {
        {"999999999999.999999*0.1", "100000000000"},
        {"0.1*999999999999.999999", "100000000000"},
        {"999999999999.999999/0.000001", NULL},
        {"999999999999.999999*1000000", NULL},
        {"10/3", "3.333333"},
        {"2/3", "0.666667"},
        {"0.000001/2", "0.000001"},
        {"0-999999999999.999999", "-999999999999.999999"},
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
        key(KC_DEL, 23, 0, false);
        enter(cases[i].expression);
        key(KC_ENT, 20, 0, false);
        if (cases[i].result) value(cases[i].result);
        else assert(eh_calc_mode_view().error == CALC_OVERFLOW);
    }
    key(KC_ESC, 14, 0, false);
    puts("PASS 12 digits plus 6 fractional digits, rounding and overflow");
}
static void check_shift_and_type(void) {
    key(EH_CALC, 14, 0, false);
    key(KC_2, 23, 0, false);
    assert(!send(KC_LSFT, 12, true, 0));
    key(KC_EQL, 23, 0, false);
    assert(!send(KC_LSFT, 12, false, 0));
    key(KC_3, 23, 0, false);
    key(KC_ENT, 20, 0, false);
    value("5");
    assert(!send(RSFT_T(KC_SCLN), 13, true, 0));
    key(KC_8, 23, 0, false);
    assert(!send(RSFT_T(KC_SCLN), 13, false, 0));
    key(KC_2, 23, 0, false);
    key(KC_ENT, 20, 0, false);
    value("10");
    key(KC_MINS, 23, 0, false);
    key(KC_1, 23, 0, false);
    key(KC_2, 23, 0, false);
    key(KC_DOT, 23, 0, false);
    key(KC_5, 23, 0, false);
    key(EH_CALC_TYPE, 19, 0, false);
    assert(typed_len == 0 && "do not type an unfinished operation");
    key(KC_ENT, 20, 0, false);
    value("-2.5");
    key(EH_CALC_TYPE, 19, 0, false);
    const uint16_t expected[] = {KC_MINS, KC_2, KC_DOT, KC_5};
    assert(typed_len == 4 && !memcmp(typed, expected, sizeof(expected)));
    host_lang = 1;
    key(EH_CALC_TYPE, 19, 0, false);
    assert(typed_len == 8 && typed[6] == KC_SLSH);
    mac_layout = true;
    key(EH_CALC_TYPE, 19, 0, false);
    assert(typed_len == 12 && typed[10] == S(KC_7));
    host_mods = MOD_LCTL;
    key(EH_CALC_TYPE, 19, 0, false);
    assert(typed_len == 12 && "do not emit host shortcuts under a held modifier");
    host_mods = 0;
    key(KC_PSLS, 23, 0, false);
    key(KC_0, 23, 0, false);
    key(KC_EQL, 23, 0, false);
    key(EH_CALC_TYPE, 19, 0, false);
    assert(typed_len == 12 && "do not type stale text after a calculation error");
    key(KC_ESC, 14, 0, false);
    key(EH_CALC_TYPE, 19, 0, false);
    assert(typed_len == 12 && "do not type when Calc is closed");
    puts("PASS held Shift operators and explicit Calc Type (EN/RU and modifier safety)");
}

static void check_vial_calc_action(void) {
    // Vial's synthetic key path: valid key event, outside the physical matrix.
    keyrecord_t vial = {.event={{240,240},true,false}};
    assert(!eh_calc_process_record(EH_CALC, &vial));
    assert(eh_calc_mode_active());
    vial.event.pressed = false;
    assert(!eh_calc_process_record(EH_CALC, &vial) && eh_calc_mode_active());
    key(KC_CALC, 24, 0, false); // The OS calculator key is not the on-device toggle.
    assert(eh_calc_mode_active());
    key(KC_ESC, 14, 0, false);
    key(KC_CALC, 24, 0, true);
    puts("PASS Vial synthetic Calc activation without hijacking OS Calc");
}
static void check_input(void) {
    assert(send(KC_A, 25, true, 0));
    key(EH_CALC, 14, 0, false);
    assert(eh_calc_mode_active());
    assert(send(MO(2), 10, true, 0) && "QMK must receive MO on press");
    key(KC_1, 23, 0, false);  // Same physical position, different effective keycodes.
    key(KC_2, 23, 0, false);
    key(KC_BSPC, 23, 0, false);
    value("1");
    assert(send(MO(2), 10, false, 0));
    key(TG(2), 20, 0, true);
    key(OSL(3), 20, 0, true);
    key(LT(2, KC_9), 20, 0, true);
    key(KC_PLUS, 23, 0, false);
    key(LT(2, KC_2), 20, 1, false);
    key(KC_PENT, 20, 0, false);
    value("3");
    key(KC_ASTR, 23, 0, false);
    key(LCTL_T(KC_2), 20, 1, false);
    key(KC_ENT, 20, 0, false);
    value("6");
    key(KC_MINS, 23, 0, false);
    key(KC_P3, 23, 0, false);
    key(KC_EQL, 20, 0, false);
    value("3");
    key(KC_DEL, 23, 0, false);
    key(KC_P0, 23, 0, false);
    key(KC_PDOT, 23, 0, false);
    key(KC_P1, 23, 0, false);
    key(KC_PPLS, 23, 0, false);
    key(KC_0, 23, 0, false);
    key(KC_COMM, 23, 0, false);
    key(KC_2, 23, 0, false);
    key(KC_PEQL, 23, 0, false);
    value("0.3");
    assert(send(KC_A, 25, false, 0) && "a key pressed before Calc must release normally");
    key(KC_A, 25, 0, false);
    assert(send(KC_3, 27, true, 0) == false);
    assert(send(MO(2), 10, true, 0));
    key(KC_ESC, 14, 0, false);
    assert(!eh_calc_mode_active());
    assert(send(MO(2), 10, false, 0));
    assert(send(KC_3, 27, false, 0) == false);
    key(KC_3, 27, 0, true);
    key(EH_CALC, 14, 0, false);
    key(EH_CALC, 14, 0, false);
    assert(!eh_calc_mode_active());
#ifdef ENCODER_MAP_ENABLE
    key(EH_CALC, 14, 0, false);
    keyrecord_t turn = {.event={{KEYLOC_ENCODER_CW, 0}, true, false}};
    assert(!eh_calc_process_record(KC_P9, &turn));
    value("9");
    key(KC_ESC, 14, 0, false);
    turn.event.pressed = false;
    assert(!eh_calc_process_record(KC_P9, &turn));
    turn.event.pressed = true;
    assert(eh_calc_process_record(KC_VOLU, &turn));
#endif
    puts("PASS shared resolved input, layer actions and release ownership");
}

#ifdef SPLIT_KEYBOARD
static void check_route(void) {
    eh_calc_mode_init();
    key(EH_CALC, 14, 0, false);
    assert(eh_calc_mode_visible());
    eh_calc_mode_task();
    assert(sends == 0 && "master screen must not send an active scene to the peer");
#ifdef PHENOM_LCD_SM62_ENABLE
    assert(receive != NULL);
    has_panel = false;
    assert(eh_calc_mode_active() && !eh_calc_mode_visible());
    key(KC_7, 23, 0, false);
    ack = false;  // A missed reply does not guarantee the packet did not arrive.
    now += 40;
    eh_calc_mode_task();
    assert(sends == 1 && packet.active && !strcmp(packet.text, "7"));
    master = false;
    receive(sizeof(packet), &packet, 0, NULL);
    assert(!eh_calc_mode_visible());
    has_panel = true;
    assert(eh_calc_mode_visible());
    value("7");
    connected = false;
    assert(!eh_calc_mode_visible());
    connected = true;
    master = true;
    assert(!eh_calc_mode_visible() && "re-attaching master must revoke the peer route first");
    ack = true;
    now += 40;
    eh_calc_mode_task();
    assert(sends == 2 && !packet.active && eh_calc_mode_visible());
    master = false;
    receive(sizeof(packet), &packet, 0, NULL);
    assert(!eh_calc_mode_visible());
    master = true;
    has_panel = false;
    now += 40;
    eh_calc_mode_task();
    key(KC_ESC, 18, 0, false);
    now += 40;
    eh_calc_mode_task();
    assert(sends == 4 && !packet.active && !eh_calc_mode_active());
    puts("PASS Phenom master priority, sole peer panel, reroute and close");
#else
    assert(receive == NULL);
    master = false;
    assert(!eh_calc_mode_visible());
    puts("PASS SM62 only shows on its USB master and sends no peer scene");
#endif
}
#endif

int main(void) {
    if (getenv("CALC_RANGE_ONLY")) { check_range(); return 0; }
    check_expression();
    check_range();
    check_input();
    check_shift_and_type();
    check_vial_calc_action();
#ifdef SPLIT_KEYBOARD
    check_route();
#endif
}
''',
    }
    for name, text in files.items():
        (work / name).parent.mkdir(parents=True, exist_ok=True)
        (work / name).write_text(text)
    exe = work / 'calc'
    for model, extra in (('PHENOM_LCD_SM62_ENABLE', ['-DSPLIT_KEYBOARD']),
                         ('KEYBOARD_ergohaven_sm62', ['-DSPLIT_KEYBOARD']),
                         ('KEYBOARD_ergohaven_macropad', ['-DENCODER_MAP_ENABLE'])):
        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', *extra,
                        '-DEH_CALCULATOR_ENABLE', '-D' + model,
                        *['-I' + str(p) for p in (work, src, root / 'quantum', root / 'quantum/keymap_extras', root / 'quantum/sequencer')],
                        str(work / 'test.c'), str(src / 'eh_calc_mode.c'), str(src / 'eh_calc.c'), '-o', str(exe)], check=True)
        subprocess.run([exe], cwd=work, check=True)
