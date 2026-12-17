#include "eh_ruen.h"
#include "eh_settings.h"
#include "hid.h"
#include "eeconfig.h"

#if defined(EH_RUEN_MIGRATE_TRIAL_GEOMETRY) || (defined(EH_UNIVERSAL_SYMBOLS) && defined(SPLIT_KEYBOARD))
#    define RUEN_GEOMETRY_WIRE_TAG 0x55530100u
#endif

#if defined(EH_UNIVERSAL_SYMBOLS) && defined(SPLIT_KEYBOARD)
#    include "transactions.h"
#    include "split_util.h"
#    include "eh_split_sync.h"
static bool geometry_synced_valid;
static uint8_t geometry_synced;

static void ruen_geometry_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len != sizeof(uint32_t) || in_data == NULL) return;
    uint32_t raw;
    memcpy(&raw, in_data, sizeof(raw));
    if ((raw & ~1u) != RUEN_GEOMETRY_WIRE_TAG) return;
    if (set_ruen_geometry(raw & 1u)) {
        eh_sync_settings_ack(out_len, out_data);
    }
}

static void ruen_geometry_sync(void) {
    static uint32_t last_sync;
    if (!is_keyboard_master() || !is_transport_connected()) {
        geometry_synced_valid = false;
        return;
    }
    if (timer_elapsed32(last_sync) < 100) return;
    last_sync = timer_read32();
    uint8_t geometry = get_ruen_geometry();
    if (geometry_synced_valid && geometry_synced == geometry) return;
    uint32_t raw = RUEN_GEOMETRY_WIRE_TAG | geometry;
    geometry_synced_valid = eh_sync_settings(RPC_RUEN_GEOMETRY, sizeof(raw), &raw);
    if (geometry_synced_valid) geometry_synced = geometry;
}
#endif

typedef union {
    uint32_t raw;
    struct {
        uint8_t ruen_toggle_mode : 2;
        bool    ruen_mac_layout : 1;
    };
} kb_settings_ruen_t;

kb_settings_ruen_t kb_settings_ruen;

static_assert(KB_SETTINGS_RUEN_SIZE == sizeof(kb_settings_ruen_t), "Invalid KB_SETTINGS_RUEN_SIZE");

#ifdef EH_UNIVERSAL_SYMBOLS
// Only bits 0..2 of this four-byte block had meaning. Use bit 3 for ISO
// and require the complete tag in bits 4..31 (old padding may be arbitrary).
// Do not change NVM offsets, block sizes or the independent core user word.
#    define RUEN_LEGACY_FLAGS 0x07u
#    define RUEN_GEOMETRY_ISO 0x08u
#    define RUEN_GEOMETRY_TAG 0x55530100u
#    define RUEN_GEOMETRY_TAG_MASK (~(RUEN_LEGACY_FLAGS | RUEN_GEOMETRY_ISO))

uint8_t get_ruen_geometry(void) {
    return (kb_settings_ruen.raw & RUEN_GEOMETRY_TAG_MASK) == RUEN_GEOMETRY_TAG && (kb_settings_ruen.raw & RUEN_GEOMETRY_ISO);
}

bool set_ruen_geometry(uint8_t geometry) {
    if (geometry > 1) return false;
    uint32_t raw = (kb_settings_ruen.raw & RUEN_LEGACY_FLAGS) | RUEN_GEOMETRY_TAG | (geometry ? RUEN_GEOMETRY_ISO : 0);
    if (kb_settings_ruen.raw == raw) return true;
    eeconfig_update_kb_datablock(&raw, KB_SETTINGS_RUEN_OFFSET, sizeof(raw));
    uint32_t saved;
    eeconfig_read_kb_datablock(&saved, KB_SETTINGS_RUEN_OFFSET, sizeof(saved));
    if (saved != raw) return false;
    kb_settings_ruen.raw = saved;
    return true;
}
#endif

void kb_settings_ruen_update(kb_settings_ruen_t new_config) {
    if (new_config.raw != kb_settings_ruen.raw) {
        kb_settings_ruen = new_config;
        dprintf("kb_settings_ruen_update %ld \n", kb_settings_ruen.raw);
        eeconfig_update_kb_datablock(&kb_settings_ruen, KB_SETTINGS_RUEN_OFFSET, sizeof(kb_settings_ruen_t));
    }
}

