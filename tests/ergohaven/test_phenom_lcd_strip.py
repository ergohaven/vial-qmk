#!/usr/bin/env python3
"""Exercise the real bridge callback through the LCD core and polled SPI adapter."""
import os
import subprocess
import tempfile
from pathlib import Path

from test_phenom_lcd_platform import PRE, ROOT


def main():
    src = ROOT / 'keyboards/ergohaven/src'
    bridge = (src / 'phenom_sm62/bridge.c').read_text()
    start = bridge.index('static void flush(')
    flush = bridge[start:bridge.index('\n}\n', start)+3]
    pre = PRE.replace('bool phenom_lcd_owned(void) {return owner;}', '')
    pre = pre.replace('static fake_timer_t *sample_timer(void) {fake_timer.TIMERAWL=micros++;return &fake_timer;}',
        'static unsigned ticks; static fake_timer_t *sample_timer(void) {if (!(++ticks % 4)) ++micros; fake_timer.TIMERAWL=micros;return &fake_timer;}')
    pre = pre.replace('static void gpio_write_pin(uint8_t p,bool v) {(void)v;assert(p<30);touches++;}', '''
static bool dc;
static unsigned count, stop_after, draws;
static uint8_t sent[1200], levels[1200];
static void gpio_write_pin(uint8_t p,bool v) {assert(p<30);if(p==8) dc=v;touches++;}
static void write_data(uint8_t value) {
 assert(spi_active && count<sizeof(sent));
 sent[count]=value;levels[count++]=dc;
 if(count==stop_after) spi_registers.SSPSR=0;
}
''')
    def source(name):
        return '\n'.join(line for line in (src / name).read_text().splitlines() if not line.replace(' ', '').startswith('#include'))
    core = source('phenom_lcd.c')
    platform = source('phenom_lcd_platform.c').replace('SPID1.spi->SSPDR = bytes[sent++];', 'write_data(bytes[sent++]);')
    assert 'write_data(bytes[sent++]);' in platform
    test = r'''
static bool flush_ok;
static unsigned input_services;
static void qp_lvgl_flush_input_service(void) {
 assert(!spi_active && spi_starts==spi_stops);
 ++input_services;
}
typedef struct {int16_t x1,y1,x2,y2;} lv_area_t;
typedef uint16_t lv_color_t;
typedef int lv_disp_drv_t;
static void lv_disp_flush_ready(lv_disp_drv_t *drv) {(void)drv;draws++;}
'''+flush+r'''
int main(void) {
 phenom_lcd_select(true, 0);
 for(unsigned landscape=0;landscape<2;landscape++) {
  unsigned w=landscape?280:240, x0=landscape?20:0, y0=landscape?0:20;
  drawn_rotation=landscape;
  lv_color_t pixels[560];
  for(unsigned i=0;i<2*w;i++) pixels[i]=(uint16_t)(i*67u);
  lv_area_t area={0,0,w-1,1};
  unsigned begins=spi_starts, old_draws=draws;
  count=0;flush_ok=true;
  flush(NULL,&area,pixels);
  assert(flush_ok && draws==old_draws+1);
  assert(input_services==3*landscape+1);
  assert(spi_starts==begins+1 && "two LVGL rows must use exactly one SPI acquisition");
  assert(!spi_active && spi_starts==spi_stops && count==11+4*w);
  const uint8_t expected[]={0x2a,0,x0,(x0+w-1)>>8,x0+w-1,0x2b,0,y0,0,y0+1,0x2c};
  assert(!memcmp(sent,expected,sizeof(expected)) && !memcmp(sent+11,pixels,4*w));
  for(unsigned i=0;i<count;i++) assert(levels[i]==(i!=0 && i!=5 && i!=10));
  count=0;stop_after=14;flush_ok=true;micros=UINT32_MAX-40;
  flush(NULL,&area,pixels);
  assert(!flush_ok && !spi_active && spi_starts==spi_stops && count==14 && (uint32_t)(micros-(UINT32_MAX-40))<=1002u);
  count=stop_after=0;flush_ok=true;
  flush(NULL,&area,pixels);
  assert(flush_ok && count==11+4*w && !memcmp(sent+11,pixels,4*w));
  assert(input_services==3*(landscape+1));

  // Eight narrow rows consume exactly the old two-wide-row payload. Include
  // nonzero origins and the bottom/right edge in both panel geometries.
  unsigned h=landscape?240:280, packed_w=w/4, x=w-packed_w, y=h-8;
  unsigned px=x+x0, py=y+y0;
  const uint8_t packed_window[]={0x2a,px>>8,px,(x0+w-1)>>8,x0+w-1,
                                 0x2b,py>>8,py,(y0+h-1)>>8,y0+h-1,0x2c};
  count=0;begins=spi_starts;
  assert(phenom_lcd_render_flush(x,y,packed_w,8,(const uint8_t *)pixels));
  assert(spi_starts==begins+1 && spi_starts==spi_stops && count==11+4*w);
  assert(!memcmp(sent,packed_window,11) && !memcmp(sent+11,pixels,4*w));
  begins=spi_starts;
  assert(!phenom_lcd_render_flush(0,y,packed_w+1,8,(const uint8_t *)pixels));
  assert(!phenom_lcd_render_flush(0,0,1,9,(const uint8_t *)pixels));
  assert(!phenom_lcd_render_flush(x+1,y,packed_w,8,(const uint8_t *)pixels));
  assert(!phenom_lcd_render_flush(x,y+1,packed_w,8,(const uint8_t *)pixels));
  assert(!phenom_lcd_tx_strip(packed_window,(const uint8_t *)pixels,1121));
  assert(spi_starts==begins && !spi_active);
 }
 puts("PASS: actual LVGL flush -> one bounded SPI strip, packed edges/payload/orientation, exact bytes, mid-strip wrap timeout and recovery");
}
'''
    with tempfile.TemporaryDirectory() as td:
        d = Path(td)
        (d/'test.c').write_text('#define PHENOM_LCD_SM62_ENABLE\n#define PHENOM_LCD_SM62_INPUT_SERVICE\n#include "phenom_sm62/clock_view.h"\n'+pre+core+'\n'+platform+'\n'+test)
        subprocess.run([os.environ.get('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-Wno-unused-variable','-Wno-unused-function','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-I'+str(src),str(d/'test.c'),'-o',str(d/'test')],check=True)
        subprocess.run([str(d/'test')],check=True)


if __name__ == '__main__':
    main()
