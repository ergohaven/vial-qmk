#!/usr/bin/env python3
"""Timed production Phenom LCD + LVGL + scene assets, with modeled scan/transport cost."""
import os, sys
from pathlib import Path

import test_phenom_sm62_modes as modes

prod = modes.prod
preamble = prod.C[:prod.C.index('static void tick(void)')]
preamble = preamble.replace('static unsigned transfers, strips;', '''static unsigned transfers, wire_bytes, pixel_rows, pixel_bytes, strips, max_strip_rows;
#define PANEL_SPI_HZ 15625000U
''')
preamble = preamble.replace('transfers++;', '''transfers++; wire_bytes += n;
 if (data && cmd == 0x2c) { pixel_rows++; pixel_bytes += n; }''')
preamble = preamble.replace('  ++strips;', '  ++strips;\n  if (h > max_strip_rows) max_strip_rows = h;')
prod.C = preamble + (Path(__file__).with_name('phenom_sm62_cadence_native.c')).read_text()

if __name__ == '__main__':
    def run_with_defaults(command, *args, **kwargs):
        if command[0] == 'gcc' and str(modes.scenes / 'bridge.c') in command:
            command = [*command, str(modes.board / 'src/phenom_module_storage.c')]
            if os.environ.get('PHENOM_TEST_SM62_INPUT'):
                cache = Path(os.environ['AGENT_BUILD_CACHE']) / 'phenom-sm62-native'
                (cache/'keyboard.h').write_text('#include <stdbool.h>\nvoid keyboard_task(void);\n')
                command += ['-DPHENOM_LCD_SM62_INPUT_SERVICE', str(modes.board/'sm62/display_input.c')]
        return modes.run_with_modes(command, *args, **kwargs)

    prod.subprocess.run = run_with_defaults
    try:
        sys.exit(prod.main())
    finally:
        prod.subprocess.run = modes.run
