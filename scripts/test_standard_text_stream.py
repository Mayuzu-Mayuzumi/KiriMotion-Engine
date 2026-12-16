#!/usr/bin/env python3
"""Source-transform regression checks; not an engine runtime test."""
import importlib.util
import pathlib
import subprocess
import sys
import tempfile
import unittest

SCRIPT = pathlib.Path(__file__).resolve().with_name("fix_standard_text_stream.py")
spec = importlib.util.spec_from_file_location("fix_text", SCRIPT)
fix = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fix)
ROOT = pathlib.Path(sys.argv.pop(1)).resolve()
TARGET = ROOT / "cpp/core/base/TextStream.cpp"

class TransformTests(unittest.TestCase):
    def setUp(self):
        self.original = TARGET.read_text(encoding="utf-8")

    def test_pinned_source(self):
        result = fix.transform(self.original)
        self.assertLess(result.index('encoding = "UTF-32LE"'), result.index('encoding = "UTF-16LE"'))
        self.assertIn("size = raw.size();", result)
        self.assertIn("if(raw.size() % 2 != 0)", result)
        self.assertIn("if(raw.size() % 4 != 0)", result)
        self.assertIn("raw[i + (be ? j : 3 - j)]", result)
        self.assertIn("cp > 0x10ffff", result)
        self.assertIn("size && size < remain ? size : remain", result)

    def test_strict_encoding_fallback(self):
        result = fix.transform(self.original)
        self.assertNotIn('encoding = "ASCII";', result[result.index('if(encoding == "SHIFT_JIS")'):result.index('return encoding;')])
        start = result.index("if(bomSize == 0 &&")
        end = result.index("if(encoding.empty())", start)
        section = result[start:end]
        utf8 = section.index('strict("UTF-8")')
        cp932 = section.index('strict("CP932")')
        self.assertLess(utf8, cp932)
        self.assertIn('encoding == "WINDOWS-1252"', section)
        self.assertIn('iconv_open("UTF-16LE", charset)', section)
        self.assertIn('left != 0', section)
        self.assertIn('iconv_close(cd)', section)
        self.assertNotIn('boost::locale::conv::conversion_error', result)
        self.assertIn("encoding, boost::locale::conv::stop", result)

    def test_drift_rejected(self):
        for old, _ in fix.REPLACEMENTS:
            with self.subTest(anchor=old[:50]):
                with self.assertRaises(ValueError):
                    fix.transform(self.original.replace(old, "", 1))

    def test_check_is_read_only_and_apply_matches(self):
        with tempfile.TemporaryDirectory() as temp:
            root = pathlib.Path(temp)
            target = root / "cpp/core/base/TextStream.cpp"
            target.parent.mkdir(parents=True)
            target.write_text(self.original, encoding="utf-8")
            before = target.read_bytes()
            subprocess.run([sys.executable, str(SCRIPT), str(root), "--check"], check=True)
            self.assertEqual(before, target.read_bytes())
            subprocess.run([sys.executable, str(SCRIPT), str(root)], check=True)
            self.assertEqual(fix.transform(self.original), target.read_text(encoding="utf-8"))
            self.assertNotEqual(before, target.read_bytes())

    def test_duplicate_anchor_rejected(self):
        with self.assertRaises(ValueError):
            fix.transform(self.original + fix.REPLACEMENTS[0][0])

if __name__ == "__main__":
    unittest.main(verbosity=2)
