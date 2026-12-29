/* The Macropad v3 background owner reaches XIP + 0x3bd800. Only use
 * whole sectors after it, to the end of the board's physical 4 MiB. */
MEMORY
{
    doom_flash (rx) : ORIGIN = 0x103BE000, LENGTH = 0x42000
}

/* Match trial-owned read-only data before QMK's catch-all patterns.
 * File-specific flags keep the engine objects out of LTO; retain normal
 * section GC and the normal RAM initialization for .data/.bss. */
SECTIONS
{
    .eh_doom : ALIGN(4)
    {
        */doom/eh_doom_mode.o(.text .text.* .rodata .rodata.* .srodata .srodata.*)
        */doom/eh_doom_platform.o(.text .text.* .rodata .rodata.* .srodata .srodata.*)
        */doom/eh_doom_render.o(.text .text.* .rodata .rodata.* .srodata .srodata.*)
        */doom/vendor/femto-doom/*.o(.text .text.* .rodata .rodata.* .srodata .srodata.*)
        /* The opt-in Vial definition advertises the game and is read from XIP. */
        *(.rodata.keyboard_definition .rodata.keyboard_definition.*)
        . = ALIGN(32);
        eh_doom_wad_start = .;
        KEEP(*(.eh_doom_wad))
        eh_doom_wad_end = .;
    } > doom_flash
}

INCLUDE platforms/chibios/boards/common/ld/RP2040_FLASH_TIMECRIT.ld

ASSERT(ORIGIN(flash1) == 0x10000000 && LENGTH(flash1) == 0xB0000 && FLASH_APP_MIN_FREE == 0x4000,
       "Macropad v3 Doom must preserve the production app budget and settings boundary")
ASSERT(ADDR(.eh_doom) == ORIGIN(doom_flash) && LOADADDR(.eh_doom) == ADDR(.eh_doom),
       "Macropad v3 Doom section must run in place at 0x103be000")
ASSERT(eh_doom_wad_end > eh_doom_wad_start && eh_doom_wad_start > ORIGIN(doom_flash),
       "Macropad v3 Doom requires live engine code and a nonempty WAD")
ASSERT((eh_doom_wad_start & 31) == 0, "Macropad v3 Doom WAD must be 32-byte aligned")
