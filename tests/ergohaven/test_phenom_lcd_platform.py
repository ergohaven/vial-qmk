#!/usr/bin/env python3
"""Compile actual RP2040 adapters; only HAL/Pico hardware functions replaced."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[2]
PRE=r'''
#define _GNU_SOURCE
#define CONSOLE_ENABLE
#include "phenom_lcd.h"
#include "phenom_module.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
static bool debug_enable, local_left=true, local_master=true, local_usb=true;
static uint32_t now;
static unsigned log_count;
static char last_log[256];
static bool is_keyboard_left(void) {return local_left;}
static bool is_keyboard_master(void) {return local_master;}
static bool usb_connected_state(void) {return local_usb;}
static uint32_t timer_read32(void) {return now;}
static void uprintf(const char *fmt, ...) {
 va_list args; va_start(args,fmt); vsnprintf(last_log,sizeof(last_log),fmt,args); va_end(args); log_count++;
}
// A missing observer is an executable missing-behavior RED, not a link error.
extern void phenom_lcd_probe_observe(uint32_t,uint32_t,bool) __attribute__((weak));
#include <sys/mman.h>
#define PICO_FLASH_SIZE_BYTES 0x200000u
#define WEAR_LEVELING_BACKING_SIZE 0x4000u
#define FLASH_PAGE_SIZE 256u
#define FLASH_SECTOR_SIZE 4096u
#define XIP_BASE 0x10000000u
#define PAL_PORT(p) 0
#define PAL_PAD(p) (p)
#define PAL_MODE_ALTERNATE_SPI 1u
#define PAL_MODE_ALTERNATE_PWM 4u
#define PAL_RP_PAD_DRIVE4 0x20u
#define PAL_RP_GPIO_OE 0x40u
#define SPI_STATUS_SUCCESS 0
#define PWM_OUTPUT_ACTIVE_HIGH 1
#define PWM_OUTPUT_DISABLED 0
typedef struct {unsigned frequency,period;void *callback;struct {int mode;void *callback;} channels[2];} PWMConfig;
#define SPI_SSPSR_TFE 1u
#define SPI_SSPSR_TNF 2u
#define SPI_SSPSR_RNE 4u
#define SPI_SSPSR_BSY 16u
typedef struct {volatile uint32_t SSPSR,SSPDR;} spi_regs_t;
static spi_regs_t spi_registers;
static struct {void *unused; spi_regs_t *spi;} SPID1={.spi=&spi_registers};
static int PWMD4;
static unsigned spi_starts,spi_stops,dma_transmits;
static bool spi_active;
static uint32_t micros, spi_flags=SPI_SSPSR_TNF|SPI_SSPSR_RNE|SPI_SSPSR_TFE;
typedef struct {uint32_t TIMERAWL;} fake_timer_t;
static fake_timer_t fake_timer;
static fake_timer_t *sample_timer(void) {fake_timer.TIMERAWL=micros++;return &fake_timer;}
#define TIMER sample_timer()
static unsigned touches,pad8,pwm_level,programs,erases;
static bool owner,irq_disabled;
static unsigned pin_mode[30];
bool phenom_lcd_owned(void) {return owner;}
static void gpio_write_pin(uint8_t p,bool v) {(void)v;assert(p<30);touches++;}
static void gpio_set_pin_output(uint8_t p) {pin_mode[p]=99;touches++;}
static void gpio_set_pin_input(uint8_t p) {pin_mode[p]=0;touches++;}
static bool gpio_read_pin(uint8_t p) {(void)p;return true;}
static void wait_us(uint16_t n) {(void)n;}
static void spiStop(void *p) {assert(p==&SPID1 && !spi_active);}
static void spi_stop(void) {assert(spi_active && "unbalanced SPI mutex release");spi_active=false;spi_stops++;}
static bool spi_start(uint8_t p,bool lsb,uint8_t mode,uint16_t div) {assert(p==9 && !lsb && mode==3 && div==8 && !spi_active);spi_active=true;spi_starts++;spi_registers.SSPSR=spi_flags;return true;}
static int spi_transmit(const uint8_t *b,uint16_t n) {assert(b && n && n<=560);dma_transmits++;return 0;}
static void palSetPadMode(int port,uint8_t p,unsigned mode) {(void)port;assert(p==10 || p==11 || p==24);if(p==8)pad8++;pin_mode[p]=mode;}
static void pwmStart(int *p,const PWMConfig *c) {assert(p==&PWMD4 && c->frequency==1000000 && c->period==1000 && c->channels[0].mode==1 && !c->channels[1].mode);}
static void pwmEnableChannel(int *p,int channel,unsigned level) {assert(p==&PWMD4 && channel==0 && level<=1000);pwm_level=level;}
static uint32_t save_and_disable_interrupts(void) {assert(!irq_disabled);irq_disabled=true;return 42;}
static void restore_interrupts(uint32_t irq) {assert(irq==42 && irq_disabled);irq_disabled=false;}
static void flash_range_erase(uint32_t off,size_t n) {assert(irq_disabled && off>=0x1fa000 && off+n<=0x1fc000 && n==4096);memset((void*)(uintptr_t)(XIP_BASE+off),255,n);erases++;}
static void flash_range_program(uint32_t off,const uint8_t *b,size_t n) {assert(irq_disabled && off>=0x1fa000 && off+n<=0x1fc000 && n==256);memcpy((void*)(uintptr_t)(XIP_BASE+off),b,n);programs++;}
'''
MAIN=r'''
int main(void) {
 void (*volatile observe)(uint32_t,uint32_t,bool)=phenom_lcd_probe_observe;
 if(observe) observe(0,0,false);
 assert(!log_count); // pre-post_init must not consume the diagnostic budget
 debug_enable=true; now=0xfffffe0cu;
 if(observe) observe(0x858552,0x858552,true);
 assert(log_count==1 && "existing QMK console must receive bounded raw ID diagnostic");
 assert(strstr(last_log,"side=L usb=1 master=1") && strstr(last_log,"a=858552 b=858552 result=ACCEPT"));
 unsigned before_touches=touches;
 now+=999; phenom_lcd_probe_observe(0,0,false); assert(log_count==1);
 now++; local_left=false; local_master=false; local_usb=false;
 phenom_lcd_probe_observe(0,0,false);
 assert(log_count==2 && strstr(last_log,"side=R usb=0 master=0") && strstr(last_log,"a=000000 b=000000 result=NO_DATA"));
 now+=1000; phenom_lcd_probe_observe(0xffffff,0xffffff,false);
 assert(log_count==3 && strstr(last_log,"a=FFFFFF b=FFFFFF result=NO_DATA"));
 now+=1000; phenom_lcd_probe_observe(0,0xffffff,false);
 assert(log_count==4 && strstr(last_log,"a=000000 b=FFFFFF result=NO_DATA"));
 now+=1000; phenom_lcd_probe_observe(0x123456,0x123456,false);
 assert(log_count==5 && strstr(last_log,"a=123456 b=123456 result=UNEXPECTED"));
 now+=1000; phenom_lcd_probe_observe(0x858552,0x858553,false);
 assert(log_count==6 && strstr(last_log,"a=858552 b=858553 result=MISMATCH"));
 now+=1000; phenom_lcd_probe_observe(0x858552,0,false);
 assert(log_count==7 && strstr(last_log,"a=858552 b=000000 result=MISMATCH"));
 now+=1000; phenom_lcd_probe_observe(0,0x123456,false);
 assert(log_count==8 && strstr(last_log,"a=000000 b=123456 result=MISMATCH"));
 for(unsigned i=0;i<10000;i++) {now+=1000;phenom_lcd_probe_observe(0,0,false);}
 assert(log_count==8 && touches==before_touches); // hard cap; no GPIO/probe side effects
 puts("PASS: production console observer: exact replies/results, side/USB/master, debug gate, 1s wrap-safe rate, first 8 hard cap, no I/O");
 uint8_t bytes[560]={0};
 assert(!phenom_lcd_tx(false,bytes,1));phenom_lcd_backlight(50);assert(!touches && !pwm_level);
 owner=true;assert(phenom_lcd_tx(false,bytes,1));assert(pin_mode[10]==1 && pin_mode[11]==1 && !pad8);
 phenom_lcd_backlight(37); assert(pwm_level==333 && pin_mode[24]==(4|0x20|0x40));
 const unsigned logical[]={0,1,50,100,255}, duty[]={0,9,450,900,900};
 for(unsigned i=0;i<5;i++){phenom_lcd_backlight(logical[i]);assert(pwm_level==duty[i]);}
 phenom_lcd_bus_release();assert(!pin_mode[8] && !pin_mode[9] && !pin_mode[10] && !pin_mode[11]);
 assert(phenom_lcd_tx(true,bytes,560) && pin_mode[10]==1 && pin_mode[11]==1);
 assert(!phenom_lcd_tx(true,bytes,561));
 // A stalled display transfer must leave ordinary MCU execution reachable.
 // These are simulated controller flags, not measured electrical signals.
 spi_flags=0; micros=UINT32_MAX-40;
 assert(!phenom_lcd_tx(true,bytes,1) && "TX FIFO stall must time out across timer wrap");
 assert(!spi_active && spi_starts==spi_stops);
 spi_flags=SPI_SSPSR_TNF|SPI_SSPSR_RNE|SPI_SSPSR_BSY;
 assert(!phenom_lcd_tx(true,bytes,1) && "busy shifter must not report a finished frame");
 assert(!spi_active && spi_starts==spi_stops);
 spi_flags=SPI_SSPSR_TNF|SPI_SSPSR_TFE|SPI_SSPSR_RNE; bytes[0]=0x52;
 assert(phenom_lcd_tx(false,bytes,1) && spi_registers.SSPDR==0x52);
 assert(!dma_transmits && !spi_active && spi_starts==spi_stops);
 void *memory=mmap((void*)(uintptr_t)XIP_BASE,PICO_FLASH_SIZE_BYTES,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);assert(memory==(void*)(uintptr_t)XIP_BASE);
 const phenom_module_store_t *s=&phenom_module_flash_store;
 memset(bytes,0x5a,256); assert(s->program_page(NULL,0,bytes));assert(programs==1 && !irq_disabled);
 memset(bytes,0,256);assert(s->read(NULL,0,bytes,256) && bytes[0]==0x5a && bytes[255]==0x5a);
 assert(s->erase_sector(NULL,0) && erases==1);
 assert(!s->erase_sector(NULL,1) && !s->erase_sector(NULL,8192));
 assert(!s->program_page(NULL,1,bytes) && !s->program_page(NULL,8192,bytes));
 assert(!s->read(NULL,8191,bytes,2) && !s->read(NULL,0xffffffff,bytes,1));
 assert(programs==1 && erases==1 && !irq_disabled);
 puts("PASS: actual adapters: TX-only SPID1 reacquisition, slice4 A PWM, gated I/O, bounded IRQ-safe flash callbacks");
}
'''
class Platform(unittest.TestCase):
 def test_adapters(self):
  src=ROOT/'keyboards/ergohaven/src'
  text='\n'.join('\n'.join(l for l in (src/f).read_text().splitlines() if not l.replace(' ', '').startswith('#include')) for f in ('phenom_lcd_platform.c','phenom_module_flash.c'))
  with tempfile.TemporaryDirectory() as d:
   p=Path(d);(p/'test.c').write_text(PRE+text+MAIN)
   subprocess.run([os.getenv('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-Wno-unused-function','-no-pie','-I'+str(src),str(p/'test.c'),'-Wl,--defsym=__flash_binary_end=0x10100000','-Wl,--defsym=__phenom_module_flash_start=0x101fa000','-Wl,--defsym=__phenom_module_flash_end=0x101fc000','-o',str(p/'test')],check=True)
   subprocess.run([str(p/'test')],check=True)
 def test_probe_to_console(self):
  src=ROOT/'keyboards/ergohaven/src'
  # Only GPIO/HAL/time/console are synthetic: both core and observer are real.
  pre=PRE.replace('bool phenom_lcd_owned(void) {return owner;}', '')
  pre=pre.replace('static unsigned touches,', 'static uint32_t replies[2];\nstatic unsigned reads;\nstatic unsigned touches,')
  pre=pre.replace('static bool gpio_read_pin(uint8_t p) {(void)p;return true;}',
                  'static bool gpio_read_pin(uint8_t p) {assert(p==11 && !pin_mode[p] && reads<50);unsigned bit=reads++;return (replies[bit/25]>>(24-bit%25))&1;}')
  text='\n'.join('\n'.join(line for line in (src/f).read_text().splitlines() if not line.replace(' ', '').startswith('#include')) for f in ('phenom_lcd.c','phenom_lcd_platform.c'))
  main=r'''
int main(void) {
 debug_enable=true;
 const uint32_t values[][2]={{0x1123456,0x1123456},{0,0},{0x1ffffff,0x1ffffff},{0x858552,0x858553},{0x1858552,0x1858552}};
 const char *expected[]={"a=123456 b=123456 result=UNEXPECTED","a=000000 b=000000 result=NO_DATA","a=FFFFFF b=FFFFFF result=NO_DATA","a=858552 b=858553 result=MISMATCH","a=858552 b=858552 result=ACCEPT"};
 for(unsigned i=0;i<5;i++) {
  replies[0]=values[i][0];replies[1]=values[i][1];reads=0;now=i*1000;
  assert(phenom_lcd_probe()==(i==4));
  assert(reads==50 && log_count==i+1 && strstr(last_log,expected[i]) && !phenom_lcd_owned());
  fputs(last_log,stdout);
 }
 puts("PASS: actual GPIO replies -> production probe -> production bounded observer -> QMK console boundary; dummy bit masked; no ownership changes");
}
'''
  with tempfile.TemporaryDirectory() as d:
   p=Path(d);(p/'test.c').write_text(pre+text+main)
   subprocess.run([os.getenv('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-fsanitize=undefined','-fno-sanitize-recover=all','-I'+str(src),str(p/'test.c'),'-o',str(p/'test')],check=True)
   subprocess.run([str(p/'test')],check=True)

 def test_without_console(self):
  src=ROOT/'keyboards/ergohaven/src'
  text='\n'.join(line for line in (src/'phenom_lcd_platform.c').read_text().splitlines() if not line.replace(' ', '').startswith('#include'))
  main='int main(void) {phenom_lcd_probe_observe(0,0,false);assert(!log_count && !touches);puts("PASS: console-disabled observer is a no-op");}'
  with tempfile.TemporaryDirectory() as d:
   p=Path(d);(p/'test.c').write_text(PRE.replace('#define CONSOLE_ENABLE','')+text+main)
   subprocess.run([os.getenv('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-I'+str(src),str(p/'test.c'),'-o',str(p/'test')],check=True)
   subprocess.run([str(p/'test')],check=True)

if __name__=='__main__':unittest.main()
