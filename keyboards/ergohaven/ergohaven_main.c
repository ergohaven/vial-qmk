#include "ergohaven.h"
#ifdef EH_CALCULATOR_ENABLE
#    include "src/display/eh_calc_mode.h"
#endif
#ifdef EH_DOOM_TRIAL
#    include "macropad/doom/eh_doom_mode.h"
#endif
#include "src/eh_settings.h"
#include "src/eh_ruen.h"
#include "src/oled/eh_oled.h"
#include "ergohaven_rgb.h"
#if defined(EH_SYNC_LED_COLORS) || defined(EH_SYNC_POINTING_SETTINGS)
#    include "src/eh_split_sync.h"
#    include "split_util.h"
#endif
#include "src/display/eh_display.h"
#include "src/eh_pointing.h"
#include "src/eh_dual_host.h"
#include "hid.h"
#include "version.h"

#ifdef PHENOM_LCD_SM62_MODES
extern void phenom_sm62_keyevent(bool left, uint8_t row, uint8_t col, bool pressed, uint32_t now);
#endif


#ifdef AUDIO_ENABLE
float base_sound[][2] = SONG(TERMINAL_SOUND);
float caps_sound[][2] = SONG(CAPS_LOCK_ON_SOUND);
#endif

bool     is_alt_tab_active = false;
uint16_t alt_tab_timer     = 0;

#if defined(EH_HAS_DISPLAY) && defined(DIRECT_PINS) && PAL_USE_CALLBACKS
static const pin_t display_wake_pins[MATRIX_ROWS][MATRIX_COLS] = DIRECT_PINS;
static volatile bool display_wake_interrupt_pending;

static void display_wake_pin_callback(void *argument) {
    (void)argument;
    // IRQ context must never call LVGL or SPI. Preserve even a very short key
    // pulse while the main thread is flushing a full animation frame.
    display_wake_interrupt_pending = true;
}

static void display_wake_interrupt_init(void) {
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        for (uint8_t col = 0; col < MATRIX_COLS; col++) {
            pin_t pin = display_wake_pins[row][col];
            if (pin == NO_PIN) continue;
            palSetLineCallback(pin, display_wake_pin_callback, NULL);
            palEnableLineEvent(pin, PAL_EVENT_MODE_FALLING_EDGE);
        }
    }
}
#endif

#if defined(EH_ENCODER_WAKE_INTERRUPTS) && defined(ENCODER_ENABLE) && PAL_USE_CALLBACKS
static const pin_t display_encoder_pins_a[] = ENCODER_A_PINS;
static const pin_t display_encoder_pins_b[] = ENCODER_B_PINS;

extern void encoder_quadrature_handle_read(uint8_t index, uint8_t pin_a_state, uint8_t pin_b_state);

static void display_encoder_pin_callback(void *argument) {
    uint8_t index = (uint8_t)(uintptr_t)argument;
    // The QMK quadrature driver explicitly supports feeding pin changes from
    // IRQ context. It only updates its tiny state machine and queues a normal
    // encoder event; keycodes, LVGL and SPI remain in the main thread.
    encoder_quadrature_handle_read(index, gpio_read_pin(display_encoder_pins_a[index]), gpio_read_pin(display_encoder_pins_b[index]));
}

void encoder_quadrature_post_init_kb(void) {
    for (uint8_t index = 0; index < NUM_ENCODERS; index++) {
        palSetLineCallback(display_encoder_pins_a[index], display_encoder_pin_callback, (void *)(uintptr_t)index);
        palSetLineCallback(display_encoder_pins_b[index], display_encoder_pin_callback, (void *)(uintptr_t)index);
        palEnableLineEvent(display_encoder_pins_a[index], PAL_EVENT_MODE_BOTH_EDGES);
        palEnableLineEvent(display_encoder_pins_b[index], PAL_EVENT_MODE_BOTH_EDGES);
    }
}
#endif

#if defined(RGB_MATRIX_ENABLE) && defined(EH_RGB_MATRIX_RUNTIME_TIMEOUT)
static bool rgb_matrix_timeout_suspended = false;
#endif

#ifdef EH_SYNC_LED_COLORS
static kb_settings_led_colors_t synced_led_colors;
static bool synced_led_colors_valid = false;

