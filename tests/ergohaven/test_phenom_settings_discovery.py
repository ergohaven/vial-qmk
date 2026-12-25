#!/usr/bin/env python3
"""Compile the production query and preprocessed registry; model host cursor only."""
from pathlib import Path
import os
import subprocess
import hashlib
import json

ROOT=Path(__file__).resolve().parents[2]
BASE='a0088df58645870cc4dcd85bbd1d667141ccc847'
OUT=Path(os.environ['AGENT_BUILD_CACHE'])/'phenom-discovery'

def array(text, marker):
    start=text.index(marker)
    return text[start:text.index('\n};',start)+3]

quantum=(ROOT/'quantum/qmk_settings.c').read_text()
query=quantum[quantum.index('void qmk_settings_query('):quantum.index('\nstatic const qmk_settings_proto_t *find_setting')]
core=array(quantum,'static const qmk_settings_proto_t protos[]')
registry_path='keyboards/ergohaven/src/eh_settings.c'
old=subprocess.check_output(['git','show',BASE+':'+registry_path],cwd=ROOT,text=True)
current=(ROOT/registry_path).read_text()
legacy=array(old,'qmk_settings_proto_t kb_protos[')
active=array(current,'qmk_settings_proto_t kb_protos[').replace('kb_protos[KB_SETTINGS_NPROTOS]','kb_protos[]')
# Only Phenom's active registry feature flags. Callback bodies are irrelevant
# to enumeration; retain every actual entry/order and the actual query loop.
header='''#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define PROGMEM
#define KB_SETTINGS
#define EH_KEYBOARD_SPLIT_POINTING_V2
#define DYNAMIC_KEYMAP_LAYER_COUNT 16
#define EH_SPLIT_POINTING_INVERT_AXES
#define POINTING_DEVICE_AUTO_MOUSE_ENABLE
#define MOUSEKEY_ENABLE
#define PHENOM_LCD_ENABLE
#define KB_SETTINGS_NPROTOS (sizeof(kb_protos)/sizeof(*kb_protos))
#define DECLARE_SETTING(id, ...) {id}
#define DECLARE_STATIC_SETTING(id, ...) {id}
#define DECLARE_STATIC_SETTING_NOTIFY(id, ...) {id}
#define DECLARE_STATIC_BITSETTING(id, ...) {id}
#define pgm_read_word(p) (*(p))
typedef struct { uint16_t qsid; } qmk_settings_proto_t;
'''
# Infer exact active legacy universe through C preprocessor, not copied IDs.
legacy=legacy.replace('kb_protos[KB_SETTINGS_NPROTOS]','legacy[]')
main='''
int main(void) {
    uint8_t seen[65536]={0}; uint16_t cursor=0; int ended=0;
    for(unsigned page=0;page<1024;page++) {
        uint16_t reply[16]; qmk_settings_query(cursor,reply,sizeof(reply));
        uint16_t next=cursor;
        for(unsigned i=0;i<16;i++) {
            if(reply[i]>next) next=reply[i];
            if(reply[i]!=65535) seen[reply[i]]=1;
        }
        if(next==65535) {ended=1;break;}
        if(next==cursor) {fprintf(stderr,"cursor stalled\\n");return 2;}
        cursor=next;
    }
    if(!ended) return 3;
    unsigned missing=0;
    for(size_t i=0;i<sizeof(legacy)/sizeof(*legacy);i++)
        if(!seen[legacy[i].qsid]) {fprintf(stderr,"missing legacy QSID %u\\n",legacy[i].qsid);missing++;}
    for(unsigned i=442;i<448;i++) if(!seen[i]) {fprintf(stderr,"missing LCD QSID %u\\n",i);missing++;}
    for(unsigned i=450;i<470;i++) {
        bool retired = i==451 || i==452 || i==456 || i==457 || i==466 || i==467;
        if(seen[i] == retired) {fprintf(stderr,"incorrect display QSID %u\\n",i);missing++;}
    }
    if(!seen[470] || !seen[471]) {fprintf(stderr,"missing volatile brightness capabilities\\n");missing++;}
    if(seen[440] || seen[441]) { fprintf(stderr,"unexpected experimental selector\\n"); return 1; }
    if(missing) return 1;
    printf("PASS: all %zu legacy keyboard QSIDs plus 20 Phenom module/display IDs and 2 volatile capabilities discovered through production paginated query\\n",sizeof(legacy)/sizeof(*legacy));
    return 0;
}
'''
OUT.mkdir(exist_ok=True)
descriptor_path='keyboards/ergohaven/src/json/settings_phenom_display.inc'
groups=json.loads('['+(ROOT/descriptor_path).read_text()+']')
fields={f['qsid']:f for group in groups for f in group['fields']}
assert len(fields)==sum(len(group['fields']) for group in groups)==14
assert set(fields)==set(range(450,470))-{451,452,456,457,466,467}
assert [qsid for qsid, field in sorted(fields.items()) if field.get('width')==2]==[462,463]
assert fields[450]['variants']==fields[455]['variants']==['Clock','Player','Layout']
for model in ('phenom','phenom_mini','phenom_micro'):
    vial=(ROOT/f'keyboards/ergohaven/{model}/keymaps/v1/vial.json').read_text()
    assert vial.count(f'#include "{descriptor_path}"')==1
source=header+core+'\n'+legacy+'\n'+active+'\n'+query+'\n'+main
(OUT/'discovery.c').write_text(source)
subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror',str(OUT/'discovery.c'),'-o',str(OUT/'current')],check=True)
p=subprocess.run([str(OUT/'current')],text=True,capture_output=True)
print(p.stdout+p.stderr,end='')
result={'exit':p.returncode,'stdout':p.stdout,'stderr':p.stderr,'registry_sha256':hashlib.sha256(current.encode()).hexdigest(),'query_source_sha256':hashlib.sha256(quantum.encode()).hexdigest(),'scope':'actual production C query and preprocessed registry; host max-cursor algorithm modeled, no HID'}
(OUT/'result.json').write_text(json.dumps(result,indent=2))
raise SystemExit(p.returncode)
