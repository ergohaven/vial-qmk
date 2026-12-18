#ifdef EH_DATE_SETTINGS_ENABLE
#    include "display/eh_date_settings.h"
#    include "display/eh_display.h"
#endif
#include "eh_settings.h"
#include "eh_ruen.h"
#include "eh_pointing.h"
#ifdef PHENOM_LCD_ENABLE
#    include "phenom_module.h"
#    include "phenom_lcd_runtime.h"
#endif
#ifdef EH_ENCODER_SETTINGS
#    include "eh_encoder.h"
#endif
#include "ergohaven_rgb.h"
#ifdef EH_QMK_SETTINGS_SIMPLE_JOYSTICK
#    include "drivers/sensors/analog_joystick.h"
#endif
#include <eeconfig.h>
#include <debug.h>
#include <qmk_settings.h>
#include "via.h"
#include "dynamic_keymap.h"
#include "keymap_introspection.h"
#include <strings.h>
#if defined(KEYBOARD_ergohaven_sm62)
#    include "keyboards/ergohaven/sm62/sm62_settings.h"
#endif

char layer_names[DYNAMIC_KEYMAP_LAYER_COUNT][LAYER_LABEL_SIZE];

__attribute__((weak)) void kb_settings_led_colors_init(void) {}
__attribute__((weak)) void kb_settings_led_colors_reset(void) {}
__attribute__((weak)) void kb_settings_lcd_init(void) {}
__attribute__((weak)) void kb_settings_lcd_reset(void) {}
__attribute__((weak)) void kb_settings_extra_init(void) {}
__attribute__((weak)) void kb_settings_extra_reset(void) {}
__attribute__((weak)) uint8_t get_layer_rgb_color(uint8_t layer) {
    (void)layer;
    return 0;
}
__attribute__((weak)) void set_layer_rgb_color(uint8_t layer, uint8_t color) {
    (void)layer;
    (void)color;
}
__attribute__((weak)) uint8_t get_led_rgb_brightness(void) {
    return 128;
}
__attribute__((weak)) void set_led_rgb_brightness(uint8_t brightness) {
    (void)brightness;
}
__attribute__((weak)) uint8_t get_led_rgb_timeout_mins(void) {
    return 10;
}
__attribute__((weak)) void set_led_rgb_timeout_mins(uint8_t timeout_mins) {
    (void)timeout_mins;
}
__attribute__((weak)) uint32_t get_led_rgb_timeout_ms(void) {
    return 10 * 60 * 1000;
}
__attribute__((weak)) uint8_t get_lcd_brightness(void) {
    return 10;
}
__attribute__((weak)) void set_lcd_brightness(uint8_t brightness) {
    (void)brightness;
}
__attribute__((weak)) uint8_t get_lcd_timeout_mins(void) {
    return 10;
}
__attribute__((weak)) void set_lcd_timeout_mins(uint8_t timeout_mins) {
    (void)timeout_mins;
}
__attribute__((weak)) uint32_t get_lcd_timeout_ms(void) {
    return 10 * 60 * 1000;
}
__attribute__((weak)) uint8_t get_display_accent_red(void) {
    return 84;
}
__attribute__((weak)) uint8_t get_display_accent_green(void) {
    return 189;
}
__attribute__((weak)) uint8_t get_display_accent_blue(void) {
    return 191;
}
__attribute__((weak)) void set_display_accent_red(uint8_t red) {
    (void)red;
}
__attribute__((weak)) void set_display_accent_green(uint8_t green) {
    (void)green;
}
__attribute__((weak)) void set_display_accent_blue(uint8_t blue) {
    (void)blue;
}
__attribute__((weak)) uint8_t get_display_background_red(void) {
    return 0;
}
__attribute__((weak)) uint8_t get_display_background_green(void) {
    return 0;
}
__attribute__((weak)) uint8_t get_display_background_blue(void) {
    return 0;
}
__attribute__((weak)) void set_display_background_red(uint8_t red) {
    (void)red;
}
__attribute__((weak)) void set_display_background_green(uint8_t green) {
    (void)green;
}
__attribute__((weak)) void set_display_background_blue(uint8_t blue) {
    (void)blue;
}
__attribute__((weak)) uint8_t get_display_button_style(void) {
    return 0;
}
__attribute__((weak)) void set_display_button_style(uint8_t style) {
    (void)style;
}
__attribute__((weak)) uint8_t get_clock_text_red(void) {
    return 255;
}
__attribute__((weak)) uint8_t get_clock_text_green(void) {
    return 255;
}
__attribute__((weak)) uint8_t get_clock_text_blue(void) {
    return 255;
}
__attribute__((weak)) void set_clock_text_red(uint8_t red) {
    (void)red;
}
__attribute__((weak)) void set_clock_text_green(uint8_t green) {
    (void)green;
}
__attribute__((weak)) void set_clock_text_blue(uint8_t blue) {
    (void)blue;
}
__attribute__((weak)) uint8_t get_clock_background_red(void) {
    return 0;
}
__attribute__((weak)) uint8_t get_clock_background_green(void) {
    return 0;
}
__attribute__((weak)) uint8_t get_clock_background_blue(void) {
    return 0;
}
__attribute__((weak)) void set_clock_background_red(uint8_t red) {
    (void)red;
}
__attribute__((weak)) void set_clock_background_green(uint8_t green) {
    (void)green;
}
__attribute__((weak)) void set_clock_background_blue(uint8_t blue) {
    (void)blue;
}
__attribute__((weak)) uint8_t get_clock_style(void) {
    return 0;
}
__attribute__((weak)) void set_clock_style(uint8_t style) {
    (void)style;
}
__attribute__((weak)) uint8_t get_clock_size(void) {
    return 2;
}
__attribute__((weak)) void set_clock_size(uint8_t size) {
    (void)size;
}
__attribute__((weak)) uint8_t get_clock_alignment(void) {
    return 1;
}
__attribute__((weak)) void set_clock_alignment(uint8_t alignment) {
    (void)alignment;
}
__attribute__((weak)) uint8_t get_clock_delay_variant(void) {
    return 1;
}
__attribute__((weak)) void set_clock_delay_variant(uint8_t variant) {
    (void)variant;
}
__attribute__((weak)) uint32_t get_clock_delay_ms(void) {
    return 10 * 1000;
}
__attribute__((weak)) bool get_clock_colon_blink(void) {
    return false;
}
__attribute__((weak)) void set_clock_colon_blink(bool enabled) {
    (void)enabled;
}
__attribute__((weak)) uint8_t get_clock_info_red(void) {
    return 255;
}
__attribute__((weak)) uint8_t get_clock_info_green(void) {
    return 255;
}
__attribute__((weak)) uint8_t get_clock_info_blue(void) {
    return 255;
}
__attribute__((weak)) void set_clock_info_red(uint8_t red) {
    (void)red;
}
__attribute__((weak)) void set_clock_info_green(uint8_t green) {
    (void)green;
}
__attribute__((weak)) void set_clock_info_blue(uint8_t blue) {
    (void)blue;
}
__attribute__((weak)) bool get_clock_visible(void) {
    return true;
}
__attribute__((weak)) void set_clock_visible(bool visible) {
    (void)visible;
}
__attribute__((weak)) uint8_t get_clock_opacity(void) {
    return 100;
}
__attribute__((weak)) void set_clock_opacity(uint8_t opacity) {
    (void)opacity;
}
__attribute__((weak)) bool get_clock_info_visible(void) {
    return true;
}
__attribute__((weak)) void set_clock_info_visible(bool visible) {
    (void)visible;
}
__attribute__((weak)) uint8_t get_clock_info_opacity(void) {
    return 100;
}
__attribute__((weak)) void set_clock_info_opacity(uint8_t opacity) {
    (void)opacity;
}
__attribute__((weak)) bool get_clock_modifiers_visible(void) {
    return true;
}
__attribute__((weak)) void set_clock_modifiers_visible(bool visible) {
    (void)visible;
}
__attribute__((weak)) uint8_t get_clock_modifiers_red(void) {
    return get_clock_info_red();
}
__attribute__((weak)) uint8_t get_clock_modifiers_green(void) {
    return get_clock_info_green();
}
__attribute__((weak)) uint8_t get_clock_modifiers_blue(void) {
    return get_clock_info_blue();
}
__attribute__((weak)) void set_clock_modifiers_red(uint8_t red) {
    (void)red;
}
__attribute__((weak)) void set_clock_modifiers_green(uint8_t green) {
    (void)green;
}
__attribute__((weak)) void set_clock_modifiers_blue(uint8_t blue) {
    (void)blue;
}
__attribute__((weak)) uint8_t get_clock_modifiers_opacity(void) {
    return 100;
}
__attribute__((weak)) void set_clock_modifiers_opacity(uint8_t opacity) {
    (void)opacity;
}
__attribute__((weak)) uint8_t get_clock_background_dim(void) {
    return 30;
}
__attribute__((weak)) void set_clock_background_dim(uint8_t dim) {
    (void)dim;
}
__attribute__((weak)) uint8_t get_split_lcd_brightness(void) {
    return get_lcd_brightness();
}
__attribute__((weak)) uint32_t get_split_lcd_timeout_ms(void) {
    return get_lcd_timeout_ms();
}

