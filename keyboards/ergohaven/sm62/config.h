// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
// Vial GUI matches this magic substring; append the USB-leading half's flash ID.
// build_vial.mk supplies a model-wide constant on the compiler command line.
#undef SERIAL_NUMBER
#define SERIAL_NUMBER_USE_HARDWARE_ID TRUE
#define SERIAL_NUMBER_PREFIX "vial:f64c2b3c:"
#define SM62_OLD_RENDERER 1
/* OLD line only: synchronous historical QP/LVGL on core0. Core1 is not started.
 * Ten 240x28 RGB565 strips (13440-byte LCD draw buffer), plus the exact
 * 240x224 RGB565 Orbit scene (107520 bytes). No decoder/indexed substitute.
 * Keyboard scans run between flushed strips on core0; protocol/housekeeping
 * retain their ordinary main-loop scheduling. Physical gaps remain unmeasured. */
#define QP_LVGL_BUFFER_ROWS 28
/* Core housekeeping_task owns the sole user dispatch, after the kb hook. */
#define SM62_SINGLE_USER_HOUSEKEEPING

#define BOOTMAGIC_LITE_ROW          1
#define BOOTMAGIC_LITE_COLUMN       5
#define BOOTMAGIC_LITE_ROW_RIGHT    6
#define BOOTMAGIC_LITE_COLUMN_RIGHT 5

#define SERIAL_USART_FULL_DUPLEX
#define SERIAL_USART_TX_PIN GP0
#define SERIAL_USART_RX_PIN GP1
#define SPLIT_HAND_PIN GP29
#define SELECT_SOFT_SERIAL_SPEED 1
#define EH_APP_LAYOUT_ENABLE
#define EH_SM62_SPLIT_RUNTIME_ENABLE
#define RPC_M2S_BUFFER_SIZE 40
// Dual-host keymap pull: the new master receives keymap chunks as the RPC
// response (target2initiator, S2M). Default 32 would need ~70 round trips for
// a 16-layer matrix; 255 cuts that to ~9 (phenom_mini raises M2S the same way).
#define RPC_S2M_BUFFER_SIZE 255
#define SPLIT_TRANSACTION_IDS_USER RPC_SYNC_HID, RPC_SM62_DIAG, RPC_SM62_SETTINGS, RPC_SM62_APP_LAYOUT, RPC_RUEN_GEOMETRY, RPC_DUAL_HOST_CONFIG, RPC_DUAL_HOST_KEYMAP_PULL, RPC_DUAL_HOST_RESET, RPC_EH_CALC
#define SPLIT_MODS_ENABLE
#define SPLIT_ACTIVITY_ENABLE
#define SPLIT_LAYER_STATE_ENABLE
#define SPLIT_LED_STATE_ENABLE
#define SPLIT_WATCHDOG_ENABLE
// sm62 reboots carry a heavier RTOS/display re-init than phenom; the 3000ms
// default can fire while the peer is still coming back up after a swap.
#define SPLIT_WATCHDOG_TIMEOUT 10000
#define SPLIT_MAX_CONNECTION_ERRORS 10 // tolerate transient display/flash stalls before declaring the slave absent
#define SM62_DEFER_HID_RELAY

