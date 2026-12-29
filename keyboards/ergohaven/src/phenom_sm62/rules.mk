MCU = RP2040
BOARD = GENERIC_RP_RP2040
BOOTLOADER = rp2040
# ALLOW_WARNINGS = yes
# PICO_INTRINSICS_ENABLED = no

# Build options
SLEEP_LED_ENABLE = no
SPLIT_KEYBOARD = yes
SERIAL_DRIVER = vendor

NKRO_ENABLE = yes
BOOTMAGIC_ENABLE = yes
MOUSEKEY_ENABLE = yes
EXTRAKEY_ENABLE = yes
LTO_ENABLE = no
VIA_ENABLE = yes
CONSOLE_ENABLE = yes
COMBO_ENABLE = yes
KEY_OVERRIDE_ENABLE = yes
DYNAMIC_MACRO_ENABLE = yes
CAPS_WORD_ENABLE = yes
REPEAT_KEY_ENABLE = yes
AUTO_SHIFT_ENABLE = yes
NO_USB_STARTUP_CHECK = no
RAW_ENABLE = yes

UNICODE_COMMON = yes
UNICODE_ENABLE = yes

ENCODER_ENABLE = yes
ENCODER_MAP_ENABLE = yes

POINTING_DEVICE_ENABLE = yes
POINTING_DEVICE_DRIVER = custom
I2C_DRIVER_REQUIRED = yes

RGBLIGHT_ENABLE = yes
RGBLIGHT_DRIVER = ws2812
WS2812_DRIVER = vendor

SRC += keyboards/ergohaven/ergohaven_main.c
SRC += keyboards/ergohaven/ergohaven_rgb.c
SRC += keyboards/ergohaven/src/eh_settings.c
SRC += keyboards/ergohaven/src/eh_ruen.c
SRC += keyboards/ergohaven/hid.c
SRC += keyboards/ergohaven/src/eh_pointing.c
SRC += drivers/sensors/azoteq_iqs5xx.c
SRC += drivers/sensors/pmw3610.c
SRC += keyboards/ergohaven/src/eh_dual_host.c

# All Phenom models run the same LVGL scenes on the keyboard process stack.
include keyboards/ergohaven/src/display/eh_calc.mk
# Keep the 1 KiB exception stacks and RP2040 scratch/boot areas separate.
USE_PROCESS_STACKSIZE ?= 0xA80
# Reuse SM62 scenes and its guarded post-flush keyboard task, on Phenom's bus.
SRC += keyboards/ergohaven/sm62/display_input.c
SPI_DRIVER_REQUIRED = yes
PHENOM_SRC := keyboards/ergohaven/src
# Every Phenom rev1 uses the full-duplex PIO transport. A host-connected
# half only yields when the preferred peer announces itself on that link.
OPT_DEFS += -DEH_DUAL_HOST_REQUIRE_PEER
# Serial callbacks stage settings; only foreground housekeeping persists
# them. Keep UART I/O outside the target's split-publication mutex.
OPT_DEFS += -DPHENOM_SPLIT_TARGET_UNLOCKED_UART
SRC += $(addprefix $(PHENOM_SRC)/,phenom_pointing.c phenom_module_storage.c phenom_module_flash.c phenom_module.c phenom_lcd.c phenom_lcd_platform.c phenom_lcd_runtime.c phenom_lcd_diagnostics.c phenom_sm62/bridge.c)
LDFLAGS += -Wl,-T,$(PHENOM_SRC)/phenom_module_storage_bounds.ld
OPT_DEFS += -DPHENOM_LCD_SM62_ENABLE -DPHENOM_LCD_SM62_MODES -DPHENOM_LCD_SM62_INPUT_SERVICE -DPHENOM_LCD_QP_REFRESH
# Use the core's sole user dispatch, as on SM62. Each hook can send one band.
OPT_DEFS += -DSM62_SINGLE_USER_HOUSEKEEPING

OPT_DEFS += -DLV_CONF_PATH=../../../keyboards/ergohaven/src/phenom_sm62/lv_conf.h
COMMON_VPATH += lib/lvgl
SRC += $(wildcard lib/lvgl/src/core/*.c lib/lvgl/src/draw/*.c lib/lvgl/src/draw/sw/*.c lib/lvgl/src/font/*.c lib/lvgl/src/misc/*.c lib/lvgl/src/hal/*.c lib/lvgl/src/widgets/*.c)
SRC += lib/lvgl/src/extra/lv_extra.c lib/lvgl/src/extra/layouts/flex/lv_flex.c
SRC += keyboards/ergohaven/sm62/screen_clock.c
SRC += $(addprefix keyboards/ergohaven/macropad/,sm62_font_unbounded_16.c sm62_font_unbounded_48.c sm62_font_zen_medium_16.c sm62_font_zen_medium_20.c sm62_font_zen_regular_20.c)

SRC += $(addprefix $(PHENOM_SRC)/phenom_sm62/,player.c layout.c geometry.c qmk_input.c)
SRC += keyboards/ergohaven/sm62/player_fonts.c
SRC += $(addprefix $(PHENOM_SRC)/display/,eh_keycode_str.c fonts/eh_font_iosevka_18.c)
SRC += $(addprefix keyboards/ergohaven/macropad/,sm62_layer_04.c sm62_font_zen_medium_17.c sm62_font_zen_medium_28.c sm62_font_zen_regular_24.c sm62_font_zen_bold_24.c)
