import unittest

import numpy as np

from fontgen import encode, glyphs


def reference_encode(bitmap):
    """The firmware formula (bitmap-font.cpp): pixel i + j * height is bit p % 8 of byte p // 8."""
    h, w = bitmap.shape
    out = [0] * ((h * w + 7) // 8)
    for j in range(w):
        for i in range(h):
            p = i + j * h
            if bitmap[i, j]:
                out[p // 8] |= 1 << (p % 8)
    return out


def glyph_set(height=9):
    rng = np.random.default_rng(2)
    return [rng.integers(0, 2, (height, 1 + i % 5)).astype(bool) for i in range(len(glyphs.CHARS))]


class GlyphEncodingTest(unittest.TestCase):
    def test_matches_the_firmware_bit_order(self):
        rng = np.random.default_rng(1)
        for h in (8, 9, 33):
            for w in (0, 1, 2, 7):
                b = rng.integers(0, 2, (h, w)).astype(bool)
                self.assertEqual(encode.encode_glyph(b), reference_encode(b), (h, w))

    def test_round_trip_and_firmware_width(self):
        rng = np.random.default_rng(3)
        for h in (8, 9, 33):
            for w in (1, 2, 7, 30):
                b = rng.integers(0, 2, (h, w)).astype(bool)
                data = encode.encode_glyph(b)
                self.assertEqual(len(data), (h * w + 7) // 8)
                self.assertEqual(len(data) * 8 // h, w)  # Font::getSymbolWidth
                self.assertTrue((encode.decode_glyph(data, h) == b).all())


class CppTest(unittest.TestCase):
    def test_file_round_trip(self):
        bitmaps = glyph_set()
        text = encode.generate_cpp("7", bitmaps, 9, "test font")
        self.assertIn('#include "fonts.h"', text)
        self.assertIn("// test font", text)
        self.assertIn("const uint16_t fontBitmap7Size = sizeof(fontBitmap7);", text)
        back = encode.glyphs_from_cpp(text, "7", 9)
        for c, b in zip(glyphs.CHARS, bitmaps):
            self.assertTrue((back[c] == b).all(), c)
        data, offsets = encode.parse_cpp(text, "7")
        self.assertEqual(len(offsets), len(glyphs.CHARS) + 1)
        self.assertEqual(offsets[-1], len(data))

    def test_empty_glyph_has_no_bytes_and_no_stray_comma(self):
        bitmaps = glyph_set()
        bitmaps[1] = np.zeros((9, 0), bool)  # '"'
        text = encode.generate_cpp("1", bitmaps, 9)
        line = next(l for l in text.splitlines() if "'\"'" in l and "pixels" in l)
        self.assertTrue(line.lstrip().startswith("//"), line)
        _, offsets = encode.parse_cpp(text, "1")
        self.assertEqual(offsets[1], offsets[2])

    def test_real_firmware_fonts_parse(self):
        from pathlib import Path
        fonts = Path(__file__).resolve().parents[2] / "firmware" / "lib" / "fonts"
        for name in ("1", "2"):
            data, offsets = encode.parse_cpp((fonts / f"font{name}.cpp").read_text(), name)
            for k, c in enumerate(glyphs.CHARS):
                stored = data[offsets[k]:offsets[k + 1]]
                # decoded and encoded again: the same bytes as the firmware file
                self.assertEqual(encode.encode_glyph(encode.decode_glyph(stored, 33)), stored, (name, c))
            g = encode.glyphs_from_cpp((fonts / f"font{name}.cpp").read_text(), name, 33)
            self.assertEqual(len(g), 94)
            if name == "1":
                self.assertEqual(g["0"].shape[1], 27)  # as RealFonts in test_font.cpp

    def test_errors(self):
        with self.assertRaises(ValueError):
            encode.generate_cpp("1", glyph_set(7), 7)  # height below 8
        with self.assertRaises(ValueError):
            encode.generate_cpp("1", glyph_set()[:-1], 9)  # a glyph missing
        bad = glyph_set()
        bad[5] = np.ones((10, 2), bool)
        with self.assertRaises(ValueError):
            encode.generate_cpp("1", bad, 9)  # wrong height
        huge = [np.ones((36, 200), bool)] * len(glyphs.CHARS)  # 94 * 900 bytes
        with self.assertRaises(ValueError):
            encode.generate_cpp("1", huge, 36)
        with self.assertRaises(ValueError):
            encode.parse_cpp("nothing", "1")