static const char empty_layer_label[LAYER_LABEL_SIZE] PROGMEM = {0};

#ifndef EH_ADJUST_LAYER_LABEL
#    define EH_ADJUST_LAYER_LABEL "Adjust"
#endif

static const char *standard_layer_label(uint8_t layer) {
    static const char default_layer_labels[][LAYER_LABEL_SIZE] PROGMEM = {
        "Base", "Num + Nav", "Symbols", EH_ADJUST_LAYER_LABEL,
#if defined(EH_PHENOM_LAYER_NAMES) || defined(POINTING_DEVICE_ENABLE)
        "Mouse",
#else
        "4",
#endif
        "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15",
    };
    return layer < ARRAY_SIZE(default_layer_labels) ? default_layer_labels[layer] : empty_layer_label;
}

static bool layer_has_assignments(uint8_t layer, bool factory) {
    if (factory) return keymap_layer_has_assignments_raw(layer);
    for (uint8_t row = 0; row < MATRIX_ROWS; ++row) {
        for (uint8_t column = 0; column < MATRIX_COLS; ++column) {
            uint16_t keycode = dynamic_keymap_get_keycode(layer, row, column);
            if (keycode != KC_NO && keycode != KC_TRNS) return true;
        }
    }
#if defined(ENCODER_ENABLE) && defined(ENCODER_MAP_ENABLE)
    for (uint8_t encoder = 0; encoder < NUM_ENCODERS; ++encoder) {
        for (uint8_t direction = 0; direction < 2; ++direction) {
            uint16_t keycode = dynamic_keymap_get_encoder(layer, encoder, direction != 0);
            if (keycode != KC_NO && keycode != KC_TRNS) return true;
        }
    }
#endif
    return false;
}

__attribute__((weak)) const char *default_layer_label(uint8_t layer) {
    return layer_has_assignments(layer, true) ? standard_layer_label(layer) : empty_layer_label;
}

void kb_settings_layer_labels_reset(void) {
    for (int i = 0; i < DYNAMIC_KEYMAP_LAYER_COUNT; ++i) {
        eeconfig_update_kb_datablock(default_layer_label(i), KB_SETTINGS_LAYER_LABELS_OFFSET + i * LAYER_LABEL_SIZE, LAYER_LABEL_SIZE);
    }
    layer_name_updated = true;
}

void kb_settings_layer_labels_init(void) {
    for (int i = 0; i < DYNAMIC_KEYMAP_LAYER_COUNT; ++i) {
        eeconfig_read_kb_datablock(layer_names[i], KB_SETTINGS_LAYER_LABELS_OFFSET + i * LAYER_LABEL_SIZE, LAYER_LABEL_SIZE);
        /* Native records are 16-byte C strings (15 text bytes + NUL), unlike
         * the independent 22-byte application names. Corrupt storage must not
         * bleed into the next row/render snapshot. Sanitize RAM only. */
        layer_names[i][LAYER_LABEL_SIZE - 1] = '\0';
    }
#if !defined(KEYBOARD_ergohaven_macropad)
    // Macropad retains its specialized factory names, not the split-keyboard profile.
    static const char *const legacy[] = {
        "BASE",
#if defined(KEYBOARD_ergohaven_sm62)
        "NAV",
#else
        "LOWER",
#endif
        "RAISE", "ADJST", "FOUR", "FIVE", "SIX", "SEVEN", "EIGHT", "NINE", "TEN", "ELEVN", "TWLVE", "THRTN", "FRTN", "FIFTN",
    };
    bool factory_profile = DYNAMIC_KEYMAP_LAYER_COUNT <= ARRAY_SIZE(legacy);
    for (uint8_t layer = 0; factory_profile && layer < DYNAMIC_KEYMAP_LAYER_COUNT; ++layer) {
        char numeric[LAYER_LABEL_SIZE], generated[LAYER_LABEL_SIZE];
        snprintf(numeric, sizeof(numeric), "%u", layer);
        snprintf(generated, sizeof(generated), "Layer %u", layer);
        const char *name = layer_names[layer];
        factory_profile = !*name || !strcasecmp(name, legacy[layer]) || !strcasecmp(name, standard_layer_label(layer))
                          || !strcasecmp(name, default_layer_label(layer))
                          || !strcmp(name, numeric) || !strcasecmp(name, generated) || (layer == 0 && !strcasecmp(name, "Main"))
                          || (layer == 3 && !strcasecmp(name, "Adjust"));
    }
    // Migrate only an entirely generated factory profile; retain every custom profile unchanged.
    if (factory_profile) {
        for (uint8_t layer = 0; layer < DYNAMIC_KEYMAP_LAYER_COUNT; ++layer) {
            const char *default_name = default_layer_label(layer);
            if (!strcmp(layer_names[layer], default_name)) continue;
            // A formerly unused factory slot may now contain the user's keys.
            if (!*default_name && !layer_has_assignments(layer, true) && layer_has_assignments(layer, false)) continue;
            memset(layer_names[layer], 0, LAYER_LABEL_SIZE);
            strncpy(layer_names[layer], default_name, LAYER_LABEL_SIZE - 1);
            eeconfig_update_kb_datablock(layer_names[layer], KB_SETTINGS_LAYER_LABELS_OFFSET + layer * LAYER_LABEL_SIZE, LAYER_LABEL_SIZE);
            layer_name_updated = true;
        }
    }
#endif
}

void kb_settings_reset(void) {
#ifdef EH_ENCODER_SETTINGS
    eh_encoder_settings_reset();
#endif
    kb_settings_ruen_reset();
    kb_settings_layer_labels_reset();
    kb_settings_pointing_reset();
    kb_settings_split_pointing_reset();
    kb_settings_led_colors_reset();
    kb_settings_lcd_reset();
#ifdef EH_DATE_SETTINGS_ENABLE
    eh_date_reset();
    eh_extra_settings_flush();
#endif
    kb_settings_extra_reset();
    kb_settings_init();
}

void eeconfig_init_kb(void) {
    kb_settings_reset();
    eeconfig_init_user();
}

void kb_settings_init(void) {
#ifdef EH_ENCODER_SETTINGS
    eh_encoder_settings_init();
#endif
    kb_settings_ruen_init();
    kb_settings_layer_labels_init();
    kb_settings_pointing_init();
    kb_settings_split_pointing_init();
#ifdef EH_QMK_SETTINGS_SIMPLE_JOYSTICK
    maxCursorSpeed = get_settings_pointing().sens[POINTING_MODE_NORMAL] ? get_settings_pointing().sens[POINTING_MODE_NORMAL] : ANALOG_JOYSTICK_SPEED_MAX;
    uint8_t joystick_regulator = (get_settings_pointing().dpi >= 101 && get_settings_pointing().dpi <= 150) ? (uint8_t)(get_settings_pointing().dpi - 100) : ANALOG_JOYSTICK_SPEED_REGULATOR;
    speedRegulator = joystick_regulator;
#endif
    kb_settings_led_colors_init();
    kb_settings_lcd_init();
    kb_settings_extra_init();
}

#define DECLARE_SETTING_NOTIFY(id, _get, _set, _notify) {.qsid = id, .get = _get, .set = _set, .notify = _notify}
#define DECLARE_SETTING(id, _get, _set) DECLARE_SETTING_NOTIFY(id, _get, _set, NULL)

static int ruen_toggle_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t mode = get_ruen_toggle_mode();
    if (maxsz < sizeof(mode)) return -1;
    memcpy(setting, &mode, sizeof(mode));
    return 0;
}

static int ruen_toggle_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t mode;
    if (maxsz < sizeof(mode)) return -1;
    memcpy(&mode, setting, sizeof(mode));
    set_ruen_toggle_mode(mode);
    return 0;
}

static int ruen_macos_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    bool mac = get_ruen_mac_layout();
    if (maxsz < sizeof(mac)) return -1;
    memcpy(setting, &mac, sizeof(mac));
    return 0;
}

static int ruen_macos_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    bool mac;
    if (maxsz < sizeof(mac)) return -1;
    memcpy(&mac, setting, sizeof(mac));
    set_ruen_mac_layout(mac);
    return 0;
}

#ifdef EH_UNIVERSAL_SYMBOLS
static int ruen_geometry_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    if (maxsz < 1) return -1;
    *(uint8_t *)setting = get_ruen_geometry();
    return 0;
}

static int ruen_geometry_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    if (maxsz < 1) return -1;
    return set_ruen_geometry(*(const uint8_t *)setting) ? 0 : -1;
}
#endif

// should match with json/settings_ruen.json
// and UNICODE_SELECTED_MODES in config.h
static int unicode_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t unicode_mode = get_unicode_input_mode();
    uint8_t mode         = 0;
    switch (unicode_mode) {
        case UNICODE_MODE_MACOS:
            mode = 0;
            break;
        case UNICODE_MODE_LINUX:
            mode = 1;
            break;
        case UNICODE_MODE_WINDOWS:
            mode = 2;
            break;
        case UNICODE_MODE_WINCOMPOSE:
            mode = 3;
            break;
        default:
            return -1;
    }
    if (maxsz < sizeof(mode)) return -1;
    memcpy(setting, &mode, sizeof(mode));
    return 0;
}

