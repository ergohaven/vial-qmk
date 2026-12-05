#!/usr/bin/env python3
"""Preserve the original four QMK RuEn helpers using the real shared owner.

The historical filename is retained for existing callers; helpers are active.
Mock only host I/O, EEPROM and time. No board/device access is performed.
Usage: python3 -B tests/ergohaven/run_ruen_retired_actions.py MANAGED_OUTPUT_DIR
"""
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]


def main():
    out = Path(sys.argv[1]).resolve()
    out.mkdir(parents=True, exist_ok=True)
    (out / 'quantum.h').write_text(r'''#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "keycodes.h"
#include "keymap_us.h"
#include "modifiers.h"
#define LSFT(kc) (0x0200 | (kc))
#define S(kc) LSFT(kc)
#define MOD_BIT(code) (1U << ((code) & 7))
#define dprintf(...) ((void)0)
typedef struct { struct { bool pressed; } event; } keyrecord_t;
typedef struct { int8_t x, y, h, v; uint8_t buttons; } report_mouse_t;
''')
    (out / 'probe.c').write_text(r'''
#include "quantum.h"
#include "keyboards/ergohaven/config.h"
#include "keyboards/ergohaven/hid.h"
static uint32_t now;
static uint8_t mods, oneshot, weak;
static unsigned output_events, writes, caps_changes;
static bool caps;
static uint16_t last_tap;
static struct { bool swap_lctl_lgui; } keymap_config;
static hid_data_t host;
static uint8_t eeprom[KB_SETTINGS_RUEN_SIZE];
static uint8_t get_mods(void) { return mods; }
static uint8_t get_oneshot_mods(void) { return oneshot; }
static uint8_t get_weak_mods(void) { return weak; }
static void clear_oneshot_mods(void) { oneshot = 0; }
static void del_mods(uint8_t m) { mods &= ~m; output_events++; }
static void add_mods(uint8_t m) { mods |= m; output_events++; }
static void add_weak_mods(uint8_t m) { weak |= m; output_events++; }
static void register_code(uint8_t c) { (void)c; output_events++; }
static void unregister_code(uint8_t c) { (void)c; output_events++; }
static void tap_code(uint8_t c) { last_tap = c; output_events++; }
static void tap_code16(uint16_t c) { last_tap = c; output_events++; }
static void wait_ms(unsigned t) { now += t; }
static void dynamic_keymap_macro_send(unsigned m) { (void)m; output_events++; }
static uint16_t timer_read(void) { return now; }
static uint16_t timer_elapsed(uint16_t t) { return (uint16_t)(now - t); }
static uint32_t timer_read32(void) { return now; }
static uint32_t timer_elapsed32(uint32_t t) { return now - t; }
static unsigned get_tapping_term(uint16_t k, keyrecord_t *r) { (void)k; (void)r; return 200; }
static bool is_caps_word_on(void) { return caps; }
static void caps_word_on(void) { caps = true; caps_changes++; }
static void caps_word_off(void) { caps = false; caps_changes++; }
static void eeconfig_update_kb_datablock(const void *p, unsigned off, size_t n) {
    assert(off == 0 && n == sizeof(eeprom)); memcpy(eeprom, p, n); writes++;
}
static void eeconfig_read_kb_datablock(void *p, unsigned off, size_t n) {
    assert(off == 0 && n == sizeof(eeprom)); memcpy(p, eeprom, n);
}
hid_data_t *get_hid_data(void) { return &host; }
#include "keyboards/ergohaven/src/eh_ruen.c"
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static void key(uint16_t k, bool down) {
    keyrecord_t r = {.event.pressed = down};
    pre_process_record_ruen(k, &r);
    process_record_ruen(k, &r);
}
static void tap(uint16_t k) { key(k, true); key(k, false); }
static void sync_lang(uint8_t lang) {
    host.layout = lang; host.layout_changed = true; now += 1000;
    housekeeping_task_ruen();
}
int main(void) {
    _Static_assert(LAYER_NEXT == 0x7e05 && LAYER_PREV == 0x7e06, "layer wire IDs");
    _Static_assert(LG_NUM == 0x7e25 && LG_PERC == 0x7e2a, "interior slots");
    _Static_assert(LG_TG_MAC == 0x7e2b && LG_RU_BE == 0x7e2c && LG_RU_YO == 0x7e32 && LG_END == 0x7e33, "tail wire IDs");
    kb_settings_ruen_init();
    // Exercise raw persisted bindings as well as the production enum/descriptor
    // contracts checked by the build receipt. Numeric inputs let the retired
    // source compile too: RED must be behavior, not an undefined helper name.
    enum { WORD = 0x7e26, MOD = 0x7e27, STORE = 0x7e28, REVERT = 0x7e29 };
    const uint16_t ends[] = {KC_SPACE, KC_ENTER, KC_ESCAPE, KC_MINUS};
    for (unsigned mode = TG_DEFAULT; mode <= TG_M1M2; mode++) {
        set_ruen_toggle_mode(mode);
        for (unsigned shift = 0; shift < 4; shift++) {
            for (unsigned e = 0; e < sizeof(ends)/sizeof(ends[0]); e++) {
                sync_lang(LANG_RU); CHECK(get_cur_lang() == LANG_RU);
                mods = shift == 1 ? MOD_BIT(KC_LSFT) : 0;
                oneshot = shift == 2 ? MOD_BIT(KC_LSFT) : 0;
                weak = shift == 3 ? MOD_BIT(KC_LSFT) : 0;
                caps = false;
                unsigned before = output_events, saved = writes;
                tap(WORD); CHECK(get_cur_lang() == LANG_EN);
                CHECK(output_events > before && caps == (shift != 0));
                CHECK(oneshot == 0 && mods == (shift == 1 ? MOD_BIT(KC_LSFT) : 0));
                before = output_events; tap(WORD);
                CHECK(get_cur_lang() == LANG_EN && output_events == before);
                tap(KC_A); CHECK(get_cur_lang() == LANG_EN);
                key(ends[e], false); CHECK(get_cur_lang() == LANG_EN);
                key(ends[e], true); CHECK(get_cur_lang() == LANG_RU && !caps);
                CHECK(writes == saved);
            }
        }
        mods = oneshot = weak = 0; caps = false;
        sync_lang(LANG_EN);
        unsigned before = output_events; tap(WORD);
        CHECK(get_cur_lang() == LANG_EN && output_events == before && !caps);
        for (unsigned lang = LANG_EN; lang <= LANG_RU; lang++) {
            for (unsigned elapsed = 199; elapsed <= 200; elapsed++) {
                sync_lang(lang); unsigned saved = writes;
                before = output_events; key(MOD, true);
                CHECK(get_cur_lang() == !lang && output_events > before);
                now += elapsed; key(MOD, false);
                CHECK(get_cur_lang() == (elapsed < 200 ? !lang : lang));
                CHECK(writes == saved);
            }
            // STORE blocks asynchronous host resync while a macro selects a
            // different language; REVERT restores the saved one and unblocks
            // resync only after the existing 500ms fence.
            sync_lang(lang); unsigned saved = writes;
            before = output_events; tap(STORE);
            CHECK(get_cur_lang() == lang && output_events == before);
            tap(LG_TOGGLE); CHECK(get_cur_lang() == !lang);
            sync_lang(lang); CHECK(get_cur_lang() == !lang && host.layout_changed);
            tap(REVERT); CHECK(get_cur_lang() == lang);
            host.layout = !lang; host.layout_changed = true;
            now += 499; housekeeping_task_ruen();
            CHECK(get_cur_lang() == lang && host.layout_changed);
            now++; housekeeping_task_ruen();
            CHECK(get_cur_lang() == !lang && !host.layout_changed && writes == saved);
        }
    }
    puts("PASS original WORD (all terminators/shift sources), MOD tap/hold, STORE/REVERT macro fence and host resync in all toggle modes; persisted numeric bindings and settings preserved");
    mods = oneshot = weak = 0; caps = false;
    // Ordinary RU/EN controls and mode settings remain on their production path.
    set_ruen_toggle_mode(TG_DEFAULT); sync_lang(LANG_EN);
    tap(LG_TOGGLE); CHECK(get_cur_lang() == LANG_RU);
    tap(LG_SET_EN); CHECK(get_cur_lang() == LANG_EN);
    tap(LG_SET_RU); CHECK(get_cur_lang() == LANG_RU);
    unsigned before = output_events; tap(LG_SYNC);
    CHECK(get_cur_lang() == LANG_EN && output_events == before);
    tap(LG_SET_M0); CHECK(get_ruen_toggle_mode() == TG_M0);
    tap(LG_SET_M1M2); CHECK(get_ruen_toggle_mode() == TG_M1M2);
    tap(LG_SET_DFLT); CHECK(get_ruen_toggle_mode() == TG_DEFAULT);
    // Universal Symbols still switch temporarily and revert on Russian input/time.
    sync_lang(LANG_RU); tap(LG_LBR);
    CHECK(get_cur_lang() == LANG_EN && last_tap == KC_LBRC);
    tap(KC_A); CHECK(get_cur_lang() == LANG_RU);
    tap(LG_AT); CHECK(get_cur_lang() == LANG_EN && last_tap == KC_AT);
    now += 500; housekeeping_task_ruen(); CHECK(get_cur_lang() == LANG_RU);
    key(QK_UNICODE, true); CHECK(get_cur_lang() == LANG_EN);
    now += 500; housekeeping_task_ruen(); CHECK(get_cur_lang() == LANG_RU);
    tap(LG_NUM); CHECK(get_cur_lang() == LANG_RU && last_tap == LSFT(KC_3));
    tap(LG_TG_MAC); CHECK(get_ruen_mac_layout());
    tap(LG_PERC); CHECK(last_tap == LSFT(KC_4));
    tap(LG_RU_BE); CHECK(last_tap == KC_COMMA);
    sync_lang(LANG_EN); before = output_events; tap(LG_RU_BE); CHECK(output_events == before);
    puts("PASS ordinary RU/EN controls, settings, Universal Symbols, Russian letters, Unicode and temporary language reversion; numeric bindings preserved");
    return 0;
}
''')
    # Keep the same host boundary on retired and restored sources so a
    # negative control fails on helper behavior, not missing fixture symbols.
    command = ['cc', '-std=gnu11', '-Wall', '-Wextra', '-Werror',
               '-Wno-unused-function', '-I' + str(out), '-I' + str(ROOT),
               '-I' + str(ROOT / 'quantum'),
               '-I' + str(ROOT / 'quantum/keymap_extras'),
               '-I' + str(ROOT / 'keyboards/ergohaven'),
               str(out / 'probe.c'), '-o', str(out / 'probe')]
    print('COMMAND', ' '.join(command), flush=True)
    subprocess.run(command, check=True)
    result = subprocess.run([str(out / 'probe')])
    print('NATIVE EXIT', result.returncode, flush=True)
    return result.returncode


if __name__ == '__main__':
    sys.exit(main())