static void sync_led_colors_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(kb_settings_led_colors_t) && in_data != NULL) {
        kb_settings_led_colors_t value;
        memcpy(&value, in_data, sizeof(value));
        set_settings_led_colors(value);
        eh_sync_settings_ack(out_len, out_data);
    }
}
#endif

#ifdef EH_SYNC_POINTING_SETTINGS
static kb_settings_pointing_t synced_pointing_settings;
static bool synced_pointing_settings_valid = false;
static kb_settings_split_pointing_t synced_split_pointing_settings;
static bool synced_split_pointing_settings_valid = false;

static void sync_pointing_settings_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(kb_settings_pointing_t) && in_data != NULL) {
        kb_settings_pointing_t value;
        memcpy(&value, in_data, sizeof(value));
        set_settings_pointing(value);
        eh_sync_settings_ack(out_len, out_data);
    }
}

static void sync_split_pointing_settings_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(kb_settings_split_pointing_t) && in_data != NULL) {
        kb_settings_split_pointing_t value;
        memcpy(&value, in_data, sizeof(value));
        set_split_pointing_settings(value);
        eh_sync_settings_ack(out_len, out_data);
    }
}
#endif

#if defined(SPLIT_KEYBOARD) && defined(VIAL_ENABLE) && defined(VIAL_UNLOCK_COMBO_ROWS) && defined(VIAL_UNLOCK_COMBO_COLS)
static const uint8_t ergohaven_vial_unlock_combo_rows[] = VIAL_UNLOCK_COMBO_ROWS;
static const uint8_t ergohaven_vial_unlock_combo_cols[] = VIAL_UNLOCK_COMBO_COLS;
#define ERGOHAVEN_VIAL_UNLOCK_NUM_KEYS ((uint8_t)(sizeof(ergohaven_vial_unlock_combo_rows) / sizeof(ergohaven_vial_unlock_combo_rows[0])))

static uint8_t ergohaven_vial_unlock_row_for_current_side(uint8_t row) {
    if (is_keyboard_left()) {
        return row;
    }
    return row + MATRIX_ROWS / 2;
}

bool vial_unlock_combo_active(void) {
    bool holding = true;
    for (uint8_t i = 0; i < ERGOHAVEN_VIAL_UNLOCK_NUM_KEYS; ++i) {
        if (!matrix_is_on(ergohaven_vial_unlock_row_for_current_side(ergohaven_vial_unlock_combo_rows[i]), ergohaven_vial_unlock_combo_cols[i])) {
            holding = false;
            break;
        }
    }
    return holding;
}

void vial_get_unlock_combo_coords(uint8_t *rows, uint8_t *cols, size_t count) {
    if (count < ERGOHAVEN_VIAL_UNLOCK_NUM_KEYS) {
        return;
    }

    for (uint8_t i = 0; i < ERGOHAVEN_VIAL_UNLOCK_NUM_KEYS; ++i) {
        rows[i] = ergohaven_vial_unlock_row_for_current_side(ergohaven_vial_unlock_combo_rows[i]);
        cols[i] = ergohaven_vial_unlock_combo_cols[i];
    }
}
#endif

#if defined(EH_CALCULATOR_ENABLE) && defined(COMBO_ENABLE)
bool combo_should_trigger(uint16_t combo_index, combo_t *combo, uint16_t keycode, keyrecord_t *record) {
    (void)combo_index;
    (void)combo;
    (void)keycode;
    (void)record;
    // Combos run before resolved-key capture and can invoke actions directly.
    return !eh_calc_mode_active();
}
#endif

