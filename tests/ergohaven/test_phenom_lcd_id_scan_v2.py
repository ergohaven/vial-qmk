#!/usr/bin/env python3
"""Command-aware GPIO -> actual production boot RAM/dispatcher/VIA. Not hardware."""
import os, json, subprocess, sys
from pathlib import Path
from test_phenom_lcd_wire import PRE, ROOT
from test_phenom_lcd_detection import function
import re

HW=r'''
#define PHENOM_LCD_ENABLE
#define SPLIT_KEYBOARD
#define EH_FORCE_SPLIT_HID_SYNC
#define RPC_SYNC_HID 7
#define VIAL_HID_MAGIC UINT64_C(0xfeedfacecafebeef)
static unsigned gpio, probes, usb, transactions, edges, reads, command, data_bit;
static uint64_t ticks, fall_at, rise_at;
static bool cs=true, clk, sda, input;
static uint8_t response[32];
static unsigned profile, half, sample_delay;
static uint32_t baseline_words[2]={0x8181b3,0x8181b3};
static bool alternate_id,alternate_bad_register,alternate_bad_timing;
static uint32_t word(unsigned cmd,unsigned repeat,unsigned page) {
 if(alternate_id) {
  if(cmd==4)return (alternate_bad_timing && page==1)?0x8181b2:baseline_words[repeat];
  return cmd==0xda?0x81:cmd==0xdb?0x81:(alternate_bad_register?0xb2:0xb3);
 }
 if(page==2)return repeat?(cmd==4?0xffffff:0xff):0;
 if(cmd==4)return page ? (0x112233u+page*0x10101u+repeat) : baseline_words[repeat];
 return (cmd==0xda?0xa0:cmd==0xdb?0xb0:0xc0)+page*2+repeat;
}
void phenom_lcd_output(uint8_t pin,bool high) {
 assert(!in_callback);gpio++;assert(pin==8 || pin==9 || pin==10 || pin==11);
 if(pin==8){assert(!high);return;}
 if(pin==11){sda=high;input=false;return;}
 if(pin==9){
  if(cs && !high){command=edges=reads=0;input=false;}
  if(!cs && high){
   assert(edges==8 && (command==4 || command==0xda || command==0xdb || command==0xdc));
   assert(reads==(command==4?25:8));assert(ticks-rise_at==half);transactions++;
  }cs=high;return;
 }
 if(!high){if(clk)assert(ticks-rise_at==half);fall_at=ticks;clk=false;return;}
 assert(!clk && !cs);profile=transactions<8?0:transactions<16?1:2;half=profile?8:2;sample_delay=profile==2?4:0;
 if(ticks-fall_at!=half)fprintf(stderr,"TIMING transaction=%u command=%x edges=%u input=%u delta=%llu expected=%u\\n",transactions,command,edges,input,(unsigned long long)(ticks-fall_at),half);
 assert(ticks-fall_at==half);clk=true;rise_at=ticks;
 if(!input){assert(edges<8);command=(command<<1)|sda;edges++;}
}
void phenom_lcd_input(uint8_t pin){assert(pin==11 && !cs && edges==8 && !clk);input=true;gpio++;}
bool phenom_lcd_read(uint8_t pin){
 assert(pin==11 && input && clk && ticks-rise_at==sample_delay);
 unsigned repeat;
 // Baseline pair precedes the six independent registers on page0.
 unsigned t=transactions%8;repeat=command==4?t:(t-2)%2;
 uint32_t v=word(command,repeat,profile);unsigned n=command==4?25:8;
 assert(reads<n);return (v>>(n-1-reads++))&1;
}
void phenom_lcd_delay_us(uint16_t us){ticks+=us;}
bool phenom_lcd_tx(bool d,const uint8_t*b,uint16_t n){(void)d;(void)b;(void)n;assert(0);return false;}
void phenom_lcd_backlight(uint8_t p){(void)p;assert(0);}
void phenom_lcd_bus_release(void){assert(!in_callback);}
void phenom_lcd_probe_observe(uint32_t a,uint32_t b,bool ok){bool qualified=alternate_id && !alternate_bad_register && !alternate_bad_timing && a==0x8181b3;assert(a==baseline_words[0] && b==baseline_words[1] && ok==((a==0x858552 || qualified) && b==a));probes++;}
static void raw_hid_send(uint8_t*p,uint8_t n){assert(n==32);memcpy(response,p,32);usb++;}
static bool process_raw_hid_data(uint8_t*p,uint8_t n){(void)p;(void)n;return false;}
static bool transaction_rpc_send(int8_t id,uint8_t n,const void*p){(void)id;(void)n;(void)p;assert(0);return false;}
static uint32_t le(const uint8_t*p){return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void request(uint8_t*p,unsigned side,unsigned page){memset(p,0,32);p[0]=0xed;p[1]=0x4c;p[2]=2;p[3]=side;p[4]=1+side*3+page;p[8]=page;}
static void emit(const char*name,const uint8_t*p){printf("CASE %s ",name);for(unsigned i=0;i<32;i++)printf("%02x",p[i]);printf(" ");for(unsigned i=0;i<32;i++)printf("%02x",response[i]);puts("");}
void raw_hid_receive(uint8_t*,uint8_t);
static void get(uint8_t*p){unsigned sends=usb;raw_hid_receive(p,32);assert(usb==sends+1);assert(*((uint64_t*)p)==VIAL_HID_MAGIC);}
'''
MAIN=r'''
int main(int argc,char **argv){
 (void)argc;(void)argv;

 memset(flash,255,sizeof(flash));phenom_lcd_runtime_init();uint8_t p[32],r[32];
 request(p,0,0);memcpy(r,p,32);get(p);assert(response[1]==0xd2 && response[8]==1 && response[10]==255 && response[12]==2);emit("COLD_LOCAL",r);
 phenom_lcd_runtime_task();request(p,0,1);memcpy(r,p,32);get(p);assert(response[8]==0 && response[12]==2 && le(response+28)==UINT32_MAX);emit("UNPROBED",r);
 // Historical scan transport only: production marker Auto never arms or probes.
 now=700;phenom_lcd_id_scan_arm(true,now);assert(!phenom_lcd_probe());
 assert(transactions==24 && probes==1);
 phenom_lcd_probe_snapshot_t baseline;assert(phenom_lcd_probe_snapshot(&baseline));assert(baseline.attempts==1 && baseline.first_id==0x8181b3 && baseline.result==PHENOM_LCD_PROBE_UNEXPECTED);
 now=700;phenom_lcd_runtime_task();unsigned before=gpio, saved=writes;
 request(p,0,0);p[2]=1;get(p);assert(response[1]==0xd1 && response[11]==3 && (le(response+12)&0xffffff)==0x8181b3 && le(response+18)==1 && response[26]==3);
 for(unsigned page=0;page<3;page++){
  request(p,0,page);memcpy(r,p,32);get(p);
  assert(response[1]==0xd2 && response[2]==2 && response[8]==0 && response[9]==page && response[10]==0 && response[11]==0 && response[12]==3);
  assert(response[13]==(page?8:2) && response[14]==(page==2?4:0) && response[15]==1);
  assert((le(response+16)&0xffffff)==word(4,0,page));assert((le(response+19)&0xffffff)==word(4,1,page));
  assert((le(response+22)&0xffffff)==((word(0xda,0,page)<<16)|(word(0xdb,0,page)<<8)|word(0xdc,0,page)));
  assert((le(response+25)&0xffffff)==((word(0xda,1,page)<<16)|(word(0xdb,1,page)<<8)|word(0xdc,1,page)));
  char name[32];sprintf(name,"LEFT_PAGE_%u",page);emit(name,r);
  // Publish the same real boot capture as physical-right MCU RAM, then use its actual callback.
  left=false;now=710;phenom_lcd_runtime_task();request(p,1,page);
  in_callback=true;dispatch(6,32,p,36,remote);in_callback=false;
  assert(response[12]==3);left=true;now=720;phenom_lcd_runtime_task();
  request(p,1,page);memcpy(r,p,32);get(p);assert(response[3]==1 && response[12]==1 && response[8]==0);sprintf(name,"RIGHT_PAGE_%u",page);emit(name,r);
 }
 assert(gpio==before && writes==saved);
 // Peer freshness uses an internal prepared age, never capture age or MCU epochs.
 remote[32]=0xcb;remote[33]=7;remote[34]=remote[35]=0;rpc_elapsed=10;
 request(p,1,2);get(p);assert(response[8]==2 && response[12]==0 && response[10]==255);
 remote[32]=remote[33]=0;remote[28]=0x88;remote[29]=0x13;remote[30]=remote[31]=0;
 request(p,1,2);get(p);assert(response[8]==0 && le(response+28)==5010);rpc_elapsed=0;
 remote[1]=0xd1;request(p,1,2);get(p);assert(response[8]==1);remote[1]=0xd2;
 unsigned calls=peer_calls;request(p,0,0);p[9]=1;memset(remote,0xaa,36);
 in_callback=true;dispatch(6,32,p,36,remote);in_callback=false;
 for(unsigned i=0;i<36;i++)assert(remote[i]==0);
 assert(gpio==before && writes==saved && peer_calls==calls);
 now=5000;phenom_lcd_runtime_task();now=5100;request(p,0,2);get(p);assert(response[8]==0 && le(response+28)==4400);
 now=7001;request(p,0,2);memcpy(r,p,32);get(p);assert(response[8]==2 && response[10]==255 && response[12]==2 && le(response+28)==UINT32_MAX);emit("STALE_LOCAL",r);
 connected=false;request(p,1,0);memcpy(r,p,32);get(p);assert(response[8]==1 && response[12]==0);emit("ABSENT_PEER",r);connected=true;
 // Correlation/padding strictness: actual VIA echo, no diagnostic peer call or GPIO.
 for(unsigned i=2;i<32;i++){
  request(p,1,0);if(i==2)p[i]=3;else if(i==3)p[i]=2;else if(i<8)memset(p+4,0,4);else if(i==8)p[i]=3;else p[i]=1;
  unsigned calls=peer_calls,sends=usb;raw_hid_receive(p,32);assert(usb==sends+1 && response[1]!=0xd2 && calls==peer_calls);
 }
 assert(gpio==before && writes==saved);
 // Subsequent Auto probes retain original pair/counters but never repeat the scan.
 transactions=0; // boundary treats the ordinary pair as baseline timing again
 assert(!phenom_lcd_probe());assert(transactions==2);assert(phenom_lcd_probe_snapshot(&baseline) && baseline.attempts==2);
 puts("PASS command-aware baseline/three profiles/independent registers/once-only/core RAM/real dispatcher/VIA/read-only");
}
'''

