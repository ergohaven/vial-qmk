#!/usr/bin/env python3
"""Phenom LCD caller + pinned LVGL + shared QP flush, with modeled hardware."""
import sys
from pathlib import Path
import test_phenom_sm62_modes as modes

prod = modes.prod
preamble = prod.C[:prod.C.index('static void tick(void)')]
preamble = preamble.replace('h<=8 && count==2*w*h && count<=1120', 'count==2*w*h && count<=13440')
preamble = preamble.replace('static unsigned transfers, strips;', 'static unsigned transfers, strips, max_pixels; static bool on_bus;')
preamble = preamble.replace('++strips;', '++strips; if (w*h > max_pixels) max_pixels = w*h; on_bus = true;')
preamble = preamble.replace('if(!phenom_lcd_tx(false,window,1)', 'if(!phenom_lcd_tx(false,window,1)').replace('window+10,1)) return false;', 'window+10,1)) { on_bus=false; return false; }').replace('2*w)) return false;\n  return true;', '2*w)) { on_bus=false; return false; }\n  on_bus=false; return true;')
prod.C = preamble + r'''
static unsigned scans, key_at, first_feedback;
static bool detach, trigger;
void protocol_keyboard_task(void);
void keyboard_task(void) {}
uint32_t phenom_lcd_refresh_clock_us(void) {return 1000*t;}
void phenom_lcd_matrix_service(void) {
 assert(!on_bus && strips == scans+1); ++scans;
 if (trigger) {
   trigger=false; key_at=strips;
   extern void phenom_sm62_keyevent(bool,uint8_t,uint8_t,bool,uint32_t);
   phenom_sm62_keyevent(true,3,5,true,t);
   phenom_sm62_keyevent(true,3,5,false,t+1);
 }
 if(detach) phenom_lcd_select(false,t);
}
static void turn(void) {
 unsigned start=strips;
 phenom_lcd_task(t,100,timeout,0,12,"MAIN",true,true,t-activity);
#ifdef PHENOM_LCD_QP_REFRESH
 assert(strips-start<=1);
#else
 (void)start;
#endif
 assert(scans==strips && !on_bus);
}
static void drain(void) { for(unsigned i=0;i<280;i++) turn(); }
int main(int argc,char **argv) {
 assert(argc==2); (void)first_feedback;
 protocol_keyboard_task(); status(0,false,0,0,false,true);
 settings[0]=2; settings[3]=1;
 phenom_lcd_set_display_settings(settings,true);
 phenom_lcd_select(true,0);
 t=0;turn(); t=10;turn(); t=130;turn(); t=250;turn(); t=251;turn();
 t=252; turn(); assert(!bl && phenom_sm62_busy()); drain();
 printf("boot: %u transported bands, max %u pixels, %u post-TX services\n",strips,max_pixels,scans);fflush(stdout);
 assert(bl==100 && strips==10 && max_pixels==6720 && "use linked SM62 QP /10 RGB565 draw band");
 save(argv[1],"qp-orbit");
 t+=50; drain();
 t+=50; trigger=true; turn(); assert(key_at && phenom_sm62_busy());
 t+=2; turn(); assert(strips==key_at+1 && row==28 && "next window must start Layout, not Orbit continuation");
 drain(); save(argv[1],"qp-layout"); memcpy(expected,raster,sizeof(raster));
 t+=60;drain();
 assert(!memcmp(expected,raster,26*480));
 assert(memcmp(expected+26,raster+26,(252-26)*480) && "debounced tap must change transmitted key pixels");
 settings[0]=0;settings[3]=0;phenom_lcd_set_display_settings(settings,true);
 t+=600;fail=true;turn();assert(!bl);fail=false;
 t+=1;turn();t+=10;turn();t+=120;turn();t+=120;turn();turn();
 assert(!bl);drain();assert(bl==100);save(argv[1],"qp-clock");
 unsigned steady=strips;drain();assert(strips==steady);
 status(1,true,7,3,false,true);detach=true;turn();
 assert(!bl && !phenom_lcd_owned());steady=strips;drain();assert(strips==steady);
 puts("PASS QP bands, post-TX service, Orbit interruption and tap raster, failure/recovery, idle, detach");
}
'''

def run(command, *args, **kwargs):
    if command[0] == 'gcc' and str(modes.scenes / 'bridge.c') in command:
        cache = Path(prod.os.environ['AGENT_BUILD_CACHE']) / 'phenom-sm62-native'
        (cache/'keyboard.h').write_text('#include <stdbool.h>\nvoid keyboard_task(void);\n')
        command = [*command, '-DPHENOM_LCD_SM62_INPUT_SERVICE', str(modes.board/'sm62/display_input.c')]
        if '--qp' in sys.argv:
            command += ['-DPHENOM_LCD_QP_REFRESH', str(prod.ROOT/'quantum/painter/lvgl/qp_lvgl.c')]
    return modes.run_with_modes(command, *args, **kwargs)

if __name__ == '__main__':
    prod.subprocess.run = run
    sys.exit(prod.main())
