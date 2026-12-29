#!/usr/bin/env python3
"""Micro left peer with a right USB master; actual housekeeping, RPC, journal and LCD core."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from test_phenom_lcd_detection import ROOT, detector_source, function
from test_phenom_lcd_wire import PRE
from test_phenom_lcd_contract import config_defines

# Mainloop runs on the left peer even when its pointing report callback has not run.
# Only hardware, the remote MCU's packet transport, and unrelated pointing settings are faked.
HW = r'''
#define PHENOM_MODULE_PROBE_INTERVAL_MS 250
#define PHENOM_MODULE_PROBE_STREAK_REQUIRED 2
#define pd_dprintf(...) ((void)0)
static bool phenom_touchpad_available,phenom_touchpad_initialized,phenom_trackball_available,phenom_trackball_initialized;
static bool phenom_applied_devices_valid;
static uint32_t phenom_applied_raw,phenom_last_probe_time;
static uint8_t phenom_probe_streak;
static unsigned probes,reset_count,rows,releases,encoder_rebinds;
static uint8_t backlight;
static bool adc0_high=true;
static void gpio_set_pin_input_high(uint8_t pin) {assert(pin==26);}
static bool gpio_read_pin(uint8_t pin) {assert(pin==26);return adc0_high;}
static uint32_t timer_elapsed32(uint32_t then) {return now-then;}
static bool phenom_probe_touchpad_present(void) {probes++;return false;}
static bool phenom_probe_trackball_present(void) {probes++;return false;}
static void encoder_quadrature_post_init(void) {assert(!phenom_lcd_owned());encoder_rebinds++;}
void phenom_lcd_ordinary_release(void) {assert(!phenom_lcd_owned());}
void phenom_lcd_bus_release(void) {assert(phenom_lcd_owned());releases++;}
void phenom_lcd_backlight(uint8_t b) {assert(phenom_lcd_owned());backlight=b;}
void phenom_lcd_output(uint8_t p,bool high) {assert(phenom_lcd_owned());if(p==23 && !high) reset_count++;}
void phenom_lcd_input(uint8_t p) {(void)p;}
bool phenom_lcd_read(uint8_t p) {(void)p;assert(false);return false;}
void phenom_lcd_delay_us(uint16_t us) {(void)us;assert(false);}
void phenom_lcd_probe_observe(uint32_t a,uint32_t b,bool ok) {(void)a;(void)b;(void)ok;assert(false);}
bool phenom_lcd_tx(bool data,const uint8_t *bytes,uint16_t n) {
 assert(phenom_lcd_owned() && !split_locked && bytes && n);
 if(data && n==480) rows++;
 return true;
}
// LCD core uses its shipped SM62 code paths. The scene producer is a
// deterministic one-row source; this is not LVGL or raster qualification.
bool phenom_lcd_tx_strip(const uint8_t window[11],const uint8_t *pixels,uint16_t n) {
 assert(phenom_lcd_owned() && !split_locked && window[0]==0x2a && window[5]==0x2b && window[10]==0x2c && pixels && n==480);
 rows++;
 return true;
}
bool phenom_lcd_render_flush(uint16_t x, uint16_t y, uint16_t width, uint16_t height,const uint8_t *pixels);
static bool seen_valid_view;
static phenom_clock_view_t scene_clock;
void phenom_sm62_set_clock(phenom_clock_view_t tick) {scene_clock=tick;}
void phenom_sm62_poll(uint32_t t) {(void)t;}
bool phenom_sm62_modes_due(uint32_t t) {(void)t;return false;}
void phenom_sm62_pause_animations(void) {}
void phenom_sm62_reset(void) {}
bool phenom_sm62_busy(void) {return rows<280;}
bool phenom_sm62_render(uint32_t t,uint8_t rotation,uint8_t layer,const char *name,
                       uint8_t lang,bool mac,uint8_t mods,uint8_t leds,bool caps,bool valid) {
 (void)t;(void)mac;(void)leds;(void)caps;
 assert(rotation==0);
 if(valid) {
  assert(layer==3 && !strcmp(name,"Right USB") && lang==1 && mods==0x22);
  seen_valid_view=true;
 }
 if(rows>=280) return true;
 static const uint8_t strip[480];
 return phenom_lcd_render_flush(0,rows,240,1,strip);
}
typedef uint32_t kb_settings_split_pointing_t;
typedef uint32_t kb_settings_led_colors_t;
static kb_settings_split_pointing_t get_split_pointing_settings(void) {return 0;}
static kb_settings_led_colors_t get_settings_led_colors(void) {return 0;}
static kb_settings_split_pointing_t phenom_synced_devices;
static kb_settings_led_colors_t phenom_synced_led_colors;
static struct {uint32_t raw;} phenom_via_config;
static bool phenom_synced_raw_valid,phenom_synced_devices_valid,phenom_synced_led_colors_valid;
static uint32_t phenom_synced_raw;
#define RPC_PHENOM_CONFIG 0
#define RPC_PHENOM_SPLIT_POINTING_SETTINGS 1
#define RPC_PHENOM_LED_COLORS 2
static void housekeeping_task_modules(void) {}
static void housekeeping_task_kb(void) {}
'''
MAIN = r'''
int main(void) {
 memset(flash,255,sizeof(flash));
 master=false;left=true;connected=true; // physical left, no USB; right sends the RPCs
 phenom_lcd_runtime_init();
 uint8_t settings[]={0,4,71,29,1,0,0,1},ack=0;
 dispatch(RPC_PHENOM_MODULE_SETTINGS,8,settings,1,&ack);
 housekeeping_task();
 assert(!phenom_lcd_owned() && !rows && !reset_count && !probes && "remote historic override cannot select LCD");
 assert(phenom_module_local_request(false)==4 && phenom_module_local_request(true)==0);
 phenom_lcd_view_t right_view={.layer=3,.name="Right USB",.lang=1,.mods=0x22,.clock={.hours=13,.minutes=21}};
 dispatch(RPC_PHENOM_LCD_VIEW,sizeof(right_view),&right_view,1,&ack);
 assert(ack);
 // A synchronized historic override and brightness cannot touch connector pins.
 settings[0]=4;settings[2]=72;ack=0;
 dispatch(RPC_PHENOM_MODULE_SETTINGS,8,settings,1,&ack);
 assert(!ack && !phenom_lcd_owned() && !split_locked && "RPC must not touch the connector");
 now=40;housekeeping_task();
 assert(!phenom_lcd_owned() && !reset_count && !rows && phenom_module_local_request(true)==4);
 adc0_high=false;

 for(unsigned i=0;i<650;i++) {
  now+=5;
  if(i%100==0) dispatch(RPC_PHENOM_LCD_VIEW,sizeof(right_view),&right_view,1,&ack);
  housekeeping_task();
 }
 assert(phenom_module_local_request(true)==4);
 assert(phenom_lcd_owned() && reset_count==1 && rows==280 && backlight==72 && !probes &&
        "left ADC0 must finish GRAM and illuminate from real housekeeping without a pointing report");
 assert(seen_valid_view && peer_view_valid && peer_view.clock.hours==13 && peer_view.mods==0x22);
 dispatch(RPC_PHENOM_MODULE_SETTINGS,8,settings,1,&ack);assert(ack);
 connected=false;now+=5;housekeeping_task();
 assert(phenom_lcd_owned() && !peer_view_valid && backlight==72 && "link loss must not revoke a physically present LCD");
 connected=true;
 // The peer clock can lag a newly received activity timestamp. The QMK
 // elapsed API returns the modular difference as an unsigned value.
 activity_elapsed=now-(now+2u);
 housekeeping_task();
 assert(backlight==72 && "a future split activity timestamp must not blank the active LCD");
 activity_elapsed=1;now+=3;housekeeping_task();
 assert(backlight==72 && reset_count==1);
 // A genuine one-minute idle deadline still expires, including across wrap.
 const uint32_t last_activity=UINT32_MAX-1000u;
 now=58998u;activity_elapsed=now-last_activity;housekeeping_task();
 assert(activity_elapsed==59999u && backlight==72);
 now++;activity_elapsed=now-last_activity;housekeeping_task();
 assert(activity_elapsed==60000u && !backlight);
 now++;activity_elapsed=0;housekeeping_task();
 assert(backlight==72 && reset_count==1);
 settings[0]=0;ack=0;
 dispatch(RPC_PHENOM_MODULE_SETTINGS,8,settings,1,&ack);
 housekeeping_task();assert(phenom_lcd_owned());
 adc0_high=true;now+=10;housekeeping_task();assert(phenom_lcd_owned());
 now+=40;housekeeping_task();
 assert(!phenom_lcd_owned() && releases==1 && !backlight && encoder_rebinds==2 && !probes);
 assert(phenom_module_local_request(false)==4 && "left release must not change right selection");
}
'''


def omit(text, *names):
    # The wire fixture doubles the panel core. This test links the actual core.
    for name in names:
        text = text.replace(function(text, name), '')
    return text


class LcdLifecycle(unittest.TestCase):
    def test_micro_left_peer_right_usb(self):
        src = ROOT / 'keyboards/ergohaven/src'
        points = ROOT / 'keyboards/ergohaven/phenom_micro/rev1'
        pointing = (src / 'phenom_pointing.c').read_text()
        keyboard = (ROOT / 'quantum/keyboard.c').read_text()
        pre = omit(PRE, 'phenom_lcd_owned', 'phenom_lcd_select', 'phenom_lcd_probe_snapshot',
                   'phenom_lcd_backlight', 'phenom_lcd_set_clock', 'phenom_lcd_set_status', 'phenom_lcd_task')
        elapsed_stub = 'static uint32_t last_input_activity_elapsed(void) {return 7;}'
        self.assertEqual(pre.count(elapsed_stub), 1)
        pre = pre.replace(elapsed_stub, 'static uint32_t activity_elapsed=7;\n'
                          'static uint32_t last_input_activity_elapsed(void) {return activity_elapsed;}')
        flash = (ROOT / 'tests/ergohaven/phenom_module_native.c').read_text().split('static unsigned attempts;')[0]
        eh = '\n'.join(line for line in (src / 'eh_split_sync.h').read_text().splitlines() if not line.startswith('#'))
        runtime = '\n'.join(line for name in ('phenom_lcd_diagnostics.c', 'phenom_lcd_runtime.c')
                            for line in (src / name).read_text().splitlines() if not line.startswith('#include'))
        platform = (src / 'phenom_lcd_platform.c').read_text()
        marker_start = platform.index('#ifdef PHENOM_LCD_ADC0_MARKER')
        marker_end = platform.index('#endif', marker_start) + len('#endif')
        marker = platform[marker_start:marker_end]
        config = config_defines(points)
        self.assertIn('#define PHENOM_LCD_ADC0_MARKER', config.splitlines())
        with tempfile.TemporaryDirectory() as work:
            source = Path(work) / 'lifecycle.c'
            binary = Path(work) / 'lifecycle'
            source.write_text('\n'.join((pre, flash, eh, runtime, HW, marker,
                                         detector_source(pointing, ensure=False),
                                         # This probe never delivers legacy settings RPCs; the
                                         # deferred mailbox has its own production-backed fixture.
                                         'static void phenom_legacy_sync_task(void) {}',
                                         function(pointing, 'housekeeping_task_user'),
                                         function(keyboard, 'housekeeping_task'), MAIN)))
            subprocess.run([os.environ.get('CC', 'gcc'), '-std=c11', '-Wall', '-Wextra', '-Werror',
                            '-Wno-unused-variable', '-Wno-unused-function', '-Wno-misleading-indentation',
                            '-fsanitize=undefined', '-fno-sanitize-recover=all', '-DPHENOM_LCD_SM62_ENABLE',
                            '-DPHENOM_LCD_SM62_MODES', '-DPHENOM_LCD_ADC0_MARKER', '-I' + str(src), str(source),
                            *(str(src / name) for name in ('phenom_lcd.c', 'phenom_module.c', 'phenom_module_storage.c')),
                            '-o', str(binary)], check=True)
            subprocess.run([str(binary)], check=True)


if __name__ == '__main__':
    unittest.main()
