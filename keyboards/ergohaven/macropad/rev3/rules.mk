include keyboards/ergohaven/macropad/common.mk

# Preserve the production board's 4 MiB flash and EEPROM display settings.
OPT_DEFS += -DPICO_FLASH_SIZE_BYTES=4194304

# Reduce alignment padding within the existing application flash region.
EXTRALDFLAGS += -Wl,--sort-section=alignment

# Keep four unused 4 KiB erase sectors before the display settings journal.
# This is a build budget, not a change to the on-device flash layout.
LTO_ENABLE = yes
EXTRALDFLAGS += -Wl,--defsym=FLASH_APP_MIN_FREE=0x4000

ifeq ($(strip $(EH_DOOM_TRIAL)),yes)
    include keyboards/ergohaven/macropad/doom/doom.mk
endif
