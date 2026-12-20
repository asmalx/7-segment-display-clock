"""Shared test data: a real TTF file without shipping a font (Pillow's own)."""
import os
import tempfile

from PIL import ImageFont

_path = None


def font_path() -> str:
    """Path of a TTF file: Pillow's built-in font, written to a temp file once."""
    global _path
    if _path is None:
        data = ImageFont.load_default(size=20).font_bytes
        fd, _path = tempfile.mkstemp(suffix=".ttf")
        with os.fdopen(fd, "wb") as f:
            f.write(data)
    return _path
