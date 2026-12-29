// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "options.h"

// Closely spaced press/release pairs count for at least one game tick.
void eh_doom_input(uint8_t key, bool pressed);
void eh_doom_clear_input(void);
// One bounded simulation tick. The firmware scheduler, not the engine, paces it.
bool eh_doom_tick(void);
bool eh_doom_level_done(void);
void eh_doom_restart_level(void);
uint32_t eh_doom_frame(void);
const uint8_t *eh_doom_pixels(void);
const uint8_t *eh_doom_palette(void);
