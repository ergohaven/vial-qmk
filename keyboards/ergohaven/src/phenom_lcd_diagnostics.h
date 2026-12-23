// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>
// Mainloop only. The serial callback reads only the published RAM mailbox.
void phenom_lcd_diagnostics_init(void);
void phenom_lcd_diagnostics_task(uint32_t now);
bool phenom_lcd_diagnostics_hid(uint8_t *data, uint8_t length);
