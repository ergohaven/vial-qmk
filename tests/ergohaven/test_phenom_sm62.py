#!/usr/bin/env python3
"""Production LCD -> LVGL SM62 -> safe TX native evidence (not physical)."""
import os,sys,subprocess,json,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(Path(__file__).parent))
from test_phenom_home_raster import C as BOUNDARY
# Panel RAM boundary: process one window, then apply its sequential rows
# to the existing synthetic raster. Transport ownership is tested separately.
STRIP = r'''
 bool phenom_lcd_tx_strip(const uint8_t window[11], const uint8_t *pixels, uint16_t count) {
  unsigned w=((unsigned)window[3]<<8|window[4])-((unsigned)window[1]<<8|window[2])+1;
  unsigned h=((unsigned)window[8]<<8|window[9])-((unsigned)window[6]<<8|window[7])+1;
  assert(window[0]==0x2a && window[5]==0x2b && window[10]==0x2c && w<=280 && h<=8 && count==2*w*h && count<=1120);
  ++strips;
  if(!phenom_lcd_tx(false,window,1) || !phenom_lcd_tx(true,window+1,4) ||
     !phenom_lcd_tx(false,window+5,1) || !phenom_lcd_tx(true,window+6,4) ||
     !phenom_lcd_tx(false,window+10,1)) return false;
  for(unsigned i=0;i<h;i++,row++) if(!phenom_lcd_tx(true,pixels+2*w*i,2*w)) return false;
  return true;
 }
'''
C=BOUNDARY[:BOUNDARY.index('static void draw(')].replace('static uint8_t cmd,bl;', 'static unsigned transfers, strips;static uint8_t cmd,bl;').replace('if(!data)cmd=*b;', 'transfers++;if(!data)cmd=*b;')+STRIP+r'''
#include "phenom_sm62/clock_view.h"
static unsigned t=250;
static void draw(const char *name){for(unsigned i=0;i<300;i++){phenom_lcd_task(t,100,0,0,12,name,true,true,t);t++;}}
static void save(const char *dir,const char *name){char path[1024];snprintf(path,sizeof(path),"%s/%s.rgb565",dir,name);FILE*f=fopen(path,"wb");assert(f);fwrite(raster,1,sizeof(raster),f);fclose(f);}
int main(int argc,char **argv){assert(argc==2);
 status(0,false,0,0,false,true);phenom_lcd_select(true,0);
 phenom_lcd_task(0,100,0,0,12,"MAIN",true,true,0);
 phenom_lcd_task(10,100,0,0,12,"MAIN",true,true,10);
 phenom_lcd_task(130,100,0,0,12,"MAIN",true,true,130);draw("MAIN");assert(bl==100);
 unsigned gold=0;for(unsigned y=0;y<280;y++)for(unsigned x=0;x<240;x++)if(raster[y][2*x]==0xf6 && raster[y][2*x+1]==0xd2)gold++;
 assert(gold>=200 && "SM62 actual 96x3 gold header rule must replace ASCII screen");
 save(argv[1],"main-en");memcpy(before,raster,sizeof(raster));
 unsigned before_tx=transfers;
 // Ordinary key down/up changes activity, not the published layer/modifier state.
 for(unsigned pressed=0;pressed<2;pressed++){status(0,false,0,0,false,true);draw("MAIN");}
 assert(transfers==before_tx && "ordinary key down/up must cause zero panel transfers");
 assert(!memcmp(before,raster,sizeof(raster)) && "ordinary activity/press/release must not animate or redraw content");
 status(1,true,0xff,7,true,true);draw("Разработка");save(argv[1],"main-ru-mods");assert(memcmp(before,raster,sizeof(raster)));
 memcpy(before,raster,sizeof(raster));draw("Рисование");assert(memcmp(before,raster,sizeof(raster)) && "real UTF8 glyphs, not bytewise question marks");
 status(1,true,0xff,7,true,false);draw("");save(argv[1],"peer-unavailable");
 status(0,false,0,0,false,true);draw("MAIN");memcpy(before,raster,sizeof(raster));
 phenom_lcd_set_clock((phenom_clock_view_t){12,34,16,12,0xea,0x07});draw("MAIN");
 assert(memcmp(before,raster,sizeof(raster)) && "real master time/date changes the production scene");
 save(argv[1],"main-clock");
 phenom_lcd_set_clock((phenom_clock_view_t){.hours=255});draw("MAIN");
 assert(!memcmp(before,raster,sizeof(raster)) && "expired telemetry restores the non-clock scene");
 fail=true;status(0,false,0,0,false,true);draw("FAULT");assert(!bl);
 puts("PASS production SM62 gold header, UTF8 Cyrillic raster, status, stable ordinary activity, invalid peer, TX failure dark");
}
'''
C=C.replace('static uint8_t cmd,bl;', 'static uint8_t cmd,bl;static unsigned col;')
C=C.replace('else if(cmd==0x2b)', 'else if(cmd==0x2a){col=((unsigned)b[0]<<8|b[1]);assert(col<240);}\n else if(cmd==0x2b)')
C=C.replace('assert(n==480);memcpy(raster[row],b,n);', 'assert(col*2+n<=480);memcpy(raster[row]+col*2,b,n);')
def main():
 cache=Path(os.environ['AGENT_BUILD_CACHE'])/'phenom-sm62-native';cache.mkdir(exist_ok=True)
 out=Path(os.environ.get('PHENOM_EVIDENCE_OUT', str(cache)));evidence=out/'native';evidence.mkdir(parents=True,exist_ok=True)
 (cache/'test.c').write_text(C)
 src=ROOT/'keyboards/ergohaven/src'; prod=src/'phenom_sm62'
 cmd=['gcc','-std=c11','-O1','-g','-I'+str(ROOT),'-I'+str(ROOT/'keyboards/ergohaven'),'-fsanitize=undefined','-fno-sanitize-recover=all','-I'+str(src),str(cache/'test.c'),str(src/'phenom_lcd.c')]
 if '--baseline' not in sys.argv:
  cmd+=['-DPHENOM_LCD_SM62_ENABLE','-DLV_CONF_PATH='+str(prod/'lv_conf.h'),'-I'+str(ROOT/'lib/lvgl'),str(prod/'bridge.c'),str(ROOT/'keyboards/ergohaven/sm62/screen_clock.c'),str(ROOT/'keyboards/ergohaven/macropad/sm62_starfield.c')]
  cmd += [str(ROOT/'keyboards/ergohaven/macropad'/f'sm62_font_{name}.c') for name in ('unbounded_16','unbounded_48','zen_medium_16','zen_medium_20','zen_regular_20')]
  (cache/'timer.h').write_text('#include <stdint.h>\n#define timer_elapsed32 phenom_sm62_elapsed\nuint32_t timer_elapsed32(uint32_t);\nuint32_t timer_read32(void);\n')
  (cache/'clock_boundary.c').write_text('#include <stdint.h>\nextern uint32_t phenom_sm62_time(void);\nuint32_t timer_read32(void) { return phenom_sm62_time(); }\n')
  cmd += [str(cache/'clock_boundary.c')]
  cmd+=['-I'+str(cache)]
  archive=cache/('lvgl-'+hashlib.sha256((prod/'lv_conf.h').read_bytes()).hexdigest()[:12]+'.a')
  if not archive.exists():
   import concurrent.futures
   sources=list((ROOT/'lib/lvgl/src').rglob('*.c'))
   def compile(p):
    obj=cache/(str(p.relative_to(ROOT/'lib/lvgl')).replace('/','_')+'.o')
    subprocess.run(['gcc','-std=c11','-O1','-DLV_CONF_PATH='+str(prod/'lv_conf.h'),'-I'+str(ROOT/'lib/lvgl'),'-c',str(p),'-o',str(obj)],check=True,stdout=subprocess.DEVNULL);return str(obj)
   with concurrent.futures.ThreadPoolExecutor(max_workers=6) as ex:objects=list(ex.map(compile,sources))
   subprocess.run(['ar','rcs',str(archive),*objects],check=True)
  cmd+=[str(archive),'-lm']
 cmd+=['-o',str(cache/'current')]
 label='red-raster' if '--baseline' in sys.argv else 'green-raster'
 p=subprocess.run(cmd,capture_output=True,text=True);(evidence/(label+'-compile.log')).write_text(p.stdout+p.stderr)
 if p.returncode: print(p.stderr);return p.returncode
 p=subprocess.run([str(cache/'current'),str(evidence)],capture_output=True,text=True);(evidence/(label+'.log')).write_text(p.stdout+p.stderr)
 print(p.stdout+p.stderr);return p.returncode
if __name__=='__main__':sys.exit(main())