// Dual-host master swap (src/eh_dual_host.c). sm62 has no free VIA
// layout-options bit (VIA_EEPROM_LAYOUT_OPTIONS_SIZE stays 1; widening it would
// shift the legacy EEPROM), so the preference is persisted in the
// KB_SETTINGS_LED_COLORS block, which sm62 leaves unused. The keymap is PULLED
// by the new master because sm62's flash_guard forbids NVM writes from the RPC
// worker. See SM62_DUAL_HOST_DESIGN.md sections 1.1-1.3 and 2.
#if defined(RGBLIGHT_ENABLE) || defined(RGB_MATRIX_ENABLE)
#error "EH_DUAL_HOST_PREF_SM62 borrows the KB_SETTINGS_LED_COLORS block; sm62 must keep RGBLIGHT_ENABLE/RGB_MATRIX_ENABLE off"
#endif
#define EH_DUAL_HOST_ENABLE
#define EH_DUAL_HOST_PREF_SM62
#define EH_DUAL_HOST_KEYMAP_PULL
#define EH_DUAL_HOST_CONFIG_RPC RPC_DUAL_HOST_CONFIG
// Swap confirmation + failed-swap recovery (SM62_HOTPLUG_REDESIGN.md). Replaces
// the old EH_DUAL_HOST_HOST_GUARD, which blocked the legit hot-plug case ("boot
// with one PC, plug a second into the target half, then swap") on a stale boot
// latch. The demoted master waits for the incoming master to confirm that the
// keymap was written. Missing completion (no host or a failed sync) triggers a
// rollback, and the recovered master re-syncs the restored preference.
// sm62-only: phenom/phenom_mini do not define this and stay byte-identical.
#define EH_SWAP_CONFIRM
// The outgoing timeout includes the peer's reboot and USB enumeration. Keep it
// below the split watchdog. The incoming timeout starts after enumeration.
#define EH_SWAP_CONFIRM_MS 9000u
#define EH_SWAP_PULL_MS 2000u

// Single-PC dual-host boot race (RC0): the host-less half blocks in
// split_pre_init for SPLIT_USB_TIMEOUT (split_util.c:68-76) before it can
// answer as slave, so the peer master sees a dead link for that whole window.
// 5000 ms mirrors the hardware-verified phenom_mini precedent
// (phenom_mini/rev1/config.h:35) for VBUS-backfeed-slowed enumeration; sm62
// had no override and lived on the 2000 ms default.
// The resolve debounce must stay above the peer's boot window
// (SPLIT_USB_TIMEOUT + ~2 s init / connection-error-accumulation margin), or
// the non-preferred master demotes itself before the peer's slave responder
// is up — a regression vs the old 2000/3000 pair when USB_ACTIVE arrives fast.
// Keep the two defines coupled; the expression tracks any future
// SPLIT_USB_TIMEOUT bump. Watchdog assert (split_util.c:93: 5000 <
// SPLIT_WATCHDOG_TIMEOUT 10000) still holds.
#define SPLIT_USB_TIMEOUT 5000
#define EH_RESOLVE_DEBOUNCE_MS (SPLIT_USB_TIMEOUT + 2000u)

#define SPI_DRIVER SPID0
#define SPI_SCK_PIN GP2
#define SPI_MOSI_PIN GP3
#define SPI_MISO_PIN GP3
#define LCD_RST_PIN GP4
#define LCD_DC_PIN GP5
#define LCD_CS_PIN GP6
#define BACKLIGHT_PWM_DRIVER PWMD3
#define BACKLIGHT_PWM_CHANNEL RP2040_PWM_CHANNEL_B
// Preserve the generic QMK backlight settings; LCD percent runs directly on PWM.
#define BACKLIGHT_PWM_PERCENT
// Keep PWM close to the previous 2 kHz while increasing duty resolution.
#define BACKLIGHT_PWM_COUNTER_FREQUENCY 8192000
#define BACKLIGHT_PWM_PERIOD 4096
#define QUANTUM_PAINTER_LVGL_USE_CUSTOM_CONF
#define QUANTUM_PAINTER_DISPLAY_TIMEOUT 0
#define SM62_DISPLAY_SYNC_DELAY_MS 2500U
#define QUANTUM_PAINTER_TASK_THROTTLE 8
#define QP_ROTATION QP_ROTATION_0

#define TAP_CODE_DELAY 1
#define EH_HAS_DISPLAY
#define EH_SHORT_PRODUCT_NAME "SM62"
// This candidate retains the exact legacy EEPROM format across rebuilds.
#define SM62_PRESERVE_LEGACY_DEFAULT
/* Keep historical TD EEPROM bytes, without executable or advertised TD. */
#define SM62_RESERVED_TD_BYTES 40U
/* RU/EN and pointing tap semantics still use the configurable QMK term. */
#define TAPPING_TERM_PER_KEY
#define VIAL_COMBO_ENTRIES 32
#define VIAL_KEY_OVERRIDE_ENTRIES 32

// Keep all historical addresses/macro bytes; extra slots use reserved flash.
#define SM62_VIAL_LEGACY_EXTENSION
#define SM62_MACRO_OVERLAY
