#!/usr/bin/env python3
"""Production master status -> bounded split view -> local/peer renderer validity."""
import os,subprocess,tempfile,unittest
from pathlib import Path
from test_phenom_lcd_wire import ROOT,PRE
MAIN=r'''
int main(void){
 memset(flash,255,sizeof(flash));phenom_lcd_runtime_init();owned=true;
 host_time=true;hid_input=(hid_data_t){.hours=13,.minutes=21,.day=16,.month=12,.year=2026,.date_valid=true};
 input_lang=1;keymap_config.swap_lctl_lgui=true;input_mods=0x21;input_oneshot=0x84;input_leds=7;input_caps=true;
 phenom_lcd_runtime_task();
 assert(status_calls && shown_valid && shown_lang==1 && shown_mac && shown_mods==0xa5 && shown_leds==7 && shown_cw && "actual master status must reach renderer");
 assert(shown_clock.hours==13 && shown_clock.day==16);
 unsigned syncs=sent;now+=600;phenom_lcd_runtime_task();assert(sent>syncs && "unchanged status heartbeat keeps peer fresh");
 master=false;host_time=false;input_lang=0;input_mods=0;input_oneshot=0;input_leds=0;input_caps=false;keymap_config.swap_lctl_lgui=false;
 now+=100;phenom_lcd_runtime_task();
 assert(shown_valid && shown_lang==1 && shown_mac && shown_mods==0xa5 && shown_leds==7 && shown_cw && "slave must use actual received master snapshot, never local metadata");
 assert(shown_clock.hours==13 && shown_clock.minutes==21);
 now+=2100;phenom_lcd_runtime_task();assert(!shown_valid && "connected but stale peer snapshot must be unavailable");
 connected=false;phenom_lcd_runtime_task();assert(!shown_valid);
 connected=true;phenom_lcd_runtime_task();assert(!shown_valid);
 master=true;now+=600;phenom_lcd_runtime_task();assert(shown_valid && !shown_lang && !shown_mac && !shown_mods && !shown_leds && !shown_cw);
 host_layout=false;phenom_lcd_runtime_task();assert(shown_valid && shown_lang==255 && shown_clock.hours==255);
 unsigned before=renders; flash[0]=0;phenom_module_init();
 phenom_lcd_runtime_task();assert(renders==before+1 && "owned LCD must render without a readable settings journal");
 puts("PASS master/peer status including mods+oneshot, opposite USB role, heartbeat, stale/disconnect invalidation");
}
'''
class Runtime(unittest.TestCase):
 def test_actual_master_peer(self):
  src=ROOT/'keyboards/ergohaven/src'
  module=(ROOT/'tests/ergohaven/phenom_module_native.c').read_text().split('static unsigned attempts;')[0]
  eh='\n'.join(l for l in (src/'eh_split_sync.h').read_text().splitlines() if not l.startswith('#'))
  glue='\n'.join(l for f in ('phenom_lcd_diagnostics.c','phenom_lcd_runtime.c') for l in (src/f).read_text().splitlines() if not l.startswith('#include'))
  pre=PRE.replace('assert(t==now && b==50 && timeout==10 && !r && l==3 && !strcmp(name,"Work") && m==master && c==connected && activity==now-7); renders++;','(void)t;(void)b;(void)timeout;(void)r;(void)l;(void)name;(void)m;(void)c;(void)activity;renders++;')
  with tempfile.TemporaryDirectory() as d:
   p=Path(d);(p/'test.c').write_text(pre+module+eh+glue+MAIN)
   subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-Wno-misleading-indentation','-I'+str(src),str(p/'test.c'),str(src/'phenom_module.c'),str(src/'phenom_module_storage.c'),'-o',str(p/'test')],check=True)
   subprocess.run([str(p/'test')],check=True)
if __name__=='__main__':unittest.main()