static int unicode_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t mode = 0;
    if (maxsz < sizeof(mode)) return -1;
    memcpy(&mode, setting, sizeof(mode));
    switch (mode) {
        case 0:
            set_unicode_input_mode(UNICODE_MODE_MACOS);
            break;
        case 1:
            set_unicode_input_mode(UNICODE_MODE_LINUX);
            break;
        case 2:
            set_unicode_input_mode(UNICODE_MODE_WINDOWS);
            break;
        case 3:
            set_unicode_input_mode(UNICODE_MODE_WINCOMPOSE);
            break;
        default:
            return -1;
    }
    return 0;
}

const char *layer_name(uint8_t layer) {
    if (layer >= 0 && layer <= 15)
        return layer_names[layer];
    else
        return "UNDEF";
}

static int layer_name_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    int layer = proto->qsid - 200;
    if (layer < 0 || layer >= DYNAMIC_KEYMAP_LAYER_COUNT) return -1;
    strcpy(setting, layer_names[layer]);
    return 0;
}

bool layer_name_updated = false;

static int layer_name_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    int layer = proto->qsid - 200;
    if (layer < 0 || layer >= DYNAMIC_KEYMAP_LAYER_COUNT) return -1;
    /* Native names are literal bytes: read only the supplied source extent
     * and retain the existing 15-byte text limit, independent of app names. */
    const char *name = setting;
    size_t len = 0;
    while (len < maxsz && len < sizeof(layer_names[layer]) - 1 && name[len] != '\0') {
        layer_names[layer][len] = name[len];
        ++len;
    }
    layer_names[layer][len] = '\0';
    /* Log the terminated native copy, never an unbounded host payload. */
    dprintf("layer_name_set %d %s\n", layer, layer_names[layer]);
    eeconfig_update_kb_datablock(layer_names[layer], KB_SETTINGS_LAYER_LABELS_OFFSET + LAYER_LABEL_SIZE * layer, LAYER_LABEL_SIZE);
    layer_name_updated = true;
    return 0;
}

#if !defined(EH_KEYBOARD_SPLIT_POINTING_V2) && !defined(EH_QMK_SETTINGS_SIMPLE_TOUCHPAD) && !defined(EH_QMK_SETTINGS_SIMPLE_TRACKBALL)
static const uint16_t phenom_trackball_cpi_table[] = {200, 400, 600, 800, 1000, 1200, 1400, 1600, 1800, 2000, 2200, 2400, 2600, 2800, 3000, 3200};
static const uint16_t phenom_touchpad_cpi_table[]  = {100, 200, 300, 400, 500, 600, 700, 800, 900, 1000};
#endif

static split_pointing_device_id_t split_pointing_device_for_qsid(uint16_t qsid) {
#if defined(EH_KEYBOARD_SPLIT_POINTING_V2)
    switch (qsid) {
        case 120:
        case 130:
            return SPLIT_POINTING_DEVICE_LEFT_BALL;
        case 121:
        case 131:
            return SPLIT_POINTING_DEVICE_RIGHT_BALL;
        case 122:
        case 132:
            return SPLIT_POINTING_DEVICE_LEFT_TOUCH;
        case 123:
        case 133:
            return SPLIT_POINTING_DEVICE_RIGHT_TOUCH;
        default:
            return SPLIT_POINTING_DEVICE_LEFT_BALL;
    }
#else
    switch (qsid) {
        case 120:
        case 129:
            return SPLIT_POINTING_DEVICE_LEFT_BALL;
        case 121:
        case 130:
            return SPLIT_POINTING_DEVICE_RIGHT_BALL;
        case 122:
        case 131:
            return SPLIT_POINTING_DEVICE_LEFT_TOUCH;
        case 123:
        case 132:
            return SPLIT_POINTING_DEVICE_RIGHT_TOUCH;
        default:
            return SPLIT_POINTING_DEVICE_LEFT_BALL;
    }
#endif
}

#if defined(EH_KEYBOARD_SPLIT_POINTING_V2)
static split_pointing_side_t split_pointing_side_for_qsid(uint16_t qsid) {
    switch (qsid) {
        case 124:
        case 125:
        case 126:
        case 134:
        case 136:
        case 137:
        case 140:
        case 147:
        case 149:
        case 151:
        case 325:
        case 327:
        case 376:
            return SPLIT_POINTING_SIDE_LEFT;
        case 127:
        case 128:
        case 129:
        case 135:
        case 138:
        case 139:
        case 141:
        case 148:
        case 150:
        case 152:
        case 326:
        case 328:
        case 377:
            return SPLIT_POINTING_SIDE_RIGHT;
        default:
            return SPLIT_POINTING_SIDE_LEFT;
    }
}
#endif

#if !defined(EH_KEYBOARD_SPLIT_POINTING_V2) && !defined(EH_QMK_SETTINGS_SIMPLE_TOUCHPAD) && !defined(EH_QMK_SETTINGS_SIMPLE_TRACKBALL)
static uint8_t phenom_index_from_value_u16(const uint16_t *table, size_t count, uint16_t value) {
    uint8_t best    = 0;
    uint16_t best_d = UINT16_MAX;
    for (size_t i = 0; i < count; ++i) {
        uint16_t d = table[i] > value ? table[i] - value : value - table[i];
        if (d < best_d) {
            best_d = d;
            best   = (uint8_t)i;
        }
    }
    return best;
}

static uint16_t phenom_value_from_index_u16(const uint16_t *table, size_t count, uint8_t idx) {
    if (idx >= count) idx = (uint8_t)(count - 1);
    return table[idx];
}

static const uint16_t *phenom_dpi_table_for_qsid(uint16_t qsid, size_t *count) {
    switch (qsid) {
        case 120:
        case 121:
            *count = ARRAY_SIZE(phenom_trackball_cpi_table);
            return phenom_trackball_cpi_table;
        case 122:
        case 123:
            *count = ARRAY_SIZE(phenom_touchpad_cpi_table);
            return phenom_touchpad_cpi_table;
        default:
            *count = 0;
            return NULL;
    }
}

__attribute__((unused)) static int modules_trackball_dpi_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    size_t count = 0;
    const uint16_t *table = phenom_dpi_table_for_qsid(proto->qsid, &count);
    if (!table) return -1;
    uint16_t cpi = phenom_value_from_index_u16(table, count, get_split_pointing_device_dpi_index(split_pointing_device_for_qsid(proto->qsid)));
    if (maxsz < sizeof(cpi)) return -1;
    memcpy(setting, &cpi, sizeof(cpi));
    return 0;
}

__attribute__((unused)) static int modules_trackball_dpi_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    size_t count = 0;
    const uint16_t *table = phenom_dpi_table_for_qsid(proto->qsid, &count);
    if (!table) return -1;
    uint16_t cpi;
    if (maxsz < sizeof(cpi)) return -1;
    memcpy(&cpi, setting, sizeof(cpi));
    set_split_pointing_device_dpi_index(split_pointing_device_for_qsid(proto->qsid), phenom_index_from_value_u16(table, count, cpi));
    return 0;
}
#endif

#if defined(EH_KEYBOARD_SPLIT_POINTING_V2)
static int modules_dpi_select_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t value = get_split_pointing_device_dpi_index(split_pointing_device_for_qsid(proto->qsid));
    if (maxsz < sizeof(value)) return -1;
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int modules_dpi_select_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t value;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    set_split_pointing_device_dpi_index(split_pointing_device_for_qsid(proto->qsid), value);
    return 0;
}
#endif

static int modules_sens_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t sens = 0;
#if defined(EH_KEYBOARD_SPLIT_POINTING_V2)
    switch (proto->qsid) {
        case 124:
        case 127:
            sens = get_split_pointing_side_sens(split_pointing_side_for_qsid(proto->qsid), POINTING_MODE_SNIPER);
            break;
        case 125:
        case 128:
            sens = get_split_pointing_side_sens(split_pointing_side_for_qsid(proto->qsid), POINTING_MODE_SCROLL);
            break;
        case 126:
        case 129:
            sens = get_split_pointing_side_sens(split_pointing_side_for_qsid(proto->qsid), POINTING_MODE_TEXT);
            break;
        default:
            return -1;
    }
#else
    switch (proto->qsid) {
        case 124:
            sens = get_sniper_sens();
            break;
        case 125:
            sens = get_scroll_sens();
            break;
        case 126:
            sens = get_text_sens();
            break;
        default:
            return -1;
    }
#endif
    if (maxsz < sizeof(sens)) return -1;
    memcpy(setting, &sens, sizeof(sens));
    return 0;
}

static int modules_sens_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t sens;
    if (maxsz < sizeof(sens)) return -1;
    memcpy(&sens, setting, sizeof(sens));
#if defined(EH_KEYBOARD_SPLIT_POINTING_V2)
    switch (proto->qsid) {
        case 124:
        case 127:
            set_split_pointing_side_sens(split_pointing_side_for_qsid(proto->qsid), POINTING_MODE_SNIPER, sens);
            break;
        case 125:
        case 128:
            set_split_pointing_side_sens(split_pointing_side_for_qsid(proto->qsid), POINTING_MODE_SCROLL, sens);
            break;
        case 126:
        case 129:
            set_split_pointing_side_sens(split_pointing_side_for_qsid(proto->qsid), POINTING_MODE_TEXT, sens);
            break;
        default:
            return -1;
    }
