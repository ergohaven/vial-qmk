#!/usr/bin/env python3
"""Build and validate the Phenom release-based UF2 under agent-storage."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess as sp

ROOT = Path(__file__).resolve().parents[2]
BASE = '660b210844545350ca5d9b5cdeaea53992067e6d'
TOOLCHAIN = Path.home() / 'projects/ben/.toolchains-qmk/extracted/qmk_toolchains_linuxX64/bin'


def run(model, out):
    cache = Path(os.environ['AGENT_BUILD_CACHE']).resolve()
    name = f'{model}-rev1-qmk-1.0-display-common'
    # QMK expands every object path into one shell argument; retain long
    # descriptive names only after the link, outside that argument.
    target = {'phenom_micro':'micro', 'phenom_mini':'mini', 'phenom':'full'}[model]
    build = cache / target
    build.mkdir(exist_ok=True)
    env = dict(os.environ, PATH=f'{TOOLCHAIN}:{os.environ["PATH"]}',
               LDFLAGS=f'-Wl,-Map={build / (target + ".map")},--cref', PYTHONDONTWRITEBYTECODE='1')
    cmd = ['make', '-rR', '-j6', '-f', 'builddefs/build_keyboard.mk', 'elf', 'uf2',
           'SILENT=false', 'SKIP_GIT=yes', 'QMK_BIN=qmk', f'BUILD_DIR={os.path.relpath(build, ROOT)}',
           f'KEYBOARD=ergohaven/{model}/rev1', 'KEYMAP=v1', f'TARGET={target}']
    with (out / f'{name}.log').open('x') as log:
        print(cmd, file=log, flush=True)
        status = sp.run(cmd, cwd=ROOT, env=env, stdout=log, stderr=sp.STDOUT).returncode
        print(f'exit: {status}', file=log)
    for suffix in ('elf', 'uf2', 'map'):
        p = build / f'{target}.{suffix}'
        if p.exists():
            shutil.move(p, out / f'{name}.{suffix}')
    if status:
        raise SystemExit(status)
    uf2 = out / f'{name}.uf2'
    elf = out / f'{name}.elf'
    data = uf2.read_bytes()
    if not data or len(data) % 512:
        raise ValueError('bad UF2 length')
    blocks = {}
    for i in range(len(data) // 512):
        block = data[i*512:(i+1)*512]
        a, b, flags, address, count, number, total, family = struct.unpack_from('<8I', block)
        if (a, b, flags, number, total, family) != (0x0A324655, 0x9E5D5157, 0x2000, i, len(data)//512, 0xe48bff56) or struct.unpack_from('<I', block, 508)[0] != 0x0AB16F30 or not (count == 256 and address == 0x10000000 + i*count and address+count <= 0x101FA000):
            raise ValueError(f'bad RP2040 UF2 block {i}')
        blocks[address] = block[32:32+count]
    actual = b''.join(blocks.values())
    raw = cache / 'elf-load.bin'
    sp.run(['arm-none-eabi-objcopy', '-O', 'binary', str(elf), str(raw)], env=env, check=True)
    expected = raw.read_bytes()
    if not expected or actual[:len(expected)] != expected or any(actual[len(expected):]):
        raise ValueError('UF2 differs from ELF flash image')
    symbols = {line.split()[-1]: line.split()[0] for line in sp.check_output(['arm-none-eabi-nm', str(elf)], env=env, text=True).splitlines() if line.split()}
    for sym in ('phenom_lcd_task', 'phenom_sm62_render', 'eh_screen_clock', 'encoder_quadrature_pins_available', 'phenom_lcd_runtime_task'):
        if sym not in symbols:
            raise ValueError(f'not linked: {sym}')
    if not {'phenom_lcd_marker_present', 'phenom_lcd_marker_ready'} <= symbols.keys():
        raise ValueError('missing Phenom ADC0 auto-start')
    if (symbols['__phenom_module_flash_start'], symbols['__phenom_module_flash_end']) != ('101fa000', '101fc000'):
        raise ValueError('journal linker geometry mismatch')
    sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
    changed = sp.check_output(['git', 'ls-files', '-m', '-o', '--exclude-standard', '-z'], cwd=ROOT).decode().split('\0')
    manifest = {'base': BASE, 'role': 'COMMON', 'model': model, 'payload_bytes': len(expected),
                'artifacts_sha256': {p.name: sha(p) for p in (elf, uf2, out/f'{name}.map')},
                'sources_sha256': {p: sha(ROOT/p) for p in sorted(set(filter(None, changed)))}}
    (out / f'{name}.json').write_text(json.dumps(manifest, indent=2)+'\n')
    print(name, manifest['artifacts_sha256'], flush=True)


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('model', choices=('phenom_micro', 'phenom_mini', 'phenom'))
    ap.add_argument('out', type=Path)
    args = ap.parse_args()
    if sp.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip() != BASE:
        raise SystemExit('wrong release base')
    out = args.out.resolve()
    if out.parent != ROOT.parent / 'qmk-artifacts':
        raise SystemExit('use a unique retained qmk-artifacts directory')
    out.mkdir(exist_ok=True)
    run(args.model, out)
