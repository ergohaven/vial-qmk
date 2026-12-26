// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#include "eh_calc.h"
#include <string.h>

// Signed fixed-point: six whole and six fractional digits. The limit also
// bounds every intermediate below INT64_MAX, including division's numerator.
#define SCALE INT64_C(1000000)
#define LIMIT (SCALE * SCALE - 1)

void eh_calc_reset(eh_calc_t *calc) {
    *calc = (eh_calc_t){.text = "0", .op = CALC_NONE};
}

static int64_t read_value(const char *text) {
    bool negative = *text == '-';
    if (negative) ++text;
    int64_t value = 0;
    int64_t place = 0;
    for (; *text; ++text) {
        if (*text == '.') {
            place = SCALE;
        } else if (place) {
            place /= 10;
            value += (*text - '0') * place;
        } else {
            value = value * 10 + (*text - '0') * SCALE;
        }
    }
    return negative ? -value : value;
}

static void write_value(char *text, int64_t value) {
    if (value < 0) {
        *text++ = '-';
        value = -value;
    }
    uint32_t whole = value / SCALE, fraction = value % SCALE;
    uint32_t place = 100000;
    while (place > 1 && whole < place) place /= 10;
    for (; place; place /= 10) *text++ = '0' + whole / place % 10;
    if (fraction) {
        *text++ = '.';
        for (place = 100000; fraction; place /= 10) {
            *text++ = '0' + fraction / place;
            fraction %= place;
        }
    }
    *text = '\0';
}

static bool evaluate(eh_calc_t *calc, int64_t right) {
    const int64_t left = calc->value;
    const bool negative = (left < 0) != (right < 0);
    const int64_t a = left < 0 ? -left : left, b = right < 0 ? -right : right;
    int64_t result;
    switch (calc->op) {
        case CALC_ADD: result = left + right; break;
        case CALC_SUB: result = left - right; break;
        case CALC_MUL:
            result = (a / SCALE) * b + ((a % SCALE) * b + SCALE / 2) / SCALE;
            if (negative) result = -result;
            break;
        case CALC_DIV:
            if (!b) {
                calc->error = CALC_DIV_ZERO;
                return false;
            }
            result = (a * SCALE + b / 2) / b;
            if (negative) result = -result;
            break;
        default: result = right; break;
    }
    if (result > LIMIT || result < -LIMIT) {
        calc->error = CALC_OVERFLOW;
        return false;
    }
    calc->value = result;
    write_value(calc->text, result);
    return true;
}

void eh_calc_press(eh_calc_t *calc, enum eh_calc_key key) {
    if (key == CALC_CLEAR) {
        eh_calc_reset(calc);
        return;
    }
    if (calc->error) {
        if (key > CALC_9 && key != CALC_POINT) return;
        eh_calc_reset(calc);
    }
    if (key >= CALC_ADD && key <= CALC_DIV) {
        // Operators chain left-to-right, like a pocket calculator. Two
        // consecutive operators replace the pending one without calculating.
        if ((calc->editing || calc->op == CALC_NONE) && !evaluate(calc, read_value(calc->text))) return;
        calc->editing = false;
        calc->op = key;
        return;
    }
    if (key == CALC_EQUAL) {
        if (calc->op != CALC_NONE && calc->editing && !evaluate(calc, read_value(calc->text))) return;
        calc->editing = false;
        calc->op = CALC_NONE;
        return;
    }
    if (key == CALC_DELETE && !calc->editing) return;
    if (key > CALC_9 && key != CALC_POINT && key != CALC_DELETE && key != CALC_SIGN) return;

    char *text = calc->text;
    if (!calc->editing && (key != CALC_SIGN || calc->op != CALC_NONE)) strcpy(text, "0");
    calc->editing = true;
    if (key == CALC_SIGN) {
        size_t len = strlen(text);
        if (*text == '-') memmove(text, text + 1, len);
        else {
            memmove(text + 1, text, len + 1);
            *text = '-';
        }
        return;
    }
    if (*text == '-') ++text;
    size_t len = strlen(text);
    if (key == CALC_DELETE) {
        if (len > 1) text[len - 1] = '\0';
        else strcpy(calc->text, "0");
        return;
    }
    const char *point = strchr(text, '.');
    if (key == CALC_POINT) {
        if (point) return;
        text[len++] = '.';
    } else {
        if (point ? strlen(point + 1) >= 6 : len >= 6) return;
        if (!point && len == 1 && *text == '0') len = 0;
        text[len++] = '0' + key;
    }
    text[len] = '\0';
}