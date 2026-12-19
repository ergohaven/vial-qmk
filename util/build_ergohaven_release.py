#!/usr/bin/env python3
"""Build and stage the official Ergohaven UF2 release locally; never publish it."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from ci_ergohaven_release_scope import REQUIRED_RELEASE_TARGETS
from firmware_checkpoints import Checkpoints, checkpoint_root, tools_identity
from prepare_ergohaven_release import prepare, validate_release_version, validate_uf2

ROOT = Path(__file__).resolve().parents[1]
ARM_GCC_VERSION = '15.2.0'


def checked_output(*args):
    return subprocess.check_output(args, cwd=ROOT, text=True).strip()


def source_commit():
    commit = checked_output('git', 'rev-parse', 'HEAD')
    if checked_output('git', 'status', '--porcelain=v1', '--untracked-files=all', '--ignore-submodules=none'):
        raise ValueError('Release builds require a clean, committed checkout and clean submodules')
    # Do not let ignored hand-written files under the source tree alter the build.
    ignored = subprocess.check_output(['git', 'ls-files', '-z', '--others', '--ignored', '--exclude-standard'],
                                      cwd=ROOT, text=True)
    for path in ignored.split('\0')[:-1]:
        parts = Path(path).parts
        if ('__pycache__' in parts and path.endswith('.pyc')) or parts[0] == '.build':
            continue
        if len(parts) == 1 and Path(path).suffix in {'.uf2', '.bin', '.hex'}:
            continue
        raise ValueError('Unexpected ignored file in release checkout: ' + path)
    # The leading space means present and exactly at the gitlink, not '-', '+' or 'U'.
    submodules = subprocess.check_output(['git', 'submodule', 'status', '--recursive'], cwd=ROOT, text=True)
    if any(not line.startswith(' ') for line in submodules.splitlines()):
        raise ValueError('Initialize pinned submodules: git submodule update --init --recursive')
    return commit


def toolchain_version():
    version = checked_output('arm-none-eabi-gcc', '-dumpfullversion')
    if version != ARM_GCC_VERSION:
        raise ValueError(f'Use QMK ARM GCC {ARM_GCC_VERSION}; found {version}')
    checked_output('qmk', '--version')
    return version


def checkpoint_inputs():
    tools = ('make', 'qmk', 'python3', 'cpp', 'arm-none-eabi-gcc', 'arm-none-eabi-as',
             'arm-none-eabi-ld', 'arm-none-eabi-ar', 'arm-none-eabi-objcopy')
    # GCC's frontend and multilib location can override what PATH suggests.
    gcc = 'arm-none-eabi-gcc'
    programs = [checked_output(gcc, '-print-prog-name=' + name)
                for name in ('cc1', 'collect2', 'as', 'ld')]
    return {'tools': tools_identity((*tools, *programs), ROOT), 'qmk': checked_output('qmk', '--version'),
            'search': checked_output(gcc, '-print-search-dirs')}


def build_firmware(keyboard, keymap, build_dir, jobs):
    # Do not inherit make overrides or a personal userspace/config. SKIP_GIT
    # prevents make from updating submodules after the source preflight.
    env = {key: os.environ[key] for key in ('HOME', 'PATH', 'TMPDIR', 'TMP', 'TEMP') if key in os.environ}
    env.update(QMK_HOME=str(ROOT), XDG_CONFIG_HOME=str(build_dir), PYTHONDONTWRITEBYTECODE='1')
    subprocess.run(['make', f'-j{jobs}', f'{keyboard}:{keymap}:uf2', 'SKIP_GIT=yes',
                    'QMK_USERSPACE=', 'QMK_LINK_RESPONSE_FILE=yes', f'BUILD_DIR={build_dir}'],
                   cwd=ROOT, env=env, check=True)
    raw = build_dir / (keyboard.replace('/', '_') + '_' + keymap + '.uf2')
    if not raw.is_file() or raw.is_symlink():
        raise ValueError('Build did not produce the expected UF2: ' + raw.name)
    return raw


def release_notes(version):
    lines = (ROOT / 'keyboards/ergohaven/changelog_ru.md').read_text(encoding='utf-8').splitlines()
    entry = []
    for line in lines:
        if line.startswith('## '):
            if entry:
                break
            if line == f'## {version}':
                entry.append(line)
        elif entry:
            entry.append(line)
    return '\n'.join(entry).rstrip() + '\n' if entry else f'Release {version}\n'


def build_release(output, version, jobs, allow_patch_version=False, checkpoint_dir=None):
    validate_release_version(version, allow_patch_version)
    if jobs < 1:
        raise ValueError('--jobs must be positive')
    if os.path.lexists(output):
        raise FileExistsError('Preserve the existing output; select a new directory: ' + str(output))
    output = output.resolve()
    if output == ROOT or ROOT in output.parents:
        raise ValueError('Release output must be outside the source checkout')
    if not re.fullmatch(r'[A-Za-z0-9_./+-]+', str(output)):
        raise ValueError('Release output path must not contain spaces or shell metacharacters')
    commit = source_commit()
    compiler = toolchain_version()
    checkpoints = None
    if checkpoint_dir is not None:
        root = checkpoint_root(checkpoint_dir, ROOT, output)
        checkpoints = Checkpoints(root, {'kind': 'qmk', 'commit': commit, 'source_root': str(ROOT),
                                         'compiler': compiler, 'tools': checkpoint_inputs()})
    for check in ('ci_ergohaven_release_scope.py', 'ci_vial_verify_uid.py'):
        subprocess.run([sys.executable, '-B', 'util/' + check], cwd=ROOT, check=True)

    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.qmk-release-', dir=output.parent) as tmp:
        staged = Path(tmp) / 'release'
        build_dir = staged / 'build'
        build_dir.mkdir(parents=True)
        for keyboard, keymap in sorted(REQUIRED_RELEASE_TARGETS):
            name = keyboard.replace('/', '_') + '_' + keymap + '.uf2'
            resumed = checkpoints.load(name) if checkpoints else None
            if resumed is not None:
                print(f'Reusing {keyboard}:{keymap}', flush=True)
                (build_dir / name).write_bytes(resumed[0])
                continue
            print(f'Building {keyboard}:{keymap}', flush=True)
            raw = build_firmware(keyboard, keymap, build_dir, jobs)
            if checkpoints:
                image = raw.read_bytes()
                validate_uf2(image, name)
                if source_commit() != commit:
                    raise ValueError('Source changed during the release build')
                checkpoints.save(name, image)

        notes = release_notes(version)
        if source_commit() != commit:
            raise ValueError('Source changed during the release build')
        manifest = prepare(build_dir, staged / 'assets', version, commit, allow_patch_version)
        manifest['arm_gcc_version'] = compiler
        (staged / 'release-notes.md').write_text(notes, encoding='utf-8')
        (staged / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
        if os.path.lexists(output):
            raise FileExistsError('Release output appeared while building: ' + str(output))
        staged.rename(output)
    print(f'Staged {manifest["asset_count"]} local assets: {output / "assets"}')
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True, help='New directory outside the checkout')
    parser.add_argument('--version', required=True)
    parser.add_argument('--jobs', type=int, default=2, help='Parallel make jobs per target (default: 2)')
    parser.add_argument('--allow-patch-version', action='store_true')
    parser.add_argument('--checkpoint-dir', type=Path, help='reuse verified targets in this separate directory')
    args = parser.parse_args()
    try:
        build_release(args.output, args.version, args.jobs, args.allow_patch_version, args.checkpoint_dir)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f'Release preparation stopped: {error}\n')


if __name__ == '__main__':
    main()
