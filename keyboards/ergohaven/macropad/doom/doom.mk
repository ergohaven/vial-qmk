# Experimental Macropad v3:v3 only. Use separate BUILD_DIR for the trial.
ifneq ($(KEYBOARD):$(KEYMAP),ergohaven/macropad/rev3:v3)
    $(error EH_DOOM_TRIAL=yes is supported only for ergohaven/macropad/rev3:v3)
endif
ifeq ($(strip $(EH_DOOM_WAD)),)
    $(error EH_DOOM_TRIAL=yes requires EH_DOOM_WAD=/path/to/packed.wad)
endif

EH_DOOM_TEXTURE_SHIFT ?= 0

eh_doom_dir := keyboards/ergohaven/macropad/doom
eh_doom_engine := $(eh_doom_dir)/vendor/femto-doom
eh_doom_engine_src := $(sort $(wildcard $(eh_doom_engine)/*.c))
eh_doom_adapter_src := $(addprefix $(eh_doom_dir)/,eh_doom_mode.c eh_doom_platform.c eh_doom_render.c)
eh_doom_wad_src := $(eh_doom_dir)/eh_doom_wad.S
eh_doom_wad_object := $(INTERMEDIATE_OUTPUT)/$(eh_doom_wad_src:.S=.o)
eh_doom_wad_stamp := $(INTERMEDIATE_OUTPUT)/eh_doom_wad.txt
eh_doom_wad_path := $(abspath $(EH_DOOM_WAD))
eh_doom_packer := util/macropad_v3_doom_uf2.py

OPT_DEFS += -DEH_DOOM_TRIAL
EXTRAINCDIRS += $(eh_doom_dir) $(eh_doom_engine)
SRC += $(eh_doom_adapter_src) $(eh_doom_engine_src) $(eh_doom_wad_src)

eh_doom_cflags := -fno-lto -DSCREEN_WIDTH=120 -DSCREEN_HEIGHT=80 -DVIEW_WINDOW_HEIGHT=80 \
                  -DNO_DEMOS -DDISABLE_STATUS_BAR -DSMALL_TRIG -DTEXTURE_SHIFT=$(EH_DOOM_TEXTURE_SHIFT)
eh_doom_adapter_objects := $(addprefix $(INTERMEDIATE_OUTPUT)/,$(eh_doom_adapter_src:.c=.o))
eh_doom_engine_objects := $(addprefix $(INTERMEDIATE_OUTPUT)/,$(eh_doom_engine_src:.c=.o))
eh_doom_flags_stamp := $(INTERMEDIATE_OUTPUT)/eh_doom_cflags.txt
$(eh_doom_adapter_objects): private FILE_SPECIFIC_CFLAGS += $(eh_doom_cflags)
$(eh_doom_engine_objects): private FILE_SPECIFIC_CFLAGS += $(eh_doom_cflags) -Wno-error
$(eh_doom_adapter_objects) $(eh_doom_engine_objects): $(eh_doom_flags_stamp)
$(eh_doom_flags_stamp): $(INTERMEDIATE_OUTPUT)/force
	@mkdir -p "$(@D)"
	printf '%s\n' '$(eh_doom_cflags)' | cmp -s - "$@" || printf '%s\n' '$(eh_doom_cflags)' > "$@"

# Override only the optional trial's script; it includes the production script.
eh_doom_platform_ld_dir := platforms/chibios/boards/common/ld
override LDSCRIPT := $(eh_doom_dir)/doom.ld
EXTRALDFLAGS += -L$(eh_doom_platform_ld_dir)
$(BUILD_DIR)/$(TARGET).elf: $(LDSCRIPT) $(wildcard $(eh_doom_platform_ld_dir)/RP2040*.ld)
$(BUILD_DIR)/$(TARGET).uf2: $(BUILD_DIR)/$(TARGET).elf $(eh_doom_packer)
	python3 -B "$(eh_doom_packer)" "$<" "$@"

# Changing the input pathname must rebuild even if the new WAD is older.
$(eh_doom_wad_stamp): $(INTERMEDIATE_OUTPUT)/force
	@mkdir -p "$(@D)"
	printf '%s\n' '$(eh_doom_wad_path)' | cmp -s - "$@" || printf '%s\n' '$(eh_doom_wad_path)' > "$@"

$(eh_doom_wad_object): $(eh_doom_wad_src) $(eh_doom_wad_path) $(eh_doom_wad_stamp)
	@mkdir -p "$(@D)"
	$(CC) -c -mcpu=cortex-m0plus -mthumb '-DEH_DOOM_WAD_PATH="$(eh_doom_wad_path)"' "$<" -o "$@"
