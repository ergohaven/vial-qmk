"""Dependencies of the focused Macropad and peer-backlight source probes."""


def display_backlight_selector(display):
    start = display.index('#if defined(BACKLIGHT_PWM_PERCENT)')
    end = display.index('\n#endif', start) + len('\n#endif')
    return display[start:end] + '\n'


def macropad_calc_guard(get_function):
    # These probes exercise encoder dispatch and application wake, not calc
    # input. Keep the actual inactive-mode check and fail if they unexpectedly
    # reach the calculator renderer (outside their fixture boundary).
    guard = get_function('keyboards/ergohaven/src/display/eh_calc_mode.c', 'eh_calc_mode_active')
    return 'static bool active;\n' + guard + '''
static void unexpected_calculator_screen(void) { assert(!"calculator input is not part of this fixture"); }
static const eh_screen_t eh_screen_calc = {
    .init = unexpected_calculator_screen,
    .load = unexpected_calculator_screen,
    .housekeep = unexpected_calculator_screen,
};
'''
