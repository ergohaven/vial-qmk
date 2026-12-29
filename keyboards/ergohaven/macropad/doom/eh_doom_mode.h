// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "action.h"
#include "src/display/eh_display.h"

bool eh_doom_capture(uint16_t keycode, keyevent_t event);
bool eh_doom_toggle_key(uint16_t keycode, keyevent_t event);
bool eh_doom_mode_active(void);
void eh_doom_mode_exit(void);
extern const eh_screen_t eh_screen_doom;
