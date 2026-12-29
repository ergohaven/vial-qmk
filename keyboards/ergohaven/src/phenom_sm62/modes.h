// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "bridge.h"
#ifndef ARRAY_SIZE
#    define ARRAY_SIZE(array) (sizeof(array) / sizeof((array)[0]))
#endif
enum { PHENOM_CLOCK, PHENOM_PLAYER, PHENOM_ORBIT, PHENOM_LAYOUT };
extern const eh_screen_t eh_screen_player, eh_screen_orbit, eh_screen_keymap;
#ifdef EH_CALCULATOR_ENABLE
extern const eh_screen_t eh_screen_calc;
bool eh_screen_calc_due(void);
#endif
typedef struct {
    char media_title[256], media_artist[32];
    uint32_t media_position_seconds, media_duration_seconds;
    bool active, media_title_changed, media_artist_changed;
} phenom_sm62_player_snapshot_t;
phenom_sm62_player_snapshot_t *phenom_sm62_player_snapshot(void);
void sm62_player_frame_completed(void);
void sm62_orbit_frame_completed(void);
/* Scene preparation only: add a display-space span without using LVGL's
 * bounded invalidation list. The existing row lease still owns all flushing. */
void phenom_sm62_damage_span(int y, int left, int right);
void sm62_orbit_restart(void);
bool phenom_sm62_player_due(uint32_t now);
bool phenom_sm62_player_marquee(void);
bool phenom_sm62_orbit_due(uint32_t now);
bool phenom_sm62_layout_due(uint32_t now);
void phenom_sm62_layout_bindings_changed(void);
bool phenom_sm62_layout_observe(bool left, uint32_t now);
void phenom_sm62_keyevent(bool left, uint8_t row, uint8_t col, bool pressed, uint32_t now);
bool phenom_sm62_layout_active(uint32_t now);
bool phenom_sm62_is_left(void);
bool phenom_sm62_cyrillic(void);
uint8_t phenom_sm62_configured_mode(void);
uint16_t phenom_sm62_hold_ms(void);
void phenom_sm62_poll(uint32_t now);
bool phenom_sm62_modes_due(uint32_t now);
bool phenom_sm62_position(bool left, uint8_t row, uint8_t col, uint8_t *matrix_row, uint8_t *matrix_col);
uint8_t phenom_sm62_first_row(void);
bool phenom_sm62_matrix_on(uint8_t row, uint8_t col);
uint16_t phenom_sm62_keycode(uint8_t layer, uint8_t row, uint8_t col);
void phenom_sm62_keycode_str(char *text, uint16_t keycode);
