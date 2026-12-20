"""Renders the characters of a font as bitmaps of a fixed height.

A glyph bitmap is a 2D numpy array of bool: rows = height, columns = the
width of the ink. Most characters are centred vertically; ". , _" sit on
the bottom and ' " ^ ` : ;' on the top, so they keep their place in a line.
"""
from PIL import Image, ImageDraw, ImageFont
import numpy as np

# The characters of a font file, in firmware order (Font::FIRST_CHAR..LAST_CHAR).
CHARS = "".join(chr(c) for c in range(ord("!"), ord("~") + 1))

BOTTOM_CHARS = ".,_"
TOP_CHARS = "\"'^`:;"


def load_font(path: str, size: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(path, size)


def measure(font, char: str) -> tuple[int, int, int, int]:
    """Ink box of `char`: (width, height, left, top).

    Width and height are from the first to the last pixel with ink (gaps
    inside, as in '"' or '=', count). left and top are relative to the
    drawing position. (0, 0, 0, 0) for a character without ink.
    """
    size = int(getattr(font, "size", 64))
    margin = 2 * size + 8  # room for glyphs that reach left of or above the origin
    image = Image.new("L", (4 * size + 16, 4 * size + 16), color=0)
    ImageDraw.Draw(image).text((margin, margin), char, font=font, fill=255)

    ink = np.array(image) > 0
    cols = np.where(ink.any(axis=0))[0]
    rows = np.where(ink.any(axis=1))[0]
    if len(cols) == 0:
        return (0, 0, 0, 0)
    return (int(cols[-1] - cols[0] + 1), int(rows[-1] - rows[0] + 1),
            int(cols[0] - margin), int(rows[0] - margin))


def render_gray(font, char: str, height: int) -> np.ndarray:
    """Ink of `char` as 0..255 (255 = full ink), `height` rows, ink width."""
    width, ink_height, left, top = measure(font, char)
    image = Image.new("L", (width, height), color=255)
    if char in BOTTOM_CHARS:
        y = height - ink_height
    elif char in TOP_CHARS:
        y = 0
    else:
        y = (height - ink_height) / 2
    ImageDraw.Draw(image).text((-left, y - top), char, font=font, fill=0)
    return 255.0 - np.array(image)


def render(font, char: str, height: int, threshold: int = 128) -> np.ndarray:
    """Glyph bitmap: a pixel is on where the ink is above `threshold` (0..255)."""
    return render_gray(font, char, height) > threshold


def cut_glyphs(font, chars: str, height: int) -> list[str]:
    """The characters whose ink is taller than `height` (they are cut)."""
    return [c for c in chars if measure(font, c)[1] > height]


def fit_size(path: str, chars: str, height: int, low: int = 4, high: int = 400) -> int:
    """The largest font size at which no character of `chars` is cut."""
    if cut_glyphs(load_font(path, low), chars, height):
        raise ValueError(f"even size {low} is taller than {height} pixels")
    while low < high:
        mid = (low + high + 1) // 2
        if cut_glyphs(load_font(path, mid), chars, height):
            high = mid - 1
        else:
            low = mid
    return low


def render_font(font, height: int, threshold: int = 128, only: str | None = None) -> list[np.ndarray]:
    """Bitmaps for all CHARS. Characters not in `only` get an empty glyph
    (no bytes in flash; the firmware draws nothing for them)."""
    return [render(font, c, height, threshold) if only is None or c in only
            else np.zeros((height, 0), dtype=bool)
            for c in CHARS]
