// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

/* Optional-action extension in the existing FE 0D 00 count response.
 * Bytes 0..3 (counts) and 31 (legacy features) are unchanged.
 * Bytes 4..7: "QMAF" identifies this QMK action report, not a board family.
 * Byte 8: format revision; byte 9: payload length (bytes 10..13).
 * Bytes 10..11: optional-action flags, little-endian.
 * Bytes 12..13: RGBLight preset ACTION mask, little-endian; bit N denotes
 *   keycode RGB_MODE_PLAIN + N (0x782B..0x7833), not a lighting mode index.
 * Bytes 14..30: reserved, zero. Unrecognized/missing headers prove nothing.
 * Flags describe the compiled core dispatch, not arbitrary user hooks or
 * permission to execute a key in every editor/transport context.
 */
#define VIAL_ACTION_REPORT_VERSION 1
#define VIAL_ACTION_REPORT_PAYLOAD_SIZE 4
#define VIAL_ACTION_DYNAMIC_MACRO (1u << 0)
#define VIAL_ACTION_GRAVE_ESCAPE (1u << 1)
#define VIAL_ACTION_SPACE_CADET (1u << 2)
#define VIAL_ACTION_KEY_LOCK (1u << 3)
#define VIAL_ACTION_DEBUG (1u << 4)
#define VIAL_ACTION_MAKE (1u << 5)
