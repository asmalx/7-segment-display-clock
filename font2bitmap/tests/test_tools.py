"""Tests for the font tools. Run: python -m unittest discover -s font2bitmap/tests"""
import os
import sys
import unittest

import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))

import codegen  # noqa: E402
import encoding  # noqa: E402
import font_transform as ft  # noqa: E402


def font(size=40):
    return ImageFont.load_default(size=size)


def ink_extent(char, size):
    """Reference: draw on a large canvas and take first..last pixel with ink."""
    im = Image.new("L", (6 * size, 6 * size), 0)
    ImageDraw.Draw(im).text((2 * size, 2 * size), char, font=font(size), fill=255)
    a = np.array(im) > 0
    cols, rows = np.where(a.any(0))[0], np.where(a.any(1))[0]
    return cols[-1] - cols[0] + 1, rows[-1] - rows[0] + 1


class MeasureTest(unittest.TestCase):
    def test_extent_includes_gaps(self):
        # '"' and '=' have gaps between strokes; the old code counted only
        # columns/rows with ink and cut the glyph
        for size in (20, 33, 60):
            for c in '"=:i%':
                ww, hh, _, _ = ft.measure_char(font(size), c)
                self.assertEqual((ww, hh), ink_extent(c, size), f"{c!r} size {size}")

    def test_large_size_is_not_clipped(self):
        ww, hh, _, _ = ft.measure_char(font(200), "W")
        self.assertEqual((ww, hh), ink_extent("W", 200))

    def test_space_has_no_ink(self):
        self.assertEqual(ft.measure_char(font(), " "), (0, 0, 0, 0))

    def test_rendered_glyph_keeps_all_ink(self):
        for c in '"W%':
            bmp = ft.render_char_with_font(c, font(30), 0, 40) > 0  # any ink, like the measurement
            ww, hh = ink_extent(c, 30)
            self.assertEqual(bmp.shape[1], ww)
            self.assertTrue(bmp[:, 0].any() and bmp[:, -1].any(), f"{c!r} first/last column empty")


class PackTest(unittest.TestCase):
    def test_wrap_keeps_every_glyph(self):
        bitmaps = [np.ones((5, 30), bool) for _ in range(10)]
        M = ft.pack_bitmaps(bitmaps, 100)
        self.assertEqual(int((M[:, :, 0] > 0).sum()), 10 * 5 * 30)

    def test_empty_glyph_does_not_produce_nan(self):
        M = ft.pack_bitmaps([np.zeros((5, 4), bool), np.ones((5, 4), bool)], 50)
        self.assertFalse(np.isnan(M).any())


class EncodingTest(unittest.TestCase):
    def test_round_trip_with_padding(self):
        rng = np.random.default_rng(1)
        for h in (8, 9, 33):
            for w in (1, 2, 7):
                b = rng.integers(0, 2, (h, w))
                e = encoding.toVerticalEncodedBitmap(b)
                self.assertEqual(len(e), (h * w + 7) // 8)
                self.assertTrue((e.bitmap() == b).all())
                self.assertEqual(len(e) * 8 // h, w)  # firmware width formula

    def test_codegen_format(self):
        bitmaps = [np.ones((9, 2)), np.ones((9, 3))]
        data, offsets = codegen.generate_C_code(["!", '"'], bitmaps, name="7")
        self.assertIn("const uint8_t fontBitmap7[] PROGMEM", data)
        self.assertIn("const uint16_t fontOffsets7[] PROGMEM", offsets)
        values = [int(l.split(",")[0].split("//")[0]) for l in offsets.splitlines()[2:-1]]
        self.assertEqual(values, [0, 3, 7])

    def test_codegen_empty_glyph(self):
        # an empty glyph has no bytes: its line must not start with a comma
        bitmaps = [np.ones((9, 2)), np.zeros((9, 0)), np.ones((9, 1))]
        data, offsets = codegen.generate_C_code(["!", '"', "#"], bitmaps)
        rows = data.splitlines()[2:-1]
        self.assertTrue(rows[1].lstrip().startswith("//"), rows[1])
        values = [int(t, 0) for r in rows for t in r.split("//")[0].split(",") if t.strip()]
        self.assertEqual(len(values), 3 + 0 + 2)

    def test_codegen_font_file(self):
        text = codegen.generate_font_file(["!"], [np.ones((9, 2))], name="3")
        self.assertIn('#include "fonts.h"', text)
        self.assertIn("const uint16_t fontBitmap3Size = sizeof(fontBitmap3);", text)


if __name__ == "__main__":
    unittest.main()
