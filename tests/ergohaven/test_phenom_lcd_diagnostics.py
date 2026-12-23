#!/usr/bin/env python3
"""Native production core/runtime/diagnostics and HID dispatcher + actual VIA tail.
Only GPIO/time/settings NOR/split-RPC/USB are substituted boundaries.
"""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from test_phenom_lcd_wire import PRE, ROOT
from test_phenom_lcd_detection import function

HW = r'''
#include "phenom_lcd_diagnostics.h"
#define PHENOM_LCD_ENABLE
#define SPLIT_KEYBOARD
#define EH_FORCE_SPLIT_HID_SYNC
#define RPC_PHENOM_LCD_DIAGNOSTICS 6
#define RPC_SYNC_HID 7
#define VIAL_HID_MAGIC UINT64_C(0xfeedfacecafebeef)
static uint32_t samples[2];
static unsigned bit, gpio, probes, usb, peer_calls;
static bool in_callback;
static uint8_t response[32], remote[32];
static bool bad_peer, remote_echo;
void phenom_lcd_output(uint8_t pin,bool high) {(void)pin;(void)high;gpio++;}
void phenom_lcd_input(uint8_t pin) {(void)pin;gpio++;}
bool phenom_lcd_read(uint8_t pin) {(void)pin;unsigned i=bit++;return (samples[(i/25)%2]>>(24-i%25))&1;}
void phenom_lcd_delay_us(uint16_t us) {(void)us;}
bool phenom_lcd_tx(bool data,const uint8_t *bytes,uint16_t n) {(void)data;(void)bytes;(void)n;return true;}
void phenom_lcd_backlight(uint8_t percent) {(void)percent;}
void phenom_lcd_bus_release(void) {}
void phenom_lcd_probe_observe(uint32_t a,uint32_t b,bool ok) {(void)a;(void)b;(void)ok;probes++;}
static void raw_hid_send(uint8_t *p,uint8_t n) {assert(n==32);memcpy(response,p,32);usb++;}
static bool process_raw_hid_data(uint8_t *p,uint8_t n) {(void)p;(void)n;return false;}
static bool transaction_rpc_send(int8_t id,uint8_t n,const void *p) {(void)id;(void)n;(void)p;assert(0);return false;}
static uint32_t le(const uint8_t *p) {return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void request(uint8_t p[32],uint8_t side) {memset(p,0,32);p[0]=0xed;p[1]=0x4c;p[2]=1;p[3]=side;p[4]=0x78;p[5]=0x56;p[6]=0x34;p[7]=0x12;}
'''
MAIN = r'''
int main(void) {
 memset(flash,255,sizeof(flash)); phenom_lcd_runtime_init();
 assert(registered[RPC_PHENOM_LCD_DIAGNOSTICS]);
 uint8_t p[32]; request(p,0);
 // Cold local RAM is unavailable, not a synthetic successful zero sample.
 raw_hid_receive(p,32); assert(usb==1 && response[8]==1 && response[9]==255 && response[26]==2 && le(response+22)==UINT32_MAX);
 printf("COLD_LOCAL ");for(unsigned i=0;i<32;i++)printf("%02x",response[i]);puts("");
 phenom_lcd_runtime_task(); request(p,0);raw_hid_receive(p,32);
 assert(usb==2 && response[8]==0 && response[11]==0 && !(response[26]&1) && le(response+22)==UINT32_MAX);
 samples[0]=samples[1]=0x858552;bit=0;assert(phenom_lcd_probe());
 now=700;phenom_lcd_runtime_task();
 unsigned before_gpio=gpio,before_probes=probes,before_writes=writes;
 request(p,0);raw_hid_receive(p,32);
 assert(usb==3 && response[0]==0xed && response[1]==0xd1 && response[3]==0 && le(response+4)==0x12345678);
 assert(response[11]==1 && le(response+18)==1 && response[12]==0x52 && response[13]==0x85 && response[26]==3 && le(response+22)==0);
 for(unsigned i=0;i<32;i++)printf("%02x",response[i]);puts("");
 now=800;request(p,0);raw_hid_receive(p,32);assert(le(response+22)==100 && le(response+27)==100);
 now=2700;request(p,0);raw_hid_receive(p,32);assert(response[8]==0);
 now=2701;request(p,0);raw_hid_receive(p,32);assert(response[8]==2 && response[9]==255 && le(response+22)==UINT32_MAX && le(response+27)==UINT32_MAX && response[26]==2);
 for(unsigned i=10;i<22;i++)assert(response[i]==0);
 printf("STALE_LOCAL ");for(unsigned i=0;i<32;i++)printf("%02x",response[i]);puts("");
 assert(gpio==before_gpio && probes==before_probes && writes==before_writes && !peer_calls);
 // Prepare a genuine right-MCU sample; transport captures its prepared RAM.
 left=false; samples[0]=0x112233;samples[1]=0x445566;bit=0;assert(!phenom_lcd_probe());
 now=3000;phenom_lcd_runtime_task();request(p,1);
 in_callback=true;dispatch(6,32,p,32,remote);in_callback=false;
 assert(remote[3]==1 && remote[11]==4 && remote[12]==0x33);
 left=true;samples[0]=samples[1]=0x858552;bit=0;assert(phenom_lcd_probe());now=3100;phenom_lcd_runtime_task();
 request(p,0);raw_hid_receive(p,32);assert(response[11]==1 && response[12]==0x52);
 request(p,1);raw_hid_receive(p,32);assert(peer_calls==1 && response[8]==0 && response[3]==1 && response[11]==4 && response[26]==1 && response[12]==0x33);
 transport=false;request(p,1);raw_hid_receive(p,32);assert(peer_calls==2 && response[8]==1 && response[9]==255 && !response[26] && le(response+27)==UINT32_MAX);transport=true;
 remote_echo=true;request(p,1);raw_hid_receive(p,32);assert(response[8]==1);remote_echo=false;
 bad_peer=true;request(p,1);raw_hid_receive(p,32);assert(response[8]==1);bad_peer=false;
 connected=false;unsigned calls=peer_calls;request(p,1);raw_hid_receive(p,32);assert(response[8]==1 && calls==peer_calls);connected=true;
 // Every malformed request is merely echoed by VIA; never a D1 snapshot/RPC.
 for(unsigned i=1;i<32;i++) {
  request(p,1);if(i==1)p[i]=0;else if(i==2)p[i]=2;else if(i==3)p[i]=2;else if(i<8)memset(p+4,0,4);else p[i]=1;
  calls=peer_calls;unsigned sends=usb;raw_hid_receive(p,32);assert(usb==sends+1 && response[1]!=0xd1 && peer_calls==calls);
 }
 request(p,0);unsigned sends=usb;raw_hid_receive_kb(p,31);assert(usb==sends);
 // ManualDisplay is ownership, never an inferred accepted probe.
 uint8_t manual[8]={4,0,50,50,10,10,0,0};assert(phenom_module_accept(manual));
 phenom_lcd_select(true,now);samples[0]=0;samples[1]=0xffffff;bit=0;assert(!phenom_lcd_probe());
 now=4000;phenom_lcd_runtime_task();request(p,0);raw_hid_receive(p,32);
 assert(response[9]==4 && response[10]==1 && response[11]==2 && response[12]==0 && response[15]==255 && response[26]==3);
 // RPC callback cannot touch GPIO or flash or recurse through the split lock.
 before_gpio=gpio;before_writes=writes;before_probes=probes;calls=peer_calls;
 request(p,0);now=6001;in_callback=true;dispatch(6,32,p,32,remote);in_callback=false;
 assert(remote[8]==2 && le(remote+27)==UINT32_MAX && remote[26]==0 && remote[9]==255);
 assert(gpio==before_gpio && writes==before_writes && probes==before_probes && peer_calls==calls);
 p[8]=1;memset(remote,0xaa,32);in_callback=true;dispatch(6,32,p,32,remote);in_callback=false;
 for(unsigned i=0;i<32;i++)assert(!remote[i]);
 // A fresh publication never resets historical probe age; uint32 wrap is safe.
 now=UINT32_MAX-20;phenom_lcd_runtime_task();now=10;request(p,0);raw_hid_receive(p,32);
 assert(response[8]==0 && le(response+27)==31);
 phenom_lcd_select(false,now);
 puts("PASS: real core -> mainloop RAM -> production HID dispatcher/VIA tail; cold/not-probed/IDs/ages/stale/physical-peer/failure/echo/correlation/malformed; no getter hardware or persistence");
}
'''

