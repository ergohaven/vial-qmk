// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum eh_calc_key {
    CALC_0, CALC_1, CALC_2, CALC_3, CALC_4, CALC_5, CALC_6, CALC_7, CALC_8, CALC_9,
    CALC_ADD, CALC_SUB, CALC_MUL, CALC_DIV, CALC_POINT, CALC_EQUAL, CALC_CLEAR,
    CALC_DELETE, CALC_SIGN, CALC_EXIT, CALC_NONE,
};

#define EH_CALC_TEXT_SIZE 15

enum eh_calc_error { CALC_OK, CALC_DIV_ZERO, CALC_OVERFLOW };

typedef struct {
    int64_t value;
    char text[EH_CALC_TEXT_SIZE];
    uint8_t op;
    uint8_t error;
    bool editing;
} eh_calc_t;

void eh_calc_reset(eh_calc_t *calc);
void eh_calc_press(eh_calc_t *calc, enum eh_calc_key key);

// Render state, not the calculator's arithmetic or input state. All fields
// are byte-sized, so the same representation can travel across the split.
typedef struct {
    uint8_t active, op, error, menu;
    char text[EH_CALC_TEXT_SIZE];
} eh_calc_view_t;