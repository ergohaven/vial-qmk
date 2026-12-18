// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>

// Internal view data, not part of the frozen diagnostics wire protocol. All
// byte fields, no native padding; year is little endian.
typedef struct {
    uint8_t hours, minutes, day, month, year_lo, year_hi;
} phenom_clock_view_t;

// Invalid clock hours are UINT8_MAX; invalid date is day == 0.
void phenom_lcd_set_clock(phenom_clock_view_t clock);
void phenom_sm62_set_clock(phenom_clock_view_t clock);