void kb_settings_ruen_init(void) {
    eeconfig_read_kb_datablock(&kb_settings_ruen, KB_SETTINGS_RUEN_OFFSET, sizeof(kb_settings_ruen_t));
#ifdef EH_RUEN_MIGRATE_TRIAL_GEOMETRY
    // Phenom test builds stored the selector in the user word. Read that
    // exact format only until the RuEn block has its own tag; never write it.
    if ((kb_settings_ruen.raw & RUEN_GEOMETRY_TAG_MASK) != RUEN_GEOMETRY_TAG) {
        uint32_t trial = eeconfig_read_user();
        if ((trial & ~1u) == RUEN_GEOMETRY_WIRE_TAG) set_ruen_geometry(trial & 1u);
    }
#endif
#if defined(EH_UNIVERSAL_SYMBOLS) && defined(SPLIT_KEYBOARD)
    geometry_synced_valid = false;
    transaction_register_rpc(RPC_RUEN_GEOMETRY, ruen_geometry_rpc);
#endif
}

void kb_settings_ruen_reset(void) {
    kb_settings_ruen_t default_config = {.raw = 0};
#ifdef EH_UNIVERSAL_SYMBOLS
    // Prevent re-importing the trial value after explicitly resetting to ANSI.
    default_config.raw = RUEN_GEOMETRY_TAG;
#endif
    default_config.ruen_toggle_mode = TG_DEFAULT;
    default_config.ruen_mac_layout  = false;
    kb_settings_ruen_update(default_config);
}

static uint8_t cur_lang = LANG_EN;

static uint8_t stored_lang = LANG_EN;

static bool should_revert_macro = false;

static uint32_t revert_time = 0;

static bool should_revert_ru = false;

static bool english_word = false;

