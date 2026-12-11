#!/usr/bin/env python3
import json,pathlib,re,subprocess
Q=pathlib.Path(__file__).resolve().parents[3]
R=pathlib.Path(__file__).parent
new_names=['LG_EXLM','LG_LPRN','LG_RPRN','LG_MINUS','LG_PLUS','LG_ASTR','LG_EQUAL','LG_BSLS','LG_UNDS']
def expand(rel):
    s=(Q/rel).read_text()
    return re.sub(r'#include "([^"]+)"',lambda m:expand(m[1]),s)
legacy_descriptors=json.loads((R/'legacy_descriptors.json').read_text())
freeze={}
for model in ['phenom','phenom_mini','phenom_micro']:
    rel=f'keyboards/ergohaven/{model}/keymaps/v1/vial.json'
    old=legacy_descriptors[model]; current=json.loads(expand(rel))
    legacy=old['customKeycodes']; now=current['customKeycodes']
    freeze[model]= {str(0x7e00+i):x['name'] for i,x in enumerate(legacy)}
    assert len(legacy)==76,(model,len(legacy))
    assert now[:76]==legacy,model+' legacy numeric/keycode drift'
    assert [x['name'] for x in now[76:]]==new_names,model+' missing appended symbols'
    assert old['layouts']==current['layouts'],model+' module/layout packing changed'
    fields=[f for g in current['settings'] for f in g['fields']]
    geometry=[f for f in fields if f.get('qsid')==103]
    assert len(geometry)==1 and len(geometry[0]['variants'])==2
    for f in [f for g in old['settings'] for f in g['fields']]:
        assert any(n.get('qsid')==f.get('qsid') and n.get('variants')==f.get('variants') for n in fields)

print('PASS Phenom/Mini/Micro: frozen 76 slots each, nine appended, geometry QSID103, unchanged layouts and legacy settings')