#else
    switch (proto->qsid) {
        case 124:
            set_sniper_sens(sens);
            break;
        case 125:
            set_scroll_sens(sens);
            break;
        case 126:
            set_text_sens(sens);
            break;
        default:
            return -1;
    }
#endif
    return 0;
}

static int modules_bool_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    bool value = false;
#if defined(EH_KEYBOARD_SPLIT_POINTING_V2)
    switch (proto->qsid) {
        case 136: value = get_split_pointing_side_invert_scroll(SPLIT_POINTING_SIDE_LEFT); break;
        case 137: value = get_split_pointing_side_acceleration(SPLIT_POINTING_SIDE_LEFT); break;
        case 138: value = get_split_pointing_side_invert_scroll(SPLIT_POINTING_SIDE_RIGHT); break;
        case 139: value = get_split_pointing_side_acceleration(SPLIT_POINTING_SIDE_RIGHT); break;
        case 140:
        case 141: value = get_split_pointing_side_sticky_mode(split_pointing_side_for_qsid(proto->qsid)); break;
        case 142: value = get_split_pointing_auto_mouse_mode_enabled(POINTING_MODE_NORMAL); break;
        case 144: value = get_split_pointing_auto_mouse_mode_enabled(POINTING_MODE_SNIPER); break;
        case 145: value = get_split_pointing_auto_mouse_mode_enabled(POINTING_MODE_SCROLL); break;
        case 146: value = get_split_pointing_auto_mouse_mode_enabled(POINTING_MODE_TEXT); break;
        case 147:
        case 148: value = get_split_pointing_side_invert_text(split_pointing_side_for_qsid(proto->qsid)); break;
#    ifdef EH_SPLIT_POINTING_INVERT_AXES
        case 149:
        case 150: value = get_split_pointing_side_invert_scroll_h(split_pointing_side_for_qsid(proto->qsid)); break;
        case 151:
        case 152: value = get_split_pointing_side_invert_text_h(split_pointing_side_for_qsid(proto->qsid)); break;
#    endif
        case 327:
        case 328: value = get_split_pointing_side_touch_gestures(split_pointing_side_for_qsid(proto->qsid)); break;
        case 375: value = get_split_pointing_auto_mouse_off_on_key(); break;
        default: return -1;
    }
#else
    switch (proto->qsid) {
        case 127: value = get_invert_scroll(); break;
        case 128: value = get_acceleration(); break;
        case 136: value = get_invert_text(); break;
        case 327: value = get_pointing_touch_gestures(); break;
#    ifdef EH_HPD_SIMPLE_AUTO_MOUSE_SETTINGS
        case 375: value = get_hpd_auto_mouse_off_on_key(); break;
#    endif
        case 133:
        case 140: value = get_sticky_mode(); break;
        case 134:
        case 141:
        case 142: value = get_led_blinks(); break;
        default: return -1;
    }
#endif
    if (maxsz < sizeof(value)) return -1;
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int modules_bool_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    bool value;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
#if defined(EH_KEYBOARD_SPLIT_POINTING_V2)
    switch (proto->qsid) {
        case 136: set_split_pointing_side_invert_scroll(SPLIT_POINTING_SIDE_LEFT, value); break;
        case 137: set_split_pointing_side_acceleration(SPLIT_POINTING_SIDE_LEFT, value); break;
        case 138: set_split_pointing_side_invert_scroll(SPLIT_POINTING_SIDE_RIGHT, value); break;
        case 139: set_split_pointing_side_acceleration(SPLIT_POINTING_SIDE_RIGHT, value); break;
        case 140:
        case 141: set_split_pointing_side_sticky_mode(split_pointing_side_for_qsid(proto->qsid), value); break;
        case 142: set_split_pointing_auto_mouse_mode_enabled(POINTING_MODE_NORMAL, value); break;
        case 144: set_split_pointing_auto_mouse_mode_enabled(POINTING_MODE_SNIPER, value); break;
        case 145: set_split_pointing_auto_mouse_mode_enabled(POINTING_MODE_SCROLL, value); break;
        case 146: set_split_pointing_auto_mouse_mode_enabled(POINTING_MODE_TEXT, value); break;
        case 147:
        case 148: set_split_pointing_side_invert_text(split_pointing_side_for_qsid(proto->qsid), value); break;
#    ifdef EH_SPLIT_POINTING_INVERT_AXES
        case 149:
        case 150: set_split_pointing_side_invert_scroll_h(split_pointing_side_for_qsid(proto->qsid), value); break;
        case 151:
        case 152: set_split_pointing_side_invert_text_h(split_pointing_side_for_qsid(proto->qsid), value); break;
#    endif
        case 327:
        case 328: set_split_pointing_side_touch_gestures(split_pointing_side_for_qsid(proto->qsid), value); break;
        case 375: set_split_pointing_auto_mouse_off_on_key(value); break;
        default: return -1;
    }
#else
    switch (proto->qsid) {
        case 127: set_invert_scroll(value); break;
        case 128: set_acceleration(value); break;
        case 136: set_invert_text(value); break;
        case 327: set_pointing_touch_gestures(value); break;
#    ifdef EH_HPD_SIMPLE_AUTO_MOUSE_SETTINGS
        case 375: set_hpd_auto_mouse_off_on_key(value); break;
#    endif
        case 133:
        case 140: set_sticky_mode(value); break;
        case 134:
        case 141:
        case 142: set_led_blinks(value); break;
        default: return -1;
    }
#endif
    return 0;
}

#ifdef EH_KEYBOARD_SPLIT_POINTING_V2
// Shared by all three Phenom drivers. The category edits UI visibility, not hardware detection.
// Public values are zero-based; EEPROM retains the existing 1..3 encoding in reserved bits.
#    define PHENOM_LEFT_SETTINGS_MODULE_SHIFT 26
#    define PHENOM_RIGHT_SETTINGS_MODULE_SHIFT 28

uint8_t get_split_pointing_side_settings_module(split_pointing_side_t side) {
    if (side >= SPLIT_POINTING_SIDE_COUNT) return 0;
    uint8_t shift = side == SPLIT_POINTING_SIDE_LEFT ? PHENOM_LEFT_SETTINGS_MODULE_SHIFT : PHENOM_RIGHT_SETTINGS_MODULE_SHIFT;
    uint8_t module = (via_get_layout_options() >> shift) & 0x3u;
    return module ? module - 1 : 0;
}

void set_split_pointing_side_settings_module(split_pointing_side_t side, uint8_t module) {
    if (side >= SPLIT_POINTING_SIDE_COUNT || module > 2) return;
    uint8_t shift = side == SPLIT_POINTING_SIDE_LEFT ? PHENOM_LEFT_SETTINGS_MODULE_SHIFT : PHENOM_RIGHT_SETTINGS_MODULE_SHIFT;
    uint32_t raw = via_get_layout_options();
    uint32_t updated = (raw & ~(0x3u << shift)) | ((uint32_t)(module + 1) << shift);
    if (updated != raw) via_set_layout_options(updated);
}
#endif

#ifndef EH_KEYBOARD_SPLIT_POINTING_V2
#    ifdef EH_HPD_SIMPLE_AUTO_MOUSE_SETTINGS
static const uint16_t modules_auto_mouse_timeout_ms[] = {50, 100, 150, 200, 250, 300, 350, 400, 450, 500, 750, 1000, 1250, 1500};
#        define MODULES_AUTO_MOUSE_TIMEOUT_DEFAULT_IDX 10
#    else
static const uint16_t modules_auto_mouse_timeout_ms[] = {250, 500, 750, 1000, 1250, 1500};
#        define MODULES_AUTO_MOUSE_TIMEOUT_DEFAULT_IDX 2
#    endif
#endif

static int modules_select_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t v = 0;
#if defined(EH_KEYBOARD_SPLIT_POINTING_V2)
    switch (proto->qsid) {
        case 130:
        case 131:
        case 132:
        case 133:
            v = (uint8_t)get_split_pointing_device_orientation(split_pointing_device_for_qsid(proto->qsid));
            break;
        case 134:
        case 135:
            v = (uint8_t)get_split_pointing_side_mode(split_pointing_side_for_qsid(proto->qsid));
            break;
        case 143:
            v = get_split_pointing_auto_mouse_layer();
            break;
        case 372:
        case 373: {
            split_pointing_side_t side = proto->qsid == 372 ? SPLIT_POINTING_SIDE_LEFT : SPLIT_POINTING_SIDE_RIGHT;
            v = get_split_pointing_side_settings_module(side);
            break;
        }
        case 324:
            v = get_split_pointing_auto_mouse_timeout_idx();
            break;
        case 325:
        case 326:
            v = get_split_pointing_side_encoder_interval_idx(split_pointing_side_for_qsid(proto->qsid));
            break;
        case 374:
            v = get_split_pointing_auto_mouse_threshold();
            break;
        case 376:
        case 377:
            v = get_split_pointing_side_encoder_steps(split_pointing_side_for_qsid(proto->qsid)) - 1;
            break;
        default: return -1;
    }
