// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <lvgl.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "keyboards/ergohaven/macropad/sm62_starfield.h"
#include "clock_view.h"
#define SM62_FAST_RETURN 0
#define LANG_EN 0
#define LANG_RU 1
typedef struct {void (*init)(void);void (*load)(void);void (*housekeep)(void);} eh_screen_t;
extern const eh_screen_t eh_screen_clock;
#define timer_read32 phenom_sm62_time
#define timer_elapsed32 phenom_sm62_elapsed
uint32_t timer_read32(void);
uint32_t timer_elapsed32(uint32_t start);
lv_obj_t *display_view_create(void);
void display_show_view(lv_obj_t *view);
#define get_current_layer phenom_sm62_layer
#define get_cur_lang phenom_sm62_language
#define sm62_effective_layer_name phenom_sm62_name
#define is_hid_layout_valid phenom_sm62_language_valid
#define sm62_local_language_enabled phenom_sm62_language_enabled
uint8_t get_current_layer(void);
uint8_t get_cur_lang(void);
const char *sm62_effective_layer_name(uint8_t layer);
bool sm62_local_language_enabled(void);
bool is_hid_layout_valid(void);
bool phenom_sm62_valid(void);
void sm62_main_frame_completed(void);
bool phenom_sm62_clock_due(uint32_t now);
void phenom_sm62_set_clock_stars(bool enabled);
void sm62_stars_update(sm62_starfield_t *field);
void sm62_diag_star(void);
void sm62_date_update(lv_obj_t *label,bool force);
void phenom_sm62_status_init(lv_obj_t *parent);
void phenom_sm62_status_update(void);
bool phenom_sm62_render(uint32_t now,uint8_t rotation,uint8_t layer,const char *name,uint8_t lang,bool mac,uint8_t mods,uint8_t leds,bool caps_word,bool valid);
bool phenom_lcd_render_flush(uint16_t x,uint16_t y,uint16_t width,uint16_t height,const uint8_t *pixels);

bool phenom_sm62_clock(uint8_t *hours, uint8_t *minutes);
void phenom_sm62_clock_visibility(lv_obj_t *hours, lv_obj_t *colon, lv_obj_t *minutes, bool visible);

#ifdef PHENOM_LCD_SM62_MODES
void phenom_sm62_header_visibility(lv_obj_t *number, lv_obj_t *rule, lv_obj_t *name);
#endif
