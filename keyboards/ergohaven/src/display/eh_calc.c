// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#include "eh_calc.h"
#include <string.h>

#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ >= 12
// Keep fixed-point arithmetic inside the calculator's small flash budget.
#    pragma GCC optimize ("Oz")
#endif

// Signed fixed point: 12 whole and six fractional digits. Split products at
// the decimal point and divide one fractional digit at a time; no 128-bit math.
#define SCALE INT64_C(1000000)
#define LIMIT INT64_C(999999999999999999)
_Static_assert(LIMIT <= UINT64_MAX / 10 && LIMIT <= INT64_MAX / 2, "Calculator intermediate must fit");

void eh_calc_reset(eh_calc_t *calc) {
    *calc = (eh_calc_t){.text = "0", .op = CALC_NONE};
}

static int64_t read_value(const char *text) {
    bool negative = *text == '-';
    if (negative) ++text;
    uint64_t whole = 0;
    uint32_t fraction = 0, place = SCALE;
    while (*text && *text != '.') whole = whole * 10 + (*text++ - '0');
    if (*text == '.') {
        while (*++text) {
            place /= 10;
            fraction += (*text - '0') * place;
        }
    }
    int64_t value = whole * SCALE + fraction;
    return negative ? -value : value;
}

static void write_value(char *text, int64_t value) {
    if (value < 0) {
        *text++ = '-';
        value = -value;
    }
    uint64_t whole = (uint64_t)value / SCALE;
    uint32_t fraction = (uint64_t)value % SCALE;
    char digits[EH_CALC_WHOLE_DIGITS], *digit = digits + sizeof(digits);
    do {
        *--digit = '0' + whole % 10;
        whole /= 10;
    } while (whole);
    while (digit != digits + sizeof(digits)) *text++ = *digit++;
    if (fraction) {
        *text++ = '.';
        for (uint32_t place = SCALE / 10; fraction; place /= 10) {
            *text++ = '0' + fraction / place;
            fraction %= place;
        }
    }
    *text = '\0';
}

void eh_calc_readout(const eh_calc_t *calc, char text[EH_CALC_READOUT_SIZE]) {
    if (calc->error) return; // Caller selects the localized/visual error text.
    if (calc->op != CALC_NONE) {
        write_value(text, calc->value);
        text += strlen(text);
        *text++ = "+-*/"[calc->op - CALC_ADD];
        if (!calc->editing) {
            *text = '\0';
            return;
        }
    }
    strcpy(text, calc->text);
}

static bool evaluate(eh_calc_t *calc, int64_t right) {
    const int64_t left = calc->value;
    const bool negative = (left < 0) != (right < 0);
    const uint64_t a = left < 0 ? -left : left, b = right < 0 ? -right : right;
    int64_t result;
    switch (calc->op) {
        case CALC_ADD: result = left + right; break;
        case CALC_SUB: result = left - right; break;
        case CALC_MUL: {
            const uint64_t whole = a / SCALE;
            const uint32_t fraction = a % SCALE;
            if (whole && b > (uint64_t)LIMIT / whole) goto overflow;
            result = whole * b + fraction * (b / SCALE) + ((uint64_t)fraction * (uint32_t)(b % SCALE) + SCALE / 2) / SCALE;
            if (negative) result = -result;
            break;
        }
        case CALC_DIV: {
            if (!b) {
                calc->error = CALC_DIV_ZERO;
                return false;
            }
            uint64_t whole = a / b, remainder = a % b;
            if (whole > LIMIT / SCALE) goto overflow;
            uint32_t fraction = 0;
            for (unsigned i = 0; i < EH_CALC_FRACTION_DIGITS; ++i) {
                remainder *= 10;
                fraction *= 10;
                // At most nine subtractions per digit; avoids a wide divide per step.
                while (remainder >= b) {
                    remainder -= b;
                    ++fraction;
                }
            }
            result = whole * SCALE + fraction + (remainder >= b - remainder);
            if (negative) result = -result;
            break;
        }
        default: result = right; break;
    }
    if (result > LIMIT || result < -LIMIT) goto overflow;
    calc->value = result;
    write_value(calc->text, result);
    return true;
overflow:
    calc->error = CALC_OVERFLOW;
    return false;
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
    if (key > CALC_9 && key != CALC_POINT && key != CALC_DELETE) return;

    char *text = calc->text;
    if (!calc->editing) strcpy(text, "0");
    calc->editing = true;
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
        if (point ? strlen(point + 1) >= EH_CALC_FRACTION_DIGITS : len >= EH_CALC_WHOLE_DIGITS) return;
        if (!point && len == 1 && *text == '0') len = 0;
        text[len++] = '0' + key;
    }
    text[len] = '\0';
}