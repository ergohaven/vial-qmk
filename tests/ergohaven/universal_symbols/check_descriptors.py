#!/usr/bin/env python3
import hashlib,json,pathlib,subprocess
Q=pathlib.Path(__file__).resolve().parents[3]
R=pathlib.Path(__file__).parent
new_names=['LG_EXLM','LG_LPRN','LG_RPRN','LG_MINUS','LG_PLUS','LG_ASTR','LG_EQUAL','LG_BSLS','LG_UNDS']
def expand(rel):
    return subprocess.check_output(['cpp', '-I.', '-P', rel], cwd=Q, text=True)

def digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, separators=(',', ':')).encode()).hexdigest()

def ruen_group(value):
    groups = [g for g in value['settings'] if g['name'] == 'Universal Symbols']
    assert len(groups) == 1
    all_fields = [f for g in value['settings'] for f in g['fields']]
    assert [f['qsid'] for f in groups[0]['fields']] == [100, 101, 103, 102]
    assert sum(f.get('qsid') == 103 for f in all_fields) == 1
    return groups[0]
legacy_descriptors=json.loads((R/'legacy_descriptors.json').read_text())
shared_group = None
for model in ['phenom','phenom_mini','phenom_micro']:
    rel=f'keyboards/ergohaven/{model}/keymaps/v1/vial.json'
    old=legacy_descriptors[model]; current=json.loads(expand(rel))
    legacy = old['customKeycodes'].copy()
    now = current['customKeycodes']
    if model != 'phenom_micro':
        # Main #69 already assigns the formerly reserved slot 54 to Swap Host.
        assert legacy[54]['name'] == 'EH_RSRV5'
        legacy[54] = {'name': 'EH_SWAP_MASTER', 'shortName': 'Swap\nHost', 'title': 'Swap master half (dual host)'}
    assert len(legacy)==76,(model,len(legacy))
    assert now[:76]==legacy,model+' legacy numeric/keycode drift'
    assert [x['name'] for x in now[76:]]==new_names,model+' missing appended symbols'
    assert old['layouts']==current['layouts'],model+' module/layout packing changed'
    fields=[f for g in current['settings'] for f in g['fields']]
    geometry=[f for f in fields if f.get('qsid')==103]
    assert len(geometry)==1 and len(geometry[0]['variants'])==2
    for f in [f for g in old['settings'] for f in g['fields']]:
        assert any(n.get('qsid')==f.get('qsid') and n.get('variants')==f.get('variants') for n in fields)
    group = ruen_group(current)
    if shared_group is None:
        shared_group = group
    assert group == shared_group

print('PASS Phenom/Mini/Micro: frozen 76 slots each, nine appended, geometry QSID103, unchanged layouts and legacy settings')

# Canonical JSON hashes from the pinned pre-rollout SM62/Macropad definitions
# in integration tree 5e5489d400ff4f458789d21309d870a1aeba9dff.
legacy_slots = '50ac51530ba3290500ee7222dfb3ef285414b51f0bb5e162ab723b0a32897954'
for path, legacy_rest in (
    ('sm62/keymaps/v1', '7f3173b2fbab7fb13dc898f07ec9d6e4668a16245758d24df8fb50a1676dbaa2'),
    ('macropad/keymaps/v2', '85d651bdab99ac2ddaee9b66aac3833b29e355a55db5946fcf5c6ee88bba921c'),
    ('macropad/keymaps/v2_ccw', '85d651bdab99ac2ddaee9b66aac3833b29e355a55db5946fcf5c6ee88bba921c'),
    ('macropad/keymaps/v3', 'e018933b4e12b90be82ab517a679c677f7c2491a6bfda1090220e7b322220409'),
):
    current = json.loads(expand(f'keyboards/ergohaven/{path}/vial.json'))
    keycodes = current.pop('customKeycodes')
    assert digest(keycodes[:67]) == legacy_slots, (path, 'legacy keycode slots changed')
    assert [x['name'] for x in keycodes[67:]] == new_names, (path, 'nine symbols not appended at slot 67')
    group = ruen_group(current)
    assert group == shared_group, (path, 'Universal Symbols settings differ from Phenom')
    current['settings'].remove(group)
    assert digest(current) == legacy_rest, (path, 'unrelated descriptor fields changed')
    print(f'PASS {path}: frozen 67 slots, nine appended, shared QSID menu and unchanged other fields')
