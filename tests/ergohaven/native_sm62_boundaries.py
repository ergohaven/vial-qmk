"""Injected hardware/settings boundaries for the source-backed SM62 fixtures."""

EEPROM_WRITE_BLOCK_SOURCE = r'''
/* Model the same backing bytes for both pointer and EEPROM-offset fixtures. */
static void eeprom_write_block(const void *src, void *target, size_t size) {
    uintptr_t offset = (uintptr_t)target - (uintptr_t)DYNAMIC_KEYMAP_EEPROM_ADDR;
    assert(offset <= sizeof(eeprom) && size <= sizeof(eeprom) - offset);
    memcpy(eeprom + offset, src, size);
}
'''

DISPLAY_SCHEME_SOURCE = r'''
#include "src/display/split_display_palette.h"
/* Only the saved setting is injected; palette selection is production code. */
static uint8_t fixture_scheme = SPLIT_SCHEME_DEFAULT;
uint8_t split_display_scheme(void) { return fixture_scheme; }
'''


def inactive_calculator_source(read):
    """Keep the real split visibility predicate; these cases never open Calc."""
    mode = read('keyboards/ergohaven/src/display/eh_calc_mode.c')
    visibility = mode[mode.index('bool eh_calc_mode_active(void) {'):
                      mode.index('eh_calc_view_t eh_calc_mode_view(void) {')]
    return ('static bool active;\n#define SPLIT_KEYBOARD\n' + visibility +
            '#undef SPLIT_KEYBOARD\n' + r'''
static void unexpected_calc_screen(void) { assert(!"calculator input is not part of this fixture"); }
static const eh_screen_t eh_screen_calc = {unexpected_calc_screen, unexpected_calc_screen, unexpected_calc_screen};
''')