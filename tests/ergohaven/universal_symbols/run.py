#!/usr/bin/env python3
"""Execute the production RuEn owner; simulate only QMK HID/time/EEPROM boundaries."""
import os, pathlib, subprocess, sys, hashlib, json
Q = pathlib.Path(__file__).resolve().parents[3]
R = pathlib.Path(__file__).parent
# The caller owns this disposable output directory (use a managed cache locally).
B = pathlib.Path(os.environ['RUEN_BUILD_DIR']).resolve()
if B == Q or Q in B.parents or B in Q.parents:
    raise SystemExit('RUEN_BUILD_DIR must be outside the source checkout and its ancestors')
B.mkdir(parents=True, exist_ok=True)
source = (Q/'keyboards/ergohaven/src/eh_ruen.c').read_text()
header = (Q/'keyboards/ergohaven/src/eh_ruen.h').read_text()
stub = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "quantum/keycodes.h"
#include "keyboards/ergohaven/config.h"
#define static_assert _Static_assert
#define S(k) ((k)|0x200)
#define LSFT(k) S(k)
#define KC_LCBR S(KC_LBRC)
#define KC_RCBR S(KC_RBRC)
#define KC_LT S(KC_COMM)
#define KC_GT S(KC_DOT)
#define KC_TILD S(KC_GRV)
#define KC_AT S(KC_2)
#define KC_HASH S(KC_3)
#define KC_DLR S(KC_4)
#define KC_CIRC S(KC_6)
#define KC_AMPR S(KC_7)
#define KC_PIPE S(KC_BSLS)
#define KC_COLON S(KC_SCLN)
#define KC_DQUO S(KC_QUOT)
#define KC_QUES S(KC_SLSH)
#define KC_EXLM S(KC_1)
#define KC_LPRN S(KC_9)
#define KC_RPRN S(KC_0)
#define KC_PLUS S(KC_EQL)
#define KC_ASTR S(KC_8)
#define KC_UNDS S(KC_MINS)
#define LAYER_PREV (QK_KB+6)
#define MOD_BIT(k) (1u<<((k)-KC_LCTL))
#define MOD_MASK_SHIFT 0x22

