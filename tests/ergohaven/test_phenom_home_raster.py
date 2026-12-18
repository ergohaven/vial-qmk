#!/usr/bin/env python3
"""Actual production RGB565 byte stream: native deterministic raster, not hardware."""
import os,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
C=r'''
#include "phenom_lcd.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern void phenom_lcd_set_status(uint8_t,bool,uint8_t,uint8_t,bool,bool) __attribute__((weak));
static unsigned char raster[280][480],before[280][480];
static uint8_t cmd,bl;static unsigned row;static bool fail;
void phenom_lcd_output(uint8_t p,bool v){(void)p;(void)v;}
void phenom_lcd_input(uint8_t p){(void)p;}
bool phenom_lcd_read(uint8_t p){(void)p;return false;}
void phenom_lcd_delay_us(uint16_t n){(void)n;}
void phenom_lcd_bus_release(void){}
void phenom_lcd_probe_observe(uint32_t a,uint32_t b,bool c){(void)a;(void)b;(void)c;}
void phenom_lcd_backlight(uint8_t b){bl=b;}
bool phenom_lcd_tx(bool data,const uint8_t *b,uint16_t n){
 if(fail)return false;
 if(!data)cmd=*b;
 else if(cmd==0x2b){row=((unsigned)b[0]<<8|b[1])-20;assert(row<280);}
 else if(cmd==0x2c){assert(n==480);memcpy(raster[row],b,n);}
 return true;
}
static void status(uint8_t lang,bool mac,uint8_t mods,uint8_t leds,bool cw,bool valid){if(phenom_lcd_set_status)phenom_lcd_set_status(lang,mac,mods,leds,cw,valid);}
static void draw(unsigned t){for(unsigned i=0;i<300;i++)phenom_lcd_task(t+i,37,1,0,12,"Development",true,true,t+i);}
int main(int argc,char **argv){
 status(0,false,0,0,false,true);phenom_lcd_select(true,0);
 phenom_lcd_task(0,37,1,0,12,"Development",true,true,0);
 phenom_lcd_task(10,37,1,0,12,"Development",true,true,10);
 phenom_lcd_task(130,37,1,0,12,"Development",true,true,130);draw(250);assert(bl==37);
 memcpy(before,raster,sizeof(raster));status(1,true,0xff,7,true,true);draw(1000);
 assert(memcmp(before,raster,sizeof(raster)) && "actual home raster must reflect master RU/Mac/mods/locks/CapsWord");
 assert(memcmp(&before[124],&raster[124],20*480) && "RU/Mac visible in language/OS band");
 assert(memcmp(&before[156],&raster[156],20*480) && "modifier status visible");
 assert(memcmp(&before[188],&raster[188],20*480) && "lock/CapsWord status visible");
 if(argc>1){FILE *f=fopen(argv[1],"wb");assert(f);assert(fwrite(raster,1,sizeof(raster),f)==sizeof(raster));fclose(f);}
 memcpy(before,raster,sizeof(raster));status(1,true,0xff,7,true,false);draw(1500);
 assert(memcmp(before,raster,sizeof(raster)) && "invalid peer must not show fabricated local master data");
 assert(bl==37);fail=true;status(0,false,0,0,false,true);draw(2000);assert(!bl);
 puts("PASS actual RGB565 home bands, validity, content update lit, fault dark");
}
'''
class Raster(unittest.TestCase):
 def test_actual_rgb565(self):
  with tempfile.TemporaryDirectory() as d:
   p=Path(d);(p/'home.c').write_text(C)
   b=Path(os.environ['AGENT_BUILD_CACHE'])/'phenom-native/home-current'
   subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=undefined','-I'+str(ROOT/'keyboards/ergohaven/src'),str(p/'home.c'),str(ROOT/'keyboards/ergohaven/src/phenom_lcd.c'),'-o',str(b)],check=True)
   subprocess.run([str(b),str(b.parent/'home-native.rgb565')],check=True)
if __name__=='__main__':unittest.main()
