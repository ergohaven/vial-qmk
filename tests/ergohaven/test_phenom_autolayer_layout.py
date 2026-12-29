#!/usr/bin/env python3
"""Phenom: the Layout screen uses the live effective binding on both halves."""
import sys
import test_phenom_qp_refresh as fixture
from run_phenom_micro_layout_focus import function

prod = fixture.prod
src = prod.ROOT / 'keyboards/ergohaven/src'
input_source = (src / 'phenom_sm62/qmk_input.c').read_text()
runtime = (src / 'phenom_lcd_runtime.c').read_text()
view_schema = runtime[runtime.index('// Internal RPC only;'):runtime.index('// The serial dispatcher already holds')]
layout_input = input_source[input_source.index('#ifdef EH_APP_LAYOUT_MATRIX_ENABLE'):input_source.index('void phenom_sm62_keycode_str')]
preamble = prod.C[:prod.C.index('static unsigned scans, key_at, first_feedback;')]
start = preamble.index('uint16_t phenom_sm62_keycode(')
end = preamble.index('\nvoid phenom_sm62_keycode_str(', start)
preamble = preamble[:start] + preamble[end+1:]
start = preamble.index('void phenom_sm62_keycode_str(')
end = preamble.index('\n', start)
preamble = preamble[:start] + r'''void phenom_sm62_keycode_str(char *text,uint16_t code) {
    strcpy(text,code==30?"1":code==10?"G":code==11?"H":"?");
}''' + preamble[end:]
prod.C = '#define EH_APP_LAYOUT_MATRIX_ENABLE\n' + preamble + r'''
#include <lvgl.h>
#include "phenom_sm62/modes.h"
#define MATRIX_ROWS 10
#define MATRIX_COLS 8
#define DYNAMIC_KEYMAP_LAYER_COUNT 16
#define RPC_M2S_BUFFER_SIZE 255
#define LAYER_LABEL_SIZE 16
#define SPLIT_DISPLAY_PROFILE_BYTES 23
#define KC_TRNS 1
#define KC_NO 0
#define KC_G 10
#define KC_H 11
#define KC_1 30
static bool app_active;
static uint16_t app_code, app_peer_code;
static bool hid_app_layout_get_combo_keycode(uint8_t row,uint8_t col,uint16_t *out) {
 if (!app_active || (row!=2 && row!=7) || col!=0) return false;
 *out=row==2 ? app_code : app_peer_code;
 return true;
}
static uint16_t dynamic_keymap_get_keycode(uint8_t layer,uint8_t row,uint8_t col) {
 if (layer==1) return KC_TRNS;
 return (row==2 && !col) ? KC_G : (row==7 && !col) ? KC_H : KC_NO;
}
void protocol_keyboard_task(void);
void keyboard_task(void) {}
void sm62_diag_star(void) {}
void phenom_lcd_matrix_service(void) {}
uint32_t phenom_lcd_refresh_clock_us(void) {return 1000*t;}
''' + layout_input + view_schema + r'''
typedef struct { uint8_t sequence, part, bytes[46]; } phenom_media_packet_t;
static void media_receive(const void *in,void *out) {(void)in;(void)out;assert(false);}
static void eh_sync_settings_ack(uint8_t size,void *out) {assert(size==1);*(uint8_t*)out=1;}
#define timer_read32() (t)
''' + function(runtime, 'view_rpc') + r'''
static bool has_label(lv_obj_t *obj,const char *label) {
 if (lv_obj_has_flag(obj,LV_OBJ_FLAG_HIDDEN)) return false;
 if (lv_obj_check_type(obj,&lv_label_class) && !strcmp(lv_label_get_text(obj),label)) return true;
 for(unsigned i=0;i<lv_obj_get_child_cnt(obj);++i) if(has_label(lv_obj_get_child(obj,i),label)) return true;
 return false;
}
static void turn(void) {
 unsigned start=strips;
 phenom_lcd_task(t,100,0,0,0,"Base",true,true,t);
 assert(strips-start<=1);
}
static void drain(void) {for(unsigned i=0;i<80;i++) turn();}
int main(void) {
 (void)timeout;(void)activity;(void)expected;(void)max_pixels;(void)save;
 (void)sent_view;(void)sent_view_bytes;(void)last_view_sync;(void)last_view_success;(void)sent_view_valid;
 protocol_keyboard_task(); status(0,false,0,0,false,true);
 settings[0]=3;phenom_lcd_set_display_settings(settings,true);
 phenom_lcd_select(true,0);
 t=0;turn(); t=10;turn(); t=130;turn(); t=250;turn(); t=251;drain();
 assert(bl==100);
 keys[2][0]=true;drain();keys[2][0]=false;t+=700;drain();
 assert(phenom_sm62_keycode(0,2,0)==KC_G && has_label(lv_scr_act(),"G"));
 unsigned steady=strips;
 memcpy(expected,raster,sizeof(raster));
 phenom_lcd_view_t packet={.profile="Notepad"};
 app_active=true;app_code=KC_1;app_peer_code=KC_NO;
 assert(capture_layout_bindings(packet.bindings));
 phenom_lcd_set_layout_bindings(0,packet.bindings);
 drain();assert(steady<strips && memcmp(expected,raster,sizeof(raster)));
 assert(phenom_sm62_keycode(0,2,0)==KC_1 && has_label(lv_scr_act(),"1") && !has_label(lv_scr_act(),"G"));
 assert(phenom_sm62_keycode(0,7,0)==KC_NO && phenom_sm62_keycode(1,7,0)==KC_H);
 steady=strips;
 phenom_lcd_set_layout_bindings(0,packet.bindings);drain();assert(strips==steady);
 // Restore Default, then replay an actual LCD RPC with a snapshot from the other half.
 phenom_lcd_set_layout_bindings(0,NULL);drain();assert(has_label(lv_scr_act(),"G"));
 uint8_t ack=0;
 view_rpc(sizeof(packet)-1,&packet,1,&ack);assert(!ack && !peer_view_valid);
 view_rpc(sizeof(packet),&packet,1,&ack);
 assert(ack && peer_view_valid && peer_view_received==t && peer_view_bytes==sizeof(packet));
 assert(!memcmp(peer_view.bindings,packet.bindings,sizeof(packet.bindings)));
 phenom_lcd_set_layout_bindings(peer_view.layer,peer_view.bindings);
 drain();assert(has_label(lv_scr_act(),"1"));
 ack=0;app_active=false;assert(!capture_layout_bindings(packet.bindings));
 view_rpc(PHENOM_LCD_BASE_VIEW_BYTES,&packet,1,&ack);assert(ack && peer_view_bytes==PHENOM_LCD_BASE_VIEW_BYTES);
 phenom_lcd_set_layout_bindings(peer_view.layer,peer_view_bytes==sizeof(peer_view)?peer_view.bindings:NULL);
 drain();assert(has_label(lv_scr_act(),"G"));
 puts("PASS Notepad G->1 on the parked Layout screen and through the real split-view receiver; explicit None, fallback, identical snapshots and Default");
}
'''

if __name__ == '__main__':
    if '--qp' not in sys.argv:
        raise SystemExit('requires the integrated QP path')
    prod.subprocess.run = fixture.run
    sys.exit(prod.main())
