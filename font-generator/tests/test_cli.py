import contextlib
import io
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from PIL import Image

from fontgen import cli, encode, glyphs
from tests.helpers import font_path


def run(*args):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        code = cli.main([font_path(), *args])
    return code, out.getvalue()


class CliTest(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)

    def path(self, name):
        return os.path.join(self.dir.name, name)

    def test_writes_a_valid_font_file(self):
        code, out = run("--name", "5", "--out", self.path("font5.cpp"))
        self.assertEqual(code, 0)
        self.assertIn("bytes of flash", out)
        self.assertIn("A new font: add to", out)  # font 5 is not in fonts.h
        g = encode.glyphs_from_cpp(open(self.path("font5.cpp")).read(), "5", 33)
        self.assertEqual(len(g), len(glyphs.CHARS))

    def test_auto_size_cuts_nothing_and_fixed_size_warns(self):
        _, out = run("--dry-run")
        self.assertNotIn("cut at the top", out)
        _, out = run("--dry-run", "--size", "80")
        self.assertIn("cut at the top or bottom", out)

    def test_only_and_previews(self):
        with mock.patch.object(cli, "FONTS_DIR", Path(self.dir.name)):
            code, out = run("--dry-run", "--only", "0123456789:", "--preview", self.path("p.png"),
                            "--sheet", self.path("s.png"), "--sample", "12:34:56:78", "--threshold", "250")
        self.assertEqual(code, 0)
        self.assertFalse(os.path.exists(self.path("font3.cpp")))  # the default output, here
        self.assertEqual(Image.open(self.path("p.png")).size[0], 32 * 30 + 28)
        self.assertTrue(os.path.exists(self.path("s.png")))
        self.assertIn("px wide, the display 128 px", out)

    def test_empty_glyph_warning(self):
        _, out = run("--dry-run", "--threshold", "255")
        self.assertIn("no pixels at this threshold", out)

    def test_known_font_gets_no_fonts_h_hint(self):
        _, out = run("--name", "1", "--out", self.path("font1.cpp"))
        self.assertNotIn("A new font", out)

    def test_existing_font_keeps_its_height(self):
        err = io.StringIO()
        with contextlib.redirect_stderr(err):
            code, _ = run("--name", "1", "--height", "30", "--out", self.path("font1.cpp"))
        self.assertEqual(code, 2)
        self.assertIn("use --height 33", err.getvalue())
        self.assertFalse(os.path.exists(self.path("font1.cpp")))
        self.assertIsNone(cli.height_error("9", 20))  # a new font: any height

    def test_bad_arguments(self):
        for args in (["--height", "7"], ["--height", "37"], ["--threshold", "300"], ["--size", "big"],
                     ["--name", "my font"]):
            with self.subTest(args=args), contextlib.redirect_stderr(io.StringIO()):
                with self.assertRaises(SystemExit):
                    cli.parse_args([font_path(), *args])

    def test_fonts_h_lines(self):
        self.assertIn("static const uint8_t FONT4_HEIGHT = 20;", cli.fonts_h_lines("4", 20))


class MainPyTest(unittest.TestCase):
    def test_main_py_with_arguments_is_the_command_line(self):
        folder = Path(__file__).resolve().parents[1]
        result = subprocess.run([sys.executable, "main.py", font_path(), "--dry-run", "--only", "0"],
                                cwd=folder, capture_output=True, text=True, timeout=120)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("bytes of flash", result.stdout)
