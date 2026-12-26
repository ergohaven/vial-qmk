// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "action.h"
#include "eh_calc.h"

bool eh_calc_capture(uint16_t keycode, keyevent_t event);
bool eh_calc_toggle_key(uint16_t keycode, keyevent_t event);
void eh_calc_mode_exit(void);
void eh_calc_mode_init(void);
void eh_calc_mode_task(void);
bool eh_calc_mode_active(void);
eh_calc_view_t eh_calc_mode_view(void);