def main():
 cache=Path(os.environ['AGENT_BUILD_CACHE']);out=cache/'phenom-id-scan-v2';out.mkdir(exist_ok=True)
 src=ROOT/'keyboards/ergohaven/src'
 pre=PRE.split('bool phenom_lcd_probe_snapshot(')[0].replace('registered[7]','registered[8]')
 pre=pre.replace('static void raw_hid_send(uint8_t *data,uint8_t n) {(void)data;(void)n;}','')
 pre=pre.replace('static bool transaction_rpc_exec','static bool in_callback;static unsigned peer_calls,rpc_elapsed;static uint8_t remote[36];\nstatic bool transaction_rpc_exec')
 pre=pre.replace('sent++; if(!transport)return false;','sent++;if(id==6){assert(!split_locked && !in_callback);peer_calls++;if(!transport)return false;now+=rpc_elapsed;memcpy(out,remote,outn);memcpy((uint8_t*)out+4,(const uint8_t*)in+4,4);return true;}if(!transport)return false;')
 strip=lambda p:'\n'.join(x for x in p.read_text().splitlines() if not x.startswith('#include'))
 module=(ROOT/'tests/ergohaven/phenom_module_native.c').read_text().split('static unsigned attempts;')[0]
 sync='\n'.join(x for x in (src/'eh_split_sync.h').read_text().splitlines() if not x.startswith('#'))
 hid=(ROOT/'keyboards/ergohaven/hid.c').read_text();dispatch=hid[hid.index('void raw_hid_receive_kb('):hid.index('\nvoid hid_sync(')]
 via=(ROOT/'quantum/via.c').read_text();tail=via[via.index('    if (*((uint64_t*)data) == VIAL_HID_MAGIC) return;'):via.index('\n#if defined(VIA_QMK_BACKLIGHT_ENABLE)',via.index('// Return the same buffer'))]
 wrapper='\nvoid raw_hid_receive(uint8_t *data,uint8_t length){raw_hid_receive_kb(data,length);\n'+tail
 code=pre+HW+module+sync+strip(src/'phenom_lcd_diagnostics.c').replace('static bool diagnostic_request(',strip(src/'phenom_lcd_id_scan_transport.inc')+'\nstatic bool diagnostic_request(')+'\n'+strip(src/'phenom_lcd_runtime.c')+'\nstatic bool process_via_custom_lighting(uint8_t*p,uint8_t n){(void)p;(void)n;return false;}\n'+dispatch+wrapper+MAIN
 (out/'test.c').write_text(code)
 cmd=['gcc','-std=c11','-O2','-fstack-usage','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-Wno-misleading-indentation','-fsanitize=undefined','-fno-sanitize-recover=all','-DPHENOM_LCD_ID_SCAN_ENABLE','-I'+str(src),str(out/'test.c'),*[str(src/x) for x in ['phenom_lcd.c','phenom_module.c','phenom_module_storage.c']],'-o',str(out/'current')]
 print('COMMAND',cmd,flush=True);subprocess.run(cmd,check=True)
 result=subprocess.run([str(out/'current')],text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT);print(result.stdout,flush=True)
 (out/'execution.log').write_text(result.stdout)
 if result.returncode:raise SystemExit(result.returncode)
 cases=[]
 for line in result.stdout.splitlines():
  if line.startswith('CASE '):
   _,name,req,resp=line.split();assert len(req)==len(resp)==64;cases.append(dict(name=name,request_hex=req,response_hex=resp))
 assert len(cases)>=6
 (out/'native-c-v2-packets.json').write_text(json.dumps(dict(source='actual production C scan GPIO/core/runtime/prepared RAM/RPC/HID dispatcher/VIA tail; deterministic native boundary, not physical hardware',hardware=False,cases=cases),indent=2)+'\n')
if __name__=='__main__':main()
