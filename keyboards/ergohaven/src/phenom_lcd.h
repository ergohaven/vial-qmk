// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
// Hardware boundary. Probe uses GPIO only; tx uses TX-only hardware SPI.
void phenom_lcd_output(uint8_t pin, bool high);
void phenom_lcd_input(uint8_t pin);
bool phenom_lcd_read(uint8_t pin);
void phenom_lcd_delay_us(uint16_t us);
bool phenom_lcd_tx(bool data, const uint8_t *bytes, uint16_t count);
#ifdef PHENOM_LCD_QP_REFRESH
#    include "quantum/painter/lvgl/qp_lvgl_buffer.h"
enum { PHENOM_LCD_STRIP_MAX_PIXELS = QP_LVGL_BUFFER_PIXELS(240, 280) };
#else
// Legacy small-strip native reference path.
enum { PHENOM_LCD_STRIP_MAX_ROWS = 8, PHENOM_LCD_STRIP_MAX_PIXELS = 2 * 280 };
#endif
// Send ST7789 CASET/RASET/RAMWR and one bounded strip under one CS.
bool phenom_lcd_tx_strip(const uint8_t window[11], const uint8_t *pixels, uint16_t count);
void phenom_lcd_backlight(uint8_t percent);
void phenom_lcd_bus_release(void);
typedef enum {
    PHENOM_LCD_PROBE_NONE=0,
    PHENOM_LCD_PROBE_ACCEPT,
    PHENOM_LCD_PROBE_NO_DATA,
    PHENOM_LCD_PROBE_UNEXPECTED,
    PHENOM_LCD_PROBE_MISMATCH,
} phenom_lcd_probe_result_t;
typedef struct {
    uint32_t first_id;
    uint32_t second_id;
    uint32_t attempts; // saturates at UINT32_MAX; independent of console budget
    phenom_lcd_probe_result_t result;
    bool valid;
} phenom_lcd_probe_snapshot_t;
// Local MCU only, not peer-forwarded or persisted. Main-loop context only:
// transports running in another thread must request/copy this on the main loop.
// Copies zero/NONE/invalid before the first probe. No GPIO/SPI/probe is triggered.
bool phenom_lcd_probe_snapshot(phenom_lcd_probe_snapshot_t *out);
// Observer receives the two actual 24-bit replies; it must never change ownership.
void phenom_lcd_probe_observe(uint32_t a, uint32_t b, bool accepted);
#ifdef PHENOM_LCD_ID_SCAN_ENABLE
typedef struct {
    uint32_t id[3][2], registers[3][2], captured_at;
    bool valid;
} phenom_lcd_id_scan_t;
// Caller authorizes only the initial owner-free Auto context. False permanently
// revokes this boot's opportunity. Consumed by the next ordinary baseline probe.
void phenom_lcd_id_scan_arm(bool owner_free_auto, uint32_t now);
// Mainloop only, historical capture; never initiates any I/O.
bool phenom_lcd_id_scan_snapshot(phenom_lcd_id_scan_t *out);
#endif
bool phenom_lcd_probe(void);
bool phenom_lcd_owned(void);
// Debounced periodic GP26 input-pullup strap. Never drives the connector.
bool phenom_lcd_marker_present(void);
bool phenom_lcd_marker_ready(void);
void phenom_lcd_ordinary_release(void);
void phenom_lcd_select(bool selected, uint32_t now);
// Status is actual USB-master data; invalid means unavailable, not local-slave metadata.
void phenom_lcd_set_status(uint8_t lang, bool mac, uint8_t mods, uint8_t leds, bool caps_word, bool valid);
void phenom_lcd_task(uint32_t now, uint8_t brightness, uint8_t timeout_minutes, uint8_t rotation, uint8_t layer, const char *name, bool master, bool connected, uint32_t activity);

#ifdef PHENOM_LCD_SM62_MODES
// Mainloop only, physical side. Bytes are the canonical display journal/QSID values.
void phenom_lcd_set_display_settings(const uint8_t *settings, bool left);
void phenom_lcd_set_profile_name(const char *profile);
#    ifdef EH_APP_LAYOUT_MATRIX_ENABLE
// Effective overlay on the current layer. NULL restores the saved keymap;
// UINT16_MAX marks an inherited position, unlike an explicit KC_NO.
void phenom_lcd_set_layout_bindings(uint8_t layer, const uint8_t *bindings);
#    endif
// USB-master media, local or received from split. A duration of zero means
// no fresh progress, even if the title is still active. The producer owns
// freshness and transport; the renderer copies the strings.
void phenom_lcd_set_media(bool active, const char *title, const char *artist,
                          uint32_t position, uint32_t duration);
#endif
