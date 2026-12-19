"""Exercise the local release path without cross-compiling the whole matrix."""
import hashlib
import json
from pathlib import Path
import runpy
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

ROOT = Path(__file__).resolve().parents[2]
# Independent expected inventory: changes require an explicit release decision.
FILES = {
    'ergohaven_macropad_rev2_v2.uf2': '1.0_macropad_v2.uf2',
    'ergohaven_macropad_rev3_v3.uf2': '1.0_macropad_v3.uf2',
    'ergohaven_phenom_rev1_v1.uf2': '1.0_phenom_v1.uf2',
    'ergohaven_phenom_micro_rev1_v1.uf2': '1.0_phenom_micro_v1.uf2',
    'ergohaven_phenom_mini_rev1_v1.uf2': '1.0_phenom_mini_v1.uf2',
    'ergohaven_sm62_v1.uf2': '1.0_sm62_v1.uf2',
}
SHA = 'a' * 40


def uf2(marker):
    return (struct.pack('<8I', 0x0A324655, 0x9E5D5157, 0x2000, 0x10000000,
                        256, 0, 1, 0xE48BFF56)
            + bytes([marker]) * 476 + struct.pack('<I', 0x0AB16F30))


class LocalPackager(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.inputs = self.root / 'input'
        self.inputs.mkdir()
        self.assets = self.root / 'assets'
        self.manifest = self.root / 'manifest.json'
        for index, name in enumerate(FILES):
            (self.inputs / name).write_bytes(uf2(index))

    def package(self):
        return subprocess.run([sys.executable, '-B', 'util/prepare_ergohaven_release.py',
                               '--input', str(self.inputs), '--output', str(self.assets),
                               '--version', '1.0', '--source-commit', SHA,
                               '--manifest', str(self.manifest)], cwd=ROOT, capture_output=True, text=True)

    def test_public_inventory_checksums_and_exact_input_bytes(self):
        result = self.package()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual({p.name for p in self.assets.iterdir()}, {*FILES.values(), 'SHA256SUMS.txt'})
        expected = {}
        for raw, public in FILES.items():
            data = (self.inputs / raw).read_bytes()
            self.assertEqual((self.assets / public).read_bytes(), data)
            expected[public] = hashlib.sha256(data).hexdigest()
        checksums = self.assets / 'SHA256SUMS.txt'
        self.assertEqual(checksums.read_text(), ''.join(f'{expected[name]}  {name}\n' for name in sorted(expected)))
        expected[checksums.name] = hashlib.sha256(checksums.read_bytes()).hexdigest()
        manifest = json.loads(self.manifest.read_text())
        self.assertEqual(manifest['firmware_source_commit'], SHA)
        self.assertEqual((manifest['firmware_count'], manifest['asset_count']), (6, 7))
        self.assertEqual({row['name']: row['sha256'] for row in manifest['assets']}, expected)
        result = self.package()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('Preserve the existing manifest', result.stderr)

    def test_invalid_firmware_does_not_create_release_output(self):
        path = self.inputs / next(iter(FILES))
        for kind in ('corrupt', 'missing', 'extra', 'duplicate'):
            with self.subTest(kind=kind):
                if kind == 'corrupt':
                    path.write_bytes(b'bad')
                elif kind == 'missing':
                    path.unlink()
                elif kind == 'extra':
                    path.write_bytes(uf2(0))
                    (self.inputs / 'unexpected.uf2').write_bytes(uf2(0))
                else:
                    (self.inputs / 'unexpected.uf2').unlink()
                    (self.inputs / 'nested').mkdir()
                    (self.inputs / 'nested' / path.name).write_bytes(uf2(0))
                result = self.package()
                self.assertNotEqual(result.returncode, 0)
                self.assertFalse(self.assets.exists())
                self.assertFalse(self.manifest.exists())


class LocalRelease(unittest.TestCase):
    def load_builder(self):
        with patch.object(sys, 'path', [str(ROOT / 'util'), *sys.path]):
            return runpy.run_path(str(ROOT / 'util/build_ergohaven_release.py'))

    def test_checkpoint_resumes_failed_target_and_reuses_for_new_output(self):
        build = self.load_builder()['build_release']
        attempted = []
        tool = ['compiler-A']

        def compile_one(keyboard, keymap, build_dir, jobs):
            name = keyboard.replace('/', '_') + '_' + keymap + '.uf2'
            attempted.append(name)
            if len(attempted) == 2:
                raise subprocess.CalledProcessError(2, ['make'])
            raw = build_dir / name
            raw.write_bytes(uf2(1))
            return raw

        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            output, checkpoints = root / 'release', root / 'checkpoints'
            with patch.dict(build.__globals__, source_commit=lambda: SHA,
                            toolchain_version=lambda: '15.2.0', build_firmware=compile_one,
                            checkpoint_inputs=lambda: {'tool': tool[0]}):
                with self.assertRaises(subprocess.CalledProcessError):
                    build(output, '1.0', 2, checkpoint_dir=checkpoints)
                self.assertFalse(output.exists())
                first, failed = attempted
                build(output, '1.0', 2, checkpoint_dir=checkpoints)
                self.assertEqual(attempted.count(first), 1)
                self.assertEqual(attempted.count(failed), 2)
                self.assertEqual(len(attempted), len(FILES) + 1)
                build(root / 'copy', '1.0', 2, checkpoint_dir=checkpoints)
                self.assertEqual(len(attempted), len(FILES) + 1)
                for name in FILES.values():
                    self.assertEqual((output / 'assets' / name).read_bytes(),
                                     (root / 'copy' / 'assets' / name).read_bytes())
                entry = next(checkpoints.rglob(first + '.checkpoint'))
                entry.write_bytes(entry.read_bytes()[:-1] + b'\0')
                build(root / 'repaired', '1.0', 2, checkpoint_dir=checkpoints)
                self.assertEqual(attempted[-1], first)
                self.assertEqual(len(attempted), len(FILES) + 2)
                tool[0] = 'compiler-B'
                build(root / 'changed', '1.0', 2, checkpoint_dir=checkpoints)
                self.assertCountEqual(attempted[-len(FILES):], FILES.keys())
                self.assertEqual(len(attempted), 2 * len(FILES) + 2)

                retry = root / 'retry-package'
                with patch.dict(build.__globals__, prepare=Mock(side_effect=OSError('staging failed'))):
                    with self.assertRaisesRegex(OSError, 'staging failed'):
                        build(retry, '1.0', 2, checkpoint_dir=checkpoints)
                self.assertFalse(retry.exists())
                build(retry, '1.0', 2, checkpoint_dir=checkpoints)
                self.assertEqual(len(attempted), 2 * len(FILES) + 2)

    def test_source_preflight_handles_git_nul_terminated_ignored_files(self):
        source = self.load_builder()['source_commit']
        with patch('subprocess.check_output', side_effect=[SHA, '', 'util/__pycache__/example.pyc\0', '']):
            self.assertEqual(source(), SHA)
        with patch('subprocess.check_output', side_effect=[SHA, '', 'keyboards/example.c\0']), \
                self.assertRaisesRegex(ValueError, 'Unexpected ignored file'):
            source()

    def test_release_build_drives_full_matrix_and_stages_without_network(self):
        build = self.load_builder()['build_release']
        built = []

        def compile_one(keyboard, keymap, build_dir, jobs):
            raw = build_dir / (keyboard.replace('/', '_') + '_' + keymap + '.uf2')
            self.assertEqual(jobs, 2)
            self.assertIn(raw.name, FILES)
            raw.write_bytes(uf2(len(built)))
            built.append(raw.name)
            return raw

        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / 'release'
            with patch.dict(build.__globals__, source_commit=lambda: SHA,
                            toolchain_version=lambda: '15.2.0', build_firmware=compile_one):
                build(output, '1.0', 2)
                with self.assertRaises(FileExistsError):
                    build(output, '1.0', 2)
            self.assertEqual(len(built), 6)
            self.assertEqual(set(built), set(FILES))
            self.assertEqual({p.name for p in (output / 'assets').iterdir()}, {*FILES.values(), 'SHA256SUMS.txt'})
            manifest = json.loads((output / 'manifest.json').read_text())
            self.assertEqual(manifest['firmware_source_commit'], SHA)
            self.assertEqual(manifest['arm_gcc_version'], '15.2.0')
            self.assertTrue((output / 'release-notes.md').read_text().startswith('## 1.0\n'))

    def test_source_change_after_compilation_cannot_stage_assets(self):
        build = self.load_builder()['build_release']

        def compile_one(keyboard, keymap, build_dir, jobs):
            raw = build_dir / (keyboard.replace('/', '_') + '_' + keymap + '.uf2')
            raw.write_bytes(uf2(0))
            return raw

        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / 'release'
            with patch.dict(build.__globals__, source_commit=Mock(side_effect=[SHA, 'b' * 40]),
                            toolchain_version=lambda: '15.2.0', build_firmware=compile_one):
                with self.assertRaisesRegex(ValueError, 'Source changed'):
                    build(output, '1.0', 2)
            self.assertFalse((output / 'assets').exists())

    def test_refuses_dangling_output_symlink_without_creating_target(self):
        build = self.load_builder()['build_release']
        with tempfile.TemporaryDirectory() as tmp:
            link, target = Path(tmp) / 'release', Path(tmp) / 'missing'
            link.symlink_to(target, target_is_directory=True)
            with self.assertRaises(FileExistsError):
                build(link, '1.0', 2)
            self.assertFalse(target.exists())

    def test_compiler_failure_leaves_no_release_assets(self):
        build = self.load_builder()['build_release']
        fail = Mock(side_effect=subprocess.CalledProcessError(2, ['make']))
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / 'release'
            with patch.dict(build.__globals__, source_commit=lambda: SHA,
                            toolchain_version=lambda: '15.2.0', build_firmware=fail):
                with self.assertRaises(subprocess.CalledProcessError):
                    build(output, '1.0', 2)
            self.assertFalse((output / 'assets').exists())
            self.assertFalse((output / 'manifest.json').exists())
