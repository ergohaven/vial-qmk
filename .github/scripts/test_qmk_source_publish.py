"""Local, exact-source publication contracts; remote writes are fixtures only."""
from contextlib import redirect_stdout

import importlib.util
import io
from pathlib import Path
import subprocess
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('qmk_source_publish', ROOT / 'util/publish_ergohaven.py')
assert spec is not None and spec.loader is not None
publish = importlib.util.module_from_spec(spec)
spec.loader.exec_module(publish)


def protection():
    return {'allow_force_pushes': {'enabled': False}, 'allow_deletions': {'enabled': False},
            'lock_branch': {'enabled': False}, 'required_signatures': {'enabled': False}}


CANDIDATE, BASE, TREE = 'c' * 40, 'b' * 40, 'a' * 40


class FixturePublisher(publish.Publisher):
    def __init__(self):
        super().__init__(Path('fixture-receipt'))
        self.production = BASE
        self.protection = protection()
        self.events = []
        self.saved = {}
        self.dirty = False
        self.head = CANDIDATE
        self.wrong_author = False

    def identity(self):
        self.events.append('identity')

    def git(self, *args):
        if args == ('branch', '--show-current'):
            return 'main'
        if args == ('rev-parse', 'HEAD'):
            return self.head
        if args == ('rev-parse', 'HEAD^{tree}'):
            return TREE
        if args[0] == 'status':
            return ' M unexpected.py' if self.dirty else ''
        if args[0] == 'log':
            return '\t'.join([CANDIDATE, publish.ACTOR, 'other@example.com' if self.wrong_author else publish.EMAIL,
                              publish.ACTOR, publish.EMAIL])
        raise AssertionError(args)

    def policy(self):
        publish.protection_checks(self.protection, [])
        return self.production, dict(self.protection)

    def ancestry(self, base, candidate):
        assert (base, candidate) == (BASE, CANDIDATE)
        self.events.append('ancestry')

    def push(self, candidate, ref):
        assert (candidate, ref) == (CANDIDATE, 'main')
        self.events.append('push:main')
        self.production = candidate

    def verify_remote_commit(self, candidate, tree):
        assert (candidate, tree) == (CANDIDATE, TREE)
        self.events.append('remote-readback')

    def save(self, name, value):
        self.saved[name] = value