bool pre_process_record_kb(uint16_t keycode, keyrecord_t* record) {
#ifdef EH_DOOM_TRIAL
    if (eh_doom_capture(keycode, record->event)) return false;
#endif
#ifdef EH_DUAL_HOST_ENABLE
    // Intercept before the Entropy app-layout override below: that system
    // rewrites record->keycode for physical keys it knows, which would hide
    // EH_SWAP_MASTER from every later hook (process_record_kb included).
    if (keycode == EH_SWAP_MASTER) {
        if (record->event.pressed) {
            eh_dual_host_request_swap();
        }
        return false; // never leak the swap hotkey to the host
    }
#endif
#ifdef PHENOM_LCD_SM62_MODES
    if (IS_KEYEVENT(record->event) && record->event.key.row < MATRIX_ROWS && record->event.key.col < MATRIX_COLS)
        phenom_sm62_keyevent(is_keyboard_left(), record->event.key.row, record->event.key.col, record->event.pressed, timer_read32());
#endif
#if defined(EH_HAS_DISPLAY) || defined(EH_APP_LAYOUT_ENABLE)
#    if defined(ENCODER_ENABLE) && defined(ENCODER_MAP_ENABLE)
    if (IS_ENCODEREVENT(record->event) &&
        (record->event.key.row == KEYLOC_ENCODER_CW || record->event.key.row == KEYLOC_ENCODER_CCW)) {
#        ifdef EH_APP_LAYOUT_ENABLE
        bool app_layout_handled = false;
#        endif
        if (record->event.pressed) {
#        ifdef EH_HAS_DISPLAY
            display_process_encoder_event(record->event.key.col, record->event.key.row == KEYLOC_ENCODER_CW, keycode);
#        endif
        }
#        if defined(EH_APP_LAYOUT_MATRIX_ENABLE) || (defined(EH_CALCULATOR_ENABLE) && defined(KEYBOARD_ergohaven_macropad) && defined(EH_APP_LAYOUT_ENABLE))
        // Keep the encoder's resolved binding for both edges. Macropad uses
        // this path only for Calc; outside it, its app encoder still taps Vial.
        if (record->event.key.col < NUM_ENCODERS) {
            static uint16_t encoder_keycodes[NUM_ENCODERS][2];
#            ifdef EH_APP_LAYOUT_MATRIX_ENABLE
            static uint32_t encoder_revisions[NUM_ENCODERS][2];
            static uint8_t encoder_layers[NUM_ENCODERS][2];
#            endif
            uint8_t index = record->event.key.col;
            uint8_t direction = record->event.key.row == KEYLOC_ENCODER_CW ? 1 : 0;
            if (record->event.pressed) {
                uint16_t app_keycode;
                encoder_keycodes[index][direction] = 0;
                bool has_app_binding = hid_app_layout_get_combo_keycode(record->event.key.row, index, &app_keycode);
#            ifdef EH_APP_LAYOUT_MATRIX_ENABLE
                if (has_app_binding) {
                    encoder_keycodes[index][direction] = app_keycode == KC_NO ? UINT16_MAX : app_keycode;
                    hid_app_layout_capture_identity(&encoder_revisions[index][direction], &encoder_layers[index][direction]);
                }
#            else
                uint16_t code = has_app_binding ? app_keycode : keycode;
                if (eh_calc_mode_active() || code == EH_CALC) {
                    encoder_keycodes[index][direction] = code == KC_NO ? UINT16_MAX : code;
                }
#            endif
            }
            uint16_t app_keycode = encoder_keycodes[index][direction];
            if (!record->event.pressed) encoder_keycodes[index][direction] = 0;
            if (app_keycode != 0) {
                record->keycode = app_keycode;
#            ifdef EH_APP_LAYOUT_MATRIX_ENABLE
                record->app_layout_revision = encoder_revisions[index][direction];
                record->app_layout_layer = encoder_layers[index][direction];
#            endif
                return true;
            }
        }
#        endif
#        ifdef EH_APP_LAYOUT_ENABLE
        app_layout_handled = hid_app_layout_process_encoder_event(record->event.key.col, record->event.key.row == KEYLOC_ENCODER_CW, record->event.pressed);
        if (app_layout_handled) return false;
#        endif
    } else
#    endif
    {
#ifdef EH_HAS_DISPLAY
#if defined(KEYBOARD_ergohaven_sm62)
        if (IS_KEYEVENT(record->event) && record->event.key.row < MATRIX_ROWS && record->event.key.col < MATRIX_COLS)
#endif
            display_process_keyevent(record->event.key.row, record->event.key.col, record->event.pressed);
#endif
#    ifdef EH_APP_LAYOUT_ENABLE
#        ifdef COMBO_ENABLE
        if (IS_KEYEVENT(record->event) && record->event.key.row < MATRIX_ROWS && record->event.key.col < MATRIX_COLS) {
            // Combo matches chord releases by keycode, not physical position.
            // Keep the press-time override even if the combo changes layers or
            // Entropy replaces/disables its layout while the key is held. Zero
            // means the press used QMK's normal keymap/layer-cache path.
            static uint16_t combo_keycodes[MATRIX_ROWS][MATRIX_COLS];
#if defined(KEYBOARD_ergohaven_sm62) || defined(EH_APP_LAYOUT_MATRIX_ENABLE)
            static uint32_t combo_revisions[MATRIX_ROWS][MATRIX_COLS];
            static uint8_t combo_layers[MATRIX_ROWS][MATRIX_COLS];
            uint32_t *held_revision = &combo_revisions[record->event.key.row][record->event.key.col];
            uint8_t *held_layer = &combo_layers[record->event.key.row][record->event.key.col];
#endif
            uint16_t *held_keycode = &combo_keycodes[record->event.key.row][record->event.key.col];
            if (record->event.pressed) {
                uint16_t app_keycode;
                *held_keycode = 0;
                if (hid_app_layout_get_combo_keycode(record->event.key.row, record->event.key.col, &app_keycode)) {
                    // KC_NO needs a nonzero sentinel: get_record_keycode treats
                    // zero as "look up the Vial keymap".
                    *held_keycode = app_keycode == KC_NO ? UINT16_MAX : app_keycode;
#if defined(KEYBOARD_ergohaven_sm62) || defined(EH_APP_LAYOUT_MATRIX_ENABLE)
                    hid_app_layout_capture_identity(held_revision, held_layer);
#endif
                }
            }
            uint16_t app_keycode = *held_keycode;
            if (!record->event.pressed) *held_keycode = 0;
            if (app_keycode != 0) {
                record->keycode = app_keycode;
#if defined(KEYBOARD_ergohaven_sm62) || defined(EH_APP_LAYOUT_MATRIX_ENABLE)
                record->app_layout_revision = *held_revision;
                record->app_layout_layer = *held_layer;
#endif
                return true;
            }
        }
#        else
        if (hid_app_layout_process_keyevent(record->event.key.row, record->event.key.col, record->event.pressed)) return false;
#        endif
#    endif
    }
#endif
#ifdef EH_CALCULATOR_ENABLE
    // RuEn and user pre-hooks can send host keys before the resolved capture.
    if (record->event.pressed && eh_calc_mode_active()) return true;
#endif
    return pre_process_record_ruen(keycode, record) && pre_process_record_user(keycode, record);
}