void set_lang(uint8_t lang) {
#ifdef EH_UNIVERSAL_SYMBOLS
    // A companion observation queued before this firmware request cannot
    // acknowledge it (the legacy layout report carries no generation ID).
    get_hid_data()->layout_changed = false;
#endif
    uint8_t mods = get_mods();
    switch (get_ruen_toggle_mode()) {
        case TG_DEFAULT:
            if (cur_lang == lang) return;
#ifdef EH_UNIVERSAL_SYMBOLS
            uint8_t weak_mods = get_weak_mods();
            uint8_t oneshot_mods = get_oneshot_mods();
            clear_weak_mods();
            clear_oneshot_mods();
#endif
            if (mods != 0) del_mods(mods);
#ifdef EH_UNIVERSAL_SYMBOLS
            // register_code sends raw HID modifiers: do not compensate twice
            // for the global Ctrl/GUI swap or change ordinary key behavior.
            if (get_ruen_mac_layout()) {
#else
            if (keymap_config.swap_lctl_lgui) {
#endif
                register_code(KC_LCTL);
                tap_code(KC_SPACE);
                wait_ms(50);
                unregister_code(KC_LCTL);
                wait_ms(50);
            } else {
                register_code(KC_LGUI);
                tap_code(KC_SPACE);
                wait_ms(50);
                unregister_code(KC_LGUI);
                wait_ms(50);
            }
#ifdef EH_UNIVERSAL_SYMBOLS
            set_weak_mods(weak_mods);
            set_oneshot_mods(oneshot_mods);
#endif
            if (mods != 0) add_mods(mods);
#ifdef EH_UNIVERSAL_SYMBOLS
            send_keyboard_report();
#endif
            break;
        case TG_M0:
            if (cur_lang == lang) return;
            if (mods != 0) del_mods(mods);
            dynamic_keymap_macro_send(QK_MACRO_0 - QK_MACRO);
            if (mods != 0) add_mods(mods);
            break;
        case TG_M1M2:
            if (lang == LANG_EN) {
#ifdef EH_UNIVERSAL_SYMBOLS
                // LG_NUM can visit Russian while a temporary-English revert
                // is pending. The pending flag is not the current host phase.
                if (!should_revert_ru || cur_lang != LANG_EN) {
#else
                if (!should_revert_ru) {
#endif
                    if (mods != 0) del_mods(mods);
                    dynamic_keymap_macro_send(QK_MACRO_1 - QK_MACRO);
                    if (mods != 0) add_mods(mods);
                }
            } else {
                if (mods != 0) del_mods(mods);
                dynamic_keymap_macro_send(QK_MACRO_2 - QK_MACRO);
                if (mods != 0) add_mods(mods);
            }
            break;
        default:
            break;
    }
    cur_lang = lang;
}

void set_ruen_toggle_mode(uint8_t mode) {
    kb_settings_ruen_t new_config = kb_settings_ruen;
    new_config.ruen_toggle_mode   = mode;
    kb_settings_ruen_update(new_config);
}

uint8_t get_ruen_toggle_mode(void) {
    return kb_settings_ruen.ruen_toggle_mode;
}

void set_ruen_mac_layout(bool layout) {
    kb_settings_ruen_t new_config = kb_settings_ruen;
    new_config.ruen_mac_layout    = layout;
    kb_settings_ruen_update(new_config);
}

bool get_ruen_mac_layout(void) {
    return kb_settings_ruen.ruen_mac_layout;
}

void lang_toggle(void) {
#ifdef EH_UNIVERSAL_SYMBOLS
    // Temporary English still belongs to a logical Russian selection.
    // Toggle commits English instead of toggling it back to Russian.
    if (should_revert_ru) {
        should_revert_ru = false;
        set_lang(LANG_EN);
        return;
    }
#endif
    if (cur_lang == LANG_EN)
        set_lang(LANG_RU);
    else
        set_lang(LANG_EN);
}

void lang_sync(void) {
#ifdef EH_UNIVERSAL_SYMBOLS
    should_revert_ru = false;
    get_hid_data()->layout_changed = false;
#endif
    if (cur_lang == LANG_EN)
        cur_lang = LANG_RU;
    else
        cur_lang = LANG_EN;
}

uint8_t get_cur_lang(void) {
    return cur_lang;
}

uint16_t en_table[] = {
    KC_LBRC,  // LG_LBR
    KC_RBRC,  // LG_RBR
    KC_LCBR,  // LG_LCBR
    KC_RCBR,  // LG_RCBR
    KC_LT,    // LG_LT
    KC_GT,    // LG_GT
    KC_GRAVE, // LG_GRAVE
    KC_TILD,  // LG_TILD
    KC_AT,    // LG_AT
    KC_HASH,  // LG_HASH
    KC_DLR,   // LG_DLR
    KC_CIRC,  // LG_CIRC
    KC_AMPR,  // LG_AMPR
    KC_PIPE,  // LG_PIPE
    KC_QUOT,  // LG_QUOTE
};

bool pre_process_record_ruen(uint16_t keycode, keyrecord_t *record) {
    if (!record->event.pressed) return true;

    switch (keycode) {
        case KC_A ... KC_Z:
        case S(KC_A)... S(KC_Z):
        case KC_LBRC ... KC_RBRC:
        case S(KC_LBRC)... S(KC_RBRC):
        case KC_SCLN ... KC_SLSH: // KC_QUOT KC_GRAVE KC_COMMA KC_DOT
        case S(KC_SCLN)... S(KC_SLSH):
            if (should_revert_ru) {
                should_revert_ru = false;
                set_lang(LANG_RU);
            }
            break;
        case LG_SET_EN:
#ifndef EH_UNIVERSAL_SYMBOLS
        case LG_TOGGLE:
#endif
            if (should_revert_ru) {
                should_revert_ru = false;
                set_lang(LANG_EN);
            }
            break;
        case QK_UNICODE ... QK_UNICODE_MAX: {
            uint8_t lang = cur_lang;
            set_lang(LANG_EN);
            should_revert_ru = should_revert_ru || (cur_lang != lang);
            revert_time      = timer_read32();
            break;
        }
    }

    if (english_word) {
        switch (keycode & 0xFF) {
            case KC_SPACE:
            case KC_ENTER:
            case KC_ESCAPE:
            case KC_MINUS:
                english_word = false;
                caps_word_off();
                set_lang(LANG_RU);
                break;
            default:
                break;
        }
    }

    return true;
}

bool process_russian_letter(uint8_t keycode) {
    if (cur_lang == LANG_RU) {
        if (is_caps_word_on()) {
            add_weak_mods(MOD_BIT(KC_LSFT));
        }
        tap_code(keycode);
    }
    return false;
}

bool process_record_ruen(uint16_t keycode, keyrecord_t *record) {
#ifdef EH_UNIVERSAL_SYMBOLS
    if (LG_EXT_START <= keycode && keycode < LG_EXT_END) {
        if (record->event.pressed) {
            static const uint16_t symbols[] = {KC_EXLM, KC_LPRN, KC_RPRN, KC_MINUS, KC_PLUS, KC_ASTR, KC_EQUAL, KC_BSLS, KC_UNDS};
            if (cur_lang == LANG_RU) {
                set_lang(LANG_EN);
                should_revert_ru = true;
            }
            tap_code16(symbols[keycode - LG_EXT_START]);
            revert_time = timer_read32();
        }
        return false;
    }
#endif
    if (!(LG_START <= keycode && keycode < LG_END)) return true;

    if (keycode == LG_MOD) {
        static uint16_t press_timer = 0;
        if (record->event.pressed) {
            lang_toggle();
            press_timer = timer_read();
        } else {
            if (timer_elapsed(press_timer) >= get_tapping_term(keycode, record)) lang_toggle();
        }
        return false;
    }

    if (!record->event.pressed) return false;

    switch (keycode) {
        case LG_TOGGLE:
            lang_toggle();
            return false;

        case LG_SYNC:
            lang_sync();
            return false;

        case LG_SET_EN:
#ifdef EH_UNIVERSAL_SYMBOLS
            should_revert_ru = false;
#endif
            set_lang(LANG_EN);
            return false;

        case LG_SET_RU:
#ifdef EH_UNIVERSAL_SYMBOLS
            should_revert_ru = false;
#endif
            set_lang(LANG_RU);
            return false;

        case LG_SET_M0:
            set_ruen_toggle_mode(TG_M0);
            return false;

        case LG_SET_M1M2:
            set_ruen_toggle_mode(TG_M1M2);
            return false;

        case LG_SET_DFLT:
            set_ruen_toggle_mode(TG_DEFAULT);
            return false;

        case LG_DOT: // .
            tap_code16(cur_lang == LANG_EN ? KC_DOT : get_ruen_mac_layout() ? S(KC_7) : KC_SLASH);
            return false;

        case LG_COMMA: // ,
            tap_code16(cur_lang == LANG_EN ? KC_COMMA : get_ruen_mac_layout() ? S(KC_6) : S(KC_SLASH));
            return false;

        case LG_SCLN: // ;
            tap_code16(cur_lang == LANG_EN ? KC_SCLN : get_ruen_mac_layout() ? S(KC_8) : S(KC_4));
            return false;

        case LG_COLON: // :
            tap_code16(cur_lang == LANG_EN ? KC_COLON : get_ruen_mac_layout() ? S(KC_5) : S(KC_6));
            return false;

        case LG_DQUO: // "
            tap_code16(cur_lang == LANG_EN ? KC_DQUO : S(KC_2));
            return false;

        case LG_QUES: // ?
            tap_code16(cur_lang == LANG_EN || get_ruen_mac_layout() ? KC_QUES : S(KC_7));
            return false;

        case LG_SLASH: // /
            tap_code16(cur_lang == LANG_EN || get_ruen_mac_layout() ? KC_SLASH : LSFT(KC_BSLS));
            return false;

        case LG_PERC: // %
            tap_code16(cur_lang == LANG_RU && get_ruen_mac_layout() ? LSFT(KC_4) : LSFT(KC_5));
            return false;

        case LG_TG_MAC:
            set_ruen_mac_layout(!get_ruen_mac_layout());
            return false;

        case LG_EN_START ... LG_QUOTE: {
            if (cur_lang == LANG_RU) {
                set_lang(LANG_EN);
                should_revert_ru = true;
            }
#ifdef EH_UNIVERSAL_SYMBOLS
            if (get_ruen_mac_layout() && get_ruen_geometry() && (keycode == LG_GRAVE || keycode == LG_TILD)) {
                tap_code16(keycode == LG_GRAVE ? KC_NUBS : S(KC_NUBS));
            } else
#endif
            {
                tap_code16(en_table[keycode - LG_EN_START]);
            }
            revert_time = timer_read32();
            return false;
        }

        case LG_RU_BE:
            return process_russian_letter(KC_COMMA);
        case LG_RU_YU:
            return process_russian_letter(KC_DOT);
        case LG_RU_ZHE:
            return process_russian_letter(KC_SEMICOLON);
        case LG_RU_E:
            return process_russian_letter(KC_QUOT);
        case LG_RU_HRD_SGN:
            return process_russian_letter(KC_RBRC);
        case LG_RU_KHA:
            return process_russian_letter(KC_LBRC);
            return false;
        case LG_RU_YO:
            return process_russian_letter(KC_GRAVE);
            return false;

        case LG_NUM: {
            uint8_t lang = cur_lang;
            set_lang(LANG_RU);
            tap_code16(LSFT(KC_3));
            set_lang(lang);
            return false;
        }

        case LG_WORD: {
            if (cur_lang == LANG_RU && !english_word) {
                english_word = true;
                bool shift   = (get_mods() | get_oneshot_mods() | get_weak_mods()) & MOD_MASK_SHIFT;
                if (get_oneshot_mods() & MOD_MASK_SHIFT) clear_oneshot_mods();
                set_lang(LANG_EN);
                if (shift) caps_word_on();
            }
            return false;
        }

        case LG_STORE:
            stored_lang         = cur_lang;
            should_revert_macro = true;
            return false;

        case LG_REVERT:
            set_lang(stored_lang);
            should_revert_macro = false;
            revert_time         = timer_read32();
            return false;
    }

    return true;
}

void housekeeping_task_ruen(void) {
#if defined(EH_UNIVERSAL_SYMBOLS) && defined(SPLIT_KEYBOARD)
    ruen_geometry_sync();
#endif
    if (timer_elapsed32(revert_time) < 500) return;

    if (should_revert_ru) {
        should_revert_ru = false;
        set_lang(LANG_RU);
        return;
    }

    if (should_revert_macro) return;

    hid_data_t *hid_data = get_hid_data();
    if (hid_data->layout_changed) {
        if (hid_data->layout == LANG_EN)
            cur_lang = LANG_EN;
        else
            cur_lang = LANG_RU;
        hid_data->layout_changed = false;
    }
}