#else
    switch (proto->qsid) {
        case 324: {
            uint16_t timeout_ms = 750;
#    ifdef POINTING_DEVICE_AUTO_MOUSE_ENABLE
            if (qmk_settings_get(32, &timeout_ms, sizeof(timeout_ms)) < 0) {
                timeout_ms = 750;
            }
#    endif
            uint16_t best_delta = UINT16_MAX;
            for (uint8_t i = 0; i < ARRAY_SIZE(modules_auto_mouse_timeout_ms); ++i) {
                uint16_t delta = modules_auto_mouse_timeout_ms[i] > timeout_ms ? modules_auto_mouse_timeout_ms[i] - timeout_ms : timeout_ms - modules_auto_mouse_timeout_ms[i];
                if (delta < best_delta) {
                    best_delta = delta;
                    v          = i;
                }
            }
            break;
        }
        case 325:
            v = get_pointing_encoder_interval_idx();
            break;
#    ifdef EH_HPD_SIMPLE_AUTO_MOUSE_SETTINGS
        case 374:
            v = get_hpd_auto_mouse_threshold();
            break;
#    endif
        case 129:
        case 130:
        case 131:
        case 132:
            v = (uint8_t)get_split_pointing_device_orientation(split_pointing_device_for_qsid(proto->qsid));
            break;
        case 135:
        case 143:
            v = (uint8_t)get_pointing_mode();
            break;
        default:
            return -1;
    }
#endif
    if (maxsz < sizeof(v)) return -1;
    memcpy(setting, &v, sizeof(v));
    return 0;
}

static int modules_select_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t v;
    if (maxsz < sizeof(v)) return -1;
    memcpy(&v, setting, sizeof(v));
#if defined(EH_KEYBOARD_SPLIT_POINTING_V2)
    switch (proto->qsid) {
        case 130:
        case 131:
        case 132:
        case 133:
            set_split_pointing_device_orientation(split_pointing_device_for_qsid(proto->qsid), (orientation_t)v);
            break;
        case 134:
        case 135:
            set_split_pointing_side_mode(split_pointing_side_for_qsid(proto->qsid), (pointing_mode_t)v);
            break;
        case 143:
            set_split_pointing_auto_mouse_layer(v);
            break;
        case 372:
        case 373: {
            split_pointing_side_t side = proto->qsid == 372 ? SPLIT_POINTING_SIDE_LEFT : SPLIT_POINTING_SIDE_RIGHT;
            if (v > 2) return -1;
            set_split_pointing_side_settings_module(side, v);
#ifdef PHENOM_LCD_ENABLE
            if (get_split_pointing_side_settings_module(side) != v) return -1;
#endif
            break;
        }
        case 324:
            set_split_pointing_auto_mouse_timeout_idx(v);
            break;
        case 325:
        case 326:
            set_split_pointing_side_encoder_interval_idx(split_pointing_side_for_qsid(proto->qsid), v);
            break;
        case 374:
            if (v < 1 || v > 127) return -1;
            set_split_pointing_auto_mouse_threshold(v);
            break;
        case 376:
        case 377:
            if (v >= 8) return -1;
            set_split_pointing_side_encoder_steps(split_pointing_side_for_qsid(proto->qsid), v + 1);
            break;
        default: return -1;
    }
#else
    switch (proto->qsid) {
        case 324: {
            if (v >= ARRAY_SIZE(modules_auto_mouse_timeout_ms)) {
                v = MODULES_AUTO_MOUSE_TIMEOUT_DEFAULT_IDX;
            }
#    ifdef POINTING_DEVICE_AUTO_MOUSE_ENABLE
            uint16_t timeout_ms = modules_auto_mouse_timeout_ms[v];
            if (qmk_settings_set(32, &timeout_ms, sizeof(timeout_ms)) < 0) {
                return -1;
            }
#    endif
            break;
        }
        case 325:
            set_pointing_encoder_interval_idx(v);
            break;
#    ifdef EH_HPD_SIMPLE_AUTO_MOUSE_SETTINGS
        case 374:
            if (v < 1 || v > 127) return -1;
            set_hpd_auto_mouse_threshold(v);
            break;
#    endif
        case 129:
        case 130:
        case 131:
        case 132:
            set_split_pointing_device_orientation(split_pointing_device_for_qsid(proto->qsid), (orientation_t)v);
            break;
        case 135:
        case 143:
            set_pointing_mode((pointing_mode_t)v);
            break;
        default:
            return -1;
    }
#endif
    return 0;
}

#if defined(EH_QMK_SETTINGS_SIMPLE_TOUCHPAD) || defined(EH_QMK_SETTINGS_SIMPLE_TRACKBALL) || defined(EH_QMK_SETTINGS_SIMPLE_JOYSTICK)
#ifdef EH_QMK_SETTINGS_SIMPLE_TOUCHPAD
static const uint16_t simple_touchpad_cpi_table[] = {100, 200, 300, 400, 500, 600, 700, 800, 900, 1000};
#else
static const uint16_t simple_trackball_cpi_table[] = {200, 400, 600, 800, 1000, 1200, 1400, 1600, 1800, 2000, 2200, 2400, 2600, 2800, 3000, 3200};
#endif

__attribute__((unused)) static int simple_touchpad_dpi_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t  value = 0;
    uint16_t cpi   = get_cpi();
    (void)proto;
#ifdef EH_QMK_SETTINGS_SIMPLE_TOUCHPAD
    const uint16_t *cpi_table = simple_touchpad_cpi_table;
    const uint8_t cpi_table_size = ARRAY_SIZE(simple_touchpad_cpi_table);
#else
    const uint16_t *cpi_table = simple_trackball_cpi_table;
    const uint8_t cpi_table_size = ARRAY_SIZE(simple_trackball_cpi_table);
#endif
    for (uint8_t i = 0; i < cpi_table_size; ++i) {
        if (cpi_table[i] == cpi) {
            value = i;
            break;
        }
    }
    if (maxsz < sizeof(value)) return -1;
    memcpy(setting, &value, sizeof(value));
    return 0;
}

__attribute__((unused)) static int simple_touchpad_dpi_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t value;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
#ifdef EH_QMK_SETTINGS_SIMPLE_TOUCHPAD
    const uint16_t *cpi_table = simple_touchpad_cpi_table;
    const uint8_t cpi_table_size = ARRAY_SIZE(simple_touchpad_cpi_table);
#else
    const uint16_t *cpi_table = simple_trackball_cpi_table;
    const uint8_t cpi_table_size = ARRAY_SIZE(simple_trackball_cpi_table);
#endif
    if (value >= cpi_table_size) {
        value = cpi_table_size - 1;
    }
    set_cpi(cpi_table[value]);
    return 0;
}

static int simple_touchpad_sens_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t value;
    switch (proto->qsid) {
        case 121: value = get_sniper_sens(); break;
        case 122: value = get_scroll_sens(); break;
        case 123: value = get_text_sens(); break;
        default: return -1;
    }
    if (maxsz < sizeof(value)) return -1;
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int simple_touchpad_sens_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t value;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    switch (proto->qsid) {
        case 121: set_sniper_sens(value); break;
        case 122: set_scroll_sens(value); break;
        case 123: set_text_sens(value); break;
        default: return -1;
    }
    return 0;
}

static int simple_touchpad_flags_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t value = 0;
    (void)proto;
    value |= get_invert_scroll() ? (1 << 0) : 0;
    value |= get_acceleration() ? (1 << 1) : 0;
    value |= get_sticky_mode() ? (1 << 2) : 0;
    value |= get_invert_text() ? (1 << 3) : 0;
    value |= get_invert_scroll_h() ? (1 << 4) : 0;
    value |= get_invert_text_h() ? (1 << 5) : 0;
    if (maxsz < sizeof(value)) return -1;
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int simple_touchpad_flags_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t value;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    set_invert_scroll(value & (1 << 0));
    set_acceleration(value & (1 << 1));
    set_sticky_mode(value & (1 << 2));
    set_invert_text(value & (1 << 3));
    set_invert_scroll_h(value & (1 << 4));
    set_invert_text_h(value & (1 << 5));
    return 0;
}

static int simple_touchpad_auto_layer_enable_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    bool value = get_split_pointing_auto_mouse_enable();
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int simple_touchpad_auto_layer_enable_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    bool value;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    set_split_pointing_auto_mouse_enable(value);
    return 0;
}

static int simple_touchpad_auto_layer_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t value = get_split_pointing_auto_mouse_layer();
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int simple_touchpad_auto_layer_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t value;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    set_split_pointing_auto_mouse_layer(value);
    return 0;
}
#endif

#ifdef EH_QMK_SETTINGS_SIMPLE_JOYSTICK
static int simple_joystick_speed_max_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t value = get_settings_pointing().sens[POINTING_MODE_NORMAL] ? get_settings_pointing().sens[POINTING_MODE_NORMAL] : ANALOG_JOYSTICK_SPEED_MAX;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int simple_joystick_speed_max_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t value;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    if (value < 1) value = 1;
    kb_settings_pointing_t config = get_settings_pointing();
    config.sens[POINTING_MODE_NORMAL] = value;
    kb_settings_pointing_update(config);
    maxCursorSpeed = value;
    return 0;
}

