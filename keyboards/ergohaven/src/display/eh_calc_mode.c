// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#include "eh_calc_mode.h"
#include "ergohaven.h"
#include "action_util.h"
#include "src/eh_ruen.h"
#include "timer.h"

#include <string.h>
#ifdef SPLIT_KEYBOARD
#    include "split_util.h"
#endif
#ifdef PHENOM_LCD_SM62_ENABLE
#    include "../phenom_lcd.h"
#    include "synchronization_util.h"
#    include "transactions.h"
#endif

#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ >= 12
// Only the calculator's input/transport code is size-tuned, not the board.
#    pragma GCC optimize ("Oz")
#endif

static eh_calc_t calc;
static bool active;
static uint32_t last_input;

_Static_assert(MATRIX_COLS <= 8, "Calculator capture bitmap needs wider rows");
// Each word tracks captured keys in its low byte and held calc-only Shifts
// in its high byte. The same release clears both flags for that contact.
static uint16_t swallowed[MATRIX_ROWS];
#ifdef ENCODER_MAP_ENABLE
static uint16_t swallowed_encoder[NUM_ENCODERS];
#endif

#ifdef PHENOM_LCD_SM62_ENABLE
#    define CALC_SYNC_MIN_MS 32U
#    define CALC_SYNC_HEARTBEAT_MS 500U
#    define CALC_PEER_LEASE_MS 1800U
static eh_calc_view_t peer, sent;
static uint32_t last_rx, last_send, last_attempt, last_remote_open;
static bool sent_valid, remote_open_pending;

static void receive_view(uint8_t len, const void *data, uint8_t out_len, void *out) {
    (void)out_len;
    (void)out;
    if (len != sizeof(peer) || is_keyboard_master()) return;
    const eh_calc_view_t *view = data;
    if (view->active > 1 || view->error > CALC_OVERFLOW || view->text[EH_CALC_READOUT_SIZE - 1]) return;
    peer = *view;
    last_rx = timer_read32();
}

static eh_calc_view_t peer_snapshot(void) {
    bool connected = is_transport_connected();
    // The target callback publishes the packet under the transport lock.
    split_shared_memory_lock();
    eh_calc_view_t view = peer;
    if (!connected || timer_elapsed32(last_rx) >= CALC_PEER_LEASE_MS) peer.active = view.active = false;
    split_shared_memory_unlock();
    return view;
}

static bool remote_may_show(void) {
    return remote_open_pending && timer_elapsed32(last_remote_open) < CALC_PEER_LEASE_MS;
}
#endif

static uint16_t *capture_word(keyevent_t event, uint8_t *bit) {
    if (IS_KEYEVENT(event) && event.key.row < MATRIX_ROWS && event.key.col < MATRIX_COLS) {
        *bit = 1U << event.key.col;
        return &swallowed[event.key.row];
    }
#ifdef ENCODER_MAP_ENABLE
    if (IS_ENCODEREVENT(event) && event.key.col < NUM_ENCODERS) {
        *bit = event.key.row == KEYLOC_ENCODER_CW ? 1U : 2U;
        return &swallowed_encoder[event.key.col];
    }
#endif
    return NULL;
}

void eh_calc_mode_exit(void) { active = false; }

static void toggle(void) {
    if (active) {
        eh_calc_mode_exit();
    } else {
        eh_calc_reset(&calc);
        last_input = timer_read32();
        active = true;
    }
}

static bool consume_release(uint16_t *captured, uint8_t bit) {
    // The release belongs to the owner of the press, not the current mode.
    bool swallow = *captured & bit;
    *captured &= ~(bit | ((uint16_t)bit << 8));
    return swallow;
}

static bool calc_shift_held(void) {
    if (get_mods() & MOD_MASK_SHIFT) return true;
    for (unsigned row = 0; row < MATRIX_ROWS; ++row) if (swallowed[row] >> 8) return true;
    return false;
}

