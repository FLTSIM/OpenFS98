#!/usr/bin/env python3
"""Exercise the verdict checker's failure paths without touching live runners."""

import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


class VerdictGateTests(unittest.TestCase):
    def setUp(self):
        self.tools = Path(self.enterContext(tempfile.TemporaryDirectory()))
        source = Path(__file__).resolve().parent
        for filename in ('check_break_verdicts.py', 'break_verdict.py'):
            shutil.copyfile(source / filename, self.tools / filename)
        (self.tools / 'break_verdict_manifest.py').write_text(
            "E = [('example', 'example_breaks.py', [('fn:lane', {})], {'delegate': 'delegate.py'})]\n"
        )
        self.runner = self.tools / 'example_breaks.py'
        self.runner.write_text('import delegate\n')
        self.delegate = self.tools / 'delegate.py'
        self.delegate.write_text("import break_verdict as bv\ndef verdict():\n    return bv.lane('host')\n")

    def assert_gate_failure(self, diagnostic):
        result = subprocess.run(
            [sys.executable, '-B', str(self.tools / 'check_break_verdicts.py')],
            cwd=self.tools, capture_output=True, text=True,
        )
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertEqual(result.stderr, '')
        self.assertEqual(result.stdout.splitlines(), [f'FAIL {diagnostic}', '1 FAILURES'])

    def test_unlisted_runner(self):
        (self.tools / 'zz_breaks.py').write_text('')
        (self.tools / 'samples_breaks.py').mkdir()
        self.assert_gate_failure('zz_breaks.py: not covered by the fixture manifest')

    def test_missing_manifest_file(self):
        self.runner.unlink()
        self.assert_gate_failure('example_breaks.py: manifest row names a file that is missing from the tree')

    def test_missing_delegate(self):
        self.delegate.unlink()
        self.assert_gate_failure('example: example_breaks.py is missing its verdict delegate delegate.py')

    def test_runner_without_a_top_level_absolute_delegate_import(self):
        for source in ('pass', 'if False:\n    import delegate',
                       'from .delegate import verdict', 'import delegate.child'):
            with self.subTest(source=source):
                self.runner.write_text(source + '\n')
                self.assert_gate_failure('example: example_breaks.py does not import its verdict delegate delegate.py')


if __name__ == '__main__':
    unittest.main()
