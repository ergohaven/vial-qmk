#pragma once

#define EH_SHORT_PRODUCT_NAME "Phenom Micro"

// Keep the existing Micro Vial assignments and split transaction IDs.
#define EH_DUAL_HOST_SWAP_SLOT 85
#define EH_CALC_SLOT 86
#define SPLIT_TRANSACTION_IDS_USER RPC_PHENOM_CONFIG, RPC_PHENOM_SPLIT_POINTING_SETTINGS, RPC_PHENOM_LED_COLORS, RPC_RUEN_GEOMETRY, RPC_DUAL_HOST_KEYMAP_WRITE, RPC_DUAL_HOST_RESET, RPC_PHENOM_MODULE_SETTINGS, RPC_PHENOM_LCD_VIEW, RPC_PHENOM_LCD_DIAGNOSTICS, RPC_EH_CALC

#define BOOTMAGIC_LITE_ROW          1
#define BOOTMAGIC_LITE_COLUMN       4
#define BOOTMAGIC_LITE_COLUMN_RIGHT 4

// More time for the second host to enumerate in Dual Host mode.
#define SPLIT_USB_TIMEOUT 5000

#include "../../src/phenom_sm62/config.h"
