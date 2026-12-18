#!/usr/bin/env python3
"""Exercise the shared SM62 starfield via Phenom's production row scheduler."""
import sys
import test_phenom_sm62 as prod

prod.C = prod.C[:prod.C.index('int main(')] + r'''
extern void phenom_sm62_set_clock_stars(bool enabled) __attribute__((weak));
static void settle(void) { for (unsigned i = 0; i < 700; ++i) phenom_lcd_task(t,100,0,0,12,"MAIN",true,true,t); }
int main(void) {
 status(0,false,0,0,false,true); phenom_lcd_select(true,0);
 phenom_lcd_task(0,100,0,0,12,"MAIN",true,true,0);
 phenom_lcd_task(10,100,0,0,12,"MAIN",true,true,10);
 phenom_lcd_task(130,100,0,0,12,"MAIN",true,true,130);
 if (phenom_sm62_set_clock_stars) phenom_sm62_set_clock_stars(true);
 settle(); assert(bl==100);
 memcpy(before,raster,sizeof(raster)); unsigned count=transfers;
 t+=49; settle(); assert(transfers==count);
 t+=1; settle(); assert(transfers>count && "clock starfield must advance at 50ms");
 assert(memcmp(before,raster,sizeof(raster)));
 count=transfers; settle(); assert(transfers==count && "no catch-up at the same timestamp");
 t+=60000;
 for (unsigned i=0;i<700;i++) phenom_lcd_task(t,100,1,0,12,"MAIN",true,true,t-60000);
 assert(!bl && transfers==count && "timed-out panel must not schedule an animation frame");
 settle(); assert(bl==100 && transfers>count);
 count=transfers;
 if (phenom_sm62_set_clock_stars) phenom_sm62_set_clock_stars(false);
 settle(); assert(transfers>count);
 count=transfers; t+=500; settle(); assert(transfers==count && "disabled stars render no idle updates");
 puts("PASS production clock stars cadence, no catch-up, explicit disable and idle draw gate");
}
'''
if __name__ == '__main__':
    sys.exit(prod.main())
