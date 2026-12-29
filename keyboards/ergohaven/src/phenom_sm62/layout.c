// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later

// SM62 focused 3x3 renderer, with Phenom geometry and QMK keymap input.
#include "modes.h"
#include "keycodes.h"
#include "src/display/eh_symbols.h"

LV_FONT_DECLARE(eh_font_iosevka_28);
LV_FONT_DECLARE(sm62_font_zen_medium_16);
LV_FONT_DECLARE(sm62_font_zen_medium_17);
LV_FONT_DECLARE(eh_font_iosevka_18);
LV_FONT_DECLARE(sm62_font_zen_medium_20);
LV_FONT_DECLARE(sm62_font_zen_medium_28);

#include "src/display/split_display_palette.h"

#define KEYMAP_BG          (split_display_palette()->background)
#define KEYMAP_KEY_BG      KEYMAP_BG
#define KEYMAP_BORDER      KEYMAP_TEXT
#define KEYMAP_TEXT        (split_display_palette()->subdued)
#define KEYMAP_ACTIVE_BG   (split_display_palette()->accent)
#define KEYMAP_ACTIVE_TEXT KEYMAP_BG
#define KEYMAP_RELEASE_BG  KEYMAP_ACTIVE_BG

#define KEYMAP_RELEASE_FADE_MS  50U
/* Preserve the existing view lease independently of the shorter color fade. */
#define KEYMAP_RELEASE_VIEW_MS  96U
/* Shipping SM62 FAST_RETURN tail, separate from the 50 ms color fade. */
#define KEYMAP_POST_FADE_HOLD_MS 70U
#define KEYMAP_FADE_FRAME_MS    12U
#define KEYMAP_GRID_LINE_SIZE    2
#define KEYMAP_GRID_NODE_SIZE    20
#define KEYMAP_GRID_FILLET_RADIUS 9
#define KEYMAP_ACTIVE_SIZE       69
#define KEYMAP_ACTIVE_RADIUS      7

typedef enum {
    KEY_VISUAL_REST,
    KEY_VISUAL_PRESSED,
    KEY_VISUAL_RELEASED,
} key_visual_state_t;

typedef struct {
    lv_obj_t *box;
    lv_obj_t *primary;
    lv_obj_t *secondary;
    lv_obj_t *shifted;
    char primary_text[64];
} key_widgets_t;

static lv_obj_t *screen_keymap;
static key_widgets_t keys[9];
static lv_obj_t *vertical_grid_lines[12];
static lv_obj_t *horizontal_grid_lines[12];
static lv_obj_t *grid_junctions[4];
static bool old_pressed[5][7];
static bool released_fading[5][7];
static uint32_t released_at[5][7];
static uint8_t rendered_row[9];
static uint8_t rendered_col[9];
static uint8_t rendered_state[9];
static uint8_t rendered_mix[9];
static uint8_t first_row;
static uint8_t first_visual_col;
static bool focus_initialized;
static uint8_t previous_layer = 0xFF;
static bool previous_side_left;
static bool force_refresh;
static uint8_t previous_cyrillic_enabled = 0xFF;
static uint32_t fade_frame_timer;
static bool pending_matrix_change;
static bool focus_next_press_after_layer_change;
static bool recent_press_valid;
static uint8_t recent_press_row, recent_press_col;
static struct {
    bool pending, released, left;
    uint8_t row, col;
    uint32_t released_at;
} captured_press;
static uint8_t visual_col_from_matrix(bool left, uint8_t matrix_col);
static uint8_t visual_row_from_matrix(bool left, uint8_t matrix_row, uint8_t matrix_col);


static lv_obj_t *make_label(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t width, lv_coord_t height, const lv_font_t *font, lv_text_align_t align) {
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_size(label, width, height);
    lv_obj_set_style_pad_all(label, 0, 0);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(KEYMAP_TEXT), 0);
    lv_obj_set_style_text_align(label, align, 0);
    lv_obj_set_style_text_letter_space(label, 0, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_label_set_text_static(label, "");
    return label;
}

