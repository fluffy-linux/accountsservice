#!/usr/bin/python3

import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


SOURCE_SCRIPT = Path(__file__).parents[1] / 'generate-version.sh'


class GenerateVersionTests(unittest.TestCase):
    def setUp(self):
        self.temporary_directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary_directory.cleanup)
        self.root = Path(self.temporary_directory.name)
        self.git_program = shutil.which('git')

    def copy_script(self, directory):
        directory.mkdir(parents=True)
        script = directory / SOURCE_SCRIPT.name
        shutil.copy2(SOURCE_SCRIPT, script)
        return script

    def run_script(self, script):
        environment = os.environ.copy()
        environment['GIT_CEILING_DIRECTORIES'] = str(self.root)

        return subprocess.run(
            [script],
            check=False,
            capture_output=True,
            text=True,
            env=environment,
        )

    def git(self, repository, *arguments, timestamp=None):
        if self.git_program is None:
            self.skipTest('Git is required for repository version tests')

        environment = os.environ.copy()
        if timestamp is not None:
            environment['GIT_AUTHOR_DATE'] = timestamp
            environment['GIT_COMMITTER_DATE'] = timestamp

        return subprocess.run(
            [self.git_program, '-C', repository, *arguments],
            check=True,
            capture_output=True,
            text=True,
            env=environment,
        )

    def create_repository(self, name='accountsservice'):
        repository = self.root / name
        script = self.copy_script(repository)
        self.git(repository, 'init', '--quiet')
        self.git(repository, 'config', 'user.name', 'Test User')
        self.git(repository, 'config', 'user.email', 'test@example.com')
        return repository, script

    def commit(self, repository, message, timestamp):
        marker = repository / 'history'
        with marker.open('a', encoding='utf-8') as stream:
            stream.write(f'{message}\n')
        self.git(repository, 'add', 'history')
        self.git(repository, 'commit', '--quiet', '-m', message,
                 timestamp=timestamp)

    def tag(self, repository, name, timestamp):
        self.git(repository, 'tag', '-a', name, '-m', name,
                 timestamp=timestamp)

    def test_tarball_directory_name(self):
        script = self.copy_script(self.root / 'accountsservice-26.12.3')

        result = self.run_script(script)

        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.strip(), '26.12.3')

    def test_unknown_non_repository_directory(self):
        script = self.copy_script(self.root / 'source')

        result = self.run_script(script)

        self.assertEqual(result.returncode, 1)
        self.assertIn('Version unknown', result.stdout)

    def test_exact_release_tag(self):
        repository, script = self.create_repository()
        timestamp = '2026-02-02T12:00:00+00:00'
        self.commit(repository, 'release', timestamp)
        self.tag(repository, '26.06.0', timestamp)

        result = self.run_script(script)

        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.strip(), '26.06.0')

    def test_repository_without_release_tag(self):
        repository, script = self.create_repository()
        self.commit(repository, 'first', '2026-02-02T12:00:00+00:00')
        self.commit(repository, 'second', '2026-02-03T12:00:00+00:00')

        result = self.run_script(script)

        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.strip(), '26.06.2')

    def test_post_release_version_uses_commit_week(self):
        repository, script = self.create_repository()
        release_timestamp = '2026-02-02T12:00:00+00:00'
        self.commit(repository, 'release', release_timestamp)
        self.tag(repository, '26.06.0', release_timestamp)
        self.commit(repository, 'development', '2026-02-09T12:00:00+00:00')

        result = self.run_script(script)

        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.strip(), '26.07.1')

    def test_post_release_version_never_goes_backwards(self):
        repository, script = self.create_repository()
        release_timestamp = '2030-12-09T12:00:00+00:00'
        self.commit(repository, 'release', release_timestamp)
        self.tag(repository, '30.50.4', release_timestamp)
        self.commit(repository, 'first fix', '2026-02-02T12:00:00+00:00')
        self.commit(repository, 'second fix', '2026-02-03T12:00:00+00:00')

        result = self.run_script(script)

        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.strip(), '30.50.6')


if __name__ == '__main__':
    unittest.main()
