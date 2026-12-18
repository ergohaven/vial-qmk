/* Phenom only, current GENERIC_RP_RP2040 2-MiB flash target.
 * Last 16 KiB remain the EXISTING wear-leveling backing, unmodified.
 * New two-sector journal is immediately below it. Platform C bindings must
 * statically assert PICO_FLASH_SIZE_BYTES == 0x200000 and existing backing
 * == 0x4000; do not apply these fixed bounds to another hardware geometry.
 */
PROVIDE(__phenom_module_flash_start = 0x101FA000);
PROVIDE(__phenom_module_flash_end = 0x101FC000);
/* Referencing the symbol also fails the link if it is absent. Do not use
 * DEFINED() here: it can reject a symbol supplied later by the main script. */
ASSERT(__flash_binary_end <= __phenom_module_flash_start, "Phenom module storage overlaps firmware")
ASSERT((__phenom_module_flash_start & 0xFFF) == 0, "Phenom module storage is not sector-aligned")
ASSERT(__phenom_module_flash_end - __phenom_module_flash_start == 0x2000, "Phenom module storage size mismatch")
ASSERT(__phenom_module_flash_end <= 0x101FC000, "Phenom module storage overlaps legacy EEPROM backing")
