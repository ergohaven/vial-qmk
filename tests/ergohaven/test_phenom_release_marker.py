#!/usr/bin/env python3
"""Real durable boot selection, detector, LCD core and quadrature; fake hardware only."""
import os, subprocess, tempfile, unittest
from pathlib import Path
from test_phenom_lcd_detection import ROOT, PRE, detector_source, function
from test_phenom_lcd_contract import config_defines

class Marker(unittest.TestCase):
 def test_production_lifecycle(self):
  src=ROOT/'keyboards/ergohaven/src'
  journal=(ROOT/'tests/ergohaven/phenom_module_native.c').read_text().split('static unsigned attempts;')[0]
  platform=(src/'phenom_lcd_platform.c').read_text()
  pre=PRE.replace('static bool owned, lcd_reply, left=true;','static bool left=true;')
  pre=pre.replace(function(pre,'phenom_module_local_request'),'').replace('static uint8_t request;','')
  for name in ('phenom_lcd_owned','phenom_lcd_select','phenom_lcd_probe','encoder_quadrature_post_init'):
   pre=pre.replace(function(pre,name),'')
  pre=pre.replace('touch_probes++;return true;','assert(!phenom_lcd_owned());touch_probes++;return true;').replace('ball_probes++;return true;','assert(!phenom_lcd_owned());ball_probes++;return true;')
  encoder=(ROOT/'drivers/encoder/encoder_quadrature.c').read_text()
  encoder='\n'.join(l for l in encoder.splitlines() if not l.startswith('#include'))
  start=encoder.index('__attribute__((weak)) bool encoder_quadrature_pins_available')
  end=encoder.index('\n}',start)+2
  encoder=encoder[:start]+encoder[end:]
  hardware=r'''
#include <string.h>

#define NUM_ENCODERS 1
#define NUM_ENCODERS_MAX_PER_SIDE 1
#define ENCODER_A_PINS {24}
#define ENCODER_B_PINS {23}
#define NO_PIN 255
typedef uint8_t pin_t;
static unsigned encoder_touches,releases,resets,txs,backlight;
bool phenom_module_peer_send(const uint8_t values[8]) {(void)values;return false;}
bool encoder_quadrature_pins_available(uint8_t index);
static bool bad_tx;
static bool marker_high = true;
static void gpio_set_pin_input_high(uint8_t p){if(p==26)return;assert(p==23 || p==24);assert(!phenom_lcd_owned());encoder_touches++;}
static bool gpio_read_pin(uint8_t p){if(p==26)return marker_high;assert(p==23 || p==24);assert(!phenom_lcd_owned());encoder_touches++;return true;}
static void wait_us(uint16_t us){assert(us==100 || us==50 || us==5);}
static void encoder_queue_event(uint8_t i,bool d){(void)i;(void)d;}
void phenom_lcd_output(uint8_t p,bool v){assert(phenom_lcd_owned());if(p==23 && !v)resets++;}
void phenom_lcd_input(uint8_t p){(void)p;}
bool phenom_lcd_read(uint8_t p){(void)p;assert(0);return false;}
void phenom_lcd_delay_us(uint16_t n){(void)n;assert(0);}
void phenom_lcd_bus_release(void){releases++;}
static void gpio_set_pin_input(uint8_t p){assert(p!=26);assert(!phenom_lcd_owned());assert(!phenom_touchpad_initialized && !phenom_trackball_initialized && !phenom_touchpad_available && !phenom_trackball_available);}
void phenom_lcd_backlight(uint8_t b){assert(phenom_lcd_owned());backlight=b;}
bool phenom_lcd_tx(bool d,const uint8_t*b,uint16_t n){(void)d;(void)b;(void)n;assert(phenom_lcd_owned());txs++;return !bad_tx;}
void phenom_lcd_probe_observe(uint32_t a,uint32_t b,bool c){(void)a;(void)b;(void)c;assert(0);}
'''
  main=r'''
static bool master;
static void tick(uint32_t t){now=t;phenom_update_lcd_owner();phenom_ensure_selected_module_ready(false);encoder_driver_task();}
static void frame(void){for(unsigned i=0;i<600;i++){now+=5;phenom_lcd_task(now,80,1,0,0,"BASE",master,true,0);}}
int main(int argc,char**argv){
 assert(argc==4);left=strcmp(argv[1],"left")==0;master=strcmp(argv[2],"master")==0;
 unsigned local=left?0:1, mode=(unsigned)(argv[3][0]-'0');
 memset(flash,255,sizeof(flash)); phenom_module_init();
 if(mode==4) {
  assert(phenom_module_set(local,4) && phenom_module_set(1-local,4));
  phenom_module_init();
 }
 if(mode==6) {flash[0]=0;phenom_module_init();assert(!phenom_module_set(local,4));}
 const unsigned prior_writes=writes;
 marker_high=false;
 encoder_driver_init();tick(0);tick(30);
 assert(!encoder_touches && !touch_probes && !ball_probes && !phenom_lcd_owned());
 tick(40);assert(phenom_lcd_owned());frame();assert(backlight==80);
 assert(writes==prior_writes && !encoder_touches && !touch_probes && !ball_probes);
 unsigned rs=resets;
 marker_high=true;tick(now+10);assert(phenom_lcd_owned());
 tick(now+40);assert(!phenom_lcd_owned() && !backlight);
 assert((encoder_touches != 0)==(mode!=6));
 tick(now+250);tick(now+250);
 assert((touch_probes != 0 && ball_probes != 0 && phenom_touchpad_initialized)==(mode!=6));
 marker_high=false;tick(now+10);assert(!phenom_lcd_owned());
 tick(now+40);assert(phenom_lcd_owned());frame();assert(backlight==80 && resets==rs+1);
 assert(writes==prior_writes);
 phenom_lcd_task(now,80,1,0,0,"BASE",true,true,60001);assert(!backlight);
 phenom_lcd_task(now,80,1,0,0,"BASE",true,true,0);assert(backlight==80);
 bad_tx=true;phenom_lcd_task(now,80,1,1,1,"OTHER",true,true,0);assert(!backlight);bad_tx=false;frame();assert(backlight==80);
 phenom_lcd_probe_snapshot_t p;assert(!phenom_lcd_probe_snapshot(&p) && !p.valid && !p.attempts && !p.first_id && !p.second_id);
}
'''
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)
   failures=[]
   for model in ('phenom','phenom_mini','phenom_micro'):
    board=ROOT/f'keyboards/ergohaven/{model}/rev1'
    detector=detector_source((src/'phenom_pointing.c').read_text())
    config = config_defines(board)
    marker_define = next(line for line in config.splitlines() if line.strip() == '#define PHENOM_LCD_ADC0_MARKER')
    marker_case = marker_define+'\n'+platform[platform.index('#ifdef PHENOM_LCD_ADC0_MARKER'):platform.index('#endif',platform.index('#ifdef PHENOM_LCD_ADC0_MARKER'))+6]
    source='#include "phenom_lcd.h"\n'+journal+pre+hardware+marker_case+'\n'+function(platform,'phenom_lcd_ordinary_release')+'\n'+encoder+'\n'+detector+main
    (p/'test.c').write_text(source)
    subprocess.run([os.getenv('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-fsanitize=undefined','-fno-sanitize-recover=all','-I'+str(src),str(p/'test.c'),*[str(src/f) for f in ('phenom_lcd.c','phenom_module.c','phenom_module_storage.c')],'-o',str(p/'test')],check=True)
    for side in ('left','right'):
     for role in ('peer','master'):
      for mode in ('4','5','6'):
       run=subprocess.run([str(p/'test'),side,role,mode],capture_output=True,text=True)
       if run.returncode: failures.append((model,side,role,mode,run.returncode,run.stderr))
    print(model, 'tested cold LOW, release and reacquire on both sides × both USB roles')
   self.assertEqual(failures,[])
if __name__=='__main__':unittest.main()
