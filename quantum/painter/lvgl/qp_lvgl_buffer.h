// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

/* Effective SM62 1.0 allocation: panel area / 10 RGB565 pixels. */
#ifndef QP_LVGL_BUFFER_DIVISOR
#    define QP_LVGL_BUFFER_DIVISOR 10
#endif
#if QP_LVGL_BUFFER_DIVISOR < 1
#    error "QP_LVGL_BUFFER_DIVISOR must be at least 1"
#endif
#define QP_LVGL_BUFFER_PIXELS(width, height) ((width) * (height) / QP_LVGL_BUFFER_DIVISOR)