#if defined(EH_HAS_DISPLAY) && defined(ENCODER_ENABLE) && !defined(ENCODER_MAP_ENABLE)
bool encoder_update_kb(uint8_t index, bool clockwise) {
    display_process_encoder_event(index, clockwise, KC_NO);
#    ifdef EH_APP_LAYOUT_ENABLE
    if (hid_app_layout_process_encoder_event(index, clockwise, true)) return false;
#    endif
    return encoder_update_user(index, clockwise);
}
#endif

bool process_record_kb(uint16_t keycode, keyrecord_t* record) {
#ifdef EH_DUAL_HOST_ENABLE
    if (keycode == EH_SWAP_MASTER) {
        if (record->event.pressed) {
            eh_dual_host_request_swap();
        }
        return false; // never leak the swap hotkey to the host
    }
#endif
#if defined(EH_APP_LAYOUT_ENABLE) && defined(COMBO_ENABLE)
    // Combo delays and replays candidate key events. Dispatch the Entropy
    // binding only after it has either rejected the combo or passed the key.
#if defined(EH_APP_LAYOUT_MATRIX_ENABLE)
    if ((IS_KEYEVENT(record->event) || IS_ENCODEREVENT(record->event)) &&
#else
    if (IS_KEYEVENT(record->event) &&
#endif
#if defined(KEYBOARD_ergohaven_sm62) || defined(EH_APP_LAYOUT_MATRIX_ENABLE)
        hid_app_layout_process_cached_keyevent(record->event.key.row, record->event.key.col, record->event.pressed, record->keycode, record->app_layout_revision, record->app_layout_layer)) return false;
#else
        hid_app_layout_process_keyevent(record->event.key.row, record->event.key.col, record->event.pressed)) return false;
#endif
#endif
#ifdef EH_DOOM_TRIAL
    if (eh_doom_toggle_key(keycode, record->event)) return false;
#endif
    // Some Vial keymaps need to consume keyboard-range user slots before shared
    // Ergohaven handlers see them.
#ifdef EH_PROCESS_RECORD_USER_FIRST
    if (!process_record_user(keycode, record)) {
        return false;
    }
#endif

    // #ifdef WPM_ENABLE
    //   if (record->event.pressed) {
    //       extern uint32_t tap_timer;
    //       tap_timer = timer_read32();
    //   }
    // #endif

    switch (keycode) { // This will do most of the grunt work with the keycodes.
        case WRD_NXT:
            if (record->event.pressed) {
                register_code16(keymap_config.swap_lctl_lgui ? A(KC_RIGHT) : C(KC_RIGHT));
            } else
                unregister_code16(keymap_config.swap_lctl_lgui ? A(KC_RIGHT) : C(KC_RIGHT));
            return false;

        case WRD_PRV:
            if (record->event.pressed) {
                register_code16(keymap_config.swap_lctl_lgui ? A(KC_LEFT) : C(KC_LEFT));
            } else
                unregister_code16(keymap_config.swap_lctl_lgui ? A(KC_LEFT) : C(KC_LEFT));
            return false;

        case WNEXT:
            if (record->event.pressed) {
                if (!is_alt_tab_active) {
                    is_alt_tab_active = true;
                    register_code(keymap_config.swap_lctl_lgui ? KC_LGUI : KC_LALT);
                }
                alt_tab_timer = timer_read();
                register_code(KC_TAB);
            } else {
                unregister_code(KC_TAB);
            }
            return false;

        case WPREV:
            if (record->event.pressed) {
                if (!is_alt_tab_active) {
                    is_alt_tab_active = true;
                    register_code(keymap_config.swap_lctl_lgui ? KC_LGUI : KC_LALT);
                }
                alt_tab_timer = timer_read();
                register_code16(S(KC_TAB));
            } else {
                unregister_code16(S(KC_TAB));
            }
            return false;

        case KC_CAPS:
            if (record->event.pressed) {
#ifdef AUDIO_ENABLE
                PLAY_SONG(caps_sound);
#endif
            }
            return true; // Let QMK send the enter press/release events

        case LAYER_NEXT:
        case LAYER_PREV:
            // Our logic will happen on presses, nothing is done on releases
            if (!record->event.pressed) {
                // We've already handled the keycode (doing nothing), let QMK know so no further code is run unnecessarily
                return false;
            }

            int current_layer = get_highest_layer(layer_state);

            // Check if we are within the range, if not quit
            if (current_layer > LAYER_CYCLE_END || current_layer < LAYER_CYCLE_START) {
                return false;
            }

            int next_layer = keycode == LAYER_NEXT ? current_layer + 1 : current_layer - 1;
            if (next_layer > LAYER_CYCLE_END) {
                next_layer = LAYER_CYCLE_START;
            } else if (next_layer < LAYER_CYCLE_START) {
                next_layer = LAYER_CYCLE_END;
            }

            layer_move(next_layer);
            return false;

        case EH_PRINFO: {
            if (record->event.pressed) {
                send_string("Product: " PRODUCT "\n");
                send_string("FW version: " EH_VERSION_STR "\n");
                send_string("Build date: " QMK_BUILDDATE "\n");
                send_string("Git hash: " QMK_GIT_HASH "\n");

                send_string("Mac mode: ");
                send_string(keymap_config.swap_lctl_lgui ? "on\n" : "off\n");

                send_string("Unicode mode: ");
                uint8_t uc_input_mode = get_unicode_input_mode();
                switch (uc_input_mode) {
                    case UNICODE_MODE_MACOS:
                        send_string("Mac\n");
                        break;
                    case UNICODE_MODE_LINUX:
                        send_string("Linux\n");
                        break;
                    case UNICODE_MODE_WINDOWS:
                        send_string("Windows\n");
                        break;
                    case UNICODE_MODE_WINCOMPOSE:
                        send_string("WinCompose\n");
                        break;
                    default:
                        send_string("error\n");
                        break;
                }

                send_string("RuEn mode: ");
                uint8_t ruen_mode = get_ruen_toggle_mode();
                if (ruen_mode == TG_DEFAULT)
                    send_string("default\n");
                else if (ruen_mode == TG_M0)
                    send_string("M0\n");
                else if (ruen_mode == TG_M1M2)
                    send_string("M1M2\n");
                else
                    send_string("error\n");

                send_string("RuEn layout: ");
                send_string(get_ruen_mac_layout() ? "Mac\n" : "PC\n");

                send_string("Led blinks: ");
                send_string(get_led_blinks() ? "enabled\n" : "disabled\n");
            }
            return false;
        }
    }

    if (!process_record_ruen(keycode, record)) return false;

    if (!process_record_pointing(keycode, record)) return false;

#ifdef EH_PROCESS_RECORD_USER_FIRST
    return true;
#else
    return process_record_user(keycode, record);
#endif
}

