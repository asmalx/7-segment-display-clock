"""Command line: python -m fontgen FONT --name N [options]

Writes firmware/lib/fonts/font<N>.cpp and, on request, preview images.
Run with --help for the options.
"""
import argparse
import re
import sys
from pathlib import Path

from . import display, encode, glyphs

REPO = Path(__file__).resolve().parents[2]
FONTS_DIR = REPO / "firmware" / "lib" / "fonts"
DISPLAY_HEIGHT = display.HEIGHT


def parse_args(argv):
    p = argparse.ArgumentParser(
        prog="python -m fontgen",
        description="Make a firmware font (font<N>.cpp) from a TTF/OTF font.")
    p.add_argument("font", help="TTF or OTF file")
    p.add_argument("--name", default="3", help="font number N: fontBitmapN, fontOffsetsN (default 3)")
    p.add_argument("--height", type=int, default=33, help="glyph height in pixels, 8..36 (default 33)")
    p.add_argument("--size", default="auto",
                   help="font size, or 'auto': the largest size at which no glyph is cut (default)")
    p.add_argument("--threshold", type=int, default=128,
                   help="ink level 0..255 above which a pixel is on (default 128); lower = bolder")
    p.add_argument("--only", help="only these characters get pixels, the others stay empty "
                                  "(saves flash; for example --only '0123456789:-')")
    p.add_argument("--out", help="output file (default firmware/lib/fonts/font<N>.cpp)")
    p.add_argument("--dry-run", action="store_true", help="check and preview only, write no C++ file")
    p.add_argument("--preview", help="PNG: the sample text on the 7-segment display")
    p.add_argument("--sheet", help="PNG: all glyphs")
    p.add_argument("--sample", default="12:34", help="text for --preview (default 12:34)")
    p.add_argument("--spacing", type=int, default=4,
                   help="pixels between glyphs in --preview, reduced as the clock does if too wide (default 4)")
    args = p.parse_args(argv)
    if not 8 <= args.height <= DISPLAY_HEIGHT:
        p.error(f"--height must be 8..{DISPLAY_HEIGHT}")
    if not 0 <= args.threshold <= 255:
        p.error("--threshold must be 0..255")
    if not args.name.isdigit():
        p.error("--name must be a number")
    if args.size != "auto" and not args.size.isdigit():
        p.error("--size must be a number or 'auto'")
    return args


def firmware_height(name: str):
    """FONT<N>_HEIGHT in fonts.h, or None for a new font."""
    fonts_h = FONTS_DIR / "fonts.h"
    if not fonts_h.exists():
        return None
    m = re.search(rf"FONT{name}_HEIGHT\s*=\s*(\d+)", fonts_h.read_text())
    return int(m.group(1)) if m else None


def height_error(name: str, height: int):
    """A message if font N exists in the firmware with another height."""
    known = firmware_height(name)
    if known is not None and known != height:
        return (f"font {name} is {known} px high in fonts.h (FONT{name}_HEIGHT): "
                f"use --height {known}, or a new --name")
    return None


def fonts_h_lines(name: str, height: int) -> str:
    return (f"static const uint8_t FONT{name}_HEIGHT = {height};\n"
            f"extern const uint8_t fontBitmap{name}[];\n"
            f"extern const uint16_t fontOffsets{name}[];\n"
            f"extern const uint16_t fontBitmap{name}Size;")


def main(argv=None) -> int:
    args = parse_args(sys.argv[1:] if argv is None else argv)
    error = height_error(args.name, args.height)
    if error:
        print(f"error: {error}", file=sys.stderr)
        return 2
    chars = args.only or glyphs.CHARS
    size = glyphs.fit_size(args.font, chars, args.height) if args.size == "auto" else int(args.size)
    font = glyphs.load_font(args.font, size)

    bitmaps = glyphs.render_font(font, args.height, args.threshold, args.only)
    nbytes = sum(len(encode.encode_glyph(b)) for b in bitmaps)
    widest = max(zip(glyphs.CHARS, bitmaps), key=lambda cb: cb[1].shape[1])
    print(f"size {size}, height {args.height}, threshold {args.threshold}: "
          f"{nbytes} bytes of flash, widest glyph {widest[0]!r} {widest[1].shape[1]} px")

    cut = glyphs.cut_glyphs(font, chars, args.height)
    if cut:
        print(f"warning: cut at the top or bottom: {''.join(cut)} (use a smaller --size)")
    empty = [c for c, b in zip(glyphs.CHARS, bitmaps) if not b.any() and c in chars]
    if empty:
        print(f"warning: no pixels at this threshold: {''.join(empty)}")

    by_char = dict(zip(glyphs.CHARS, bitmaps))
    width = display.text_width(by_char, args.sample, display.fit_spacing(by_char, args.sample, args.spacing))
    if width > display.WIDTH:
        print(f"note: '{args.sample}' is {width} px wide, the display {display.WIDTH} px")

    if args.preview:
        bitmap = display.centered_text(by_char, args.sample, args.spacing)
        display.render_display(display.to_segments(bitmap)).save(args.preview)
        print(f"wrote {args.preview}")
    if args.sheet:
        display.glyph_sheet(bitmaps).save(args.sheet)
        print(f"wrote {args.sheet}")
    if args.dry_run:
        return 0

    out = Path(args.out) if args.out else FONTS_DIR / f"font{args.name}.cpp"
    source = f"{Path(args.font).name}, size {size}, threshold {args.threshold}"
    out.write_text(encode.generate_cpp(args.name, bitmaps, args.height, source))
    print(f"wrote {out}")

    fonts_h = FONTS_DIR / "fonts.h"
    if fonts_h.exists() and firmware_height(args.name) is None:
        print(f"\nA new font: add to {fonts_h}:\n{fonts_h_lines(args.name, args.height)}\n"
              f"and in firmware/src/main.cpp:\n"
              f"Font font{args.name} = Font(fontBitmap{args.name}, fontOffsets{args.name}, FONT{args.name}_HEIGHT);")
    return 0