class PublicationContract(unittest.TestCase):
    def test_local_policy_requires_no_remote_checks_and_retains_other_safety_gates(self):
        publish.protection_checks(protection(), [])
        mutations = []
        for setting in ('allow_force_pushes', 'allow_deletions', 'lock_branch', 'required_signatures'):
            mutations.append({**protection(), setting: {'enabled': True}})
        mutations += [
            {**protection(), 'required_status_checks': {'contexts': ['Check Vial UIDs']}},
            {**protection(), 'required_pull_request_reviews': {'required_approving_review_count': 1}},
            {**protection(), 'restrictions': {'users': [{'login': 'somebody'}]}},
        ]
        for value in mutations:
            with self.subTest(value=value), self.assertRaises(publish.PublishError):
                publish.protection_checks(value, [])
        with self.assertRaises(publish.PublishError):
            publish.protection_checks(protection(), [{'type': 'pull_request'}])

    def test_workflows_and_release_routes_are_not_replaced_by_the_local_publisher(self):
        original = subprocess.check_output([
            'git', 'show', '8bd528239a8ae1bc0747af53a6f0ba5a32f63fbc:.github/workflows/ci.yml'], cwd=ROOT)
        expected = original.replace(b'branches: [ergohaven]', b'branches: [main, ci/source-check]')
        self.assertEqual((ROOT / '.github/workflows/ci.yml').read_bytes(), expected)
        self.assertEqual(publish.PRODUCTION, 'main')
        self.assertEqual(publish.LOCAL_CHECKS, (
            ('Check Vial UIDs', ('util/ci_vial_verify_uid.py',)),
            ('Workflow and policy contracts', ('-m', 'unittest', 'discover', '-s', '.github/scripts', '-p', 'test_*.py', '-v')),
        ))

    def execute(self, mode='success'):
        fixture = FixturePublisher()
        if mode == 'wrong-author':
            fixture.wrong_author = True
        commands = []

        def run(command, **kwargs):
            commands.append(command)
            self.assertEqual(kwargs['cwd'], ROOT)
            self.assertEqual(kwargs['timeout'], 20)
            self.assertEqual(kwargs['env']['PYTHONDONTWRITEBYTECODE'], '1')
            self.assertFalse({'GH_TOKEN', 'GITHUB_TOKEN', 'GITHUB_TOKEN_DASH'} & set(kwargs['env']))
            index = len(commands)
            fixture.events.append('check:' + str(index))
            if mode == 'timeout':
                raise subprocess.TimeoutExpired(command, 20, output=b'partial output')
            if mode == 'dirty':
                fixture.dirty = True
            if mode == 'changed-head':
                fixture.head = 'd' * 40
            if mode == 'moved-main' and index == 2:
                fixture.production = 'd' * 40
            failed = (mode == 'uid-failure' and index == 1) or (mode == 'contracts-failure' and index == 2)
            return subprocess.CompletedProcess(command, 1 if failed else 0, 'real fixture output', '')

        with patch.object(publish.subprocess, 'run', side_effect=run), redirect_stdout(io.StringIO()):
            if mode == 'success':
                self.assertEqual(fixture.publish(20), CANDIDATE)
            else:
                with self.assertRaises(publish.PublishError):
                    fixture.publish(20)
        return fixture, commands

    def test_both_local_checks_precede_the_single_production_push(self):
        fixture, commands = self.execute()
        self.assertEqual([command[1:] for command in commands], [list(args) for _, args in publish.LOCAL_CHECKS])
        self.assertLess(fixture.events.index('check:2'), fixture.events.index('push:main'))
        self.assertEqual(fixture.events.count('push:main'), 1)
        self.assertEqual(fixture.production, CANDIDATE)
        self.assertTrue(fixture.saved['published.json']['protection_unchanged'])
        self.assertEqual(fixture.saved['local-checks.json']['tree'], TREE)
        self.assertEqual([check['exit_code'] for check in fixture.saved['local-checks.json']['checks']], [0, 0])

    def test_any_failed_or_timed_out_check_blocks_publication(self):
        for mode, count in [('uid-failure', 1), ('contracts-failure', 2), ('timeout', 1)]:
            with self.subTest(mode=mode):
                fixture, commands = self.execute(mode)
                self.assertEqual(len(commands), count)
                self.assertNotIn('push:main', fixture.events)
                self.assertEqual(fixture.production, BASE)
                self.assertIn('local-checks.json', fixture.saved)
                self.assertNotIn('published.json', fixture.saved)

    def test_source_or_destination_drift_blocks_publication(self):
        for mode in ('dirty', 'changed-head', 'moved-main'):
            with self.subTest(mode=mode):
                fixture, _ = self.execute(mode)
                self.assertNotIn('push:main', fixture.events)
                self.assertNotIn('published.json', fixture.saved)

    def test_incoming_author_is_checked_before_local_execution(self):
        fixture, commands = self.execute('wrong-author')
        self.assertEqual(commands, [])
        self.assertEqual(fixture.production, BASE)

    def test_already_published_source_only_reconciles_without_another_push(self):
        fixture = FixturePublisher()
        fixture.production = CANDIDATE
        self.assertEqual(fixture.publish(20), CANDIDATE)
        self.assertNotIn('push:main', fixture.events)
        self.assertFalse(fixture.saved['published.json']['checks_executed'])

    def test_effective_git_identity_cannot_override_the_repository_identity(self):
        fixture = publish.Publisher(Path('fixture-receipt'))

        def git(*args):
            if args == ('config', 'user.name'):
                return publish.ACTOR
            if args == ('config', 'user.email'):
                return publish.EMAIL
            if args[0] == 'var':
                return publish.ACTOR + ' <' + publish.EMAIL + '> 123 +0000'
            if args[0] == 'remote':
                return publish.REMOTE
            raise AssertionError(args)

        with patch.dict(publish.os.environ, {'GH_TOKEN': 'fixture-token'}), \
             patch.object(fixture, 'api', return_value={'login': publish.ACTOR}), \
             patch.object(fixture, 'git', side_effect=git):
            fixture.identity()
            with patch.object(fixture, 'git', side_effect=lambda *args: 'Wrong <wrong@example.com> 123 +0000' if args[0] == 'var' else git(*args)):
                with self.assertRaises(publish.PublishError):
                    fixture.identity()

    def test_push_ref_is_not_a_staging_branch_tag_or_release(self):
        fixture = publish.Publisher(Path('fixture-receipt'))
        for ref in ('ci/source-check', 'v0.4', 'other'):
            with self.subTest(ref=ref), self.assertRaises(publish.PublishError):
                fixture.push(CANDIDATE, ref)


if __name__ == '__main__':
    unittest.main()
