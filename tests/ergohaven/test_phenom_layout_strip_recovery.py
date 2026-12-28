#!/usr/bin/env python3
"""Phenom: preserve a lit peer Layout across one failed window transfer."""
import sys

import test_phenom_qp_refresh as fixture

pre = fixture.prod.C.split('static unsigned scans, key_at, first_feedback;', 1)[0]
pre = pre.replace('static bool on_bus;', 'static bool on_bus;\nstatic uint8_t attempted_window[11];')
pre = pre.replace('++strips;', 'memcpy(attempted_window, window, sizeof(attempted_window)); ++strips;')
fixture.prod.C = pre + r'''
static unsigned scans;
static uint8_t layer=1;
void protocol_keyboard_task(void);
void keyboard_task(void) {}
void sm62_diag_star(void) {}
void phenom_lcd_matrix_service(void) { assert(!on_bus && strips == scans+1); ++scans; }
static void turn(void) {
 unsigned start=strips;
 phenom_lcd_task(t,100,0,0,layer,"LAYOUT",false,true,t);
 assert(strips-start<=1 && strips==scans && !on_bus);
}
static void drain(void) {for(unsigned i=0;i<100;++i) turn();}
static void init_ticks(void) {
 turn(); t+=10; turn(); t+=120; turn(); t+=120; turn(); turn();
}
int main(int argc,char **argv) {
 (void)argv;assert(argc==2);
 protocol_keyboard_task(); status(0,false,0,0,false,true);
 settings[0]=3; phenom_lcd_set_display_settings(settings,true);
 phenom_lcd_select(true,0);
 t=0;init_ticks();drain();assert(bl==100);
 memcpy(expected,raster,sizeof(raster));
 // The new peer layer is the effect of holding MO; a failed transfer is
 // injected at the SPI boundary, not asserted to be the hardware cause.
 ++layer;
 unsigned start=strips;
 fail=true;turn();assert(strips==start+1);
 assert(bl==100 && "a single failed window on a lit Layout must not trip the full PWM/reset path");
 uint8_t first_window[11]; memcpy(first_window,attempted_window,sizeof(first_window));
 fail=false;turn();assert(strips==start+2 && bl==100);
 assert(!memcmp(first_window,attempted_window,sizeof(first_window)) && "retry the same window, not the next one");
 drain(); assert(memcmp(expected,raster,sizeof(raster)) && bl==100);
 // The final visible image must match a clean repaint of the same view.
 memcpy(expected,raster,sizeof(raster));
 phenom_lcd_select(false,t); phenom_lcd_select(true,t);
 init_ticks();drain();assert(bl==100 && !memcmp(expected,raster,sizeof(raster)));
 // A genuinely persistent fault still takes the existing dark reset path.
 ++layer;
 fail=true;turn();assert(bl==100);
 turn();assert(!bl);
 fail=false;++t;init_ticks();drain();assert(bl==100);
 puts("PASS lit peer Layout: repeat exact band once, keep backlight on, persistent failure still resets and recovers");
}
'''

if __name__ == '__main__':
    sys.argv.append('--qp')
    fixture.prod.subprocess.run = fixture.run
    sys.exit(fixture.prod.main())
