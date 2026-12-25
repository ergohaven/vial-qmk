// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>

// Keep these preset IDs stable. Zero follows the board's factory preset.
enum { SPLIT_SCHEME_DEFAULT, SPLIT_SCHEME_AMBER, SPLIT_SCHEME_STEEL, SPLIT_SCHEME_GRAPHITE, SPLIT_SCHEME_COUNT };
#define SPLIT_DISPLAY_PROFILE_BYTES 23

typedef struct {
    uint32_t background, accent, text, secondary, subdued, muted;
} split_display_palette_t;

uint8_t split_display_scheme(void);
const char *split_display_profile_name(void);

static inline const split_display_palette_t *split_display_palette(void) {
    static const split_display_palette_t presets[] = {
        {0x070705, 0xF2DB95, 0xFFF8E7, 0xC1C1C0, 0x837F76, 0x929291}, // Amber
        {0x101824, 0x88BCF2, 0xEBF3FD, 0xA9BDD2, 0x748DA7, 0x9AABC0}, // Steel blue
        {0x171A1D, 0xB9C4CF, 0xF0F2F4, 0xB1BAC3, 0x828D99, 0xA3ADB7}, // Graphite
    };
    uint8_t id = split_display_scheme();
    if (!id || id >= SPLIT_SCHEME_COUNT) {
#if defined(PHENOM_LCD_SM62_ENABLE)
        id = SPLIT_SCHEME_STEEL;
#else
        id = SPLIT_SCHEME_AMBER;
#endif
    }
    return &presets[id - 1];
}
