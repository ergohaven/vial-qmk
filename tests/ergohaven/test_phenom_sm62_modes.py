#!/usr/bin/env python3
"""Production Phenom LCD mode raster and cooperative service checks."""
import sys
import test_phenom_sm62 as prod

prod.C = prod.C[:prod.C.index('int main(')] + r'''
extern void phenom_lcd_set_display_settings(const uint8_t settings[22], bool left) __attribute__((weak));
extern void phenom_lcd_set_media(bool,const char *,const char *,uint32_t,uint32_t) __attribute__((weak));
extern bool phenom_sm62_busy(void);
static bool keys[10][8];
static uint8_t expected[280][480];
static uint8_t timeout;
static unsigned activity;
bool phenom_sm62_matrix_on(uint8_t row,uint8_t col) {return keys[row][col];}
uint16_t phenom_sm62_keycode(uint8_t layer,uint8_t row,uint8_t col) {return 4+(layer+row+col)%26;}
void phenom_sm62_keycode_str(char *text,uint16_t code) {snprintf(text,32,"%c",'A'+code-4);}
static uint8_t settings[22] = {0,0,20,0,0, 0,0,20,0,0, 1,1, 244,1,244,1, 1,1,0,0,0,0};
static void tick(void) {
 unsigned start=strips;
 phenom_lcd_task(t,100,timeout,0,12,"MAIN",true,true,t-activity);
 assert(strips-start<=1);
}
static void settle(void) { for (unsigned i=0;i<700;i++) tick(); }
static void remember(void) {memcpy(expected,raster,sizeof(raster));}
static bool same(void) {return !memcmp(expected,raster,sizeof(raster));}
int main(void) {
 status(0,false,0,0,false,true); phenom_lcd_select(true,0);
 phenom_lcd_task(0,100,0,0,12,"MAIN",true,true,0);
 phenom_lcd_task(10,100,0,0,12,"MAIN",true,true,10);
 phenom_lcd_task(130,100,0,0,12,"MAIN",true,true,130);
 settle(); assert(bl==100);
 memcpy(before,raster,sizeof(raster));
 settings[0]=2;
 if(phenom_lcd_set_display_settings) phenom_lcd_set_display_settings(settings,true);
 settle(); assert(memcmp(before,raster,sizeof(raster)) && "Orbit changes actual panel pixels");
 unsigned count=transfers;
 remember();
 t+=49; settle(); assert(transfers==count && same());
 // The first deadline shows the already-published load frame, as on SM62.
 t+=1; settle(); assert(same());
 t+=50; settle(); assert(transfers>count && !same());
 for(unsigned i=0;i<5;i++){t+=50;settle();}
 unsigned body=0;
 for(unsigned y=28;y<252;y++) for(unsigned x=0;x<240;x++)
   if(raster[y][2*x]!=raster[251][478] || raster[y][2*x+1]!=raster[251][479]) ++body;
 assert(body>100 && "must reach the real ship, not just its starfield");
 remember();count=transfers;settle();assert(same() && count==transfers);
 // The opposite half's matrix is irrelevant to this panel's temporary Layout.
 settings[3]=1;phenom_lcd_set_display_settings(settings,true);
 keys[6][0]=true;settle();assert(same());keys[6][0]=false;
 // A local key must interrupt an in-flight Orbit refresh. Orbit damage
 // starts below the header; the new Layout starts its full frame at row 0.
 t+=50;unsigned orbit_start=strips;tick();
 assert(strips==orbit_start+1 && row>2 && phenom_sm62_busy());
 keys[3][5]=true;tick();
 assert(strips==orbit_start+2 && row==2 && "first transfer after a local press must start Layout, not continue Orbit");
 keys[3][5]=false;tick();settle();assert(!same());
 remember();t+=40;settle();assert(!same() && "SM62 release fade advances");
 t+=600;settle(); assert(memcmp(raster,before,sizeof(raster)));
 // A complete debounced tap between display polls must survive as on SM62.
 extern void phenom_sm62_keyevent(bool,uint8_t,uint8_t,bool,uint32_t) __attribute__((weak));
 remember();
 if(phenom_sm62_keyevent) {
   phenom_sm62_keyevent(true,3,5,true,t);
   phenom_sm62_keyevent(true,3,5,false,t+1);
 }
 t+=2; tick(); assert(phenom_sm62_busy() && "complete tap between polls must enter Layout");
 settle();
 static uint8_t tap_pixels[280][480]; memcpy(tap_pixels,raster,sizeof(raster));
 t+=50;settle();
 // Same Layout and same focused key window, but no remaining color fade.
 assert(!memcmp(tap_pixels,raster,26*480) && "header is not the key feedback oracle");
 assert(memcmp(&tap_pixels[26],&raster[26],(252-26)*480) && "short tap must transmit key pixels, not just a header");
 // Permanent Layout reads live keycodes and responds to local matrix holds.
 settings[0]=3;phenom_lcd_set_display_settings(settings,true);settle();remember();
 keys[1][2]=true;settle();assert(!same());keys[1][2]=false;settle();
 t+=200;settle();count=transfers; settle();assert(count==transfers);
 // Real player text/progress and fallback; an identical heartbeat is quiet.
 settings[0]=1;settings[3]=0;phenom_lcd_set_display_settings(settings,true);settle();remember();
 assert(phenom_lcd_set_media);
 phenom_lcd_set_media(true,"Орбита","Исполнитель",45,150);
 t+=100;settle();assert(!same());
 remember();count=transfers;
 phenom_lcd_set_media(true,"Орбита","Исполнитель",45,150);
 t+=100;settle();assert(same() && transfers==count);
 // The progress bar and time should clear independently of the title.
 phenom_lcd_set_media(true,"Орбита","Исполнитель",0,0);
 t+=100;settle();
 assert(memcmp(raster[194],expected[194],sizeof(raster[194])) && "expired progress must clear the filled bar");
 assert(!memcmp(raster[115],expected[115],sizeof(raster[115])) && "expired progress must leave the title alone");
 phenom_lcd_set_media(true,"Very long track name / Recorded title longer than the viewport", "",45,150);
 t+=100;settle();remember();
 t+=350;settle();assert(!same() && "SM62 marquee advances on a completed-frame lease");
 phenom_lcd_set_media(false,NULL,NULL,0,0);
 t+=100;settle();assert(!same());
 // A timed-out panel must not walk animation rows or blank settings.
 settings[0]=2;phenom_lcd_set_display_settings(settings,true);settle();count=transfers;
 t+=60000;timeout=1;activity=60000;settle();assert(count==transfers && !bl);
 activity=0;tick();assert(!bl && count<transfers && "wake must start a fresh frame while still dark");
 settle();assert(bl==100);
 // Screen-off shares the blanking boundary with inactivity timeout.
 settings[20]=1;phenom_lcd_set_display_settings(settings,true);
 unsigned off_count=transfers;
 phenom_lcd_task(t,0,timeout,0,12,"MAIN",true,true,t);
 assert(!bl && transfers==off_count);
 settings[20]=0;phenom_lcd_set_display_settings(settings,true);
 tick();assert(!bl && transfers>off_count);settle();assert(bl==100);
 settings[0]=0;phenom_lcd_set_display_settings(settings,true);settle();
 assert(bl==100 && !memcmp(raster,before,sizeof(raster)) && "Clock restores the existing Phenom status raster");
 puts("PASS actual Clock/Orbit/Player/Layout rasters, local quick tap/fade, bounded strip lease and power gates");
}
'''
# Reuse the pinned LVGL build, adding exactly the scene sources from QMK rules.
import subprocess
root = prod.ROOT
board = root / 'keyboards/ergohaven'
scenes = board / 'src/phenom_sm62'
run = subprocess.run

def run_with_modes(command, *args, **kwargs):
    if command[0] == 'gcc' and str(scenes / 'bridge.c') in command and '--baseline-modes' not in sys.argv:
        orbit = board/'sm62/screen_orbit_exact.c' if '-DPHENOM_LCD_QP_REFRESH' in command else scenes/'orbit.c'
        extra = [orbit, *(scenes / f'{name}.c' for name in ('geometry', 'player', 'layout'))]
        extra += [board/'sm62/player_fonts.c', board/'src/display/space_mission_anim.c',
                  board/'src/display/fonts/eh_font_iosevka_18.c', board/'macropad/sm62_layer_04.c']
        extra += [board/'macropad'/f'sm62_font_zen_{name}.c' for name in ('medium_17','medium_28','regular_24','bold_24')]
        command = command[:1] + ['-DPHENOM_LCD_SM62_MODES', '-I'+str(root/'quantum'), *map(str,extra)] + command[1:]
    return run(command, *args, **kwargs)

if __name__ == '__main__':
    prod.subprocess.run = run_with_modes
    try:
        result = prod.main()
    finally:
        prod.subprocess.run = run
    sys.exit(result)
