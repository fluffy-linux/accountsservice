#!/usr/bin/python3

import subprocess
import sys
import tempfile
import types
import unittest
from pathlib import Path

from unittest_inspector import list_tests


class TestUnittestInspector(unittest.TestCase):
    def test_lists_test_cases_and_inherited_methods(self):
        module = types.ModuleType('synthetic_tests')

        class BaseTest(unittest.TestCase):
            def test_base(self):
                pass

        class ChildTest(BaseTest):
            def test_child(self):
                pass

        class NotATest:
            def test_ignored(self):
                pass

        module.BaseTest = BaseTest
        module.ChildTest = ChildTest
        module.NotATest = NotATest

        tests = list_tests(module)

        self.assertEqual(
            [name for _test_class, name in tests],
            [
                'BaseTest.test_base',
                'ChildTest.test_base',
                'ChildTest.test_child',
            ],
        )
        self.assertIs(tests[0][0], BaseTest)
        self.assertIs(tests[1][0], ChildTest)

    def test_ignores_test_cases_without_methods(self):
        module = types.ModuleType('empty_tests')

        class EmptyTest(unittest.TestCase):
            pass

        module.EmptyTest = EmptyTest

        self.assertEqual(list_tests(module), [])

    def test_command_line_output(self):
        inspector = Path(__file__).with_name('unittest_inspector.py')
        source = '''
import unittest

class Zebra(unittest.TestCase):
    def test_second(self):
        pass

    def test_first(self):
        pass

class Alpha(unittest.TestCase):
    def test_only(self):
        pass
'''

        with tempfile.TemporaryDirectory() as temporary_directory:
            test_file = Path(temporary_directory) / 'test_sample.py'
            test_file.write_text(source, encoding='utf-8')
            result = subprocess.run(
                [sys.executable, inspector, test_file],
                check=False,
                capture_output=True,
                text=True,
            )

        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(
            result.stdout.splitlines(),
            [
                'Alpha.test_only',
                'Zebra.test_first',
                'Zebra.test_second',
            ],
        )


if __name__ == '__main__':
    unittest.main()
