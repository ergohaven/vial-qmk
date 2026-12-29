#!/usr/bin/env python3
"""Exercise release selector through actual settings callbacks and durable journal."""
import json
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

from test_phenom_lcd_detection import ROOT, function
from test_phenom_lcd_contract import config_defines

SRC = ROOT / 'keyboards/ergohaven/src'


class ReleaseSelector(unittest.TestCase):
    def test_wire_and_boot(self):
        settings = (SRC / 'eh_settings.c').read_text()
        fixture = (ROOT / 'tests/ergohaven/phenom_module_native.c').read_text().split('static unsigned attempts;')[0]
        getter = function(settings, 'get_split_pointing_side_settings_module')
        selector = [function(settings, name) for name in ('modules_select_get', 'modules_select_set')]
        # Use the actual QSID cases; other settings cases are unrelated.
        cases = []
        for callback in selector:
            body = callback[callback.index('        case 372:'):callback.index('        case 324:')]
            signature = callback.split(' {', 1)[0]
            cases.append(signature+' {\n'
                         '    if (!setting || maxsz < 1) return -1;\n'
                         + ('    uint8_t v = 0;\n' if 'get(' in signature else '    uint8_t v = *(const uint8_t *)setting;\n')
                         + '    switch (proto->qsid) {\n' + body + '    }\n'
                         + ('    *(uint8_t *)setting = v;\n' if 'get(' in signature else '')
                         + '    return 0;\n}\n')
        code = fixture + r"""
typedef struct { uint16_t qsid; } qmk_settings_proto_t;
typedef enum { SPLIT_POINTING_SIDE_LEFT, SPLIT_POINTING_SIDE_RIGHT, SPLIT_POINTING_SIDE_COUNT } split_pointing_side_t;
#define PHENOM_LCD_ENABLE
#define PHENOM_LEFT_SETTINGS_MODULE_SHIFT 26
#define PHENOM_RIGHT_SETTINGS_MODULE_SHIFT 28
static uint32_t layout;
static uint32_t via_get_layout_options(void) { return layout; }
static void via_set_layout_options(uint32_t value) { layout = value; }
bool phenom_module_peer_send(const uint8_t values[8]) { (void)values; return false; }
""" + getter + '\n' + function(settings, 'set_split_pointing_side_settings_module') + '\n'.join(cases) + r"""
int main(void) {
    memset(flash, 255, sizeof(flash)); phenom_module_init();
    const uint32_t unrelated = 0x81000011u;
    layout = unrelated | 2u << 26 | 3u << 28;
    assert(phenom_module_set(0, 4) && phenom_module_set(1, 4)); // Historical journal, still readable.
    phenom_module_init();
    const unsigned original_writes = writes;
    for (unsigned side = 0; side < 2; ++side) {
        qmk_settings_proto_t proto = {.qsid = 372 + side};
        qmk_settings_proto_t other = {.qsid = 373 - side};
        uint8_t value, peer, prior;
        assert(!modules_select_get(&proto, &value, 1) && value == side + 1);
        assert(!modules_select_get(&other, &prior, 1));
        for (value = 0; value < 3; ++value) {
            assert(!modules_select_set(&proto, &value, 1));
            phenom_module_init();
            assert(!modules_select_get(&proto, &peer, 1) && peer == value);
            assert(!modules_select_get(&other, &peer, 1) && peer == prior);
        }
        const uint32_t saved = layout;
        for (unsigned invalid = 3; invalid <= 255; ++invalid) {
            value = invalid;
            assert(modules_select_set(&proto, &value, 1) != 0 && layout == saved);
        }
        assert((layout & ~(15u << 26)) == unrelated);
    }
    assert(writes == original_writes);
    uint8_t historic;
    assert(phenom_module_get(0, &historic) && historic == 4);
    assert(phenom_module_get(1, &historic) && historic == 4);
}
"""
        with tempfile.TemporaryDirectory() as d:
            path = Path(d)
            (path / 'test.c').write_text(code)
            subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-I'+str(SRC),
                            str(path/'test.c'), str(SRC/'phenom_module.c'),
                            str(SRC/'phenom_module_storage.c'), '-o', str(path/'test')], check=True)
            subprocess.run([str(path/'test')], check=True)

    def test_advertisement(self):
        path = 'keyboards/ergohaven/src/json/settings_phenom_modules_invert_axes.json'
        groups = json.loads('[' + (ROOT / path).read_text() + ']')
        for model in ('phenom', 'phenom_mini', 'phenom_micro'):
            vial = (ROOT / f'keyboards/ergohaven/{model}/keymaps/v1/vial.json').read_text()
            self.assertEqual(vial.count(f'#include "{path}"'), 1)
            config = config_defines(ROOT / f'keyboards/ergohaven/{model}/rev1')
            self.assertRegex(config, re.compile(r'^\s*#\s*define PHENOM_LCD_ADC0_MARKER', re.M), model)
        modules = [f for g in groups for f in g['fields'] if f['title'] == 'Module']
        self.assertEqual([f['qsid'] for f in modules], [372, 373])
        for f in modules:
            self.assertEqual(f['variants'], ['Encoder', 'Trackball', 'Touchpad'])
        self.assertNotRegex((SRC/'eh_settings.c').read_text(), r'DECLARE_SETTING\(44[01],')


if __name__ == '__main__':
    unittest.main()
