#!/usr/bin/env python3
"""Exercise the production Phenom SPI1 transport with a modeled RP2040 DMA."""
from pathlib import Path
import subprocess, sys, tempfile

root = Path(__file__).resolve().parents[2]
platform = root / 'keyboards/ergohaven/src/phenom_lcd_platform.c'
pre = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define PHENOM_LCD_STRIP_MAX_PIXELS 6720
#define PHENOM_LCD_QP_REFRESH
#define PAL_PORT(x) (x)
#define PAL_PAD(x) (x)
#define PAL_MODE_ALTERNATE_SPI 1
#define RESETS_ALLREG_SPI1 1u
#define RESETS_ALLREG_DMA 2u
#define SPI_SSPCR0_DSS_8BIT 7u
#define SPI_SSPCR0_SPO 64u
#define SPI_SSPCR0_SPH 128u
#define SPI_SSPCR1_SSE 2u
#define SPI_SSPDMACR_TXDMAE 2u
#define SPI_SSPDMACR_RXDMAE 1u
#define SPI_SSPSR_TFE 1u
#define SPI_SSPSR_TNF 2u
#define SPI_SSPSR_RNE 4u
#define SPI_SSPSR_BSY 16u
#define RP_DMA_CHANNEL_ID_ANY 12
#define RP_IRQ_SPI1_PRIORITY 2
#define DMA_CTRL_TRIG_TREQ_SPI1_RX 0x100u
#define DMA_CTRL_TRIG_TREQ_SPI1_TX 0x200u
#define DMA_CTRL_TRIG_INCR_READ 0x10u
#define DMA_CTRL_TRIG_DATA_SIZE_BYTE 0u
#define DMA_CTRL_TRIG_BUSY 0x1000000u
#define DMA_CTRL_TRIG_AHB_ERROR 0x80000000u
#define DMA_CTRL_TRIG_READ_ERROR 0x40000000u
#define DMA_CTRL_TRIG_WRITE_ERROR 0x20000000u
#define DMA_CTRL_TRIG_EN 1u
struct spi { uint32_t SSPCR0,SSPCR1,SSPCPSR,SSPDMACR,SSPSR,SSPDR; } spi1={.SSPSR=SPI_SSPSR_TFE|SPI_SSPSR_TNF|SPI_SSPSR_RNE};
#define SPI1 (&spi1)
static struct {struct spi *spi;} SPID1={&spi1};
static struct {uint32_t RESET,RESET_DONE;} resets={3,3};
#define RESETS (&resets)
static uint32_t now;
static unsigned sleeps, sent, allocations, pixel_starts;
static bool cs=true, dc, stuck_dma, stuck_abort, error, stuck_shifter;
static unsigned char wire[20000];
static bool dc_wire[20000];
static struct { uint32_t t; } timer;
static uint32_t *clock_reg(void){timer.t=now++;return &timer.t;}
#define TIMER ((struct {uint32_t TIMERAWL;}*)clock_reg())
struct channel { uint32_t CTRL_TRIG,TRANS_COUNT; uintptr_t src,dst; } rx,tx;
struct controller {uint32_t CHAN_ABORT,INTR; struct {uint32_t CHAN_ABORT;} SET;} dma;
typedef struct {struct channel *channel; struct controller *dma; uint32_t chnmask;} rp_dma_channel_t;
static rp_dma_channel_t channels[]={{&rx,&dma,1},{&tx,&dma,2}};
static const rp_dma_channel_t *dmaChannelAlloc(unsigned id,unsigned priority,void *cb,void *arg) {
 (void)id;(void)priority;assert(!cb&&!arg && allocations<2); return &channels[allocations++];
}
static void dmaChannelDisableInterruptX(const rp_dma_channel_t *c){(void)c;}
static bool dmaChannelIsBusyX(const rp_dma_channel_t *c){return c->channel->CTRL_TRIG & DMA_CTRL_TRIG_BUSY;}
static void dmaChannelSetSourceX(const rp_dma_channel_t *c,uintptr_t v){c->channel->src=v;}
static void dmaChannelSetDestinationX(const rp_dma_channel_t *c,uintptr_t v){c->channel->dst=v;}
static void dmaChannelSetCounterX(const rp_dma_channel_t *c,uint32_t v){c->channel->TRANS_COUNT=v;}
static void dmaChannelSetModeX(const rp_dma_channel_t *c,uint32_t v){assert(!dmaChannelIsBusyX(c));c->channel->CTRL_TRIG=v;}
static void dmaChannelEnableX(const rp_dma_channel_t *c){
 assert(!cs && spi1.SSPDMACR==3 && spi1.SSPCR0==199 && spi1.SSPCPSR==8);
 c->channel->CTRL_TRIG|=DMA_CTRL_TRIG_BUSY|DMA_CTRL_TRIG_EN;
 if(c->channel==&tx) {assert(dmaChannelIsBusyX(&channels[0])); if(tx.TRANS_COUNT>560) ++pixel_starts;}
}
static void dmaChannelSuspendX(const rp_dma_channel_t *c){c->channel->CTRL_TRIG &= ~DMA_CTRL_TRIG_EN;}
static void chThdSleepMicroseconds(unsigned us){
 ++sleeps; now+=us;
 if(dma.SET.CHAN_ABORT){
  assert(cs && !spi1.SSPDMACR && !(rx.CTRL_TRIG&1) && !(tx.CTRL_TRIG&1));
  dma.CHAN_ABORT=stuck_abort?3:0;
  if(!stuck_abort){rx.CTRL_TRIG=tx.CTRL_TRIG=0;dma.SET.CHAN_ABORT=0;}
  return;
 }
 if(!dmaChannelIsBusyX(&channels[1]) || stuck_dma) return;
 uint32_t n=tx.TRANS_COUNT; assert(n==rx.TRANS_COUNT && sent+n<=sizeof(wire));
 for(unsigned i=0;i<n;++i){wire[sent]=((const uint8_t*)tx.src)[i];dc_wire[sent++]=dc;}
 rx.TRANS_COUNT=tx.TRANS_COUNT=0;
 rx.CTRL_TRIG=0;tx.CTRL_TRIG=error?DMA_CTRL_TRIG_AHB_ERROR:0;
 spi1.SSPSR=SPI_SSPSR_TFE|(stuck_shifter?SPI_SSPSR_BSY:0);
}
static bool phenom_lcd_owned(void){return true;}
static void gpio_write_pin(unsigned pin,bool v){if(pin==9)cs=v;else {assert(pin==8);dc=v;}}
static void phenom_lcd_output(unsigned pin,bool v){gpio_write_pin(pin,v);}
static void palSetPadMode(unsigned a,unsigned b,unsigned c){(void)a;(void)b;(void)c;}
static bool spi_start(unsigned p,bool l,unsigned m,unsigned d){(void)p;(void)l;(void)m;(void)d;assert(false && "production Phenom must use bounded DMA, not CPU FIFO polling"); return false;}
static void spi_stop(void){}
static bool spi_ready;
'''
main = r'''
int main(void){
 static uint8_t pixels[13440];
 const uint8_t window[]={0x2a,1,2,3,4,0x2b,5,6,7,8,0x2c};
 for(unsigned i=0;i<sizeof(pixels);++i)pixels[i]=(uint8_t)(i*11);
 assert(phenom_lcd_tx_strip(window,pixels,sizeof(pixels)));
 assert(sleeps && pixel_starts && "full strip must use DMA while surrendering the CPU");
 assert(cs && !spi1.SSPDMACR && sent==sizeof(window)+sizeof(pixels));
 assert(!memcmp(wire,window,11) && !memcmp(wire+11,pixels,sizeof(pixels)));
 for(unsigned i=0;i<sent;++i)assert(dc_wire[i]==(i!=0 && i!=5 && i!=10));
 sent=0;now=UINT32_MAX-200;stuck_dma=true;
 assert(!phenom_lcd_tx_strip(window,pixels,sizeof(pixels)));assert(cs && now<15000);
 stuck_dma=false;sent=0;assert(phenom_lcd_tx_strip(window,pixels,sizeof(pixels)));
 sent=0;error=true;assert(!phenom_lcd_tx_strip(window,pixels,sizeof(pixels)));assert(cs);
 sent=0;error=false;stuck_shifter=true;assert(!phenom_lcd_tx_strip(window,pixels,sizeof(pixels)));assert(cs);
 sent=0;stuck_shifter=false;assert(phenom_lcd_tx_strip(window,pixels,sizeof(pixels)));
 sent=0;stuck_dma=stuck_abort=true;
 assert(!phenom_lcd_tx_strip(window,pixels,sizeof(pixels)));assert(cs && !spi1.SSPDMACR);
 unsigned before=sleeps;stuck_dma=false;assert(!phenom_lcd_tx_strip(window,pixels,sizeof(pixels)));assert(sleeps==before && cs);
 puts("PASS SPI1 DMA: full strip bytes/DC, thread yield, wrap/timeout, DMA error, SPI busy, recover/retry, stuck-abort quarantine");
}
'''
board = sys.argv[1] if len(sys.argv) > 1 else 'phenom_micro'
assert board in ('phenom', 'phenom_mini', 'phenom_micro')
src = platform.read_text()
decl = src.index('static const rp_dma_channel_t *lcd_rx_dma')
start = src.rindex('\n#if', 0, decl) + 1
body = src[start:src.index('void phenom_lcd_backlight(')]
with tempfile.TemporaryDirectory() as d:
    dest=Path(d)/'dma.c'
    dest.write_text(f'#define KEYBOARD_ergohaven_{board}_rev1\n'+pre+body+main)
    exe=dest.with_suffix('')
    subprocess.run(['gcc','-std=c11','-Wall','-Werror','-Wno-unused-function','-Wno-unused-variable','-fsanitize=undefined','-fno-sanitize-recover=all', str(dest), '-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
