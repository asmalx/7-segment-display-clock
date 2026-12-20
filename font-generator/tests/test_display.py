import unittest

import numpy as np

from fontgen import display


def solid(h, w):
    return np.ones((h, w), bool)


class SegmentsTest(unittest.TestCase):
    def test_matches_the_pixel_lookup(self):
        rng = np.random.default_rng(4)
        bitmap = rng.integers(0, 2, (36, 128)).astype(bool)
        seg = display.to_segments(bitmap)
        for r in range(6):
            for c in range(32):
                v = 0
                for y in range(6):
                    for x in range(4):
                        if bitmap[r * 6 + y, c * 4 + x]:
                            v |= display.PIXEL_SEGMENT[y][x]
                self.assertEqual(seg[r, c], v)

    def test_full_cell_lights_all_segments(self):
        self.assertTrue((display.to_segments(np.ones((36, 128), bool)) == 0xFF).all())


class TextTest(unittest.TestCase):
    glyphs = {"A": solid(8, 3), "B": solid(8, 5), "x": np.zeros((8, 0), bool)}

    def test_width_like_the_firmware(self):
        self.assertEqual(display.text_width(self.glyphs, "AB", 2), 3 + 2 + 5)
        self.assertEqual(display.text_width(self.glyphs, "A A", 1), 3 + 1 + 2 + 1 + 3)  # space: height / 4
        self.assertEqual(display.text_width(self.glyphs, "x", 4), 0)  # empty glyph: width 0
        self.assertEqual(display.text_width(self.glyphs, "", 4), 0)

    def test_put_text_cuts_at_the_edges(self):
        bitmap = display.put_text(np.zeros((36, 128), bool), self.glyphs, "B", 125, 30, 0)
        self.assertEqual(bitmap.sum(), 3 * 6)
        bitmap = display.put_text(np.zeros((36, 128), bool), self.glyphs, "B", 200, 0, 0)
        self.assertEqual(bitmap.sum(), 0)

    def test_space_and_unknown_characters_advance(self):
        bitmap = display.put_text(np.zeros((36, 128), bool), self.glyphs, "A A\u00e9A", 0, 0, 1)
        cols = np.where(bitmap.any(axis=0))[0]
        # A 0..2, +1; space 2 px, +1; A 7..9, +1; unknown 2 px, +1; A 14..16
        self.assertEqual(list(cols), [0, 1, 2, 7, 8, 9, 14, 15, 16])

    def test_glyph_replaces_pixels(self):
        g = {"A": np.array([[True, False]] * 8)}
        bitmap = np.ones((36, 128), bool)
        display.put_text(bitmap, g, "A", 0, 0, 0)
        self.assertFalse(bitmap[0, 1])

    def test_spacing_shrinks_like_the_clock(self):
        g = {"0": solid(8, 27), ":": solid(8, 8)}
        # 4 x 27 + 8 = 116: spacing 4 gives 132 > 128, spacing 3 gives 128
        self.assertEqual(display.fit_spacing(g, "00:00", 4), 3)
        self.assertEqual(display.fit_spacing(g, "0", 4), 4)
        self.assertEqual(display.fit_spacing({"W": solid(8, 100)}, "WW", 4), 1)
        bitmap = display.centered_text(g, "00:00", 4)
        self.assertTrue(bitmap[:, 0].any() and bitmap[:, 127].any())  # fits exactly, nothing cut

    def test_centred_at_the_top(self):
        bitmap = display.centered_text(self.glyphs, "A", 0)
        cols = np.where(bitmap.any(axis=0))[0]
        self.assertEqual((cols[0], cols[-1]), (62, 64))
        self.assertTrue(bitmap[0].any())
        wide = display.centered_text({"W": solid(8, 100)}, "WW", 0)
        self.assertTrue(wide[:, 0].any())  # too wide: from the left


class ImageTest(unittest.TestCase):
    def test_display_image_size(self):
        image = display.render_display(np.zeros((6, 32), np.uint8), cell=(10, 20), pad=5)
        self.assertEqual(image.size, (32 * 10 + 10, 6 * 20 + 10))

    def test_lit_segments_are_bright(self):
        dark = np.asarray(display.render_display(np.zeros((6, 32), np.uint8)))
        lit = np.asarray(display.render_display(np.full((6, 32), 0xFF, np.uint8)))
        self.assertGreater(lit[..., 1].mean(), dark[..., 1].mean() + 20)

    def test_glyph_sheet_wraps_and_keeps_pixels(self):
        sheet = display.glyph_sheet([solid(5, 30)] * 10, max_width=100, scale=1)
        a = np.asarray(sheet)
        self.assertEqual(int((a[..., 0] == 255).sum()), 10 * 5 * 30)
        self.assertGreater(sheet.height, 5 * 3)
