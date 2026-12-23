#!/usr/bin/env python3
"""Actual three production detector/owner state helpers; only sensor/GPIO/time boundaries mocked."""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[2]
def function(text,name):
    m=re.search(r'^(?:static )?(?:void|bool|int|uint8_t|phenom_module_t) '+name+r'\([^\n]*\) \{',text,re.M)
    if not m: raise ValueError(name)
    end=text.index('{',m.start())+1; depth=1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}'); end+=1
    return text[m.start():end]
def detector_source(text, *, ensure=True):
    enum=re.search(r'typedef enum \{\s+PHENOM_MODULE_AUTO.*?\} phenom_module_t;',text,re.S)
    assert enum is not None, 'missing production module enum'
    state='static phenom_module_t phenom_detected_module=PHENOM_MODULE_NONE,phenom_last_probed_module=PHENOM_MODULE_NONE;'
    names=['phenom_pick_module','phenom_commit_module_probe']
    if 'static bool phenom_update_lcd_owner(' in text:
        state+='\n'+text[text.index('static bool phenom_shared_pins_parked;'):text.index('bool encoder_quadrature_pins_available(')]
        names.extend(('encoder_quadrature_pins_available', 'phenom_update_lcd_owner'))
    names.append('phenom_detect_modules')
    if ensure:
        names.extend(('phenom_get_active_module','phenom_ensure_selected_module_ready'))
    return '\n'.join((enum.group(),state,*(function(text,name) for name in names)))
PRE=r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <assert.h>
#define PHENOM_LCD_ENABLE
#ifndef PHENOM_DISPLAY_OVERRIDE
#define PHENOM_DISPLAY_OVERRIDE 4
#define PHENOM_MODULE_REQUEST_UNAVAILABLE UINT8_MAX
#endif
#define PHENOM_MODULE_PROBE_INTERVAL_MS 250
#define PHENOM_MODULE_PROBE_STREAK_REQUIRED 2
#define pd_dprintf(...) ((void)0)
static unsigned touch_probes, ball_probes, lcd_probes, sensor_inits;
static uint8_t request;
static bool owned, lcd_reply, left=true;
static uint32_t now;
static bool phenom_touchpad_available,phenom_touchpad_initialized,phenom_trackball_available,phenom_trackball_initialized;
static uint32_t phenom_applied_raw,phenom_last_probe_time;
static bool phenom_applied_devices_valid;
static uint8_t phenom_probe_streak;
static uint8_t phenom_module_local_request(bool l) {assert(l==left);return request;}
static bool is_keyboard_left(void) {return left;}
static void encoder_quadrature_post_init(void) {assert(!owned);}
static bool phenom_lcd_owned(void) {return owned;}
static void phenom_lcd_select(bool b,uint32_t t) {(void)t;owned=b;}
static bool phenom_lcd_probe(void) {lcd_probes++;return lcd_reply;}
static bool phenom_probe_touchpad_present(void) {touch_probes++;return true;}
static bool phenom_probe_trackball_present(void) {ball_probes++;return true;}
static bool phenom_detect_touchpad(void) {sensor_inits++;return true;}
static bool phenom_detect_trackball(void) {sensor_inits++;return true;}
static uint32_t timer_read32(void) {return now;}
static uint32_t timer_elapsed32(uint32_t t) {return now-t;}
'''
MAIN=r'''
static void phenom_lcd_ordinary_release(void) { assert(!owned); }
'''
SEQUENCE=r'''
int main(void) {
 request=4; phenom_ensure_selected_module_ready(true);
 assert(!owned && touch_probes==1 && ball_probes==1 && sensor_inits==1);
 for (request=0; request<=4; ++request) {
  unsigned sensor_inits_before=sensor_inits;
  phenom_ensure_selected_module_ready(false);
  assert(touch_probes==1u+request && ball_probes==1u+request && "journal selectors must not bypass release throttle");
  now+=250; phenom_ensure_selected_module_ready(false);
  assert(!owned && phenom_detected_module==3 && touch_probes==2u+request && ball_probes==2u+request);
  assert(sensor_inits==sensor_inits_before && !lcd_probes);
 }
 puts("PASS: no marker means no LCD acquisition, independently of historical journal selectors");
}
'''
class Detector(unittest.TestCase):
 def test_three_production_detectors(self):
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)
   for variant in ('phenom','phenom_mini','phenom_micro'):
    s=(ROOT/f'keyboards/ergohaven/{variant}/rev1/pointing.c').read_text()
    (p/'test.c').write_text(PRE+MAIN+detector_source(s)+SEQUENCE)
    subprocess.run([os.getenv('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable',str(p/'test.c'),'-o',str(p/'test')],check=True)
    subprocess.run([str(p/'test')],check=True); print(variant, 'PASS')
if __name__=='__main__': unittest.main()