class Diagnostics(unittest.TestCase):
 def test_production_transport(self):
  src=ROOT/'keyboards/ergohaven/src'
  pre=PRE.split('bool phenom_lcd_probe_snapshot(')[0].replace('registered[7]','registered[8]')
  pre=pre.replace('static void raw_hid_send(uint8_t *data,uint8_t n) {(void)data;(void)n;}','')
  pre=pre.replace('sent++; if(!transport)return false;', '''sent++;
 if(id==6){assert(!split_locked && !in_callback);peer_calls++;if(!transport)return false;
 memcpy(out,remote_echo?in:remote,32);if(!remote_echo)memcpy((uint8_t*)out+4,(const uint8_t*)in+4,4);
 if(bad_peer)((uint8_t*)out)[3]^=1;return true;}
 if(!transport)return false;''')
  # State declarations must precede the transport boundary above.
  pre=pre.replace('static bool transaction_rpc_exec', 'static bool in_callback, bad_peer, remote_echo;\nstatic unsigned peer_calls;\nstatic uint8_t remote[32];\nstatic bool transaction_rpc_exec')
  hw=HW.replace('static bool in_callback;','').replace('static bool bad_peer, remote_echo;','').replace('usb, peer_calls','usb').replace('response[32], remote[32]','response[32]')
  module=(ROOT/'tests/ergohaven/phenom_module_native.c').read_text().split('static unsigned attempts;')[0]
  runtime=(src/'phenom_lcd_runtime.c').read_text()
  runtime='\n'.join(x for x in runtime.splitlines() if not x.startswith('#include'))
  sync=(src/'eh_split_sync.h').read_text();sync='\n'.join(x for x in sync.splitlines() if not x.startswith('#'))
  hid=(ROOT/'keyboards/ergohaven/hid.c').read_text()
  # Keep the entire production split dispatcher, including its guarded hooks.
  dispatch=hid[hid.index('void raw_hid_receive_kb('):hid.index('\nvoid hid_sync(')]
  via=(ROOT/'quantum/via.c').read_text();tail=via[via.index('    if (*((uint64_t*)data) == VIAL_HID_MAGIC) return;'):via.index('\n#if defined(VIA_QMK_BACKLIGHT_ENABLE)',via.index('// Return the same buffer'))]
  wrapper='\nvoid raw_hid_receive(uint8_t *data,uint8_t length) {raw_hid_receive_kb(data,length);\n'+tail
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)
   # Actual diagnostic TU uses QMK boundary headers, not a reimplemented encoder.
   (p/'qmk.h').write_text('#include <stdint.h>\n#include <stdbool.h>\nbool is_keyboard_left(void);bool is_keyboard_master(void);uint32_t timer_read32(void);\n#define RPC_PHENOM_LCD_DIAGNOSTICS 6\n')
   (p/'transactions.h').write_text('typedef void (*callback_t)(uint8_t,const void*,uint8_t,void*);\nvoid transaction_register_rpc(int8_t,callback_t);\nbool transaction_rpc_exec(int8_t,uint8_t,const void*,uint8_t,void*);\n')
   (p/'split_util.h').write_text('bool is_transport_connected(void);\n')
   (p/'synchronization_util.h').write_text('void split_shared_memory_lock(void);void split_shared_memory_unlock(void);\n')
   (p/'raw_hid.h').write_text('void raw_hid_send(uint8_t*,uint8_t);\n')
   # Include production diagnostic code in the fixture TU to retain boundary
   # assertions; strip includes only, matching the existing runtime fixture.
   diag=(src/'phenom_lcd_diagnostics.c').read_text()
   diag='\n'.join(x for x in diag.splitlines() if not x.startswith('#include'))
   code=pre+hw+module+sync+diag+runtime+'\nstatic bool process_via_custom_lighting(uint8_t *p,uint8_t n){(void)p;(void)n;return false;}\n'+dispatch+wrapper+MAIN
   (p/'test.c').write_text(code)
   subprocess.run([os.getenv('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-Wno-misleading-indentation','-I'+str(src),str(p/'test.c'),str(src/'phenom_lcd.c'),str(src/'phenom_module.c'),str(src/'phenom_module_storage.c'),'-o',str(p/'test')],check=True)
   subprocess.run([os.getenv('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-O2','-fstack-usage','-DQMK_KEYBOARD_H="qmk.h"','-I'+str(p),'-I'+str(src),'-c',str(src/'phenom_lcd_diagnostics.c'),'-o',str(p/'diagnostics.o')],check=True)
   stack=(p/'diagnostics.su').read_text()
   print('Native -O2 diagnostic TU stack (not MCU stack qualification):\n'+stack,end='')
   result=subprocess.run([str(p/'test')],check=True,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
   print(result.stdout,end='')
   cache=os.environ.get('AGENT_BUILD_CACHE')
   if cache:
    import json
    output=Path(cache)/'phenom-diagnostics';output.mkdir(exist_ok=True)
    (output/'transport.log').write_text(result.stdout)
    (output/'native-stack.txt').write_text(stack)
    packets=[line for line in result.stdout.splitlines() if len(line)==64 and all(c in '0123456789abcdef' for c in line)]
    self.assertEqual(len(packets),1)
    cases={'PROBED':packets[0]}
    for line in result.stdout.splitlines():
     if line.startswith(('COLD_LOCAL ','STALE_LOCAL ')):
      name,packet=line.split();self.assertEqual(len(packet),64);cases[name]=packet
    self.assertEqual(set(cases),{'PROBED','COLD_LOCAL','STALE_LOCAL'})
    (output/'c-response-fixture.json').write_text(json.dumps({'source':'actual production C core/runtime/diagnostics/dispatcher with native GPIO/RPC/USB boundaries','hardware':False,'request_hex':'ed4c010078563412'+'00'*24,'response_hex':packets[0],'cases':cases},indent=2)+'\n')
if __name__=='__main__':unittest.main()
