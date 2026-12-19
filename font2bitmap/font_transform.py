from PIL import Image, ImageFont, ImageDraw
import matplotlib.pyplot as plt
import numpy as np


'''
Defines boundaries of character in pixels
IN:
    font_path (str): Path to the .ttf or .otf font file.
    font_size (int): size of text.
    char (str): The character to render.
OUT:
    (ww, hh, w0, h0)
    ww, hh - width, height of character
    w0, h0 - start of left top corner

'''


def get_char_size(font_path: str, font_size: int, char: str):
    font = ImageFont.truetype(font_path, font_size)
    constSize = (256, 256)
    image = Image.new("L", constSize, color=0) 
    draw = ImageDraw.Draw(image)
    draw.text((0,0), char, font=font, fill=1)  # Black text

    image = np.array(image)
    ww,hh = 0, 0
    h0, w0 = 0, 0
    B = (np.ones((1, 256)) @ image) > 0
    w0 = B.argmax()
    ww = B.sum()
    # axis Y
    B = (image @ np.ones((256, 1))) > 0
    h0 = B.argmax()
    hh = B.sum()
    return (ww, hh, w0, h0)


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
    font = ImageFont.truetype(font_path, font_size)

     # Get the bounding box and start coordinates of the char
    text_width, text_height, w0, h0 = get_char_size(font_path, font_size, char) 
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
        h, w = b.shape
        if (W + w + 1) < image_max_width:
            lines[-1].append(b)
            W = W + w + 1
        else:
            W = 1
            lines.append([])
        
    h = bitmaps[0].shape[0]
    M = np.zeros(((h + 1) * len(lines), image_max_width, 3))      
    M[:, :, 2] = 1.0
    for i, line in enumerate(lines):
        wi = 0
        for j, b in enumerate(line):
            wj = b.shape[1]
            M[i + i*h:i + (i+1)*h, 1 + wi:1 + wi+wj, 0] = b / b.max()
            M[i + i*h:i + (i+1)*h, 1 + wi:1 + wi+wj, 1] = b / b.max()
            M[i + i*h:i + (i+1)*h, 1 + wi:1 + wi+wj, 2] = b / b.max()

            wi = wi + wj + 1
                
    
    return M
    
    
    

    