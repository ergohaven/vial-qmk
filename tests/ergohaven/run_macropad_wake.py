#!/usr/bin/env python3
"""Production HID/display/screen bodies + real LVGL; USB/clock/storage/panel boundaries injected."""
from pathlib import Path
from native_vial_firewall import firewall_source
from macropad_backlight_native import macropad_calc_guard
import argparse, re, subprocess
from macropad_native_support import validate_lvgl, write_stubs
from macropad_wake_scenarios import scenarios
ROOT = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser()
p.add_argument('output', type=Path)
p.add_argument('--lvgl', type=Path, required=True)
p.add_argument('--ref', help='Baseline firmware source revision (tests remain current)')
a = p.parse_args()
validate_lvgl(a.lvgl)
a.output.mkdir(parents=True, exist_ok=True)
stubs = a.output/'stubs'
write_stubs(stubs)
def source(path):
    if a.ref:
        return subprocess.check_output(['git', 'show', f'{a.ref}:{path}'], cwd=ROOT, text=True)
    return (ROOT/path).read_text()
def function(src, name):
    m = re.search(r'^(?:static )?[a-zA-Z_][^\n;]*\b'+name+r'\([^;\n]*\)\s*\{', src, re.M)
    assert m, name
    end = src.index('{', m.start())+1
    depth = 1
    while depth:
        depth += (src[end]=='{')-(src[end]=='}')
        end += 1
    return src[m.start():end]+'\n'
hid = source('keyboards/ergohaven/hid.c')
hid = hid[hid.index('#    define EH_APP_LAYOUT_PROTOCOL_VERSION'):hid.index('\nhid_data_t *get_hid_data')].rsplit('#endif', 1)[0]
modes = source('keyboards/ergohaven/macropad/display_modes.c')
state = modes[modes.index('static uint32_t screen_timer'):modes.index('bool display_should_wake_on_usb_resume')]
bodies = ''.join(function(modes,n) for n in ['apply_screen_state','display_process_matrix_press','display_process_keyevent','volume_direction_for_keycode','display_process_encoder_event','display_housekeeping_task'])
if 'eh_screen_calc' in bodies:
    bodies = macropad_calc_guard(lambda path, name: function(source(path), name)) + bodies
if 'display_load_root();' in bodies:
    # Macropad layout remains a standalone LVGL screen. Only the shared
    # calculator view uses this root; don't redirect lv_scr_load in the probe.
    display = source('keyboards/ergohaven/src/display/eh_display.c')
    bodies = 'static lv_obj_t *display_root;\n' + function(display, 'display_load_root') + bodies
if 'void hid_app_layout_changed_kb(' in modes:
    bodies += function(modes,'hid_app_layout_changed_kb')
layout = source('keyboards/ergohaven/macropad/screen_layout.c')
labels = source('keyboards/ergohaven/src/display/eh_keycode_str.c')
screen = labels[labels.index('// Application-layout labels'):]
screen += layout[layout.index('static lv_obj_t *screen_layout;'):layout.index('enum {')]
screen += layout[layout.index('static bool     key_pressed'):layout.index('static uint8_t  button_style')]
screen += layout[layout.index('static uint8_t prev_layer ='):layout.index('static uint8_t screen_layout_control_for_label')]
for name in ['get_keycode','get_encoder_keycode','screen_layout_control_for_label','set_key_pressed','finish_key_press_animations','screen_layout_set_layer_name','screen_layout_header_name','screen_layout_builtin_key_icon','screen_layout_set_key_content','screen_layout_refresh_key_content','screen_layout_load','screen_layout_housekeep']:
    screen += function(layout,name)
template = (ROOT/'tests/ergohaven/macropad_wake.c').read_text()
# quantum.h now supplies report.h/util.h: prefer the actual QMK MAX over
# the legacy harness-only fallback, without changing any wake assertions.
max_stub = '#define MAX(a,b) ((a)>(b)?(a):(b))'
assert max_stub in template
template = template.replace(max_stub, '#ifndef MAX\n'+max_stub+'\n#endif')
if 'eh_screen_calc' in bodies:
    screen_type = 'typedef struct {void (*load)(void);void (*housekeep)(void);} eh_screen_t;'
    assert screen_type in template
    template = template.replace(screen_type, 'typedef struct {void (*init)(void);void (*load)(void);void (*housekeep)(void);} eh_screen_t;')
    template = template.replace('{screen_layout_load,screen_layout_housekeep}', '{.load=screen_layout_load,.housekeep=screen_layout_housekeep}')
    template = template.replace('{noop,noop}', '{.load=noop,.housekeep=noop}')
text = template.replace('SCREEN_STATE',state).replace('HID_PRODUCTION',firewall_source(source,keycodes_included=True)+hid).replace('DISPLAY_PRODUCTION',bodies).replace('LAYOUT_PRODUCTION',screen)
src = a.output/'wake.c'
src.write_text(text)
exe = a.output/'wake'
includes = [stubs,a.lvgl,ROOT/'keyboards/ergohaven',ROOT/'keyboards/ergohaven/macropad',ROOT,ROOT/'quantum',ROOT/'quantum/keymap_extras',ROOT/'quantum/sequencer']
fonts = []
for size in [20,28]:
    font = a.output/f'eh_font_montserrat_{size}.c'
    font.write_text(source(f'keyboards/ergohaven/src/display/fonts/eh_font_montserrat_{size}.c'))
    fonts.append(str(font))
cmd = ['gcc','-std=gnu11','-O1','-g','-Wall','-Wextra','-Werror','-Wno-type-limits','-fsanitize=undefined','-fno-sanitize-recover=all','-DLV_CONF_SKIP','-DEH_APP_LAYOUT_ENABLE','-DOS_DETECTION_ENABLE','-DLV_USE_LOG=1','-DLV_USE_ASSERT_MALLOC=1']
subprocess.run([*cmd,*['-I'+str(d) for d in includes],str(src),*fonts,*sorted(str(f) for f in (a.lvgl/'src').rglob('*.c')),'-lm','-o',str(exe)],check=True)
# Empty input must be rejected even if the executable is invoked directly.
empty = subprocess.run([str(exe)], input='', text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
(a.output/'empty-input.txt').write_text(empty.stdout)
assert empty.returncode != 0, 'zero-check run falsely succeeded'
# The host integration replays every prefix, including the initial sleep-only
# prefix. S asserts a real state transition and must count as executed coverage.
initial = subprocess.run([str(exe)], input='S\n', text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
(a.output/'initial-host-prefix.txt').write_text(initial.stdout)
assert initial.returncode == 0, initial.stdout
assert 'PASS 1 ' in initial.stdout, initial.stdout
total = 0
for name, commands in scenarios().items():
    (a.output/(name+'.stdin')).write_text(commands)
    result = subprocess.run([str(exe)], input=commands, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    (a.output/(name+'.txt')).write_text(result.stdout)
    print(name+': '+result.stdout, flush=True)
    result.check_returncode()
    match = re.search(r'PASS ([1-9][0-9]*) ', result.stdout)
    assert match, 'missing positive executed-check count'
    total += int(match[1])
print(f'PASS {len(scenarios())} deterministic wake scenarios, {total} checks; empty input rejected')
