from PIL import Image, ImageFont, ImageDraw
import numpy as np


'''
Defines boundaries of character in pixels
IN:
    font_path (str): Path to the .ttf or .otf font file.
    font_size (int): size of text.
    char (str): The character to render.
OUT:
    (ww, hh, w0, h0)
    ww, hh - width, height of character: first to last pixel with ink
    w0, h0 - left top corner of the ink, relative to the drawing position
'''


def measure_char(font, char: str):
    """Same as get_char_size(), for a loaded ImageFont."""
    size = int(getattr(font, "size", 64))
    margin = 2 * size + 8  # room for glyphs that extend left/up of the origin
    image = Image.new("L", (4 * size + 16, 4 * size + 16), color=0)
    ImageDraw.Draw(image).text((margin, margin), char, font=font, fill=255)

    ink = np.array(image) > 0
    cols = np.where(ink.any(axis=0))[0]
    rows = np.where(ink.any(axis=1))[0]
    if len(cols) == 0:
        return (0, 0, 0, 0)  # no ink, for example a space

    # extent, not the count of columns/rows with ink: '"', '=', 'i' have gaps
    ww = int(cols[-1] - cols[0] + 1)
    hh = int(rows[-1] - rows[0] + 1)
    return (ww, hh, int(cols[0] - margin), int(rows[0] - margin))


def get_char_size(font_path: str, font_size: int, char: str):
    return measure_char(ImageFont.truetype(font_path, font_size), char)


'''
Renders character for given parameters. Returns numpy 2D array of bitmap.
Height is fixed and provided externaly to args, char is centered vertically.
Width depends on font, size and padding.

ARGS:
    char: str - input character to render
    font_path: str - Path to the .ttf or .otf font file.
    font_size: int - size of text.
    x_padding: int - additional boundaries for right side
    height: output height of bitmap

RETURNS:
    2D numpy array of bitmap
'''


def render_char(char:str, font_path: str, font_size: int, x_padding: int, height: int):
    return render_char_with_font(char, ImageFont.truetype(font_path, font_size), x_padding, height)


def render_char_with_font(char: str, font, x_padding: int, height: int):
    """Same as render_char(), for a loaded ImageFont."""
    # Get the bounding box and start coordinates of the char
    text_width, text_height, w0, h0 = measure_char(font, char)
    # define real width of symbol image
    final_width = text_width + x_padding
        
    image = Image.new("L", (final_width, height), color=255)  # "L" mode for 8-bit pixels (grayscale)
    draw = ImageDraw.Draw(image)

    if char in ".,_":
        y_padding = (height - text_height)
    elif char in ['"', "'", "^", "`", ":", ";"]:
        y_padding = 0
    else: 
        y_padding =(height - text_height) / 2
    # Draw character
    draw.text((-w0, y_padding-h0), char, font=font, fill=0)  # Black text
    
    # Convert to BW (binary)
    return (255.0 - np.array(image)) # Convert grayscale to binary (True = black)

'''
Takes single bitmaps and packs them into single image as dense as possible.
ARGS:
    bitmaps: list - list of bitmaps, non-empty, same height 2D arrays
RETURNS:
    image with given size and packed bitmaps inside. 
'''

def pack_bitmaps(bitmaps: list, image_max_width: int):
    lines = [[]]
    W = 1
    for b in bitmaps:
        b = np.asarray(b, dtype=float)[:, : image_max_width - 2]  # a glyph wider than the image is cut
        w = b.shape[1]
        if lines[-1] and W + w + 1 >= image_max_width:
            lines.append([])  # wrap: the glyph starts the next line
            W = 1
        lines[-1].append(b)
        W = W + w + 1

    h = bitmaps[0].shape[0]
    M = np.zeros(((h + 1) * len(lines), image_max_width, 3))
    M[:, :, 2] = 1.0
    for i, line in enumerate(lines):
        wi = 0
        for b in line:
            wj = b.shape[1]
            peak = b.max() if b.size else 0
            pixels = b / peak if peak > 0 else b  # empty glyph: stays black
            for ch in range(3):
                M[i + i*h:i + (i+1)*h, 1 + wi:1 + wi+wj, ch] = pixels
            wi = wi + wj + 1

    return M