static int simple_joystick_regulator_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t value = (get_settings_pointing().dpi >= 101 && get_settings_pointing().dpi <= 150) ? (uint8_t)(get_settings_pointing().dpi - 100) : ANALOG_JOYSTICK_SPEED_REGULATOR;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int simple_joystick_regulator_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t value;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    if (value < 1) value = 1;
    kb_settings_pointing_t config = get_settings_pointing();
    config.dpi = (uint16_t)(100 + value);
    kb_settings_pointing_update(config);
    speedRegulator = value;
    return 0;
}

static int simple_joystick_mode_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t value = get_settings_pointing().mode == POINTING_MODE_TEXT ? 1 : 0;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int simple_joystick_mode_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t value;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    kb_settings_pointing_t config = get_settings_pointing();
    config.mode = value == 1 ? POINTING_MODE_TEXT : POINTING_MODE_NORMAL;
    set_settings_pointing(config);
    return 0;
}

#endif

#if !defined(EH_QMK_SETTINGS_DISABLE_LAYER_LEDS) && !defined(KEYBOARD_ergohaven_sm62)
static int leds_color_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t layer = (uint8_t)(proto->qsid - 300);
    uint8_t value;
    if (layer >= EH_RGB_LAYER_COUNT || maxsz < sizeof(value)) return -1;
    value = get_layer_rgb_color(layer);
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int leds_color_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t layer = (uint8_t)(proto->qsid - 300);
    uint8_t value;
    if (layer >= EH_RGB_LAYER_COUNT || maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    set_layer_rgb_color(layer, value);
    return 0;
}

static int leds_brightness_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint16_t value = get_led_rgb_brightness();
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int leds_brightness_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint16_t value;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    if (value > 255) value = 255;
    set_led_rgb_brightness((uint8_t)value);
    return 0;
}

static int leds_timeout_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    static const uint8_t timeout_variants[] = {0, 1, 2, 5, 10, 15, 30, 60};
    uint8_t              minutes            = get_led_rgb_timeout_mins();
    uint8_t              value              = 4; // 10 min
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    for (uint8_t i = 0; i < sizeof(timeout_variants); ++i) {
        if (timeout_variants[i] == minutes) {
            value = i;
            break;
        }
    }
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int leds_timeout_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    static const uint8_t timeout_variants[] = {0, 1, 2, 5, 10, 15, 30, 60};
    uint8_t              value;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    if (value < sizeof(timeout_variants)) {
        set_led_rgb_timeout_mins(timeout_variants[value]);
    } else {
        set_led_rgb_timeout_mins(value);
    }
    return 0;
}

#endif

static int lcd_brightness_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t value = get_lcd_brightness();
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int lcd_brightness_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t value;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    set_lcd_brightness(value);
    return 0;
}

static int lcd_timeout_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    static const uint8_t timeout_variants[] = {0, 1, 2, 5, 10, 15, 30, 60};
    uint8_t              minutes            = get_lcd_timeout_mins();
    uint8_t              value              = 4; // 10 min
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    for (uint8_t i = 0; i < sizeof(timeout_variants); ++i) {
        if (timeout_variants[i] == minutes) {
            value = i;
            break;
        }
    }
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int lcd_timeout_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    static const uint8_t timeout_variants[] = {0, 1, 2, 5, 10, 15, 30, 60};
    uint8_t              value;
    (void)proto;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
#if defined(KEYBOARD_ergohaven_sm62)
    if (value >= sizeof(timeout_variants)) return -1;
#endif
    if (value < sizeof(timeout_variants)) {
        set_lcd_timeout_mins(timeout_variants[value]);
    } else {
        set_lcd_timeout_mins(value);
    }
    return 0;
}

#ifdef EH_DISPLAY_COLOR_SETTINGS
static int display_accent_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t value;
    if (maxsz < sizeof(value)) return -1;
    switch (proto->qsid) {
        case 320:
            value = get_display_accent_red();
            break;
        case 321:
            value = get_display_accent_green();
            break;
        case 322:
            value = get_display_accent_blue();
            break;
        default:
            return -1;
    }
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int display_accent_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t value;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    switch (proto->qsid) {
        case 320:
            set_display_accent_red(value);
            break;
        case 321:
            set_display_accent_green(value);
            break;
        case 322:
            set_display_accent_blue(value);
            break;
        default:
            return -1;
    }
    return 0;
}

static int display_background_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t value;
    if (maxsz < sizeof(value)) return -1;
    switch (proto->qsid) {
        case 330:
            value = get_display_background_red();
            break;
        case 331:
            value = get_display_background_green();
            break;
        case 332:
            value = get_display_background_blue();
            break;
        default:
            return -1;
    }
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int display_background_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t value;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    switch (proto->qsid) {
        case 330:
            set_display_background_red(value);
            break;
        case 331:
            set_display_background_green(value);
            break;
        case 332:
            set_display_background_blue(value);
            break;
        default:
            return -1;
    }
    return 0;
}

static int display_button_style_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    (void)proto;
    uint8_t value = get_display_button_style();
    if (maxsz < sizeof(value)) return -1;
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int display_button_style_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    (void)proto;
    uint8_t value;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    if (value > 32) return -1;
    set_display_button_style(value);
    return 0;
}

static int clock_color_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t value;
    if (maxsz < sizeof(value)) return -1;
    switch (proto->qsid) {
        case 333:
            value = get_clock_text_red();
            break;
        case 334:
            value = get_clock_text_green();
            break;
        case 335:
            value = get_clock_text_blue();
            break;
        case 336:
            value = get_clock_background_red();
            break;
        case 337:
            value = get_clock_background_green();
            break;
        case 338:
            value = get_clock_background_blue();
            break;
        case 344:
            value = get_clock_info_red();
            break;
        case 345:
            value = get_clock_info_green();
            break;
        case 346:
            value = get_clock_info_blue();
            break;
        case 347:
            value = get_clock_background_dim();
            break;
        case 348:
            value = get_clock_visible();
            break;
        case 349:
            value = get_clock_opacity();
            break;
        case 350:
            value = get_clock_info_visible();
            break;
        case 351:
            value = get_clock_info_opacity();
            break;
        case 352:
            value = get_clock_modifiers_visible();
            break;
        case 353:
            value = get_clock_modifiers_red();
            break;
        case 354:
            value = get_clock_modifiers_green();
            break;
        case 355:
            value = get_clock_modifiers_blue();
            break;
        case 356:
            value = get_clock_modifiers_opacity();
            break;
        default:
            return -1;
    }
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int clock_color_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t value;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    switch (proto->qsid) {
        case 333:
            set_clock_text_red(value);
            break;
        case 334:
            set_clock_text_green(value);
            break;
        case 335:
            set_clock_text_blue(value);
            break;
        case 336:
            set_clock_background_red(value);
            break;
        case 337:
            set_clock_background_green(value);
            break;
        case 338:
            set_clock_background_blue(value);
            break;
        case 344:
            set_clock_info_red(value);
            break;
        case 345:
            set_clock_info_green(value);
            break;
        case 346:
            set_clock_info_blue(value);
            break;
        case 347:
            if (value > 100) return -1;
            set_clock_background_dim(value);
            break;
        case 348:
            if (value > 1) return -1;
            set_clock_visible(value != 0);
            break;
        case 349:
            if (value > 100) return -1;
            set_clock_opacity(value);
            break;
        case 350:
            if (value > 1) return -1;
            set_clock_info_visible(value != 0);
            break;
        case 351:
            if (value > 100) return -1;
            set_clock_info_opacity(value);
            break;
        case 352:
            if (value > 1) return -1;
            set_clock_modifiers_visible(value != 0);
            break;
        case 353:
            set_clock_modifiers_red(value);
            break;
        case 354:
            set_clock_modifiers_green(value);
            break;
        case 355:
            set_clock_modifiers_blue(value);
            break;
        case 356:
            if (value > 100) return -1;
            set_clock_modifiers_opacity(value);
            break;
        default:
            return -1;
    }
    return 0;
}

static int clock_option_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    uint8_t value;
    if (maxsz < sizeof(value)) return -1;
    switch (proto->qsid) {
        case 339:
            value = get_clock_style();
            break;
        case 340:
            value = get_clock_size();
            break;
        case 341:
            value = get_clock_alignment();
            break;
        case 342:
            value = get_clock_delay_variant();
            break;
        case 343:
            value = get_clock_colon_blink();
            break;
        default:
            return -1;
    }
    memcpy(setting, &value, sizeof(value));
    return 0;
}

static int clock_option_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    uint8_t value;
    if (maxsz < sizeof(value)) return -1;
    memcpy(&value, setting, sizeof(value));
    switch (proto->qsid) {
        case 339:
            set_clock_style(value);
            break;
        case 340:
            set_clock_size(value);
            break;
        case 341:
            set_clock_alignment(value);
            break;
        case 342:
            set_clock_delay_variant(value);
            break;
        case 343:
            if (value > 1) return -1;
            set_clock_colon_blink(value != 0);
            break;
        default:
            return -1;
    }
    return 0;
}
#endif

