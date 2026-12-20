"""Preview images: the glyph sheet, and text as it looks on the clock.

The display preview follows the firmware: text -> 128 x 36 pixel bitmap
(SegmentDisplayDriver::putText) -> one segment byte per digit
(valueForPixelLookup) -> 6 x 32 seven-segment digits.
"""
from PIL import Image, ImageDraw
import numpy as np

# firmware/lib/display/display-geometry.h
DIGIT_COLS, DIGIT_ROWS = 32, 6
PIXEL_COLS, PIXEL_ROWS = 4, 6  # virtual pixels per digit
WIDTH, HEIGHT = DIGIT_COLS * PIXEL_COLS, DIGIT_ROWS * PIXEL_ROWS  # 128 x 36

# firmware/lib/display/segment-display.h: valueForPixelLookup[row][col]
PIXEL_SEGMENT = [
    [0, 64, 0, 0],
    [2, 0, 32, 0],
    [0, 1, 0, 0],
    [4, 0, 16, 0],
    [0, 8, 128, 0],
    [0, 0, 0, 0],
]
SEGMENT_BIT = {"a": 64, "b": 32, "c": 16, "d": 8, "e": 4, "f": 2, "g": 1, "dp": 128}

BACKGROUND, SEGMENT_OFF, SEGMENT_ON = (8, 12, 10), (22, 40, 30), (70, 255, 140)


def text_width(glyphs: dict, text: str, spacing: int) -> int:
    """SegmentDisplayDriver::textWidth: no spacing after the last glyph."""
    widths = [glyphs[c].shape[1] if c in glyphs else space_width(glyphs) for c in text]
    return sum(widths) + spacing * max(len(text) - 1, 0)


def space_width(glyphs: dict) -> int:
    """Font::getSymbolWidth(' '): a quarter of the height."""
    return next(iter(glyphs.values())).shape[0] // 4


def put_text(bitmap: np.ndarray, glyphs: dict, text: str, x: int, y: int, spacing: int) -> np.ndarray:
    """SegmentDisplayDriver::putText: draws into bitmap, cut at the edges."""
    for c in text:
        glyph = glyphs.get(c)
        if glyph is None:  # space and characters outside the font
            x += space_width(glyphs) + spacing
            continue
        h, w = glyph.shape
        rows = slice(max(y, 0), min(y + h, HEIGHT))
        cols = slice(max(x, 0), min(x + w, WIDTH))
        if rows.start < rows.stop and cols.start < cols.stop:  # the glyph replaces the pixels
            bitmap[rows, cols] = glyph[rows.start - y:rows.stop - y, cols.start - x:cols.stop - x]
        x += w + spacing
    return bitmap


def fit_spacing(glyphs: dict, text: str, spacing: int) -> int:
    """The spacing the clock view uses: one less until the text fits, at least 1."""
    while spacing > 1 and text_width(glyphs, text, spacing) > WIDTH:
        spacing -= 1
    return spacing


def centered_text(glyphs: dict, text: str, spacing: int) -> np.ndarray:
    """A 36 x 128 bitmap of the text as the clock view (drawClock) draws it:
    at the top, the spacing reduced until it fits (fit_spacing), centred
    across, or from the left if it is still too wide."""
    spacing = fit_spacing(glyphs, text, spacing)
    bitmap = np.zeros((HEIGHT, WIDTH), dtype=bool)
    x = max((WIDTH - text_width(glyphs, text, spacing)) // 2, 0)
    return put_text(bitmap, glyphs, text, x, 0, spacing)


def to_segments(bitmap: np.ndarray) -> np.ndarray:
    """36 x 128 bitmap -> 6 x 32 segment bytes, as SegmentDisplayDriver::flush."""
    lookup = np.array(PIXEL_SEGMENT, dtype=np.uint8)
    cells = bitmap.reshape(DIGIT_ROWS, PIXEL_ROWS, DIGIT_COLS, PIXEL_COLS).transpose(0, 2, 1, 3)
    return np.bitwise_or.reduce((cells * lookup).reshape(DIGIT_ROWS, DIGIT_COLS, -1), axis=2)


def _segment_polygons(x0: float, y0: float, cw: int, ch: int) -> dict:
    """The 8 segments of one digit cell, slanted like the real displays."""
    t = max(2, int(cw * 0.14))  # stroke width
    left, right = x0 + cw * 0.12, x0 + cw * 0.72
    top, mid, bottom = y0 + ch * 0.10, y0 + ch * 0.47, y0 + ch * 0.84

    def slant(y):
        return (mid - y) * 0.13

    def horizontal(y):
        s = slant(y)
        return [(left + t / 2 + s, y), (right - t / 2 + s, y), (right + s, y + t / 2),
                (right - t / 2 + s, y + t), (left + t / 2 + s, y + t), (left + s, y + t / 2)]

    def vertical(x, ya, yb):
        ya, yb = ya + t * 0.8, yb - t * 0.3
        return [(x + slant(ya), ya), (x + t + slant(ya), ya + t / 2),
                (x + t + slant(yb), yb - t / 2), (x + slant(yb), yb)]

    dx, dy = right + t * 0.9 + slant(bottom), bottom - t / 2
    return {
        "a": horizontal(top - t / 2), "g": horizontal(mid - t / 2), "d": horizontal(bottom - t / 2),
        "f": vertical(left - t / 2, top, mid), "b": vertical(right - t / 2, top, mid),
        "e": vertical(left - t / 2, mid, bottom), "c": vertical(right - t / 2, mid, bottom),
        "dp": [(dx, dy), (dx + t, dy + t)],
    }


def render_display(segments: np.ndarray, cell: tuple[int, int] = (30, 56), pad: int = 14) -> Image.Image:
    """Image of the 6 x 32 digits; segment bytes as from to_segments()."""
    cw, ch = cell
    image = Image.new("RGB", (DIGIT_COLS * cw + 2 * pad, DIGIT_ROWS * ch + 2 * pad), BACKGROUND)
    draw = ImageDraw.Draw(image)
    for r in range(DIGIT_ROWS):
        for c in range(DIGIT_COLS):
            value = int(segments[r, c])
            for name, polygon in _segment_polygons(pad + c * cw, pad + r * ch, cw, ch).items():
                colour = SEGMENT_ON if value & SEGMENT_BIT[name] else SEGMENT_OFF
                if name == "dp":
                    draw.ellipse(polygon, fill=colour)
                else:
                    draw.polygon(polygon, fill=colour)
    return image


def glyph_sheet(glyphs: list[np.ndarray], max_width: int = 1000, scale: int = 2) -> Image.Image:
    """All glyphs in rows, 1 pixel apart, white on dark blue."""
    lines, line, x = [], [], 1
    for glyph in glyphs:
        w = min(glyph.shape[1], max_width - 2)
        if line and x + w + 1 > max_width:
            lines.append(line)
            line, x = [], 1
        line.append(glyph[:, :w])
        x += w + 1
    lines.append(line)

    height = glyphs[0].shape[0]
    sheet = np.zeros(((height + 1) * len(lines) + 1, max_width, 3), dtype=np.uint8)
    sheet[:, :, 2] = 90
    for i, line in enumerate(lines):
        x = 1
        for glyph in line:
            sheet[1 + i * (height + 1):1 + i * (height + 1) + height, x:x + glyph.shape[1]][glyph] = 255
            x += glyph.shape[1] + 1
    image = Image.fromarray(sheet, "RGB")
    return image.resize((image.width * scale, image.height * scale), Image.Resampling.NEAREST)