bool caps_word_press_user(uint16_t keycode) {
    switch (keycode) {
        // Keycodes for russian symbols
        case KC_SCLN:
        case KC_QUOT:
        case KC_LBRC:
        case KC_RBRC:
        case KC_GRAVE:
        case KC_COMMA:
        case KC_DOT:
            if (get_cur_lang() == LANG_RU) {
                add_weak_mods(MOD_BIT(KC_LSFT));
                return true;
            } else
                return false;

        // Keycodes that continue Caps Word, with shift applied.
        case KC_A ... KC_Z:
        case KC_MINS:
        // For some reason weak mode doesn't work on this keycodes
        // so we additionaly add weak mode in process_russian_letter(...)
        case LG_RU_BE:
        case LG_RU_YU:
        case LG_RU_ZHE:
        case LG_RU_E:
        case LG_RU_HRD_SGN:
        case LG_RU_KHA:
        case LG_RU_YO:
            add_weak_mods(MOD_BIT(KC_LSFT)); // Apply shift to next key.
            return true;

        // Keycodes that continue Caps Word, without shifting.
        case KC_1 ... KC_0:
        case KC_BSPC:
        case KC_DEL:
        case KC_UNDS:
            return true;

        default:
            return false; // Deactivate Caps Word.
    }
}

