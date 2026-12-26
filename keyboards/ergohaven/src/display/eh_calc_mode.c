// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#include "eh_calc_mode.h"
#include "ergohaven.h"
#include "timer.h"

#include <string.h>
#ifdef SPLIT_KEYBOARD
#    include "split_util.h"
#    include "transactions.h"
#endif

static eh_calc_t calc;
static bool active;
static uint32_t last_input;
static uint8_t menu;

_Static_assert(MATRIX_COLS <= 8, "Calculator capture bitmap needs wider rows");
static uint8_t swallowed[MATRIX_ROWS];
#ifdef ENCODER_MAP_ENABLE
static uint8_t swallowed_encoder[NUM_ENCODERS];
#endif

#ifndef SPLIT_KEYBOARD
// Macropad physical rows, independent of the Vial or application layer.
static const enum eh_calc_key keypad[4][3] = {
    {CALC_7, CALC_8, CALC_9}, {CALC_4, CALC_5, CALC_6},
    {CALC_1, CALC_2, CALC_3}, {CALC_POINT, CALC_0, CALC_EQUAL},
};
static const enum eh_calc_key menu_keys[] = {
    CALC_ADD, CALC_SUB, CALC_MUL, CALC_DIV, CALC_CLEAR, CALC_DELETE, CALC_SIGN, CALC_EXIT,
};
#else
#    define CALC_SYNC_MIN_MS 32U
#    define CALC_SYNC_HEARTBEAT_MS 500U
#    define CALC_PEER_LEASE_MS 1800U
static eh_calc_view_t peer, sent;
static uint32_t last_rx, last_send, last_attempt;
static bool sent_valid;

static void receive_view(uint8_t len, const void *data, uint8_t out_len, void *out) {
    (void)out_len;
    (void)out;
    if (len != sizeof(peer) || is_keyboard_master()) return;
    const eh_calc_view_t *view = data;
    if (view->active > 1 || view->error > CALC_OVERFLOW || view->text[EH_CALC_TEXT_SIZE - 1]) return;
    peer = *view;
    last_rx = timer_read32();
}
#endif

static uint8_t *capture_byte(keyevent_t event, uint8_t *bit) {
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

static enum eh_calc_key key_at(keypos_t key) {
#ifndef SPLIT_KEYBOARD
    if (key.row == 0 && key.col == 2) return menu_keys[menu];
    if (key.row >= 1 && key.row <= 4 && key.col < 3) return keypad[key.row - 1][key.col];
#else
    // Both keyboards share the number-row matrix and these letter positions.
    if (key.row == 0 && key.col <= 4) return CALC_5 - key.col;
    if (key.row == 5 && key.col <= 4) return CALC_0 + (key.col + 6) % 10;
    switch (key.row * 8 + key.col) {
        case 5 * 8 + 5: return CALC_SUB;    // -
        case 6 * 8 + 4: return CALC_ADD;    // P
        case 3 * 8 + 3: return CALC_MUL;    // X
        case 8 * 8 + 4: return CALC_DIV;    // /
        case 8 * 8 + 3: return CALC_POINT;  // .
        case 3 * 8 + 2: return CALC_CLEAR;  // C
        case 3 * 8 + 0: return CALC_DELETE; // B
        case 2 * 8 + 3: return CALC_SIGN;   // S
#    ifdef KEYBOARD_ergohaven_sm62
        case 5 * 8 + 6:                    // =
        case 9 * 8 + 1: return CALC_EQUAL; // Enter
        case 9 * 8 + 0: return CALC_DELETE;
        case 1 * 8 + 5: return CALC_EXIT;  // Esc
#    else
        case 6 * 8 + 5:                    // =
        case 5 * 8 + 7: return CALC_EQUAL; // Enter
        case 0 * 8 + 5: return CALC_EXIT;  // Esc
#    endif
    }
#endif
    return CALC_NONE;
}

void eh_calc_mode_exit(void) { active = false; }

bool eh_calc_capture(uint16_t keycode, keyevent_t event) {
    uint8_t bit;
    uint8_t *captured = capture_byte(event, &bit);
    if (!captured) return false;
    if (!event.pressed) {
        // The release belongs to the owner of the press, not the current
        // mode. Let QMK release any key held before entering the calculator.
        bool swallow = *captured & bit;
        *captured &= ~bit;
        return swallow;
    }
    if (!active) return false;
    *captured |= bit;
    last_input = timer_read32();
    if (IS_ENCODEREVENT(event)) {
#ifndef SPLIT_KEYBOARD
        uint8_t count = sizeof(menu_keys) / sizeof(menu_keys[0]);
        menu = (menu + (event.key.row == KEYLOC_ENCODER_CW ? 1 : count - 1)) % count;
#endif
        return true;
    }
    enum eh_calc_key key = key_at(event.key);
    if (key == CALC_EXIT || (key == CALC_NONE && keycode == EH_CALC)) eh_calc_mode_exit();
    else eh_calc_press(&calc, key);
    return true;
}

bool eh_calc_toggle_key(uint16_t keycode, keyevent_t event) {
    if (keycode != EH_CALC) return false;
    if (event.pressed) {
        uint8_t bit;
        uint8_t *captured = capture_byte(event, &bit);
        if (captured) *captured |= bit;
        if (active) eh_calc_mode_exit();
        else {
            eh_calc_reset(&calc);
            menu = 0;
            last_input = timer_read32();
            active = true;
        }
    }
    return true;
}

void eh_calc_mode_init(void) {
#ifdef SPLIT_KEYBOARD
    _Static_assert(sizeof(eh_calc_view_t) <= RPC_M2S_BUFFER_SIZE, "Calculator view exceeds split packet limit");
    transaction_register_rpc(RPC_EH_CALC, receive_view);
#endif
}

bool eh_calc_mode_active(void) {
#ifdef SPLIT_KEYBOARD
    if (!is_keyboard_master()) return peer.active && is_transport_connected() && timer_elapsed32(last_rx) < CALC_PEER_LEASE_MS;
#endif
    return active;
}

eh_calc_view_t eh_calc_mode_view(void) {
#ifdef SPLIT_KEYBOARD
    if (!is_keyboard_master()) {
        eh_calc_view_t view = peer;
        view.active = eh_calc_mode_active();
        return view;
    }
#endif
    eh_calc_view_t view = {.active = active, .op = calc.op, .error = calc.error, .menu = menu};
    strcpy(view.text, calc.text);
    return view;
}

void eh_calc_mode_task(void) {
#ifdef SPLIT_KEYBOARD
    if (!is_keyboard_master()) {
        // A dual-host role change must not leave the old owner capturing keys.
        eh_calc_mode_exit();
        sent_valid = false;
        return;
    }
    peer.active = false;
#endif
    if (active && timer_elapsed32(last_input) >= 120000U) eh_calc_mode_exit();
#ifdef SPLIT_KEYBOARD
    if (!is_transport_connected()) {
        sent_valid = false;
        return;
    }
    if ((!active && (!sent_valid || !sent.active)) || timer_elapsed32(last_attempt) < CALC_SYNC_MIN_MS) return;
    eh_calc_view_t view = eh_calc_mode_view();
    if (sent_valid && !memcmp(&view, &sent, sizeof(view)) && timer_elapsed32(last_send) < CALC_SYNC_HEARTBEAT_MS) return;
    last_attempt = timer_read32();
    if (transaction_rpc_send(RPC_EH_CALC, sizeof(view), &view)) {
        sent = view;
        last_send = last_attempt;
        sent_valid = true;
    }
#endif
}