static key_widgets_t make_key(lv_obj_t *parent, lv_coord_t x, lv_coord_t y) {
    key_widgets_t widget = {0};
    widget.box = lv_obj_create(parent);
    lv_obj_set_pos(widget.box, x, y);
    /* The reference leaves a small gap between the reactive fill and grid. */
    lv_obj_set_size(widget.box, KEYMAP_ACTIVE_SIZE, KEYMAP_ACTIVE_SIZE);
    lv_obj_set_style_radius(widget.box, KEYMAP_ACTIVE_RADIUS, 0);
    lv_obj_set_style_pad_all(widget.box, 0, 0);
    lv_obj_set_style_border_width(widget.box, 0, 0);
    lv_obj_set_style_bg_color(widget.box, lv_color_hex(KEYMAP_KEY_BG), 0);
    lv_obj_set_style_bg_opa(widget.box, LV_OPA_COVER, 0);
    lv_obj_clear_flag(widget.box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_shadow_width(widget.box, 0, 0);
    lv_obj_set_style_shadow_spread(widget.box, 0, 0);
    lv_obj_set_style_shadow_color(widget.box, lv_color_hex(KEYMAP_ACTIVE_BG), 0);
    lv_obj_set_style_shadow_opa(widget.box, LV_OPA_TRANSP, 0);
    widget.primary = make_label(widget.box, 9, 4, 56, 34, &sm62_font_zen_medium_28, LV_TEXT_ALIGN_LEFT);
    widget.secondary = make_label(widget.box, 38, 40, 29, 25, &sm62_font_zen_medium_20, LV_TEXT_ALIGN_LEFT);
    widget.shifted = make_label(widget.box, 39, 5, 25, 25, &sm62_font_zen_medium_20, LV_TEXT_ALIGN_RIGHT);
    return widget;
}

static lv_obj_t *make_grid_line(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t width, lv_coord_t height) {
    lv_obj_t *line = lv_obj_create(parent);
    lv_obj_set_pos(line, x, y);
    lv_obj_set_size(line, width, height);
    lv_obj_set_style_radius(line, 1, 0);
    lv_obj_set_style_pad_all(line, 0, 0);
    lv_obj_set_style_border_width(line, 0, 0);
    lv_obj_set_style_bg_color(line, lv_color_hex(KEYMAP_BORDER), 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
    lv_obj_clear_flag(line, LV_OBJ_FLAG_SCROLLABLE);
    return line;
}

/*
 * A binary A4 mask avoids the isolated dim pixels produced by v14's
 * anti-aliased 0x5 nibbles. The 9 px grid fillet is concentric with the
 * active key's 7 px corner, preserving the same 2 px clearance around the
 * entire curve as along the flat edges.
 */
/*
 * A8 coverage is intentional here. The binary A4 mask used by v15 turned
 * the 9 px circles into visible diagonal chamfers on the ST7789. Four
 * sub-pixel samples per axis keep the edge circular, while every partial
 * pixel belongs to one continuous anti-aliased band (no isolated dots).
 */
static LV_ATTRIBUTE_MEM_ALIGN uint8_t grid_junction_alpha[KEYMAP_GRID_NODE_SIZE * KEYMAP_GRID_NODE_SIZE];
static LV_ATTRIBUTE_MEM_ALIGN uint8_t grid_junction_top_alpha[KEYMAP_GRID_NODE_SIZE * KEYMAP_GRID_NODE_SIZE];
static LV_ATTRIBUTE_MEM_ALIGN uint8_t grid_junction_no_bottom_left_alpha[KEYMAP_GRID_NODE_SIZE * KEYMAP_GRID_NODE_SIZE];
static LV_ATTRIBUTE_MEM_ALIGN uint8_t grid_junction_no_top_left_alpha[KEYMAP_GRID_NODE_SIZE * KEYMAP_GRID_NODE_SIZE];
static LV_ATTRIBUTE_MEM_ALIGN uint8_t grid_junction_top_right_alpha[KEYMAP_GRID_NODE_SIZE * KEYMAP_GRID_NODE_SIZE];
static bool grid_junction_alpha_ready;

static lv_img_dsc_t grid_junction_image;
static lv_img_dsc_t grid_junction_top_image;
static lv_img_dsc_t grid_junction_no_bottom_left_image;
static lv_img_dsc_t grid_junction_no_top_left_image;
static lv_img_dsc_t grid_junction_top_right_image;

static void init_grid_junction_alpha(void) {
    if (grid_junction_alpha_ready) return;

    memset(grid_junction_alpha, 0, sizeof(grid_junction_alpha));
    memset(grid_junction_top_alpha, 0, sizeof(grid_junction_top_alpha));
    memset(grid_junction_no_bottom_left_alpha, 0, sizeof(grid_junction_no_bottom_left_alpha));
    memset(grid_junction_no_top_left_alpha, 0, sizeof(grid_junction_no_top_left_alpha));
    memset(grid_junction_top_right_alpha, 0, sizeof(grid_junction_top_right_alpha));
    memset(&grid_junction_image, 0, sizeof(grid_junction_image));
    memset(&grid_junction_top_image, 0, sizeof(grid_junction_top_image));
    const uint8_t center_lo = KEYMAP_GRID_NODE_SIZE / 2U - 1U;
    const uint8_t center_hi = KEYMAP_GRID_NODE_SIZE / 2U;
    enum {
        GRID_AA_SAMPLES = 4,
        GRID_AA_SAMPLE_COUNT = GRID_AA_SAMPLES * GRID_AA_SAMPLES,
        GRID_AA_UNITS_PER_PIXEL = GRID_AA_SAMPLES * 2,
    };
    const int16_t radius_scaled = KEYMAP_GRID_FILLET_RADIUS * GRID_AA_UNITS_PER_PIXEL;
    const int32_t radius_sq = (int32_t)radius_scaled * radius_scaled;

    for (uint8_t y = 0; y < KEYMAP_GRID_NODE_SIZE; ++y) {
        for (uint8_t x = 0; x < KEYMAP_GRID_NODE_SIZE; ++x) {
            uint8_t coverage = 0;

            if (x == center_lo || x == center_hi || y == center_lo || y == center_hi) {
                coverage = GRID_AA_SAMPLE_COUNT;
            } else {
                const int16_t corner_x = x < center_lo ? GRID_AA_UNITS_PER_PIXEL / 2 :
                    KEYMAP_GRID_NODE_SIZE * GRID_AA_UNITS_PER_PIXEL - GRID_AA_UNITS_PER_PIXEL / 2;
                const int16_t corner_y = y < center_lo ? GRID_AA_UNITS_PER_PIXEL / 2 :
                    KEYMAP_GRID_NODE_SIZE * GRID_AA_UNITS_PER_PIXEL - GRID_AA_UNITS_PER_PIXEL / 2;

                for (uint8_t sy = 0; sy < GRID_AA_SAMPLES; ++sy) {
                    for (uint8_t sx = 0; sx < GRID_AA_SAMPLES; ++sx) {
                        const int16_t sample_x = (int16_t)x * GRID_AA_UNITS_PER_PIXEL + sx * 2U + 1U;
                        const int16_t sample_y = (int16_t)y * GRID_AA_UNITS_PER_PIXEL + sy * 2U + 1U;
                        const int16_t dx = sample_x - corner_x;
                        const int16_t dy = sample_y - corner_y;
                        if ((int32_t)dx * dx + (int32_t)dy * dy > radius_sq) {
                            ++coverage;
                        }
                    }
                }
            }

            /* Preserve the complete contour at T-junctions beside empty cells. */
            uint8_t alpha = (uint8_t)(((uint16_t)coverage * 255U + GRID_AA_SAMPLE_COUNT / 2U) /
                                      GRID_AA_SAMPLE_COUNT);
            uint16_t pixel = (uint16_t)y * KEYMAP_GRID_NODE_SIZE + x;
            grid_junction_alpha[pixel] = alpha;
            /* At a bottom T-junction only the two upper key corners exist.
             * Keep their fillets and the horizontal separator, but do not
             * draw a vertical tail into the empty row below. */
            grid_junction_top_alpha[pixel] = y <= center_hi ? alpha : 0;
            /* No arc in the empty lower-left cell. */
            grid_junction_no_bottom_left_alpha[pixel] =
                (x < center_lo && y > center_hi) ? 0 : alpha;
            /* Shifted PRINT leaves the upper-left cell empty. */
            grid_junction_no_top_left_alpha[pixel] =
                (x < center_lo && y < center_lo) ? 0 : alpha;
            /* The upper-right cell needs only its inner fillet. */
            grid_junction_top_right_alpha[pixel] =
                (x >= center_lo && y <= center_hi) ? alpha : 0;
        }
    }
    grid_junction_image.header.w = KEYMAP_GRID_NODE_SIZE;
    grid_junction_image.header.h = KEYMAP_GRID_NODE_SIZE;
    grid_junction_image.header.cf = LV_IMG_CF_ALPHA_8BIT;
    grid_junction_image.data_size = sizeof(grid_junction_alpha);
    grid_junction_image.data = grid_junction_alpha;
    grid_junction_top_image = grid_junction_image;
    grid_junction_top_image.data_size = sizeof(grid_junction_top_alpha);
    grid_junction_top_image.data = grid_junction_top_alpha;
    grid_junction_no_bottom_left_image = grid_junction_image;
    grid_junction_no_bottom_left_image.data = grid_junction_no_bottom_left_alpha;
    grid_junction_no_top_left_image = grid_junction_image;
    grid_junction_no_top_left_image.data = grid_junction_no_top_left_alpha;
    grid_junction_top_right_image = grid_junction_image;
    grid_junction_top_right_image.data = grid_junction_top_right_alpha;
    grid_junction_alpha_ready = true;
}

static lv_obj_t *make_grid_junction(lv_obj_t *parent, lv_coord_t x, lv_coord_t y) {
    init_grid_junction_alpha();
    lv_obj_t *junction = lv_img_create(parent);
    lv_obj_set_pos(junction, x, y);
    lv_img_set_src(junction, &grid_junction_image);
    lv_obj_set_style_img_recolor(junction, lv_color_hex(KEYMAP_BORDER), 0);
    lv_obj_set_style_img_recolor_opa(junction, LV_OPA_COVER, 0);
    lv_obj_clear_flag(junction, LV_OBJ_FLAG_SCROLLABLE);
    return junction;
}

// Grid columns are screen-space, not SM62 matrix indices.
static uint8_t matrix_col_from_visual(bool left, uint8_t col) { (void)left; return col; }
static uint8_t visual_col_from_matrix(bool left, uint8_t col) { (void)left; return col; }
static uint8_t visual_row_from_matrix(bool left, uint8_t row, uint8_t col) { (void)left; (void)col; return row; }
static uint8_t matrix_row_from_visual(bool left, uint8_t row, uint8_t col) { (void)left; (void)col; return row; }
static bool physical_key_exists(bool left, uint8_t row, uint8_t col) {
    uint8_t r,c;
    return phenom_sm62_position(left,row,col,&r,&c);
}
static bool visual_key_exists(bool left, uint8_t row, uint8_t col) {
    return physical_key_exists(left,row,col);
}
static const char *secondary_legend(uint16_t keycode) {
    // Russian ЙЦУКЕН based on the actual assigned US HID usage.
    static const char *const letters[] = {
        "Ф","И","С","В","У","А","П","Р","Ш","О","Л","Д","Ь",
        "Т","Щ","З","Й","К","Ы","Е","Г","М","Ц","Ч","Н","Я"
    };
    if (keycode >= KC_A && keycode <= KC_Z) return letters[keycode-KC_A];
    switch (keycode) {
        case KC_GRV: return "Ё"; case KC_LBRC: return "Х"; case KC_RBRC: return "Ъ";
        case KC_SCLN: return "Ж"; case KC_QUOT: return "Э"; case KC_COMM: return "Б";
        case KC_DOT: return "Ю"; default: return "";
    }
}

/* US HID Shift legends are independent of the host's language selection. */
static const char *shifted_legend(uint16_t keycode) {
    switch (keycode) {
        case KC_1: return "!";
        case KC_2: return "@";
        case KC_3: return "#";
        case KC_4: return "$";
        case KC_5: return "%";
        case KC_6: return "^";
        case KC_7: return "&";
        case KC_8: return "*";
        case KC_9: return "(";
        case KC_0: return ")";
        case KC_GRV: return "~";
        case KC_MINS: return "_";
        case KC_EQL: return "+";
        case KC_LBRC: return "{";
        case KC_RBRC: return "}";
        case KC_BSLS: return "|";
        case KC_SCLN: return ":";
        case KC_QUOT: return "\"";
        case KC_COMM: return "<";
        case KC_DOT: return ">";
        case KC_SLSH: return "?";
        default: return "";
    }
}

static uint8_t text_codepoints(const char *text) {
    uint8_t count = 0;
    while (*text) {
        if (((uint8_t)*text & 0xC0U) != 0x80U) ++count;
        ++text;
    }
    return count;
}

/* Entropy can assign many QMK families, including compound icon labels. A
 * private-use symbol needs Iosevka; Zen has only ordinary Latin/Cyrillic. */
static bool text_has_icon(const char *text) {
    while (*text) {
        if ((uint8_t)text[0] >= 0xEEU ||
            ((uint8_t)text[0] == 0xEFU && (uint8_t)text[1] >= 0x80U)) return true;
        ++text;
    }
    return false;
}

static bool keycode_is_layer_switch(uint16_t keycode) {
    return (keycode >= QK_LAYER_TAP && keycode <= QK_ONE_SHOT_LAYER_MAX) ||
           (keycode >= QK_LAYER_TAP_TOGGLE && keycode <= QK_PERSISTENT_DEF_LAYER_MAX);
}

static const char *display_keycode_text(uint16_t keycode, char *fallback) {
    switch (keycode) {
        case KC_QUOT: return "'";
        case KC_PSCR: return "PRINT";
        case KC_CAPS: return "CAPS";
        case KC_LSFT:
        case KC_RSFT: return "SHIFT";
        case KC_LCTL:
        case KC_RCTL: return "CTRL";
        case KC_LALT:
        case KC_RALT: return "ALT";
        case KC_LGUI:
        case KC_RGUI: return "WIN";
        case KC_SPC:  return "SPACE";
        case KC_ENT:  return "ENTER";
        case KC_TAB:  return "TAB";
        case KC_BSPC: return "BACK";
        case KC_VOLU: return "VOL+";
        case KC_VOLD: return "VOL-";
        case KC_MUTE: return "MUTE";
        case KC_MPRV: return "PREV";
        case KC_MNXT: return "NEXT";
        case KC_MPLY: return "PLAY";
        case KC_UP:   return "UP";
        case KC_DOWN: return "DOWN";
        case KC_LEFT: return "LEFT";
        case KC_RGHT: return "RIGHT";
        case CW_TOGG: return "CAPS WD";
    }
    if (keycode_is_layer_switch(keycode)) return EH_SYMBOL_LAYER;
    phenom_sm62_keycode_str(fallback, keycode);
    return fallback;
}

static void style_key(key_widgets_t *widget, key_visual_state_t state, uint8_t release_mix, uint8_t effect_mix) {
    lv_color_t bg = lv_color_hex(KEYMAP_KEY_BG);
    lv_color_t fg = lv_color_hex(KEYMAP_TEXT);

    if (state == KEY_VISUAL_PRESSED) {
        bg = lv_color_hex(KEYMAP_ACTIVE_BG);
        fg = lv_color_hex(KEYMAP_ACTIVE_TEXT);
        lv_obj_set_style_shadow_width(widget->box, 0, 0);
        lv_obj_set_style_shadow_spread(widget->box, 0, 0);
        lv_obj_set_style_shadow_opa(widget->box, LV_OPA_TRANSP, 0);
    } else {
        lv_obj_set_style_shadow_width(widget->box, 0, 0);
        lv_obj_set_style_shadow_spread(widget->box, 0, 0);
        lv_obj_set_style_shadow_opa(widget->box, LV_OPA_TRANSP, 0);
        if (state == KEY_VISUAL_RELEASED) {
            bg = lv_color_mix(lv_color_hex(KEYMAP_RELEASE_BG), lv_color_hex(KEYMAP_KEY_BG), release_mix);
            fg = lv_color_mix(lv_color_hex(KEYMAP_ACTIVE_TEXT), lv_color_hex(KEYMAP_TEXT), release_mix);
        }
    }

    (void)effect_mix;
    lv_obj_set_style_bg_color(widget->box, bg, 0);
    lv_obj_set_style_radius(widget->box,
                            state == KEY_VISUAL_REST ? 0 : KEYMAP_ACTIVE_RADIUS,
                            0);
    lv_obj_set_style_text_color(widget->primary, fg, 0);
    lv_obj_set_style_text_color(widget->secondary, fg, 0);
    lv_obj_set_style_text_color(widget->shifted, fg, 0);
}

static void update_widget_content(key_widgets_t *widget, bool left, uint8_t layer, uint8_t row, uint8_t col) {
    if (!physical_key_exists(left, row, col)) {
        lv_obj_add_flag(widget->box, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    /* Match the effective key seen through transparent layers. KC_NO is an
     * explicit empty binding and must stop inheritance. */
    uint8_t r,c;
    if (!phenom_sm62_position(left,row,col,&r,&c)) return;
    uint16_t keycode = phenom_sm62_valid() ? phenom_sm62_keycode(layer,r,c) : KC_NO;
    if (keycode == KC_NO || keycode == KC_TRNS) {
        lv_obj_clear_flag(widget->box, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text_static(widget->primary, "");
        lv_label_set_text_static(widget->secondary, "");
        lv_label_set_text_static(widget->shifted, "");
        return;
    }

    lv_obj_clear_flag(widget->box, LV_OBJ_FLAG_HIDDEN);
    const char *text = display_keycode_text(keycode, widget->primary_text);
    bool icon = text_has_icon(text);
    /* Only actual single-character glyphs use the existing 28 px lettering.
     * Esc, F1, Ins, Pau and every other function use one optical scale. */
    bool compact = icon || text_codepoints(text) != 1U;
    const lv_font_t *font = icon ? &eh_font_iosevka_18 :
                            (compact ? &sm62_font_zen_medium_17 : &sm62_font_zen_medium_28);
    lv_obj_set_style_text_font(widget->primary, font, 0);
    if (compact || icon) {
        /* A single standard size for words, with wrapping for longer QMK
         * names. Unlike the old 23 px label, two-line codes are not clipped. */
        lv_point_t text_size;
        lv_txt_get_size(&text_size, text, font, 0, 0, 63, LV_TEXT_FLAG_NONE);
        lv_coord_t y = text_size.y >= 61 ? 4 : (69 - text_size.y) / 2;
        lv_obj_set_pos(widget->primary, 3, y);
        lv_obj_set_size(widget->primary, 63, 69 - y - 3);
        lv_obj_set_style_text_align(widget->primary, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_long_mode(widget->primary, LV_LABEL_LONG_WRAP);
    } else {
        lv_obj_set_pos(widget->primary, 9, 4);
        lv_obj_set_size(widget->primary, 56, 34);
        lv_obj_set_style_text_align(widget->primary, LV_TEXT_ALIGN_LEFT, 0);
        lv_label_set_long_mode(widget->primary, LV_LABEL_LONG_CLIP);
    }
    lv_label_set_text(widget->primary, text);
    lv_label_set_text_static(widget->secondary, phenom_sm62_cyrillic() ? secondary_legend(keycode) : "");
    lv_label_set_text_static(widget->shifted, shifted_legend(keycode));
}

static void reset_focus(bool left) {
    first_row = phenom_sm62_first_row();
    first_visual_col = left ? 2 : 1; /* Default finger view, excluding the right encoder column. */
    focus_initialized = false;
}

/* Keep the 3x3 window still while typing inside it. Only crossing an edge
 * pans that axis, by the minimum distance needed to reveal the new key.
 * A fresh/layer anchor starts around the press, with the QWERT row at the
 * top to prefer letters below it over the number row. Physical-span clamps
 * keep corners, shifted outside switches and the short thumb row inward. */
static void focus_key(bool left, uint8_t row, uint8_t col) {
    if (!physical_key_exists(left, row, col)) return;
    uint8_t visual_row = visual_row_from_matrix(left, row, col);
    uint8_t visual_col = visual_col_from_matrix(left, col);
    bool fresh = !focus_initialized || focus_next_press_after_layer_change;
    if (!fresh && visual_row >= first_row && visual_row <= first_row + 2U &&
        visual_col >= first_visual_col && visual_col <= first_visual_col + 2U) return;

    if (fresh) {
        first_row = visual_row == 1U ? 1U : (visual_row > 0U ? visual_row - 1U : 0U);
        first_visual_col = visual_col > 0U ? visual_col - 1U : 0U;
    } else {
        if (visual_row < first_row) first_row = visual_row;
        else if (visual_row > first_row + 2U) first_row = visual_row - 2U;
        if (visual_col < first_visual_col) first_visual_col = visual_col;
        else if (visual_col > first_visual_col + 2U) first_visual_col = visual_col - 2U;
    }
    if (first_row > 2U) first_row = 2U;
    /* Fit the window to the finger grid, extending it only when the pressed
     * key lies outside that grid (an inboard thumb/encoder contact). */
    uint8_t min_col = 0, max_col = 6;
    uint8_t finger_row = phenom_sm62_first_row();
    while (min_col < visual_col && !visual_key_exists(left, finger_row, matrix_col_from_visual(left, min_col))) ++min_col;
    while (max_col > visual_col && !visual_key_exists(left, finger_row, matrix_col_from_visual(left, max_col))) --max_col;
    if (first_visual_col < min_col) first_visual_col = min_col;
    if (first_visual_col + 2U > max_col) first_visual_col = max_col - 2U;
    focus_initialized = true;
}

/* Color response is fixed, not stretched by the user's view-hold setting. */
static uint32_t keymap_release_fade_ms(void) {
    return KEYMAP_RELEASE_FADE_MS;
}

/* Keep the previous release/view lifetime, including its hold-dependent
 * scaling and post-fade tail. Faster color decay must not change when a
 * temporary layout returns to the main screen. */
static uint32_t keymap_release_view_ms(void) {
    uint32_t hold = phenom_sm62_hold_ms();
    uint32_t duration = KEYMAP_RELEASE_VIEW_MS;
    if (phenom_sm62_configured_mode() != 3 && hold > 400U)
        duration = (duration * hold) / 400U;
    return duration + KEYMAP_POST_FADE_HOLD_MS;
}

static bool keymap_release_pending(uint8_t row, uint8_t col) {
    if (released_fading[row][col] &&
        timer_elapsed32(released_at[row][col]) >= keymap_release_view_ms())
        released_fading[row][col] = false;
    return released_fading[row][col];
}

static key_visual_state_t key_visual_state(uint8_t row, uint8_t col, uint8_t *release_mix) {
    *release_mix = 0U;
    if (row >= 5U || col >= 7U) return KEY_VISUAL_REST;
    if (old_pressed[row][col]) return KEY_VISUAL_PRESSED;
    if (!keymap_release_pending(row, col)) return KEY_VISUAL_REST;

    uint32_t elapsed = timer_elapsed32(released_at[row][col]);
    uint32_t fade = keymap_release_fade_ms();
    if (elapsed >= fade) {
        /* The original view lease can outlive the color fade. */
        return KEY_VISUAL_REST;
    }

    uint32_t remaining = fade - elapsed;
    *release_mix = (uint8_t)((remaining * remaining * 255U) / (fade * fade));
    return KEY_VISUAL_RELEASED;
}

static void refresh_grid_lines(bool left) {
    /* Keep separators around a missing physical switch when an adjacent
     * switch exists; omit only segments between two empty cells. */
    for (uint8_t row = 0; row < 3; ++row) {
        uint8_t actual_row = first_row + row;
        for (uint8_t boundary = 0; boundary < 4; ++boundary) {
            bool left_exists = false;
            bool right_exists = false;
            if (boundary > 0) {
                uint8_t matrix_col = matrix_col_from_visual(left, first_visual_col + boundary - 1U);
                left_exists = visual_key_exists(left, actual_row, matrix_col);
            }
            if (boundary < 3) {
                uint8_t matrix_col = matrix_col_from_visual(left, first_visual_col + boundary);
                right_exists = visual_key_exists(left, actual_row, matrix_col);
            }
            lv_obj_t *line = vertical_grid_lines[row * 4U + boundary];
            /* The reference has open outer edges: only internal separators exist. */
            if (boundary > 0 && boundary < 3 &&
                (left_exists || right_exists)) {
                lv_obj_clear_flag(line, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(line, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }

    for (uint8_t boundary = 0; boundary < 4; ++boundary) {
        for (uint8_t col = 0; col < 3; ++col) {
            bool top_exists = false;
            bool bottom_exists = false;
            uint8_t matrix_col = matrix_col_from_visual(left, first_visual_col + col);
            if (boundary > 0) {
                top_exists = visual_key_exists(left, first_row + boundary - 1U, matrix_col);
            }
            if (boundary < 3) {
                bottom_exists = visual_key_exists(left, first_row + boundary, matrix_col);
            }
            lv_obj_t *line = horizontal_grid_lines[boundary * 3U + col];
            if (boundary > 0 && boundary < 3 &&
                (top_exists || bottom_exists)) {
                lv_obj_clear_flag(line, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(line, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }

    /* Each visible node is a transparent raster of the four SVG fillets.
     * Unlike v12, no background mask can cut into the active key fill. */
    for (uint8_t row_boundary = 1; row_boundary < 3; ++row_boundary) {
        for (uint8_t col_boundary = 1; col_boundary < 3; ++col_boundary) {
            uint8_t top_row = first_row + row_boundary - 1U;
            uint8_t bottom_row = first_row + row_boundary;
            uint8_t left_col = matrix_col_from_visual(left, first_visual_col + col_boundary - 1U);
            uint8_t right_col = matrix_col_from_visual(left, first_visual_col + col_boundary);
            bool top_left = visual_key_exists(left, top_row, left_col);
            bool top_right = visual_key_exists(left, top_row, right_col);
            bool bottom_left = visual_key_exists(left, bottom_row, left_col);
            bool bottom_right = visual_key_exists(left, bottom_row, right_col);
            uint8_t occupied = (uint8_t)top_left + (uint8_t)top_right +
                               (uint8_t)bottom_left + (uint8_t)bottom_right;
            uint8_t node = (row_boundary - 1U) * 2U + col_boundary - 1U;
            const lv_img_dsc_t *image = NULL;
            if (top_left && top_right && !bottom_left && bottom_right) {
                /* Round this physical Z/ALT junction in every visible viewport. */
                image = left && top_row == 3U && left_col == 4U && right_col == 3U
                            ? &grid_junction_image : &grid_junction_no_bottom_left_image;
            } else if (!top_left && top_right && !bottom_left && !bottom_right) {
                image = &grid_junction_top_right_image;
            } else if (!top_left && top_right && bottom_left && bottom_right) {
                /* PRINT/ESC view: round the marked upper-left side of this node. */
                image = left && first_row == 0U && first_visual_col == 0U &&
                        row_boundary == 1U && col_boundary == 1U
                            ? &grid_junction_image : &grid_junction_no_top_left_image;
            } else if (occupied >= 3U) {
                image = &grid_junction_image;
            } else if (top_left && top_right && !bottom_left && !bottom_right) {
                image = &grid_junction_top_image;
            }
            if (image) {
                lv_img_set_src(grid_junctions[node], image);
                lv_obj_clear_flag(grid_junctions[node], LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(grid_junctions[node], LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

static void refresh_grid(bool left, uint8_t layer, bool content_refresh) {
    bool window_changed = content_refresh;
    for (uint8_t i = 0; i < ARRAY_SIZE(keys) && !window_changed; ++i) {
        uint8_t col = matrix_col_from_visual(left, first_visual_col + i % 3U);
        uint8_t row = matrix_row_from_visual(left, first_row + i / 3U, col);
        window_changed = rendered_row[i] != row || rendered_col[i] != col;
    }
    if (window_changed) {
        /* Seed one dirty region BEFORE changing the nine cells. LVGL then
         * absorbs their child/style invalidations instead of overflowing its
         * small dirty list into a whole-panel redraw. Include all fixed key,
         * separator and junction bounds, but leave unchanged margins alone.
         * This changes no flush buffer or input-service scheduling. */
        const lv_area_t grid_area = {6, 26, 233, 252};
        lv_obj_invalidate_area(screen_keymap, &grid_area);
    }
    bool geometry_changed = false;
    for (uint8_t row = 0; row < 3; ++row) {
        for (uint8_t col = 0; col < 3; ++col) {
            uint8_t index = row * 3U + col;
            uint8_t visual_row = first_row + row;
            uint8_t matrix_col = matrix_col_from_visual(left, first_visual_col + col);
            uint8_t actual_row = matrix_row_from_visual(left, visual_row, matrix_col);
            if (content_refresh || rendered_row[index] != actual_row || rendered_col[index] != matrix_col) {
                rendered_row[index] = actual_row;
                rendered_col[index] = matrix_col;
                rendered_state[index] = 0xFF;
                rendered_mix[index] = 0xFF;
                update_widget_content(&keys[index], left, layer, actual_row, matrix_col);
                geometry_changed = true;
            }
            uint8_t release_mix;
            key_visual_state_t state = key_visual_state(actual_row, matrix_col, &release_mix);
            uint8_t effect_mix = 0;
            if (rendered_state[index] != state || (state == KEY_VISUAL_RELEASED && rendered_mix[index] != release_mix)
                ) {
                rendered_state[index] = state;
                rendered_mix[index] = release_mix;
                style_key(&keys[index], state, release_mix, effect_mix);
            }
        }
    }
    if (geometry_changed) refresh_grid_lines(left);
}

static bool scan_keys(bool left, uint32_t now) {
    bool changed = false;
    for (uint8_t row = 0; row < 5; ++row) {
        for (uint8_t col = 0; col < 7; ++col) {
            uint8_t r,c;
            bool pressed = phenom_sm62_position(left,row,col,&r,&c) && phenom_sm62_matrix_on(r,c);
            if (pressed != old_pressed[row][col]) {
                old_pressed[row][col] = pressed;
                changed = true;
                if (pressed) {
                    recent_press_valid = true;
                    recent_press_row = row;
                    recent_press_col = col;
                    released_fading[row][col] = false;
                    if (focus_next_press_after_layer_change) {
                        uint16_t keycode = phenom_sm62_keycode(get_current_layer(),r,c);
                        if (!keycode_is_layer_switch(keycode)) {
                            focus_key(left, row, col);
                            focus_next_press_after_layer_change = false;
                        } else {
                            focus_key(left, row, col);
                        }
                    } else {
                        focus_key(left, row, col);
                    }
                } else {
                    released_fading[row][col] = true;
                    released_at[row][col] = now;
                    fade_frame_timer = released_at[row][col];
                }
            }
        }
    }
    return changed;
}

/* SM62 1.0 stages the last debounced local press/release independently of
 * the renderer. Phenom's projection includes remapped thumb contacts. */
void phenom_sm62_keyevent(bool left, uint8_t matrix_row, uint8_t matrix_col, bool pressed, uint32_t now) {
    if (matrix_row >= 10 || matrix_col >= 8 || ((matrix_row < 5) != left)) return;
    for (uint8_t row = 0; row < 5; ++row) {
        for (uint8_t col = 0; col < 7; ++col) {
            uint8_t r, c;
            if (!phenom_sm62_position(left,row,col,&r,&c) || r != matrix_row || c != matrix_col) continue;
            if (pressed) {
                captured_press.pending = true;
                captured_press.released = false;
                captured_press.left = left;
                captured_press.row = row;
                captured_press.col = col;
            } else if (captured_press.pending && captured_press.left == left && captured_press.row == row && captured_press.col == col) {
                captured_press.released = true;
                captured_press.released_at = now;
            }
            return;
        }
    }
}

/* Observe every scan, including while MAIN/ORBIT is visible. A short tap
 * must not disappear while LVGL is drawing the previous screen. */
bool phenom_sm62_layout_observe(bool left, uint32_t now) {
    bool changed = scan_keys(left, now);
    if (captured_press.pending && captured_press.left == left) {
        uint8_t row = captured_press.row, col = captured_press.col;
        recent_press_valid = true;
        recent_press_row = row;
        recent_press_col = col;
        focus_key(left, row, col);
        if (captured_press.released && !old_pressed[row][col]) {
            released_fading[row][col] = true;
            released_at[row][col] = captured_press.released_at;
            fade_frame_timer = captured_press.released_at;
        }
        captured_press.pending = false;
        changed = true;
    }
    pending_matrix_change |= changed;
    return changed;
}


static void screen_keymap_init(void) {
    screen_keymap = display_view_create();
    lv_obj_set_style_pad_all(screen_keymap, 0, 0);
    lv_obj_set_style_border_width(screen_keymap, 0, 0);
    lv_obj_set_style_bg_color(screen_keymap, lv_color_hex(KEYMAP_BG), 0);
    lv_obj_set_style_bg_opa(screen_keymap, LV_OPA_COVER, 0);
    lv_obj_clear_flag(screen_keymap, LV_OBJ_FLAG_SCROLLABLE);
    for (uint8_t i = 0; i < ARRAY_SIZE(keys); ++i) {
        keys[i] = make_key(screen_keymap, 10 + (i % 3U) * 75, 30 + (i / 3U) * 75);
    }
    for (uint8_t row = 0; row < 3; ++row) {
        for (uint8_t boundary = 0; boundary < 4; ++boundary) {
            static const lv_coord_t line_y[3] = {30, 103, 178};
            /* Reach the next visible horizontal separator even when its node is hidden. */
            static const lv_coord_t line_h[3] = {73, 75, 72};
            lv_coord_t x = 6 + boundary * 75;
            vertical_grid_lines[row * 4U + boundary] = make_grid_line(screen_keymap, x, line_y[row], KEYMAP_GRID_LINE_SIZE, line_h[row]);
        }
    }
    for (uint8_t boundary = 0; boundary < 4; ++boundary) {
        for (uint8_t col = 0; col < 3; ++col) {
            static const lv_coord_t line_x[3] = {10, 83, 158};
            /* Meet the vertical separator without one-pixel gaps at T-junctions. */
            static const lv_coord_t line_w[3] = {73, 75, 73};
            static const lv_coord_t line_y[4] = {26, 101, 176, 251};
            horizontal_grid_lines[boundary * 3U + col] = make_grid_line(screen_keymap, line_x[col], line_y[boundary], line_w[col], KEYMAP_GRID_LINE_SIZE);
        }
    }
    static const lv_coord_t node_x[2] = {72, 147};
    static const lv_coord_t node_y[2] = {92, 167};
    for (uint8_t row = 0; row < 2; ++row) {
        for (uint8_t col = 0; col < 2; ++col) {
            uint8_t node = row * 2U + col;
            lv_coord_t x = node_x[col];
            lv_coord_t y = node_y[row];
            grid_junctions[node] = make_grid_junction(screen_keymap, x, y);
        }
    }
    for (uint8_t i = 0; i < ARRAY_SIZE(vertical_grid_lines); ++i) lv_obj_move_foreground(vertical_grid_lines[i]);
    for (uint8_t i = 0; i < ARRAY_SIZE(horizontal_grid_lines); ++i) lv_obj_move_foreground(horizontal_grid_lines[i]);
    for (uint8_t i = 0; i < ARRAY_SIZE(grid_junctions); ++i) lv_obj_move_foreground(grid_junctions[i]);
    previous_side_left = phenom_sm62_is_left();
    if (!focus_initialized) reset_focus(previous_side_left);
    memset(rendered_row, 0xFF, sizeof(rendered_row));
    memset(rendered_col, 0xFF, sizeof(rendered_col));
    memset(rendered_state, 0xFF, sizeof(rendered_state));
    memset(rendered_mix, 0xFF, sizeof(rendered_mix));
    focus_next_press_after_layer_change = false;
    recent_press_valid = false;
    force_refresh = true;
}

static void screen_keymap_housekeep(void);

static void screen_keymap_load(void) {
    /* Populate the hidden view and sample the current matrix before the
     * full-screen switch; the first visible frame already has live content. */
    force_refresh = true;
    screen_keymap_housekeep();
    display_show_view(screen_keymap);
}

static void keymap_update_palette(void) {
    static uint8_t applied = UINT8_MAX;
    uint8_t scheme = split_display_scheme();
    if (applied == scheme) return;
    applied = scheme;
    lv_obj_set_style_bg_color(screen_keymap, lv_color_hex(KEYMAP_BG), 0);
    for (unsigned i = 0; i < ARRAY_SIZE(keys); ++i) {
        lv_obj_set_style_shadow_color(keys[i].box, lv_color_hex(KEYMAP_ACTIVE_BG), 0);
    }
    for (unsigned i = 0; i < ARRAY_SIZE(vertical_grid_lines); ++i) {
        if (vertical_grid_lines[i]) lv_obj_set_style_bg_color(vertical_grid_lines[i], lv_color_hex(KEYMAP_BORDER), 0);
        if (horizontal_grid_lines[i]) lv_obj_set_style_bg_color(horizontal_grid_lines[i], lv_color_hex(KEYMAP_BORDER), 0);
    }
    for (unsigned i = 0; i < ARRAY_SIZE(grid_junctions); ++i) {
        if (grid_junctions[i]) lv_obj_set_style_img_recolor(grid_junctions[i], lv_color_hex(KEYMAP_BORDER), 0);
    }
    force_refresh = true;
}

static void screen_keymap_housekeep(void) {
    keymap_update_palette();
    bool left = phenom_sm62_is_left();
    uint8_t layer = get_current_layer();
    bool changed = pending_matrix_change;
    pending_matrix_change = false;
    bool content_refresh = force_refresh;
    static bool previous_valid;
    if (previous_valid != phenom_sm62_valid()) {
        previous_valid = phenom_sm62_valid();
        changed = content_refresh = true;
    }
    uint8_t cyrillic_enabled = phenom_sm62_cyrillic();
    if (cyrillic_enabled != previous_cyrillic_enabled) {
        previous_cyrillic_enabled = cyrillic_enabled;
        changed = true;
        content_refresh = true;
    }
    if (left != previous_side_left) {
        previous_side_left = left;
        reset_focus(left);
        changed = true;
        content_refresh = true;
    }
    if (layer != previous_layer) {
        uint8_t old_layer = previous_layer;
        previous_layer = layer;
        focus_next_press_after_layer_change = old_layer != 0xFF;
        /* A simultaneous non-layer press can arrive in the same matrix scan. */
        if (old_layer != 0xFF && recent_press_valid) {
            uint8_t r,c;
            uint16_t keycode = phenom_sm62_position(left,recent_press_row,recent_press_col,&r,&c) ? phenom_sm62_keycode(old_layer,r,c) : KC_NO;
            if (!keycode_is_layer_switch(keycode)) {
                focus_key(left, recent_press_row, recent_press_col);
                focus_next_press_after_layer_change = false;
            } else {
                focus_next_press_after_layer_change = true;
            }
        } else {
            focus_next_press_after_layer_change = old_layer != 0xFF;
            if (!changed) reset_focus(left);
        }
        changed = true;
        content_refresh = true;
    }
    recent_press_valid = false;
    bool any_release_fading = false;
    for (uint8_t row = 0; row < 5; ++row) {
        for (uint8_t col = 0; col < 7; ++col) {
            if (released_fading[row][col]) {
                if (keymap_release_pending(row, col)) any_release_fading = true;
                else changed = true; /* Ensure final resting frame is painted. */
            }
        }
    }
    if (any_release_fading && timer_elapsed32(fade_frame_timer) >= KEYMAP_FADE_FRAME_MS) {
        fade_frame_timer = timer_read32();
        changed = true;
    }
    if (changed || force_refresh) {
        force_refresh = false;
        refresh_grid(left, layer, content_refresh);
    }
}

const eh_screen_t eh_screen_keymap = {
    .init = screen_keymap_init,
    .load = screen_keymap_load,
    .housekeep = screen_keymap_housekeep,
};

/* Used by the low-idle variant to keep the layout visible until every
 * pressed key and release fade has completed. */
bool phenom_sm62_layout_active(uint32_t now) {
    bool active = false;
    for (uint8_t row = 0; row < 5; ++row) {
        for (uint8_t col = 0; col < 7; ++col) {
            if (old_pressed[row][col]) active = true;
            if (released_fading[row][col] && now - released_at[row][col] < keymap_release_view_ms()) active = true;
        }
    }
    return active;
}

bool phenom_sm62_layout_due(uint32_t now) {
    if (force_refresh || pending_matrix_change) return true;
    if (now - fade_frame_timer < KEYMAP_FADE_FRAME_MS) return false;
    for (unsigned r=0; r<5; ++r)
        for (unsigned c=0; c<7; ++c)
            if (released_fading[r][c]) return true;
    return false;
}

void phenom_sm62_layout_bindings_changed(void) { force_refresh = true; }
