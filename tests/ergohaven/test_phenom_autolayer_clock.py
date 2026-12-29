#!/usr/bin/env python3
"""Exercise Phenom's profile/name projection and Clock raster with no key input."""
import sys
import test_phenom_qp_refresh as fixture

prod = fixture.prod
src = prod.ROOT / 'keyboards/ergohaven/src'
runtime = (src / 'phenom_lcd_runtime.c').read_text()
start = runtime.index('        view.layer=get_current_layer();')
end = runtime.index('        const hid_data_t *host', start)
name_projection = runtime[start:end]

prod.C = prod.C[:prod.C.index('static unsigned scans, key_at, first_feedback;')] + r'''
#define EH_APP_LAYOUT_ENABLE
#include <lvgl.h>
static bool app_live;
static const char *app_profile, *app_layer;
static uint8_t get_current_layer(void) {return 0;}
static const char *layer_name(uint8_t layer) {assert(!layer);return "Base";}
const char *hid_app_layout_profile_name(void) {return app_live ? app_profile : "Default";}
bool hid_app_layout_get_name(uint8_t layer,char *name,uint8_t size) {
 assert(!layer);
 if (!app_live || !app_layer) return false;
 snprintf(name,size,"%s",app_layer);return true;
}
void protocol_keyboard_task(void);
void keyboard_task(void) {}
void sm62_diag_star(void) {}
void phenom_lcd_matrix_service(void) {}
uint32_t phenom_lcd_refresh_clock_us(void) {return 1000*t;}
static void project(char name_out[16],char profile_out[23]) {
 struct {uint8_t layer;char name[16], profile[23];} view={0};
''' + name_projection + r'''
 strcpy(name_out,view.name);strcpy(profile_out,view.profile);
}
static const char *drawn_name="Base";
static void turn(void) {
 unsigned start=strips;
 phenom_lcd_task(t,100,0,0,0,drawn_name,true,true,t);
 assert(strips-start<=1);
}
static void drain(void) {for(unsigned i=0;i<80;i++) turn();}
static bool has_label(lv_obj_t *obj,const char *label) {
 if (lv_obj_has_flag(obj,LV_OBJ_FLAG_HIDDEN)) return false;
 if (lv_obj_check_type(obj,&lv_label_class) && !strcmp(lv_label_get_text(obj),label)) return true;
 for(unsigned i=0;i<lv_obj_get_child_cnt(obj);++i) if(has_label(lv_obj_get_child(obj,i),label)) return true;
 return false;
}
int main(int argc,char **argv) {
 (void)argv;assert(argc==2); (void)timeout;(void)activity;(void)expected;(void)max_pixels;(void)save;
 protocol_keyboard_task(); status(0,false,0,0,false,true);
 phenom_lcd_set_display_settings(settings,true);
 phenom_lcd_set_profile_name("Default");phenom_lcd_select(true,0);
 t=0;turn(); t=10;turn(); t=130;turn(); t=250;turn(); t=251;drain();
 assert(bl==100);
 unsigned steady=strips;
 drain();assert(steady==strips);
 memcpy(expected,raster,sizeof(raster));
 phenom_lcd_set_profile_name("Google Chrome");
 drain();assert(steady<strips && memcmp(expected,raster,sizeof(raster)) && "profile change alone must repaint the clock");
 steady=strips;phenom_lcd_set_profile_name("Google Chrome");
 drain();assert(steady==strips && "identical profile should not repaint");
 phenom_lcd_set_profile_name("Notepad");
 drain();assert(steady<strips);
 steady=strips;phenom_lcd_set_profile_name("Default");
 drain();assert(steady<strips && has_label(lv_scr_act(),"Default") && "Default must reach the visible clock");
 char name[16],profile[23];
 project(name,profile);assert(!strcmp(name,"Base") && !strcmp(profile,"Default"));
 app_live=true;app_profile="Chrome";app_layer="Browsing";
 project(name,profile);assert(!strcmp(name,"Browsing") && !strcmp(profile,"Chrome"));
 drawn_name=name;phenom_lcd_set_profile_name(profile);drain();
 assert(memcmp(expected,raster,sizeof(raster)));
 static uint8_t active[280][480];memcpy(active,raster,sizeof(raster));
 steady=strips;app_layer="Navigation";project(name,profile);drain();
 assert(steady<strips && memcmp(active,raster,sizeof(raster)) && "layer name alone updates Clock pixels");
 app_layer=NULL;project(name,profile);assert(!strcmp(name,"Base"));
 app_live=false;project(name,profile);phenom_lcd_set_profile_name(profile);drain();
 assert(has_label(lv_scr_act(),"Default") && has_label(lv_scr_act(),"Base"));
 puts("PASS idle Clock repaints on profile and layer-name changes; identical heartbeats stay quiet; Default restores native label");
}
'''
if __name__ == '__main__':
    if '--qp' not in sys.argv:
        raise SystemExit('requires the integrated QP path')
    prod.subprocess.run = fixture.run
    sys.exit(prod.main())
