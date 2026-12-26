// Copyright 2026 Ergohaven (@ergohaven)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "rev1.h"
#include QMK_KEYBOARD_H
#include "ergohaven.h"
#include "hardware/structs/watchdog.h"
#include "usb_main.h"
#include "usb_util.h"

// phenom-mini-v0.0.7: align Phenom Vial halves after removing top row; Velvet v3 keycode layout.
const char chordal_hold_layout[MATRIX_ROWS][MATRIX_COLS] PROGMEM = LAYOUT(
    'L', 'L', 'L', 'L', 'L', 'L',                'R', 'R', 'R', 'R', 'R', 'R',
    'L', 'L', 'L', 'L', 'L', 'L',                'R', 'R', 'R', 'R', 'R', 'R',
    'L', 'L', 'L', 'L', 'L', 'L',                'R', 'R', 'R', 'R', 'R', 'R',
              'L', 'L', '*', '*', '*',      '*', '*', '*', 'R', 'R',
                                  '*',      '*'
);

_Static_assert(SPLIT_WATCHDOG_TIMEOUT >= 2 * SPLIT_USB_TIMEOUT + USB_RESTART_DISCONNECT_MS + 2000,
               "Allow time for the deferred reset, boot and first split ping");

// Scratch 0 survives RP2040 soft reset. The SDK uses 4..7 for reboot control.
// Consume this marker even on first-attempt success so a later ordinary boot
// never inherits the extra enumeration window.
void phenom_mini_prepare_swap(void) {
    watchdog_hw->scratch[0] = EH_MINI_SWAP_MAGIC;
}

static bool phenom_mini_wait_usb(void) {
    for (unsigned elapsed = 0; elapsed < SPLIT_USB_TIMEOUT; elapsed += 10) {
        if (usb_connected_state()) return true;
        wait_ms(10);
    }
    return usb_connected_state();
}

// Override QMK's weak split role probe only on this keyboard.
bool is_keyboard_master_impl(void) {
    bool swapping = watchdog_hw->scratch[0] == EH_MINI_SWAP_MAGIC;
    if (swapping) watchdog_hw->scratch[0] = 0;
    if (phenom_mini_wait_usb()) return true;

    if (swapping) {
        restart_usb_driver(&USB_DRIVER);
        if (phenom_mini_wait_usb()) return true;
    }
    usb_disconnect();
    return false;
}