#ifdef EH_DATE_SETTINGS_ENABLE
static int date_option_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    if (maxsz < 1) return -1;
    *(uint8_t *)setting = eh_date_get(proto->qsid - 357); return 0;
}
static int date_option_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    if (maxsz < 1 || !eh_date_set(proto->qsid - 357, *(const uint8_t *)setting)) return -1;
    display_apply_clock_settings(); display_apply_brightness(); return 0;
}
#endif

#ifdef EH_ENCODER_SETTINGS
static int encoders_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    if (maxsz < sizeof(uint8_t)) return -1;
    *(uint8_t *)setting = eh_encoder_setting_get(proto->qsid == 332);
    return 0;
}

static int encoders_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    if (maxsz < sizeof(uint8_t)) return -1;
    return eh_encoder_setting_set(proto->qsid == 332, *(const uint8_t *)setting) ? 0 : -1;
}
#endif

#ifdef PHENOM_LCD_ENABLE
static int phenom_module_option_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    if (maxsz < 1 || proto->qsid < 442 || proto->qsid > 447) return -1;
    return phenom_module_get(proto->qsid - 440, setting) ? 0 : -1;
}
static int phenom_module_option_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    if (maxsz < 1 || !setting || proto->qsid < 442 || proto->qsid > 447) return -1;
    uint8_t value = *(const uint8_t *)setting;
    if (proto->qsid <= 443 && value <= 100) {
        // A final SET supersedes the preview even if flash verification fails.
        (void)phenom_lcd_brightness_preview(proto->qsid - 442, PHENOM_BRIGHTNESS_PREVIEW_CANCEL);
    }
    return phenom_module_set(proto->qsid - 440, value) ? 0 : -1;
}
// The query advertises these transport-only QSIDs, not user settings in Vial JSON.
static int phenom_preview_option_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    (void)proto; (void)setting; (void)maxsz;
    return -1;
}
static int phenom_preview_option_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    if (!setting || !maxsz || proto->qsid < 470 || proto->qsid > 471) return -1;
    const uint8_t *bytes = setting;
    for (size_t i = 1; i < maxsz; ++i) if (bytes[i]) return -1;
    return phenom_lcd_brightness_preview(proto->qsid - 470, bytes[0]) ? 0 : -1;
}
static int phenom_display_option_get(const qmk_settings_proto_t *proto, void *setting, size_t maxsz) {
    return phenom_display_get(proto->qsid, setting, maxsz) ? 0 : -1;
}
static int phenom_display_option_set(const qmk_settings_proto_t *proto, const void *setting, size_t maxsz) {
    return phenom_display_set(proto->qsid, setting, maxsz) ? 0 : -1;
}
#endif
qmk_settings_proto_t kb_protos[KB_SETTINGS_NPROTOS] PROGMEM = {
    // clang-format off
    DECLARE_SETTING(100, ruen_toggle_get, ruen_toggle_set),
    DECLARE_SETTING(101, ruen_macos_get, ruen_macos_set),
    DECLARE_SETTING(102, unicode_get, unicode_set),
#ifdef EH_UNIVERSAL_SYMBOLS
    DECLARE_SETTING(103, ruen_geometry_get, ruen_geometry_set),
#endif
#if defined(EH_KEYBOARD_SPLIT_POINTING_V2)
    DECLARE_SETTING(120, modules_dpi_select_get, modules_dpi_select_set),
    DECLARE_SETTING(121, modules_dpi_select_get, modules_dpi_select_set),
    DECLARE_SETTING(122, modules_dpi_select_get, modules_dpi_select_set),
    DECLARE_SETTING(123, modules_dpi_select_get, modules_dpi_select_set),
#else
#    if defined(EH_QMK_SETTINGS_SIMPLE_TOUCHPAD) || defined(EH_QMK_SETTINGS_SIMPLE_TRACKBALL)
    DECLARE_SETTING(120, simple_touchpad_dpi_get, simple_touchpad_dpi_set),
    DECLARE_SETTING(121, simple_touchpad_sens_get, simple_touchpad_sens_set),
    DECLARE_SETTING(122, simple_touchpad_sens_get, simple_touchpad_sens_set),
    DECLARE_SETTING(123, simple_touchpad_sens_get, simple_touchpad_sens_set),
#    elif defined(EH_QMK_SETTINGS_SIMPLE_JOYSTICK)
    DECLARE_SETTING(121, simple_touchpad_sens_get, simple_touchpad_sens_set),
    DECLARE_SETTING(122, simple_touchpad_sens_get, simple_touchpad_sens_set),
    DECLARE_SETTING(123, simple_touchpad_sens_get, simple_touchpad_sens_set),
#    else
    DECLARE_SETTING(120, modules_trackball_dpi_get, modules_trackball_dpi_set),
    DECLARE_SETTING(121, modules_trackball_dpi_get, modules_trackball_dpi_set),
    DECLARE_SETTING(122, modules_trackball_dpi_get, modules_trackball_dpi_set),
    DECLARE_SETTING(123, modules_trackball_dpi_get, modules_trackball_dpi_set),
#    endif
#endif
#if defined(EH_KEYBOARD_SPLIT_POINTING_V2)
    DECLARE_SETTING(124, modules_sens_get, modules_sens_set),
    DECLARE_SETTING(125, modules_sens_get, modules_sens_set),
    DECLARE_SETTING(126, modules_sens_get, modules_sens_set),
    DECLARE_SETTING(127, modules_sens_get, modules_sens_set),
    DECLARE_SETTING(128, modules_sens_get, modules_sens_set),
    DECLARE_SETTING(129, modules_sens_get, modules_sens_set),
    DECLARE_SETTING(130, modules_select_get, modules_select_set),
    DECLARE_SETTING(131, modules_select_get, modules_select_set),
    DECLARE_SETTING(132, modules_select_get, modules_select_set),
    DECLARE_SETTING(133, modules_select_get, modules_select_set),
    DECLARE_SETTING(134, modules_select_get, modules_select_set),
    DECLARE_SETTING(135, modules_select_get, modules_select_set),
    DECLARE_SETTING(136, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(137, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(138, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(139, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(140, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(141, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(142, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(143, modules_select_get, modules_select_set),
    DECLARE_SETTING(144, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(145, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(146, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(147, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(148, modules_bool_get, modules_bool_set),
#    ifdef EH_SPLIT_POINTING_INVERT_AXES
    DECLARE_SETTING(149, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(150, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(151, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(152, modules_bool_get, modules_bool_set),
#    endif
#else
#    if defined(EH_QMK_SETTINGS_SIMPLE_TOUCHPAD) || defined(EH_QMK_SETTINGS_SIMPLE_TRACKBALL) || defined(EH_QMK_SETTINGS_SIMPLE_JOYSTICK)
    DECLARE_SETTING(124, simple_touchpad_flags_get, simple_touchpad_flags_set),
    DECLARE_SETTING(125, modules_sens_get, modules_sens_set),
    DECLARE_SETTING(126, modules_sens_get, modules_sens_set),
#    else
    DECLARE_SETTING(124, modules_sens_get, modules_sens_set),
    DECLARE_SETTING(125, modules_sens_get, modules_sens_set),
    DECLARE_SETTING(126, modules_sens_get, modules_sens_set),
#    endif
    DECLARE_SETTING(127, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(128, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(129, modules_select_get, modules_select_set),
    DECLARE_SETTING(130, modules_select_get, modules_select_set),
    DECLARE_SETTING(131, modules_select_get, modules_select_set),
    DECLARE_SETTING(132, modules_select_get, modules_select_set),
    DECLARE_SETTING(133, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(134, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(135, modules_select_get, modules_select_set),
    DECLARE_SETTING(136, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(137, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(138, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(139, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(140, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(141, modules_bool_get, modules_bool_set),
#    if defined(EH_QMK_SETTINGS_SIMPLE_TOUCHPAD) || defined(EH_QMK_SETTINGS_SIMPLE_TRACKBALL) || defined(EH_QMK_SETTINGS_SIMPLE_JOYSTICK)
    DECLARE_SETTING(142, simple_touchpad_auto_layer_enable_get, simple_touchpad_auto_layer_enable_set),
    DECLARE_SETTING(143, simple_touchpad_auto_layer_get, simple_touchpad_auto_layer_set),
#        if defined(EH_QMK_SETTINGS_SIMPLE_JOYSTICK)
    DECLARE_SETTING(144, simple_joystick_speed_max_get, simple_joystick_speed_max_set),
    DECLARE_SETTING(145, simple_joystick_regulator_get, simple_joystick_regulator_set),
    DECLARE_SETTING(146, simple_joystick_mode_get, simple_joystick_mode_set),
#        endif
#    else
    DECLARE_SETTING(142, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(143, modules_select_get, modules_select_set),
#    endif
#endif
    DECLARE_SETTING(200, layer_name_get, layer_name_set),
    DECLARE_SETTING(201, layer_name_get, layer_name_set),
    DECLARE_SETTING(202, layer_name_get, layer_name_set),
    DECLARE_SETTING(203, layer_name_get, layer_name_set),
    DECLARE_SETTING(204, layer_name_get, layer_name_set),
    DECLARE_SETTING(205, layer_name_get, layer_name_set),
    DECLARE_SETTING(206, layer_name_get, layer_name_set),
    DECLARE_SETTING(207, layer_name_get, layer_name_set),
    DECLARE_SETTING(208, layer_name_get, layer_name_set),
    DECLARE_SETTING(209, layer_name_get, layer_name_set),
    DECLARE_SETTING(210, layer_name_get, layer_name_set),
    DECLARE_SETTING(211, layer_name_get, layer_name_set),
    DECLARE_SETTING(212, layer_name_get, layer_name_set),
    DECLARE_SETTING(213, layer_name_get, layer_name_set),
    DECLARE_SETTING(214, layer_name_get, layer_name_set),
    DECLARE_SETTING(215, layer_name_get, layer_name_set),
#if defined(KEYBOARD_ergohaven_sm62)
    DECLARE_SETTING(230, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(231, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(232, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(233, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(234, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(235, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(236, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(237, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(238, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(239, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(240, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(241, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(242, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(243, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(244, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(245, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(246, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(247, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(248, sm62_setting_get, sm62_setting_set),
    DECLARE_SETTING(249, sm62_setting_get, sm62_setting_set),
#endif
#if !defined(EH_QMK_SETTINGS_DISABLE_LAYER_LEDS) && !defined(KEYBOARD_ergohaven_sm62)
    DECLARE_SETTING(300, leds_color_get, leds_color_set),
    DECLARE_SETTING(301, leds_color_get, leds_color_set),
    DECLARE_SETTING(302, leds_color_get, leds_color_set),
    DECLARE_SETTING(303, leds_color_get, leds_color_set),
    DECLARE_SETTING(304, leds_color_get, leds_color_set),
    DECLARE_SETTING(305, leds_color_get, leds_color_set),
    DECLARE_SETTING(306, leds_color_get, leds_color_set),
    DECLARE_SETTING(307, leds_color_get, leds_color_set),
    DECLARE_SETTING(308, leds_color_get, leds_color_set),
    DECLARE_SETTING(309, leds_color_get, leds_color_set),
    DECLARE_SETTING(310, leds_color_get, leds_color_set),
    DECLARE_SETTING(311, leds_color_get, leds_color_set),
    DECLARE_SETTING(312, leds_color_get, leds_color_set),
    DECLARE_SETTING(313, leds_color_get, leds_color_set),
    DECLARE_SETTING(314, leds_color_get, leds_color_set),
    DECLARE_SETTING(315, leds_color_get, leds_color_set),
    DECLARE_SETTING(316, leds_brightness_get, leds_brightness_set),
    DECLARE_SETTING(317, leds_timeout_get, leds_timeout_set),
#endif
    DECLARE_SETTING(318, lcd_brightness_get, lcd_brightness_set),
    DECLARE_SETTING(319, lcd_timeout_get, lcd_timeout_set),
#ifdef EH_DISPLAY_COLOR_SETTINGS
    DECLARE_SETTING(320, display_accent_get, display_accent_set),
    DECLARE_SETTING(321, display_accent_get, display_accent_set),
    DECLARE_SETTING(322, display_accent_get, display_accent_set),
    DECLARE_SETTING(323, display_button_style_get, display_button_style_set),
    DECLARE_SETTING(330, display_background_get, display_background_set),
    DECLARE_SETTING(331, display_background_get, display_background_set),
    DECLARE_SETTING(332, display_background_get, display_background_set),
    DECLARE_SETTING(333, clock_color_get, clock_color_set),
    DECLARE_SETTING(334, clock_color_get, clock_color_set),
    DECLARE_SETTING(335, clock_color_get, clock_color_set),
    DECLARE_SETTING(336, clock_color_get, clock_color_set),
    DECLARE_SETTING(337, clock_color_get, clock_color_set),
    DECLARE_SETTING(338, clock_color_get, clock_color_set),
    DECLARE_SETTING(339, clock_option_get, clock_option_set),
    DECLARE_SETTING(340, clock_option_get, clock_option_set),
    DECLARE_SETTING(341, clock_option_get, clock_option_set),
    DECLARE_SETTING(342, clock_option_get, clock_option_set),
    DECLARE_SETTING(343, clock_option_get, clock_option_set),
    DECLARE_SETTING(344, clock_color_get, clock_color_set),
    DECLARE_SETTING(345, clock_color_get, clock_color_set),
    DECLARE_SETTING(346, clock_color_get, clock_color_set),
    DECLARE_SETTING(347, clock_color_get, clock_color_set),
    DECLARE_SETTING(348, clock_color_get, clock_color_set),
    DECLARE_SETTING(349, clock_color_get, clock_color_set),
    DECLARE_SETTING(350, clock_color_get, clock_color_set),
    DECLARE_SETTING(351, clock_color_get, clock_color_set),
    DECLARE_SETTING(352, clock_color_get, clock_color_set),
    DECLARE_SETTING(353, clock_color_get, clock_color_set),
    DECLARE_SETTING(354, clock_color_get, clock_color_set),
    DECLARE_SETTING(355, clock_color_get, clock_color_set),
    DECLARE_SETTING(356, clock_color_get, clock_color_set),
#ifdef EH_DATE_SETTINGS_ENABLE
    DECLARE_SETTING(357, date_option_get, date_option_set),
    DECLARE_SETTING(358, date_option_get, date_option_set),
    DECLARE_SETTING(359, date_option_get, date_option_set),
    DECLARE_SETTING(360, date_option_get, date_option_set),
    DECLARE_SETTING(361, date_option_get, date_option_set),
    DECLARE_SETTING(362, date_option_get, date_option_set),
    DECLARE_SETTING(363, date_option_get, date_option_set),
    DECLARE_SETTING(364, date_option_get, date_option_set),
    DECLARE_SETTING(365, date_option_get, date_option_set),
    DECLARE_SETTING(366, date_option_get, date_option_set),
    DECLARE_SETTING(367, date_option_get, date_option_set),
    DECLARE_SETTING(368, date_option_get, date_option_set),
    DECLARE_SETTING(369, date_option_get, date_option_set),
    DECLARE_SETTING(370, date_option_get, date_option_set),
    DECLARE_SETTING(371, date_option_get, date_option_set),

#endif
#endif
#if defined(EH_KEYBOARD_SPLIT_POINTING_V2)
    DECLARE_SETTING(372, modules_select_get, modules_select_set),
    DECLARE_SETTING(373, modules_select_get, modules_select_set),
    DECLARE_SETTING(324, modules_select_get, modules_select_set),
    DECLARE_SETTING(325, modules_select_get, modules_select_set),
    DECLARE_SETTING(326, modules_select_get, modules_select_set),
    DECLARE_SETTING(327, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(328, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(374, modules_select_get, modules_select_set),
    DECLARE_SETTING(375, modules_bool_get, modules_bool_set),
    DECLARE_SETTING(376, modules_select_get, modules_select_set),
    DECLARE_SETTING(377, modules_select_get, modules_select_set),
#else
#    ifdef POINTING_DEVICE_AUTO_MOUSE_ENABLE
    DECLARE_SETTING(324, modules_select_get, modules_select_set),
#    endif
#    if defined(EH_ENCODER_INTERVAL_SETTINGS) && !defined(EH_ENCODER_SETTINGS)
    DECLARE_SETTING(325, modules_select_get, modules_select_set),
#    endif
#    ifdef EH_ENCODER_SETTINGS
    DECLARE_SETTING(325, encoders_get, encoders_set),
    DECLARE_SETTING(332, encoders_get, encoders_set),
#    endif
#    ifdef POINTING_DEVICE_DRIVER_azoteq_iqs5xx
    DECLARE_SETTING(327, modules_bool_get, modules_bool_set),
#    endif
#    ifdef EH_HPD_SIMPLE_AUTO_MOUSE_SETTINGS
    DECLARE_SETTING(374, modules_select_get, modules_select_set),
    DECLARE_SETTING(375, modules_bool_get, modules_bool_set),
#    endif
#endif
    /* Query pagination advances by maximum QSID; keep new IDs after legacy entries. */
#ifdef PHENOM_LCD_ENABLE
    DECLARE_SETTING(442, phenom_module_option_get, phenom_module_option_set),
    DECLARE_SETTING(443, phenom_module_option_get, phenom_module_option_set),
    DECLARE_SETTING(444, phenom_module_option_get, phenom_module_option_set),
    DECLARE_SETTING(445, phenom_module_option_get, phenom_module_option_set),
    DECLARE_SETTING(446, phenom_module_option_get, phenom_module_option_set),
    DECLARE_SETTING(447, phenom_module_option_get, phenom_module_option_set),
    DECLARE_SETTING(450, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(451, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(452, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(453, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(454, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(455, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(456, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(457, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(458, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(459, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(460, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(461, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(462, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(463, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(464, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(465, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(466, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(467, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(468, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(469, phenom_display_option_get, phenom_display_option_set),
    DECLARE_SETTING(470, phenom_preview_option_get, phenom_preview_option_set),
    DECLARE_SETTING(471, phenom_preview_option_get, phenom_preview_option_set),
#endif
    // clang-format on
};