static enum eh_calc_key key_for_code(uint16_t code) {
    if (((code >= KC_1 && code <= KC_0) || (code >= KC_MINS && code <= KC_SLSH)) && calc_shift_held()) {
        return code == KC_EQL ? CALC_ADD : code == KC_8 ? CALC_MUL : CALC_NONE;
    }
    if (code >= KC_1 && code <= KC_9) return CALC_1 + code - KC_1;
    if (code >= KC_P1 && code <= KC_P9) return CALC_1 + code - KC_P1;
    switch (code) {
        case KC_0: case KC_P0: return CALC_0;
        case KC_DOT: case KC_COMM: case KC_PDOT: case KC_PCMM: case LG_DOT: case LG_COMMA: return CALC_POINT;
#ifdef EH_UNIVERSAL_SYMBOLS
        case LG_PLUS: return CALC_ADD;
        case LG_ASTR: return CALC_MUL;
        case LG_MINUS: return CALC_SUB;
        case LG_EQUAL: return CALC_EQUAL;
#endif
        case KC_PLUS: case RSFT(KC_EQL): case KC_PPLS: return CALC_ADD;
        case KC_MINS: case KC_PMNS: return CALC_SUB;
        case KC_ASTR: case RSFT(KC_8): case KC_PAST: return CALC_MUL;
        case KC_SLSH: case KC_PSLS: case LG_SLASH: return CALC_DIV;
        case KC_EQL: case KC_PEQL: case KC_ENT: case KC_PENT: return CALC_EQUAL;
        case KC_BSPC: return CALC_DELETE;
        case KC_DEL: case KC_CLR: return CALC_CLEAR;
        case KC_ESC: return CALC_EXIT;
        default: return CALC_NONE;
    }
}

static bool is_layer_action(uint16_t code) {
    return IS_QK_TO(code) || IS_QK_MOMENTARY(code) || IS_QK_DEF_LAYER(code) ||
           IS_QK_TOGGLE_LAYER(code) || IS_QK_ONE_SHOT_LAYER(code) || IS_QK_LAYER_MOD(code) ||
           IS_QK_LAYER_TAP_TOGGLE(code) || IS_QK_PERSISTENT_DEF_LAYER(code) ||
           code == QK_LAYER_LOCK || code == LAYER_NEXT || code == LAYER_PREV;
}

static void type_result(void) {
    if (calc.error || calc.op != CALC_NONE || get_mods() || get_weak_mods() || get_oneshot_mods()) return;
    uint16_t dot = get_cur_lang() == LANG_EN ? KC_DOT : get_ruen_mac_layout() ? S(KC_7) : KC_SLSH;
    for (const char *p = calc.text; *p; ++p) {
        // The calculator only produces digits, a minus sign and a decimal point.
        uint16_t code = *p == '-' ? KC_MINS : *p == '.' ? dot : *p == '0' ? KC_0 : KC_1 + *p - '1';
        tap_code16(code);
    }
}

bool eh_calc_process_record(uint16_t keycode, keyrecord_t *record) {
    keyevent_t event = record->event;
    uint8_t bit = 0;
    uint16_t *captured = capture_word(event, &bit);
    bool calc_action = keycode == EH_CALC || keycode == EH_CALC_TYPE;
    if (!event.pressed) {
        if (captured && consume_release(captured, bit)) return false;
        return !calc_action;
    }
    if (calc_action) {
        // Vial, Tap Dance and combos may use a synthetic record with no
        // matrix contact. Only these explicit calculator actions may use it.
        if (captured) *captured |= bit;
        if (keycode == EH_CALC) toggle();
        else if (active) {
            last_input = timer_read32();
            type_result();
        }
        return false;
    }
    if (!active) return true;

    last_input = timer_read32();
    // Macropad's app overlay can forward a layer action as a Vial event
    // without matrix coordinates. QMK still owns these layer actions.
    if (is_layer_action(keycode)) return true;
    if (!captured) return false;
#ifndef NO_ACTION_TAPPING
    if (IS_QK_LAYER_TAP(keycode)) {
        if (!record->tap.count) return true;
        keycode = QK_LAYER_TAP_GET_TAP_KEYCODE(keycode);
    } else if (IS_QK_MOD_TAP(keycode)) {
        if (record->tap.count) keycode = QK_MOD_TAP_GET_TAP_KEYCODE(keycode);
        else keycode = (QK_MOD_TAP_GET_MODS(keycode) & 0x0f) == MOD_LSFT ? KC_LSFT : KC_NO;
    }
#endif

    *captured |= bit;
    if (IS_KEYEVENT(event) && (keycode == KC_LSFT || keycode == KC_RSFT)) {
        *captured |= (uint16_t)bit << 8;
        return false;
    }
    enum eh_calc_key key = key_for_code(keycode);
    if (key == CALC_EXIT) eh_calc_mode_exit();
    else if (key != CALC_NONE) eh_calc_press(&calc, key);
    return false;
}