#define dprintf(...) ((void)0)
typedef struct {struct {bool pressed;} event;} keyrecord_t;
typedef struct {bool layout_changed; uint8_t layout;} hid_data_t;
static hid_data_t hid;
static struct {bool swap_lctl_lgui;} keymap_config;
static uint8_t mods,weak,oneshot;
static uint32_t now,ee,uee=0xffffffff;
static unsigned kb_writes;
static bool kb_writable=true;
static uint16_t last_tap;
static uint8_t tap_mods;
static unsigned taps,macro_id=255;
uint8_t get_mods(void){return mods;}
uint8_t get_weak_mods(void){return weak;}
uint8_t get_oneshot_mods(void){return oneshot;}
void set_mods(uint8_t v){mods=v;}
void set_weak_mods(uint8_t v){weak=v;}
void set_oneshot_mods(uint8_t v){oneshot=v;}
void clear_mods(void){mods=0;}
void clear_weak_mods(void){weak=0;}
void clear_oneshot_mods(void){oneshot=0;}
void del_mods(uint8_t v){mods &= ~v;}
void add_mods(uint8_t v){mods |= v;}
void add_weak_mods(uint8_t v){weak |= v;}
void send_keyboard_report(void){}
void register_code(uint8_t k){mods|=MOD_BIT(k);}
void unregister_code(uint8_t k){mods&=~MOD_BIT(k);}
void tap_code(uint8_t k){last_tap=k;tap_mods=mods|weak|oneshot;++taps;}
void tap_code16(uint16_t k){last_tap=k;tap_mods=mods|weak|oneshot;++taps;}
void wait_ms(unsigned t){now+=t;}
uint32_t timer_read32(void){return now;}
uint16_t timer_read(void){return now;}
uint32_t timer_elapsed32(uint32_t t){return now-t;}
uint16_t timer_elapsed(uint16_t t){return now-t;}
unsigned get_tapping_term(uint16_t k,keyrecord_t*r){return 200;}
unsigned eeconfig_update_kb_datablock(const void*p,unsigned o,unsigned s){assert(o==0&&s==4);++kb_writes;if(kb_writable)memcpy(&ee,p,s);return s;}
unsigned eeconfig_read_kb_datablock(void*p,unsigned o,unsigned s){assert(o==0&&s==4);memcpy(p,&ee,s);return s;}
uint32_t eeconfig_read_user(void){return uee;}
void eeconfig_update_user(uint32_t v){uee=v;}
void dynamic_keymap_macro_send(unsigned v){macro_id=v;}
void caps_word_off(void){}
void caps_word_on(void){}
bool is_caps_word_on(void){return false;}
#ifdef SPLIT_KEYBOARD
#include "quantum/split_common/transaction_id_define.h"
static bool master=true, connected=true, sync_ok=true;
static unsigned sync_calls;
static uint32_t sync_payload;
static void (*geometry_receiver)(uint8_t,const void*,uint8_t,void*);
bool is_keyboard_master(void){return master;}
bool is_transport_connected(void){return connected;}
void transaction_register_rpc(unsigned id,void (*cb)(uint8_t,const void*,uint8_t,void*)){assert(id==RPC_RUEN_GEOMETRY);geometry_receiver=cb;}
void eh_sync_settings_ack(uint8_t n,void*p){if(n==1)*(uint8_t*)p=1;}
bool eh_sync_settings(unsigned id,unsigned n,const void*p){assert(id==RPC_RUEN_GEOMETRY&&n==4);++sync_calls;memcpy(&sync_payload,p,n);return sync_ok;}
#endif
hid_data_t*get_hid_data(void){return &hid;}
'''
# Includes alone are replaced; all functions, enum values and state are production.
import re
h=re.sub(r'^#(?:pragma|include).*$', '', header, flags=re.M)
s=re.sub(r'^#\s*include.*$', '', source, flags=re.M)
test=(R/os.environ.get('RUEN_ACCEPTANCE','ruen_acceptance.c')).read_text()
settings = (Q/'keyboards/ergohaven/src/eh_settings.c').read_text()
entries = re.findall(r'DECLARE_SETTING\((10[013]), (ruen_\w+), (ruen_\w+)\)',settings)
assert {entry[0] for entry in entries} == {'100', '101', '103'}, entries
assert len(re.findall(r'^static int ruen_.*?^}',settings,re.M|re.S)) == 6
# Use the same feature gate as the current production registration.
gate = re.search(r'^#ifdef (\w+)\nstatic int ruen_geometry_get', settings, re.M)[1]
funcs = '\n'.join(f'#ifdef {gate}\n{f}\n#endif' if f.startswith('static int ruen_geometry') else f
                  for f in re.findall(r'^static int ruen_.*?^}', settings, re.M|re.S))
# Function pointer prototype uses the real struct type in production functions.
proto = 'typedef struct qmk_settings_proto qmk_settings_proto_t; struct qmk_settings_proto {unsigned qsid; int (*get)(const qmk_settings_proto_t*,void*,size_t); int (*set)(const qmk_settings_proto_t*,const void*,size_t);};\n'
table = '\nstatic const qmk_settings_proto_t protos[]={\n'+''.join(
    (f'#ifdef {gate}\n' if e[0] == '103' else '') + '{'+','.join(e)+'},\n' +
    ('#endif\n' if e[0] == '103' else '') for e in entries)+'};\n'
dispatch = '''static int setting_set(unsigned id, uint8_t value, size_t size) {for(unsigned i=0;i<sizeof(protos)/sizeof(protos[0]);++i) if(protos[i].qsid==id)return protos[i].set(&protos[i],&value,size);return -1;}
static int setting_get(unsigned id, uint8_t *value, size_t size) {for(unsigned i=0;i<sizeof(protos)/sizeof(protos[0]);++i) if(protos[i].qsid==id)return protos[i].get(&protos[i],value,size);return -1;}
'''
formatter = (Q/'keyboards/ergohaven/src/display/eh_keycode_str.c').read_text()
ruen_labels = formatter[formatter.index('        case LG_TOGGLE:'):formatter.index('\nconst char *mods_to_str(')]
display = '\nstatic bool ruen_label(char *buf, uint16_t keycode) {\n    switch (keycode) {\n' + ruen_labels
(B/'current.c').write_text(stub+h+s+proto+funcs+table+dispatch+display+test)
board = os.environ.get('RUEN_BOARD','KEYBOARD_ergohaven_phenom_rev1')
flags = ['-D'+board]
split_configs = {
    'KEYBOARD_ergohaven_phenom_rev1': 'phenom/rev1',
    'KEYBOARD_ergohaven_phenom_mini_rev1': 'phenom_mini/rev1',
    'KEYBOARD_ergohaven_phenom_micro_rev1': 'phenom_micro/rev1',
    'KEYBOARD_ergohaven_sm62': 'sm62',
}
if board in split_configs:
    flags += ['-DSPLIT_KEYBOARD', '-include', str(Q/f'keyboards/ergohaven/{split_configs[board]}/config.h')]
cmd=['gcc','-std=gnu11','-I'+str(Q),'-I'+str(Q/'quantum'),*flags,str(B/'current.c'),'-o',str(B/'current')]
print('source_sha256',hashlib.sha256(source.encode()).hexdigest(),flush=True)
print('compile',cmd,flush=True)
r=subprocess.run(cmd)
if r.returncode: sys.exit(r.returncode)
r=subprocess.run([str(B/'current')]+sys.argv[1:]);sys.exit(r.returncode)
