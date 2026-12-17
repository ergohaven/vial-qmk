#!/usr/bin/env python3
"""Build and stage the official Ergohaven UF2 release locally; never publish it."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys

from ci_ergohaven_release_scope import REQUIRED_RELEASE_TARGETS
from prepare_ergohaven_release import prepare, validate_release_version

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


def build_release(output, version, jobs, allow_patch_version=False):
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
    for check in ('ci_ergohaven_release_scope.py', 'ci_vial_verify_uid.py'):
        subprocess.run([sys.executable, '-B', 'util/' + check], cwd=ROOT, check=True)

    output.mkdir(parents=True, exist_ok=False)
    build_dir = output / 'build'
    build_dir.mkdir()
    for keyboard, keymap in sorted(REQUIRED_RELEASE_TARGETS):
        print(f'Building {keyboard}:{keymap}', flush=True)
        build_firmware(keyboard, keymap, build_dir, jobs)
    notes = release_notes(version)
    if source_commit() != commit:
        raise ValueError('Source changed during the release build')

    manifest = prepare(build_dir, output / 'assets', version, commit, allow_patch_version)
    manifest['arm_gcc_version'] = compiler
    (output / 'release-notes.md').write_text(notes, encoding='utf-8')
    (output / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    print(f'Staged {manifest["asset_count"]} local assets: {output / "assets"}')
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True, help='New directory outside the checkout')
    parser.add_argument('--version', required=True)
    parser.add_argument('--jobs', type=int, default=2, help='Parallel make jobs per target (default: 2)')
    parser.add_argument('--allow-patch-version', action='store_true')
    args = parser.parse_args()
    try:
        build_release(args.output, args.version, args.jobs, args.allow_patch_version)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f'Release preparation stopped: {error}\n')


if __name__ == '__main__':
    main()