void eh_calc_mode_init(void) {
#ifdef PHENOM_LCD_SM62_ENABLE
    _Static_assert(sizeof(eh_calc_view_t) <= RPC_M2S_BUFFER_SIZE, "Calculator view exceeds split packet limit");
    transaction_register_rpc(RPC_EH_CALC, receive_view);
#endif
}

bool eh_calc_mode_active(void) {
#ifdef SPLIT_KEYBOARD
    if (!is_keyboard_master()) return false;
#endif
    return active;
}

#ifdef SPLIT_KEYBOARD
bool eh_calc_mode_visible(void) {
#    ifdef PHENOM_LCD_SM62_ENABLE
    if (!phenom_lcd_owned()) return false;
    if (!is_keyboard_master()) return peer_snapshot().active;
    // On a hot reattach, revoke the peer scene (or let its lease expire)
    // before showing locally. This also covers a lost reply to an open.
    if (remote_may_show()) return false;
#    endif
    return eh_calc_mode_active();
}
#endif

eh_calc_view_t eh_calc_mode_view(void) {
#ifdef PHENOM_LCD_SM62_ENABLE
    if (!is_keyboard_master()) return peer_snapshot();
#endif
    eh_calc_view_t view = {.active = eh_calc_mode_active(), .error = calc.error};
    if (view.active) eh_calc_readout(&calc, view.text);
    return view;
}

void eh_calc_mode_task(void) {
#ifdef SPLIT_KEYBOARD
    if (!is_keyboard_master()) {
        // A dual-host role change must not leave the old owner capturing keys.
        eh_calc_mode_exit();
#    ifdef PHENOM_LCD_SM62_ENABLE
        sent_valid = false;
        remote_open_pending = false;
#    endif
        return;
    }
#endif
    if (active && timer_elapsed32(last_input) >= 120000U) eh_calc_mode_exit();
#ifdef PHENOM_LCD_SM62_ENABLE
    if (!is_transport_connected()) {
        sent_valid = false;
        return;
    }
    const bool show_on_peer = active && !phenom_lcd_owned();
    if ((!show_on_peer && !remote_may_show()) || timer_elapsed32(last_attempt) < CALC_SYNC_MIN_MS) return;
    eh_calc_view_t view = show_on_peer ? eh_calc_mode_view() : (eh_calc_view_t){0};
    if (sent_valid && !memcmp(&view, &sent, sizeof(view)) && timer_elapsed32(last_send) < CALC_SYNC_HEARTBEAT_MS) return;
    last_attempt = timer_read32();
    sent_valid = transaction_rpc_send(RPC_EH_CALC, sizeof(view), &view);
    if (show_on_peer) {
        // Even a failed call may have delivered the scene before losing its reply.
        remote_open_pending = true;
        last_remote_open = timer_read32();
    } else if (sent_valid) {
        remote_open_pending = false;
    }
    if (sent_valid) {
        sent = view;
        last_send = last_attempt;
    }
#endif
}