void matrix_scan_kb(void) { // The very important timer.
#ifdef EH_APP_LAYOUT_ENABLE
    hid_app_layout_task();
#endif
#ifdef EH_HAS_DISPLAY
#    if defined(DIRECT_PINS) && PAL_USE_CALLBACKS
    if (display_wake_interrupt_pending) {
        display_wake_interrupt_pending = false;
        display_process_matrix_press();
    }
#    endif

    // This runs immediately after QMK has debounced the physical matrix and
    // before keycode processing or the next LVGL/Quantum Painter task. A
    // rising edge therefore leaves standby on the first accepted press.
    static matrix_row_t previous_display_matrix[MATRIX_ROWS];
    bool                display_matrix_pressed = false;
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        matrix_row_t current = matrix_get_row(row);
        display_matrix_pressed |= (current & ~previous_display_matrix[row]) != 0;
        previous_display_matrix[row] = current;
    }
    if (display_matrix_pressed) display_process_matrix_press();
#endif

    if (is_alt_tab_active) {
        if (timer_elapsed(alt_tab_timer) > 650) {
            unregister_code(keymap_config.swap_lctl_lgui ? KC_LGUI : KC_LALT);
            is_alt_tab_active = false;
        }
    }

#ifdef EH_DUAL_HOST_ENABLE
#    ifdef PHENOM_LCD_SM62_INPUT_SERVICE
    extern bool phenom_lcd_local_scan_active(void);
    // A swap can block on split traffic and change role. Only consume it
    // from the ordinary keyboard task, outside the LVGL flush stack.
    if (!phenom_lcd_local_scan_active())
#    endif
    eh_dual_host_task();
#endif

    matrix_scan_user();
}

#if defined(SPLIT_KEYBOARD) && ((defined(KEYBOARD_ergohaven_sm62) && defined(EH_HAS_DISPLAY)) || defined(PHENOM_LCD_SM62_MODES))
void matrix_slave_scan_kb(void) {
    /* matrix_post_scan dispatches peripherals here, not to matrix_scan_kb.
     * Read only this half's cooked rows (debounce writes at its hand offset).
     * Stage edges only: display policy and LVGL remain in housekeeping. */
    static matrix_row_t previous_display_matrix[MATRIX_ROWS / 2];
    uint8_t             offset = is_keyboard_left() ? 0 : MATRIX_ROWS / 2;
    for (uint8_t row = 0; row < MATRIX_ROWS / 2; ++row) {
        matrix_row_t current = matrix_get_row(offset + row);
        matrix_row_t changed = current ^ previous_display_matrix[row];
        for (uint8_t col = 0; col < MATRIX_COLS; ++col) {
            matrix_row_t mask = (matrix_row_t)1 << col;
            if (!(changed & mask)) continue;
#ifdef PHENOM_LCD_SM62_MODES
            phenom_sm62_keyevent(offset == 0, offset + row, col, (current & mask) != 0, timer_read32());
#else
            display_process_keyevent(offset + row, col, (current & mask) != 0);
#endif
        }
        previous_display_matrix[row] = current;
    }
    matrix_slave_scan_user();
}
#endif

