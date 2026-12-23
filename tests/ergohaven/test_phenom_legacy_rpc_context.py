#!/usr/bin/env python3
"""Compile the real Micro legacy settings receivers against modeled storage/lock."""
import os
import subprocess
import tempfile
from pathlib import Path

src=(Path(__file__).resolve().parents[2]/'keyboards/ergohaven/phenom_micro/rev1/pointing.c').read_text()
marker='/* Legacy split settings mailbox'; start=src.index(marker) if marker in src else src.index('static void phenom_sync_config_rpc(')
body=src[start:src.index('void keyboard_post_init_user(void)',start)]
pre=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef struct { uint8_t bytes[40]; } kb_settings_split_pointing_t;
typedef struct { uint8_t bytes[24]; } kb_settings_led_colors_t;
static bool held, phenom_applied_devices_valid=true;
static unsigned applies[3];
static uint32_t raw;
static kb_settings_split_pointing_t dev;
static kb_settings_led_colors_t led;
static void (*during_write)(void);
static void split_shared_memory_lock(void){assert(!held);held=true;}
static void split_shared_memory_unlock(void){assert(held);held=false;}
static void apply(unsigned i){assert(!held && "legacy setting applied while UART owns mutex"); ++applies[i]; if(during_write){void(*f)(void)=during_write;during_write=NULL;f();}}
static uint32_t phenom_upgrade_raw(uint32_t v){return v|0x80000000u;}
static uint32_t via_get_layout_options(void){assert(!held && "EEPROM read while UART owns mutex");return raw;}
static void via_set_layout_options(uint32_t v){apply(0);raw=v;}
static void via_set_layout_options_kb(uint32_t v){apply(0);raw=v;}
static void set_split_pointing_settings(kb_settings_split_pointing_t v){apply(1);dev=v;}
static void set_settings_led_colors(kb_settings_led_colors_t v){apply(2);led=v;}
static void eh_sync_settings_ack(uint8_t n,void *out){assert(held);if(n==1 && out)*(uint8_t*)out=0x5a;}
'''
main=r'''
typedef void (*rpc)(uint8_t,const void*,uint8_t,void*);
static unsigned send(rpc fn, unsigned n, const void *value) {
 uint8_t ack=0;split_shared_memory_lock();fn(n,value,1,&ack);split_shared_memory_unlock();return ack;
}
static void turn(void) {
#ifdef HAS_TASK
 phenom_legacy_sync_task();
#endif
}
static uint32_t newer=17;
static void supersede(void) {
 assert(!send(phenom_sync_config_rpc,sizeof(newer),&newer));
 assert(!send(phenom_sync_config_rpc,sizeof(newer),&newer));
}
int main(void) {
 uint32_t v=3; kb_settings_split_pointing_t d={{2}}; kb_settings_led_colors_t l={{5}};
 assert(!send(phenom_sync_config_rpc,sizeof(v),&v));
 assert(!send(phenom_sync_split_pointing_settings_rpc,sizeof(d),&d));
 assert(!send(phenom_sync_led_colors_rpc,sizeof(l),&l));
 assert(!send(phenom_sync_led_colors_rpc,sizeof(l)-1,&l));
 assert(!applies[0] && !applies[1] && !applies[2]);
 during_write=supersede;turn();
 assert(applies[0]==1 && raw==phenom_upgrade_raw(v));
 assert(!send(phenom_sync_config_rpc,sizeof(newer),&newer));
 turn();turn();
 assert(applies[1]==1 && applies[2]==1 && applies[0]==1);
 assert(dev.bytes[0]==2 && led.bytes[0]==5 && !phenom_applied_devices_valid);
 assert(send(phenom_sync_split_pointing_settings_rpc,sizeof(d),&d)==0x5a);
 assert(send(phenom_sync_led_colors_rpc,sizeof(l),&l)==0x5a);
 turn();
 assert(applies[0]==2 && raw==phenom_upgrade_raw(newer));
 assert(send(phenom_sync_config_rpc,sizeof(newer),&newer)==0x5a);
 turn();assert(applies[0]==2 && applies[1]==1 && applies[2]==1);
 puts("PASS 3 production RPCs: no settings in UART context; deferred apply, exact ACK, superseded request retained, one apply per turn");
}
'''
with tempfile.TemporaryDirectory(dir=os.environ['TMPDIR']) as d:
    c=Path(d)/'context.c'; exe=Path(d)/'context'; c.write_text(pre+body+main)
    cmd=['gcc','-std=c11','-Wall','-Werror','-fsanitize=undefined',str(c),'-o',str(exe)]
    if marker in src: cmd.insert(1,'-DHAS_TASK')
    subprocess.run(cmd,check=True)
    subprocess.run([str(exe)],check=True)
