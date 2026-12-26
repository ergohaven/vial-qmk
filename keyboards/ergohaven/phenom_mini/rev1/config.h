#pragma once

#define EH_PHENOM_LAYER_NAMES
#define EH_APP_LAYOUT_ENABLE
#define EH_APP_LAYOUT_MATRIX_ENABLE

#define EH_SHORT_PRODUCT_NAME "Phenom Mini"

/* Dual-host: each half may be plugged into its own computer; see
 * keyboards/ergohaven/src/eh_dual_host.c for the arbitration and swap logic. */
#define EH_DUAL_HOST_ENABLE

#define BOOTMAGIC_LITE_ROW          1
#define BOOTMAGIC_LITE_COLUMN       5
#define BOOTMAGIC_LITE_ROW_RIGHT    6
#define BOOTMAGIC_LITE_COLUMN_RIGHT 5

#define SPLIT_TRANSACTION_IDS_USER RPC_PHENOM_CONFIG, RPC_PHENOM_SPLIT_POINTING_SETTINGS, RPC_PHENOM_LED_COLORS, RPC_DUAL_HOST_KEYMAP_WRITE, RPC_DUAL_HOST_RESET, RPC_RUEN_GEOMETRY, RPC_PHENOM_MODULE_SETTINGS, RPC_PHENOM_LCD_VIEW, RPC_PHENOM_LCD_DIAGNOSTICS

// Phenom Mini split pointing settings occupy 40 bytes; dual-host keymap chunks use
// up to RPC_M2S_BUFFER_SIZE bytes per transaction. The transaction table stores
// sizes in uint8_t, so this must stay <= 255.
#define RPC_M2S_BUFFER_SIZE 255

#define PHENOM_LCD_ENABLE
// The Phenom rev1 LCD adapter grounds connector ADC0 (GP26).
#define PHENOM_LCD_ADC0_MARKER
#define SPLIT_LAYER_STATE_ENABLE
#define SPLIT_ACTIVITY_ENABLE
// GP8 is LCD DC, NOT SPI MISO. Probe turnaround uses GPIO11 only.
#define SPI_DRIVER SPID1
#define SPI_SCK_PIN GP10
#define SPI_MOSI_PIN GP11
#define SPI_MISO_PIN NO_PIN

// Read-only diagnostic reply is exactly one 32-byte report.
#define RPC_S2M_BUFFER_SIZE 32

/* Serial settings */
#define SERIAL_USART_FULL_DUPLEX
#define SERIAL_USART_TX_PIN GP0
#define SERIAL_USART_RX_PIN GP1
#define SPLIT_HAND_PIN      GP29
#define SPLIT_WATCHDOG_ENABLE
// Dual-host: give the peer half a longer window to enumerate on its own host.
// With the split cable tied to a second PC, VBUS backfeed / ground coupling can
// slow USB_ACTIVE; 2000 ms proved too short on hardware.
#define SPLIT_USB_TIMEOUT 5000
// Two enumeration windows plus detach, reboot and the first split ping.
#define SPLIT_WATCHDOG_TIMEOUT 13000
#define SPLIT_WATCHDOG_REPING
#define USB_RESTART_DISCONNECT_MS 300
#define EH_MINI_SWAP_MAGIC 0x53574150u
#define SELECT_SOFT_SERIAL_SPEED 1

#define ENCODER_A_PINS       { GP24 }
#define ENCODER_B_PINS       { GP23 }
#define ENCODER_A_PINS_RIGHT { GP24 }
#define ENCODER_B_PINS_RIGHT { GP23 }
#define ENCODER_RESOLUTION   4
#define ENCODER_DEFAULT_POS  0x3

#define WS2812_DI_PIN GP25
#define RGBLIGHT_LED_COUNT 2
#define RGBLED_SPLIT { 1, 1 }
#define RGBLIGHT_SLEEP
#define RGBLIGHT_SPLIT
#define RGBLIGHT_LAYERS
#define RGBLIGHT_MAX_LAYERS 16
#define RGBLIGHT_DEFAULT_VAL 50
#define RGBLIGHT_LIMIT_VAL 150
#define RGBLIGHT_DEFAULT_SAT 0

#define I2C_DRIVER I2CD0
#define I2C1_SDA_PIN GP20
#define I2C1_SCL_PIN GP21

#define AZOTEQ_IQS5XX_TPS43
#define AZOTEQ_IQS5XX_ROTATION_270
#define AZOTEQ_IQS5XX_REPORT_RATE 10
#define AZOTEQ_IQS5XX_PRESS_AND_HOLD_ENABLE true
#define AZOTEQ_IQS5XX_HOLD_TIME 200
#define AZOTEQ_IQS5XX_TAP_TIME 175
#define AZOTEQ_IQS5XX_TAP_DISTANCE 50
#define AZOTEQ_IQS5XX_ZOOM_ENABLE false

#define PMW3610_SCLK_PIN 10
#define PMW3610_SDIO_PIN 11
#define PMW3610_CS_PIN   9

#define SPLIT_POINTING_ENABLE
#define POINTING_DEVICE_COMBINED
#define POINTING_DEVICE_TASK_THROTTLE_MS 10

#define VIA_EEPROM_LAYOUT_OPTIONS_SIZE 4
#define VIA_EEPROM_LAYOUT_OPTIONS_DEFAULT 0x80444494

#define POINTING_DEVICE_AUTO_MOUSE_ENABLE
#define AUTO_MOUSE_LAYER_KEY_RESET
#define AUTO_MOUSE_DEFAULT_LAYER 4
#define POINTING_DEVICE_DEBUG

// phenom-mini-v0.0.7 / phenom-text-mode-v0.0.1: enable split left/right pointing modes and map Text mode movement to arrow key taps.
#define EH_KEYBOARD_SPLIT_POINTING_V2
#define EH_SPLIT_POINTING_INVERT_AXES
#define EH_TRACKBALL_TEXT_DIR_REMAP
#define EH_POINTING_KEYCODES
