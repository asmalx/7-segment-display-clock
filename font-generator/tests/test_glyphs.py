import unittest

import numpy as np
from PIL import Image, ImageDraw

from fontgen import glyphs
from tests.helpers import font_path


def font(size=40):
    return glyphs.load_font(font_path(), size)


def ink_extent(char, size):
    """Reference: draw on a large canvas, first to last pixel with ink."""
    im = Image.new("L", (6 * size, 6 * size), 0)
    ImageDraw.Draw(im).text((2 * size, 2 * size), char, font=font(size), fill=255)
    a = np.array(im) > 0
    cols, rows = np.where(a.any(0))[0], np.where(a.any(1))[0]
    return cols[-1] - cols[0] + 1, rows[-1] - rows[0] + 1


class MeasureTest(unittest.TestCase):
    def test_extent_includes_gaps(self):
        # '"' and '=' have gaps; counting only columns with ink cut them
        for size in (20, 33, 60):
            for c in '"=:i%':
                ww, hh, _, _ = glyphs.measure(font(size), c)
                self.assertEqual((ww, hh), ink_extent(c, size), f"{c!r} size {size}")

    def test_large_size_is_not_clipped(self):
        ww, hh, _, _ = glyphs.measure(font(200), "W")
        self.assertEqual((ww, hh), ink_extent("W", 200))

    def test_space_has_no_ink(self):
        self.assertEqual(glyphs.measure(font(), " "), (0, 0, 0, 0))


class RenderTest(unittest.TestCase):
    def test_glyph_keeps_all_ink(self):
        for c in '"W%':
            bmp = glyphs.render_gray(font(30), c, 40) > 0
            ww, _ = ink_extent(c, 30)
            self.assertEqual(bmp.shape, (40, ww))
            self.assertTrue(bmp[:, 0].any() and bmp[:, -1].any(), f"{c!r} first or last column empty")

    def test_vertical_placement(self):
        f = font(20)
        rows = lambda c: np.where(glyphs.render(f, c, 33).any(axis=1))[0]
        self.assertEqual(rows(".")[-1], 32)  # bottom
        self.assertEqual(rows("'")[0], 0)    # top
        r = rows("O")                        # centred
        self.assertLessEqual(abs(r[0] - (32 - r[-1])), 1)

    def test_threshold(self):
        f = font(30)
        bold = glyphs.render(f, "A", 33, 10).sum()
        thin = glyphs.render(f, "A", 33, 240).sum()
        self.assertGreater(bold, thin)

    def test_render_font_has_every_char_and_only_leaves_others_empty(self):
        bitmaps = glyphs.render_font(font(20), 33, only="0:")
        self.assertEqual(len(bitmaps), len(glyphs.CHARS))
        for c, b in zip(glyphs.CHARS, bitmaps):
            self.assertEqual(b.shape[0], 33)
            self.assertEqual(b.shape[1] > 0, c in "0:", c)

    def test_chars_are_the_firmware_range(self):
        self.assertEqual(glyphs.CHARS[0], "!")
        self.assertEqual(glyphs.CHARS[-1], "~")
        self.assertEqual(len(glyphs.CHARS), 94)


class FitTest(unittest.TestCase):
    def test_fit_size_is_the_largest_without_cut(self):
        size = glyphs.fit_size(font_path(), glyphs.CHARS, 33)
        self.assertEqual(glyphs.cut_glyphs(font(size), glyphs.CHARS, 33), [])
        self.assertNotEqual(glyphs.cut_glyphs(font(size + 1), glyphs.CHARS, 33), [])

    def test_digits_only_fit_a_larger_size(self):
        all_chars = glyphs.fit_size(font_path(), glyphs.CHARS, 33)
        digits = glyphs.fit_size(font_path(), "0123456789:", 33)
        self.assertGreater(digits, all_chars)

    def test_too_small_height(self):
        with self.assertRaises(ValueError):
            glyphs.fit_size(font_path(), "W", 2, low=20)
