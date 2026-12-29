// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "action.h"
#include "eh_calc.h"

bool eh_calc_process_record(uint16_t keycode, keyrecord_t *record);
void eh_calc_mode_exit(void);
void eh_calc_mode_init(void);
void eh_calc_mode_task(void);
bool eh_calc_mode_active(void);
#ifdef SPLIT_KEYBOARD
// This half's scene selection may differ from the master's input mode.
bool eh_calc_mode_visible(void);
#endif
eh_calc_view_t eh_calc_mode_view(void);