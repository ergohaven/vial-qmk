// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define PHENOM_BRIGHTNESS_PREVIEW_CANCEL 101
bool phenom_lcd_brightness_preview(uint8_t side, uint8_t value);
void phenom_lcd_runtime_init(void);
void phenom_lcd_runtime_task(void);
