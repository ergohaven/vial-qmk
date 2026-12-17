"""Guard QMK CI trigger scope and execute the actual required-check gate."""
from pathlib import Path
import os
import re
import subprocess
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]


class QMKCIContract(unittest.TestCase):
    def test_only_manual_host_checks_remain(self):
        workflows = ROOT / '.github/workflows'
        self.assertEqual({p.name for p in workflows.iterdir()}, {'ci.yml', 'phenom-settings.yml'})
        for path in workflows.iterdir():
            with self.subTest(path=path.name):
                text = path.read_text()
                events = re.search(r'^on:\n((?: +[^\n]*\n)+)', text, re.M)
                if events is None:
                    self.fail(f'Missing workflow events in {path.name}')
                self.assertEqual(events[1], '  workflow_dispatch:\n')
                self.assertNotIn('contents: write', text)

    def test_uid_validator_follows_shared_config_without_losing_duplicate_checks(self):
        validator = ROOT / 'util/ci_vial_verify_uid.py'
        uid = '#define VIAL_KEYBOARD_UID {0xBB, 0x17, 0xF0, 0x5B, 0x02, 0x80, 0x1D, 0x1D}\n'
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            shared = base / 'keyboards/first/keymaps/common_config.h'
            keymap = shared.parent / 'v1'
            keymap.mkdir(parents=True)
            (keymap / 'vial.json').write_text('{}')
            (keymap / 'config.h').write_text('#include "../common_config.h"\n')
            shared.write_text(uid)

            def run():
                return subprocess.run(['python3', str(validator)], cwd=base,
                                      capture_output=True, text=True)

            result = run()
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('first uses UID 1d1d80025bf017bb', result.stdout)
            second = base / 'keyboards/second/keymaps/v1'
            second.mkdir(parents=True)
            (second / 'vial.json').write_text('{}')
            (second / 'config.h').write_text(uid)
            result = run()
            self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
            self.assertIn('duplicated:', result.stdout)
            # Cycles terminate; a UID outside keyboards cannot mask a missing UID.
            shared.write_text('#include "v1/config.h"\n#include "../../../outside.h"\n')
            (base / 'outside.h').write_text(uid)
            result = run()
            self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
            self.assertIn('first does not define a VIAL_KEYBOARD_UID', result.stdout)

    def test_unknown_matrix_arguments_are_rejected(self):
        result = subprocess.run(['python3', 'util/ci_ergohaven_release_scope.py', '--unknown'],
                                cwd=ROOT, capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)

    def test_manual_check_gate_fails_closed(self):
        text = (ROOT / '.github/workflows/ci.yml').read_text()
        self.assertIn('name: Check Vial UIDs', text)
        gate = text.split('\n  required:', 1)[1]
        self.assertIn('name: Ergohaven required checks', gate)
        self.assertIn('if: ${{ always() }}', gate)
        self.assertIn('needs: check-uid', gate)
        self.assertIn('CHECKS_RESULT: ${{ needs.check-uid.result }}', gate)
        command = next(line.strip().removeprefix('run: ') for line in gate.splitlines()
                       if line.strip().startswith('run: '))
        for value in ('success', 'failure', 'cancelled', 'skipped', ''):
            result = subprocess.run(['bash', '-c', command],
                                    env={**os.environ, 'CHECKS_RESULT': value},
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode == 0, value == 'success')

    def test_product_keyboard_namespace_rejects_foreign_sources_and_missing_product(self):
        namespace = __import__('runpy').run_path(str(ROOT / 'util/ci_ergohaven_release_scope.py'))
        verify = namespace['verify_keyboard_namespace']
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            product = root / 'ergohaven'
            with patch.dict(verify.__globals__, KEYBOARDS_ROOT=root, ERGOHAVEN_ROOT=product):
                with self.assertRaisesRegex(ValueError, 'only ergohaven'):
                    verify()
                product.mkdir()
                verify()
                foreign = root / 'foreign'
                foreign.mkdir()
                with self.assertRaisesRegex(ValueError, 'foreign'):
                    verify()
                foreign.rmdir()
                foreign.write_text('Foreign files are forbidden too')
                with self.assertRaisesRegex(ValueError, 'foreign'):
                    verify()

if __name__ == '__main__':
    unittest.main()
