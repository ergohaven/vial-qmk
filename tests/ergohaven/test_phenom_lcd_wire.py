#!/usr/bin/env python3
"""Wire wrappers compiled with actual settings runtime+journal; GPIO/render/RPC transport are boundaries."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from test_phenom_lcd_detection import function
ROOT=Path(__file__).resolve().parents[2]
PRE=r'''
#include <stdbool.h>
#include <string.h>
#include "phenom_lcd_runtime.h"
#include "phenom_sm62/clock_view.h"
#define RPC_M2S_BUFFER_SIZE 48
static bool host_time, host_layout = true;
typedef struct {
 uint8_t hours,minutes,day,month; uint16_t year; bool date_valid;
 char media_title[256], media_artist[32];
 uint32_t media_position_seconds, media_duration_seconds, media_progress_time; bool media_progress_valid;
} hid_data_t;
static hid_data_t hid_input;
static phenom_clock_view_t shown_clock;
static const hid_data_t *get_hid_data(void) { return &hid_input; }
static bool is_hid_time_active(void) { return host_time; }
static bool is_hid_layout_valid(void) { return host_layout; }
static bool is_hid_media_active(void) { return hid_input.media_title[0]!=0; }
void phenom_lcd_set_clock(phenom_clock_view_t clock) { shown_clock = clock; }
void phenom_lcd_set_display_settings(const uint8_t settings[22],bool left) {(void)settings;(void)left;}
static bool media_shown;
static char shown_title[256];
static uint32_t shown_position, shown_duration;
void phenom_lcd_set_media(bool active,const char *title,const char *artist,uint32_t position,uint32_t duration) {
 media_shown=active; strcpy(shown_title,title); shown_position=position; shown_duration=duration;
 (void)artist;
}
#include "phenom_module.h"
#include "phenom_lcd.h"
#include "phenom_lcd_diagnostics.h"
#include <stdio.h>
#include <assert.h>
#define RPC_PHENOM_MODULE_SETTINGS 4
#define RPC_PHENOM_LCD_VIEW 5
#define RPC_PHENOM_LCD_DIAGNOSTICS 6
#define DYNAMIC_KEYMAP_LAYER_COUNT 16
#define LAYER_LABEL_SIZE 16
typedef void (*callback)(uint8_t,const void*,uint8_t,void*);
static callback registered[7];
static bool split_locked;
static void split_shared_memory_lock(void) {assert(!split_locked);split_locked=true;}
static void split_shared_memory_unlock(void) {assert(split_locked);split_locked=false;}
static void dispatch(int8_t id,uint8_t n,const void *in,uint8_t outn,void *out) {
 split_shared_memory_lock(); registered[id](n,in,outn,out); split_shared_memory_unlock();
}
static bool left=true,master=true,connected=true,owned,transport=true,echo;
static uint32_t now=500;
static uint32_t synced_now;
static unsigned renders, sent;
static void raw_hid_send(uint8_t *data,uint8_t n) {(void)data;(void)n;}
static bool is_keyboard_left(void) {return left;}
static bool is_keyboard_master(void) {return master;}
static bool is_transport_connected(void) {return connected;}
static uint32_t timer_read32(void) {return now;}
static uint32_t sync_timer_read32(void) {return master ? now : synced_now;}
static uint32_t last_input_activity_elapsed(void) {return 7;}
static uint8_t input_lang, input_mods, input_oneshot, input_leds;
static bool input_caps;
static struct {bool swap_lctl_lgui;} keymap_config;
typedef union {uint8_t raw;} led_t;
static uint8_t get_cur_lang(void) {return input_lang;}
static uint8_t get_mods(void) {return input_mods;}
static uint8_t get_oneshot_mods(void) {return input_oneshot;}
static led_t host_keyboard_led_state(void) {return (led_t){.raw=input_leds};}
static bool is_caps_word_on(void) {return input_caps;}
static uint8_t get_current_layer(void) {return 3;}
static const char *layer_name(uint8_t l) {assert(l==3);return "Work";}
static void transaction_register_rpc(int8_t id,callback cb) {registered[id]=cb;}
static bool transaction_rpc_exec(int8_t id,uint8_t n,const void *in,uint8_t outn,void *out) {
 sent++; if(!transport)return false;
 if(!echo)dispatch(id,n,in,outn,out); return true;
}
bool phenom_lcd_probe_snapshot(phenom_lcd_probe_snapshot_t *out) {memset(out,0,sizeof(*out));return false;}
bool phenom_lcd_owned(void) {return owned;}
void phenom_lcd_select(bool b,uint32_t t) {(void)t;owned=b;}
void phenom_lcd_backlight(uint8_t percent) {assert(percent==0);}
static unsigned status_calls;
static uint8_t shown_lang,shown_mods,shown_leds;
static bool shown_mac,shown_cw,shown_valid;
void phenom_lcd_set_status(uint8_t lang,bool mac,uint8_t mods,uint8_t leds,bool cw,bool valid) {
 status_calls++;shown_lang=lang;shown_mac=mac;shown_mods=mods;shown_leds=leds;shown_cw=cw;shown_valid=valid;
}
void phenom_lcd_task(uint32_t t,uint8_t b,uint8_t timeout,uint8_t r,uint8_t l,const char *name,bool m,bool c,uint32_t activity) {
 assert(t==now && b==50 && timeout==10 && !r && l==3 && !strcmp(name,"Work") && m==master && c==connected && activity==now-7); renders++;
}
'''
MAIN=r'''
int main(void) {
 memset(flash,255,sizeof(flash)); phenom_lcd_runtime_init();
 assert(registered[RPC_PHENOM_MODULE_SETTINGS]);
 uint8_t values[]={4,0,50,50,10,10,0,0},out=0;
 dispatch(4,7,values,1,&out); assert(out==0 && !writes);
 values[0]=5; dispatch(4,8,values,1,&out); assert(!out && !writes);
 values[0]=4; dispatch(4,8,values,1,&out);
 assert(!out && !writes);
 master=false; phenom_lcd_runtime_task(); master=true;
 dispatch(4,8,values,1,&out);
 assert(out==1 && writes && phenom_module_local_request(true)==4 && "valid module RPC must durably apply before ACK");
 echo=true; assert(!phenom_module_peer_send(values)); echo=false;assert(phenom_module_peer_send(values));
 transport=false;assert(!phenom_module_peer_send(values));transport=true;
 owned=true;phenom_lcd_runtime_task(); assert(renders==1);
 qmk_settings_proto_t p={442}; uint8_t value=50;
 assert(phenom_module_option_set(&p,&value,1)==0);
 value=255;assert(phenom_module_option_get(&p,&value,1)==0 && value==50);
 assert(phenom_module_option_set(&p,&value,0)==-1);
 uint8_t display[PHENOM_DISPLAY_SETTINGS_BYTES];
 assert(phenom_display_snapshot(display));
 display[0]=4; unsigned before=writes;
 dispatch(4,sizeof(display),display,1,&out); assert(!out && writes==before);
 display[0]=1; display[12]=0xe8; display[13]=3;
 dispatch(4,sizeof(display),display,1,&out); assert(!out && writes==before);
 owned=false; master=false;
 fail_program=true; phenom_lcd_runtime_task(); fail_program=false;
 dispatch(4,sizeof(display),display,1,&out); assert(!out);
 phenom_lcd_runtime_task();
 before=writes; dispatch(4,sizeof(display),display,1,&out); assert(out==1 && writes==before);
 phenom_module_init(); p.qsid=462;
 uint8_t hold[2]={0,0};
 assert(phenom_display_option_get(&p,hold,1)==-1);
 assert(phenom_display_option_get(&p,hold,2)==0 && hold[0]==0xe8 && hold[1]==3);
 p.qsid=455; value=3;
 assert(phenom_display_option_set(&p,&value,1)==0);
 value=0; assert(phenom_display_option_get(&p,&value,1)==0 && value==3);
 puts("PASS: display split mailbox refuses early ACK, retries failed save, preserves durable u16 and routes wire IDs");
 master=true;
 memset(hid_input.media_title,'x',sizeof(hid_input.media_title)-1);
 strcpy(hid_input.media_title+247,"Тест");
 strcpy(hid_input.media_artist,"Artist");
 hid_input.media_progress_valid=true; hid_input.media_position_seconds=40; hid_input.media_duration_seconds=100;
 hid_input.media_progress_time=now;
 now+=100; phenom_lcd_runtime_task(); assert(!peer_media_valid);
 now+=30; echo=true; phenom_lcd_runtime_task(); assert(!peer_media_valid); echo=false;
 for(unsigned i=0;i<MEDIA_PARTS;i++) {
  now+=30; phenom_lcd_runtime_task(); if(i+1<MEDIA_PARTS) assert(!peer_media_valid);
 }
 assert(peer_media_valid && !strcmp(peer_media.title,hid_input.media_title) && !strcmp(peer_media.artist,"Artist"));
 assert(peer_media.position==40 && peer_media.duration==100);
 memset(&hid_input,0,sizeof(hid_input));
 for(unsigned i=0;i<MEDIA_PARTS;i++) {now+=30; phenom_lcd_runtime_task();}
 assert(peer_media_valid && !media_present(&peer_media));
 connected=false; now+=30; phenom_lcd_runtime_task(); assert(!peer_media_valid && !media_rx_parts);
 puts("PASS: real media sender/receiver publishes only complete UTF-8 snapshot, retries missing ACK, relays clear and invalidates on disconnect");
 puts("PASS: actual RPC validation/durable ACK, wrong ACK rejection, task render, QSID SET/GET");
}
'''
class Wire(unittest.TestCase):
 def test_production_wire(self): self.run_wire(PRE, MAIN)

 def test_progress_expires_on_both_halves_without_expiring_title(self):
  pre=PRE.replace('assert(t==now && b==50 && timeout==10 && !r && l==3 && !strcmp(name,"Work") && m==master && c==connected && activity==now-7);',
                  '(void)t;(void)b;(void)timeout;(void)r;(void)l;(void)name;(void)m;(void)c;(void)activity;')
  self.run_wire(pre, r'''
static void check_progress_at(const char *title,uint32_t duration,int line) {
 if(!media_shown || strcmp(shown_title,title) || shown_duration!=duration || shown_position!=(duration?40u:0u)) {
  fprintf(stderr,"line %d, master=%d: expected %s/%lu, got %s/%lu\n",line,master,title,(unsigned long)duration,
          shown_title,(unsigned long)shown_duration);
 }
 assert(media_shown && !strcmp(shown_title,title));
 assert(shown_duration==duration && shown_position==(duration?40u:0u) &&
        "progress must expire from the last host progress packet, not from refreshes");
}
#define check_progress(title,duration) check_progress_at(title,duration,__LINE__)
static void relay_media(void) {
 for(unsigned i=0;i<MEDIA_PARTS;i++) {now+=30; phenom_lcd_runtime_task();}
}
int main(void) {
 memset(flash,255,sizeof(flash)); phenom_lcd_runtime_init(); owned=true;
 strcpy(hid_input.media_title,"Track");
 hid_input.media_progress_valid=true; hid_input.media_position_seconds=40; hid_input.media_duration_seconds=100;
 const uint32_t received=UINT32_MAX-400u;
 now=hid_input.media_progress_time=received;
 relay_media(); check_progress("Track",100);
 // A newer title and periodic split snapshots carry the same progress sample.
 strcpy(hid_input.media_title,"New title");
 now=received+9700u; relay_media(); check_progress("New title",100);
 const uint32_t peer_received_at=peer_media_received;
 master=false; left=false;
 now=peer_received_at+25u; synced_now=received+9999u; phenom_lcd_runtime_task(); check_progress("New title",100);
 now++; synced_now++; phenom_lcd_runtime_task(); check_progress("New title",0);
 master=true; left=true; now=received+10000u; phenom_lcd_runtime_task(); check_progress("New title",0);
 // A real progress refresh with identical values must still restore the timeline.
 hid_input.media_progress_time=now;
 relay_media(); // Finish any stale-clear snapshot already in flight.
 relay_media(); check_progress("New title",100);
 master=false; left=false; now=peer_media_received+2u; synced_now=hid_input.media_progress_time-2u;
 phenom_lcd_runtime_task(); check_progress("New title",100);
 master=true; left=true; now=hid_input.media_progress_time+500u;
 hid_input.media_progress_valid=false; hid_input.media_duration_seconds=0;
 relay_media(); check_progress("New title",0);
 master=false; left=false; now=peer_media_received+1u; synced_now=hid_input.media_progress_time+800u;
 phenom_lcd_runtime_task(); check_progress("New title",0);
 puts("PASS: real split relay and local Player expire progress independently of text across timer wrap, and accept a fresh sample");
}
''')

 def test_brightness_lease(self):
  pre=PRE.replace('static unsigned renders, sent;', 'static unsigned renders, sent; static uint8_t shown_brightness, relay[2]; static unsigned relays;')
  pre=pre.replace('sent++; if(!transport)return false;', 'sent++; if(!transport)return false; if(id==4 && master) {if(n==2) {memcpy(relay,in,2); relays++;} *(uint8_t *)out=1; return true;}')
  pre=pre.replace('assert(t==now && b==50 && timeout==10 && !r && l==3 && !strcmp(name,"Work") && m==master && c==connected && activity==now-7); renders++;', '(void)t;(void)timeout;(void)r;(void)l;(void)name;(void)m;(void)c;(void)activity; shown_brightness=b; renders++;')
  self.run_wire(pre, r'''
static int preview(unsigned side, uint8_t value) {
 qmk_settings_proto_t p={470+side};
 return phenom_preview_option_set(&p,&value,1);
}
int main(void) {
 memset(flash,255,sizeof(flash)); phenom_lcd_runtime_init(); owned=true;
 phenom_lcd_runtime_task(); assert(shown_brightness==50 && !writes);
 const unsigned initial_reads=reads;
 qmk_settings_proto_t saved={442}; uint8_t value=255;
 assert(preview(0,24)==0 && "firmware must accept a volatile brightness request");
 assert(preview(0,102)==-1);
 phenom_lcd_runtime_task(); assert(shown_brightness==24 && !writes && !relays);
 assert(phenom_module_option_get(&saved,&value,1)==0 && value==50);
 assert(preview(0,0)==0); phenom_lcd_runtime_task(); assert(shown_brightness==0 && !writes);
 assert(preview(0,101)==0); phenom_lcd_runtime_task(); assert(shown_brightness==50);
 assert(preview(1,81)==0); now+=50; phenom_lcd_runtime_task();
 assert(shown_brightness==50 && relays==1 && relay[0]==1 && relay[1]==81 && !writes);
 master=false; left=false;
 uint8_t out=0, wrong[]={0,29};
 dispatch(4,2,wrong,1,&out); assert(!out);
 dispatch(4,2,relay,1,&out); assert(out==1 && !writes);
 phenom_lcd_runtime_task(); assert(shown_brightness==81 && !writes);
 now+=900; phenom_lcd_runtime_task(); assert(shown_brightness==50 && !writes);
 dispatch(4,2,relay,1,&out); connected=false;
 phenom_lcd_runtime_task(); assert(shown_brightness==50 && !writes);
 connected=true;
 master=true; // USB on the right, opposite route
 assert(preview(0,32)==0); now+=50; phenom_lcd_runtime_task();
 assert(relays==2 && relay[0]==0 && relay[1]==32);
 left=true; master=false;
 dispatch(4,2,relay,1,&out); phenom_lcd_runtime_task(); assert(shown_brightness==32 && !writes);
 assert(reads==initial_reads && "neither preview mailbox nor rendering scans the journal");
 master=true; assert(preview(0,27)==0); value=63;
 assert(phenom_module_option_set(&saved,&value,1)==0 && writes);
 unsigned count=writes;
 phenom_lcd_runtime_task(); assert(shown_brightness==63 && writes==count);
 phenom_module_init(); value=0;
 assert(phenom_module_option_get(&saved,&value,1)==0 && value==63);
 assert(phenom_module_option_set(&saved,&value,1)==0 && writes==count);
 assert(preview(0,70)==0); fail_program=true; value=77;
 assert(phenom_module_option_set(&saved,&value,1)==-1);
 fail_program=false; phenom_lcd_runtime_task(); assert(shown_brightness==63);
 value=1; assert(phenom_display_set(468,&value,1));
 count=writes;
 assert(preview(0,100)==0); phenom_lcd_runtime_task(); assert(shown_brightness==0 && writes==count);
 puts("PASS: live local/peer brightness with no journal I/O, expiry, failed save and screen-off gate");
}
''')

 def run_wire(self, pre, main):
  module=(ROOT/'tests/ergohaven/phenom_module_native.c').read_text().split('static unsigned attempts;')[0]
  if 'phenom_preview_option_set' in main:
   module=module.replace('static unsigned writes;', 'static unsigned writes, reads;').replace('{(void)ctx;if(fail_read', '{(void)ctx;reads++;if(fail_read',1)
  glue=(ROOT/'keyboards/ergohaven/src/phenom_lcd_diagnostics.c').read_text()+'\n'+(ROOT/'keyboards/ergohaven/src/phenom_lcd_runtime.c').read_text()
  glue='\n'.join(l for l in glue.splitlines() if not l.startswith('#include'))
  eh=(ROOT/'keyboards/ergohaven/src/eh_split_sync.h').read_text()
  eh='\n'.join(l for l in eh.splitlines() if not l.startswith('#'))
  settings=(ROOT/'keyboards/ergohaven/src/eh_settings.c').read_text()
  # Callback extraction uses the same brace scanner with int signature support.
  settings=settings.replace('static int phenom_module_option_','static bool phenom_module_option_').replace('static int phenom_display_option_','static bool phenom_display_option_')
  callbacks='\n'.join(function(settings,n).replace('static bool','static int',1) for n in ('phenom_module_option_get','phenom_module_option_set','phenom_display_option_get','phenom_display_option_set'))
  if 'phenom_preview_option_set' in main:
   if 'DECLARE_SETTING(470, phenom_preview_option_get, phenom_preview_option_set)' in settings:
    self.assertIn('DECLARE_SETTING(471, phenom_preview_option_get, phenom_preview_option_set)',settings)
    callbacks+='\n'+function(settings.replace('static int phenom_preview_option_set','static bool phenom_preview_option_set'),'phenom_preview_option_set').replace('static bool','static int',1)
   else:
    callbacks+='\nstatic int phenom_preview_option_set(const qmk_settings_proto_t *p,const void *v,size_t n) {(void)p;(void)v;(void)n;return -1;}'
  with tempfile.TemporaryDirectory() as d:
   p=Path(d); (p/'test.c').write_text(pre+module+eh+glue+'\ntypedef struct {uint16_t qsid;} qmk_settings_proto_t;\n'+callbacks+main)
   subprocess.run([os.getenv('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-misleading-indentation','-DPHENOM_LCD_SM62_MODES','-I'+str(ROOT/'keyboards/ergohaven/src'),str(p/'test.c'),str(ROOT/'keyboards/ergohaven/src/phenom_module.c'),str(ROOT/'keyboards/ergohaven/src/phenom_module_storage.c'),'-o',str(p/'test')],check=True)
   subprocess.run([str(p/'test')],check=True)
if __name__=='__main__': unittest.main()