void keyboard_post_init_kb(void) {
#ifdef CONSOLE_ENABLE
    debug_enable = true;
#endif

    kb_settings_init();

#if defined(EH_HAS_DISPLAY) && defined(DIRECT_PINS) && PAL_USE_CALLBACKS
    display_wake_interrupt_init();
#endif

#ifdef RGBLIGHT_ENABLE
    keyboard_post_init_rgb();
#endif
    keyboard_post_init_hid();
#ifdef EH_CALCULATOR_ENABLE
    eh_calc_mode_init();
#endif
    keyboard_post_init_user();
#ifdef EH_SYNC_LED_COLORS
    transaction_register_rpc(RPC_SYNC_LED_COLORS, sync_led_colors_rpc);
    synced_led_colors_valid = false;
#endif
#ifdef EH_SYNC_POINTING_SETTINGS
    transaction_register_rpc(RPC_SYNC_POINTING_SETTINGS, sync_pointing_settings_rpc);
    transaction_register_rpc(RPC_SYNC_SPLIT_POINTING_SETTINGS, sync_split_pointing_settings_rpc);
    synced_pointing_settings_valid = false;
    synced_split_pointing_settings_valid      = false;
#endif
#ifdef EH_DUAL_HOST_ENABLE
    eh_dual_host_post_init();
#endif
}

layer_state_t default_layer_state_set_kb(layer_state_t state) {
    state = default_layer_state_set_user(state);
#ifdef RGBLIGHT_ENABLE
    layer_state_set_rgb(layer_state | state);
#endif
    return state;
}

layer_state_t layer_state_set_kb(layer_state_t state) {
    if (is_alt_tab_active) {
        unregister_code(keymap_config.swap_lctl_lgui ? KC_LGUI : KC_LALT);
        is_alt_tab_active = false;
    }
    state = layer_state_set_user(state);
#ifdef RGBLIGHT_ENABLE
    layer_state_set_rgb(state | default_layer_state);
#endif
    return state;
}

void housekeeping_task_kb(void) {
#ifdef EH_CALCULATOR_ENABLE
    eh_calc_mode_task();
#endif
#ifdef CONSOLE_ENABLE
    {
        static uint32_t t0 = 0;
        uint32_t        dt = timer_elapsed32(t0);
        if (t0 == 0) dt = 0;
        t0 = timer_read32();

        static uint32_t last_print = 0;
        static uint32_t max_dt     = 0;
        static uint32_t hz         = 0;

        max_dt = MAX(max_dt, dt);
        hz += 1;
        if (last_print == 0 || timer_elapsed32(last_print) > 1000) {
            dprintf("hz=%ld max_dt=%ld \n", hz, max_dt);
            max_dt     = 0;
            hz         = 0;
            last_print = timer_read32();
        }
    }
#endif

    uint32_t activity_elapsed = last_input_activity_elapsed();

    uint32_t led_timeout_ms = get_led_rgb_timeout_ms();
    if (led_timeout_ms > 0 && activity_elapsed > led_timeout_ms) {
#ifdef RGBLIGHT_ENABLE
        rgb_off();
#endif
#if defined(RGB_MATRIX_ENABLE) && defined(EH_RGB_MATRIX_RUNTIME_TIMEOUT)
        if (!rgb_matrix_timeout_suspended) {
            rgb_matrix_set_suspend_state(true);
            rgb_matrix_timeout_suspended = true;
        }
#endif
    } else {
#ifdef RGBLIGHT_ENABLE
        rgb_on();
#endif
#if defined(RGB_MATRIX_ENABLE) && defined(EH_RGB_MATRIX_RUNTIME_TIMEOUT)
        if (rgb_matrix_timeout_suspended) {
            rgb_matrix_set_suspend_state(false);
            rgb_matrix_timeout_suspended = false;
        }
#endif
    }

#ifdef EH_SYNC_LED_COLORS
    if (!is_transport_connected()) {
        synced_led_colors_valid = false;
    } else {
        static uint32_t last_led_sync = 0;
        if (is_keyboard_master() && timer_elapsed32(last_led_sync) >= 100) {
            last_led_sync = timer_read32();
            kb_settings_led_colors_t led_colors = get_settings_led_colors();
            if (!synced_led_colors_valid || memcmp(&synced_led_colors, &led_colors, sizeof(led_colors)) != 0) {
                if (eh_sync_settings(RPC_SYNC_LED_COLORS, sizeof(led_colors), &led_colors)) {
                    synced_led_colors = led_colors;
                    synced_led_colors_valid = true;
                } else {
                    // The peer may have applied the settings before the RPC failed.
                    synced_led_colors_valid = false;
                }
            }
        }
    }
#endif
#ifdef EH_SYNC_POINTING_SETTINGS
    if (!is_transport_connected()) {
        synced_pointing_settings_valid = false;
        synced_split_pointing_settings_valid = false;
    } else {
        static uint32_t last_pointing_sync = 0;
        if (is_keyboard_master() && timer_elapsed32(last_pointing_sync) >= 100) {
            last_pointing_sync = timer_read32();

            kb_settings_pointing_t pointing_settings = get_settings_pointing();
            if (!synced_pointing_settings_valid || memcmp(&synced_pointing_settings, &pointing_settings, sizeof(pointing_settings)) != 0) {
                if (eh_sync_settings(RPC_SYNC_POINTING_SETTINGS, sizeof(pointing_settings), &pointing_settings)) {
                    synced_pointing_settings = pointing_settings;
                    synced_pointing_settings_valid = true;
                } else {
                    // The peer may have applied the settings before the RPC failed.
                    synced_pointing_settings_valid = false;
                }
            }

            kb_settings_split_pointing_t phenom_devices = get_split_pointing_settings();
            if (!synced_split_pointing_settings_valid || memcmp(&synced_split_pointing_settings, &phenom_devices, sizeof(phenom_devices)) != 0) {
                if (eh_sync_settings(RPC_SYNC_SPLIT_POINTING_SETTINGS, sizeof(phenom_devices), &phenom_devices)) {
                    synced_split_pointing_settings = phenom_devices;
                    synced_split_pointing_settings_valid = true;
                } else {
                    // The peer may have applied the settings before the RPC failed.
                    synced_split_pointing_settings_valid = false;
                }
            }
        }
    }
#endif

#if defined(OLED_ENABLE) && defined(SPLIT_KEYBOARD)
    housekeeping_task_split_oled();
#endif
    housekeeping_task_ruen();
#ifndef SM62_SINGLE_USER_HOUSEKEEPING
    housekeeping_task_user();
#endif
}

void suspend_power_down_kb(void) {
#ifdef EH_DOOM_TRIAL
    eh_doom_mode_exit();
#endif
#ifdef EH_CALCULATOR_ENABLE
    eh_calc_mode_exit();
#endif
#ifdef EH_HAS_DISPLAY
    display_turn_off();
#endif
#ifdef RGBLIGHT_ENABLE
    rgb_off();
#endif
#ifdef OLED_ENABLE
    oled_off();
#endif
    suspend_power_down_user();
}

void suspend_wakeup_init_kb(void) {
#ifdef EH_HAS_DISPLAY
    if (display_should_wake_on_usb_resume()) display_turn_on();
#endif
#ifdef RGBLIGHT_ENABLE
    rgb_on();
#endif
#ifdef OLED_ENABLE
    oled_on();
#endif
    suspend_wakeup_init_user();
}

uint8_t get_current_layer(void) {
    return get_highest_layer(layer_state | default_layer_state);
}

__attribute__((weak)) uint8_t split_get_lang(void) {
    return get_cur_lang();
}

__attribute__((weak)) bool split_get_mac(void) {
    return keymap_config.swap_lctl_lgui;
}

__attribute__((weak)) bool split_get_caps_word(void) {
    return is_caps_word_on();
}
