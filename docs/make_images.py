"""Display simulator for README images.

Usage: python3 docs/make_images.py .   (run from the repository root)

Re-implements the firmware pipeline (firmware/lib/display/, firmware/lib/fonts/):
text -> 128x36 bitmap -> per-digit segment byte -> rendered 7-segment panel.
"""
import math
import re
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(sys.argv[1])
OUT = ROOT / "docs" / "images"
OUT.mkdir(parents=True, exist_ok=True)

# ---- geometry (firmware/lib/display/display-geometry.h) ----
DIG_COLS, DIG_ROWS = 32, 6
PX_COLS, PX_ROWS = 4, 6
W, H = DIG_COLS * PX_COLS, DIG_ROWS * PX_ROWS  # 128 x 36

# valueForPixelLookup[row][col]
LOOKUP = [
    [0, 64, 0, 0],
    [2, 0, 32, 0],
    [0, 1, 0, 0],
    [4, 0, 16, 0],
    [0, 8, 128, 0],
    [0, 0, 0, 0],
]
SEG_BIT = {"a": 64, "b": 32, "c": 16, "d": 8, "e": 4, "f": 2, "g": 1, "dp": 128}

# ---- colours ----
BG = (8, 12, 10)
OFF = (22, 40, 30)
ON = (70, 255, 140)
GRID = (40, 48, 44)
BOARD = (60, 70, 64)


# ---- fonts from firmware/lib/fonts/ ----
def parse_array(src, name):
    m = re.search(name + r"\[\]\s*PROGMEM\s*=\s*\{(.*?)\};", src, re.S)
    body = "\n".join(l.split("//")[0] for l in m.group(1).splitlines())
    return [int(t, 0) for t in re.findall(r"0x[0-9a-fA-F]+|\d+", body)]


class Font:
    def __init__(self, bitmap, offsets, height=33):
        self.b, self.o, self.h = bitmap, offsets, height

    def glyph(self, c):
        k = ord(c) - ord("!")
        start, end = self.o[k], self.o[k + 1]
        w = (end - start) * 8 // self.h
        g = np.zeros((self.h, w), dtype=np.uint8)
        for j in range(w):
            for i in range(self.h):
                p = i + j * self.h
                g[i, j] = (self.b[start + p // 8] >> (p % 8)) & 1
        return g


src1 = (ROOT / "firmware" / "lib" / "fonts" / "font1.cpp").read_text()
src2 = (ROOT / "firmware" / "lib" / "fonts" / "font2.cpp").read_text()
FONT1 = Font(parse_array(src1, "fontBitmap1"), parse_array(src1, "fontOffsets1"))
FONT2 = Font(parse_array(src2, "fontBitmap2"), parse_array(src2, "fontOffsets2"))


def put_text(bmp, text, font, x, y, spacing):
    """Same as SegmentDisplayDriver::putText (clipped to the display)."""
    for c in text:
        g = font.glyph(c)
        h, w = g.shape
        for i in range(h):
            for j in range(w):
                yy, xx = y + i, x + j
                if 0 <= yy < H and 0 <= xx < W:
                    bmp[yy, xx] = g[i, j]
        x += w + spacing
    return bmp


def encode(bmp):
    """bitmap[36][128] -> seg[6][32] (same as SegmentDisplayDriver::flush, minus chip order)."""
    seg = np.zeros((DIG_ROWS, DIG_COLS), dtype=np.uint8)
    for r in range(DIG_ROWS):
        for c in range(DIG_COLS):
            v = 0
            for x in range(PX_ROWS):
                for y in range(PX_COLS):
                    if bmp[r * PX_ROWS + x, c * PX_COLS + y]:
                        v |= LOOKUP[x][y]
            seg[r, c] = v
    return seg


# ---- 7-segment drawing ----
CW, CH = 30, 56  # one digit cell in px (~7.5 x 14 mm)


def seg_polys(x0, y0, cw=CW, ch=CH):
    """Return {segment: polygon} for one digit cell at (x0, y0)."""
    t = max(2, int(cw * 0.14))  # stroke
    l, r = x0 + cw * 0.12, x0 + cw * 0.72
    top, mid, bot = y0 + ch * 0.10, y0 + ch * 0.47, y0 + ch * 0.84
    s = 0.13  # slant
    sl = lambda yy: (mid - yy) * s

    def h(yy):
        return [(l + t / 2 + sl(yy), yy), (r - t / 2 + sl(yy), yy),
                (r + sl(yy), yy + t / 2), (r - t / 2 + sl(yy), yy + t),
                (l + t / 2 + sl(yy), yy + t), (l + sl(yy), yy + t / 2)]

    def v(xx, ya, yb):
        ya, yb = ya + t * 0.8, yb - t * 0.3
        return [(xx + sl(ya), ya), (xx + t + sl(ya), ya + t / 2),
                (xx + t + sl(yb), yb - t / 2), (xx + sl(yb), yb)]

    p = {
        "a": h(top - t / 2),
        "g": h(mid - t / 2),
        "d": h(bot - t / 2),
        "f": v(l - t / 2, top, mid),
        "b": v(r - t / 2, top, mid),
        "e": v(l - t / 2, mid, bot),
        "c": v(r - t / 2, mid, bot),
    }
    dx, dy = r + t * 0.9 + sl(bot), bot - t / 2
    p["dp"] = [(dx, dy), (dx + t, dy), (dx + t, dy + t), (dx, dy + t)]
    return p


def draw_digit(d, x0, y0, value, cw=CW, ch=CH):
    for name, poly in seg_polys(x0, y0, cw, ch).items():
        lit = value & SEG_BIT[name]
        if name == "dp":
            (ax, ay), _, (bx, by), _ = poly
            d.ellipse([ax, ay, bx, by], fill=ON if lit else OFF)
        else:
            d.polygon(poly, fill=ON if lit else OFF)


def render_panel(seg, pad=14, boards=True):
    img = Image.new("RGB", (DIG_COLS * CW + 2 * pad, DIG_ROWS * CH + 2 * pad), BG)
    d = ImageDraw.Draw(img)
    if boards:
        for bx in range(4):
            for by in range(2):
                d.rectangle([pad + bx * 8 * CW, pad + by * 3 * CH,
                             pad + (bx + 1) * 8 * CW - 1, pad + (by + 1) * 3 * CH - 1],
                            outline=BOARD)
    for r in range(DIG_ROWS):
        for c in range(DIG_COLS):
            draw_digit(d, pad + c * CW, pad + r * CH, int(seg[r, c]))
    return img


def frame(texts):
    bmp = np.zeros((H, W), dtype=np.uint8)
    for t in texts:
        put_text(bmp, *t)
    return bmp


def seconds_bar(bmp, sec):
    filled = sec * W / 60.0
    i = 0
    while filled > 0.5:
        bmp[34, i] = 1
        filled -= 1
        i += 1
    return bmp


# ===================== images =====================

def clock_text(text):
    """Same as putClockText() in main.cpp: centered, spacing 4 or less if needed."""
    def width(sp):
        return sum(FONT1.glyph(c).shape[1] for c in text) + sp * (len(text) - 1)
    sp = 4
    while sp > 1 and width(sp) > W:
        sp -= 1
    return (text, FONT1, max(0, (W - width(sp)) // 2), 0, sp)


# 1. hero: clock view, exactly like loop() viewMode 0
clock_bmp = seconds_bar(frame([clock_text("19:08")]), 42)
render_panel(encode(clock_bmp)).save(OUT / "sim-clock.png")

# 2. views GIF (time with running seconds bar -> t -> h -> p)
frames, durs = [], []
for s in range(0, 60, 3):
    frames.append(render_panel(encode(seconds_bar(frame([clock_text("12:34")]), s))))
    durs.append(120)
durs[-1] = 600
for txt in ["t23.45", "h41%", "p1013"]:
    frames.append(render_panel(encode(frame([(txt, FONT2, 0, 0, 3)]))))
    durs.append(1400)
frames[0].save(OUT / "sim-views.gif", save_all=True, append_images=frames[1:],
               duration=durs, loop=0, optimize=True)

# 3. scrolling text GIF (font 1)
msg = "7-SEGMENT-DOT-DISPLAY"
long_w = sum(FONT1.glyph(c).shape[1] + 4 for c in msg) + 2 * W
frames = []
for off in range(0, long_w - W, 4):
    bmp = np.zeros((H, long_w), dtype=np.uint8)
    x = W
    for c in msg:
        g = FONT1.glyph(c)
        bmp[0:g.shape[0], x:x + g.shape[1]] = g
        x += g.shape[1] + 4
    frames.append(render_panel(encode(bmp[:, off:off + W])))
scroll_frames = frames
# one adaptive palette per frame keeps exact colours and a small file
q = [f.convert("P", palette=Image.Palette.ADAPTIVE, colors=8) for f in scroll_frames[::2]]
q[0].save(OUT / "sim-scroll.gif", save_all=True, append_images=q[1:],
          duration=110, loop=0, optimize=True)


# 4. bouncing ball GIF (port of the notebook demo)
frames = []
i0, j0, R, ang = 18.0, 40.0, 12, 0.7
xd, yd = 1.0, 1.0
yy, xx = np.mgrid[0:H, 0:W]
for _ in range(90):
    i0 += xd * math.sin(ang) * 2
    j0 += yd * math.cos(ang) * 2
    if i0 > H - R or i0 < R:
        xd = -xd
    if j0 > W - R or j0 < R:
        yd = -yd
    bmp = (((yy - i0) ** 2 + (xx - j0) ** 2) < R ** 2).astype(np.uint8)
    frames.append(render_panel(encode(bmp)))
frames[0].save(OUT / "sim-ball.gif", save_all=True, append_images=frames[1:],
               duration=50, loop=0, optimize=True)

# 5. concept: bitmap -> sampling grid -> segments (zoom on first 10 digit columns)
ZC = 10  # digit columns in the zoom
S = 9    # px per virtual pixel
crop = clock_bmp[:, :ZC * PX_COLS]
pw, ph = ZC * PX_COLS * S, H * S
lbl_h = 34
img = Image.new("RGB", (pw * 3 + 80, ph + lbl_h + 10), (255, 255, 255))
d = ImageDraw.Draw(img)
fnt = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 18)
titles = ["1. Text as a 128x36 bitmap", "2. Sample 8 pixels per digit", "3. Light the segments"]
for k in range(3):
    ox = k * (pw + 40)
    d.text((ox + 4, 6), titles[k], fill=(20, 20, 20), font=fnt)
    oy = lbl_h
    if k < 2:
        for r in range(H):
            for c in range(ZC * PX_COLS):
                on = crop[r, c]
                sampled = LOOKUP[r % PX_ROWS][c % PX_COLS] != 0
                x0, y0 = ox + c * S, oy + r * S
                if k == 0:
                    col = (30, 30, 30) if on else (235, 235, 235)
                else:
                    if sampled:
                        col = (20, 200, 90) if on else (200, 60, 60)
                    else:
                        col = (150, 150, 150) if on else (245, 245, 245)
                d.rectangle([x0, y0, x0 + S - 2, y0 + S - 2], fill=col)
        if k == 1:
            for c in range(ZC + 1):
                d.line([ox + c * PX_COLS * S - 1, oy, ox + c * PX_COLS * S - 1, oy + ph], fill=(0, 90, 200), width=2)
            for r in range(DIG_ROWS + 1):
                d.line([ox, oy + r * PX_ROWS * S - 1, ox + pw, oy + r * PX_ROWS * S - 1], fill=(0, 90, 200), width=2)
    else:
        d.rectangle([ox, oy, ox + pw, oy + ph], fill=BG)
        seg = encode(clock_bmp)[:, :ZC]
        cw, ch = PX_COLS * S, PX_ROWS * S
        for r in range(DIG_ROWS):
            for c in range(ZC):
                draw_digit(d, ox + c * cw, oy + r * ch, int(seg[r, c]), cw, ch)
img.save(OUT / "concept-pipeline.png")

# 6. one digit cell: pixel grid -> segment
S = 64
img = Image.new("RGB", (PX_COLS * S * 2 + 120, PX_ROWS * S + 60), (255, 255, 255))
d = ImageDraw.Draw(img)
f_big = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 20)
f_sm = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", 14)
names = {v: k for k, v in SEG_BIT.items()}
d.text((10, 8), "Pixel grid (4 x 6)", fill=(0, 0, 0), font=f_big)
for r in range(PX_ROWS):
    for c in range(PX_COLS):
        x0, y0 = 10 + c * S, 44 + r * S
        v = LOOKUP[r][c]
        d.rectangle([x0, y0, x0 + S - 3, y0 + S - 3],
                    fill=(70, 220, 130) if v else (238, 238, 238), outline=(180, 180, 180))
        if v:
            d.text((x0 + 8, y0 + 6), names[v], fill=(0, 0, 0), font=f_big)
            d.text((x0 + 8, y0 + 34), f"0x{v:02X}", fill=(0, 0, 0), font=f_sm)
        else:
            d.text((x0 + 8, y0 + 34), f"r{r}c{c}", fill=(170, 170, 170), font=f_sm)
ox = 10 + PX_COLS * S + 100
d.text((ox, 8), "Segments", fill=(0, 0, 0), font=f_big)
d.rectangle([ox, 44, ox + PX_COLS * S, 44 + PX_ROWS * S], fill=BG)
draw_digit(d, ox, 44, 0xFF, PX_COLS * S, PX_ROWS * S)
for name, poly in seg_polys(ox, 44, PX_COLS * S, PX_ROWS * S).items():
    cx = sum(p[0] for p in poly) / len(poly)
    cy = sum(p[1] for p in poly) / len(poly)
    d.text((cx - 6, cy - 11), name, fill=(0, 0, 0), font=f_big)
d.text((10 + PX_COLS * S + 30, 44 + PX_ROWS * S / 2 - 12), "->", fill=(0, 0, 0), font=f_big)
img.save(OUT / "digit-cell.png")

# 7. one board: which chip/digit drives which position (front view)
MAP = [  # (chip, first DIG) per 4-digit module, front view, left -> right
    [("U1", 0, "LED1"), ("U3", 4, "LED6")],
    [("U1", 4, "LED2"), ("U3", 0, "LED5")],
    [("U2", 0, "LED3"), ("U2", 4, "LED4")],
]
CHIP_COL = {"U1": (255, 205, 120), "U2": (150, 205, 255), "U3": (180, 235, 170)}
cw, ch = 70, 110
img = Image.new("RGB", (8 * cw + 40, 3 * ch + 70), (255, 255, 255))
d = ImageDraw.Draw(img)
d.text((20, 8), "One board, front view (DIN enters on the left)", fill=(0, 0, 0), font=f_big)
for r, row in enumerate(MAP):
    for m, (chip, dig0, led) in enumerate(row):
        mx, my = 20 + m * 4 * cw, 44 + r * ch
        d.rectangle([mx, my, mx + 4 * cw - 4, my + ch - 6], fill=CHIP_COL[chip], outline=(90, 90, 90), width=2)
        d.text((mx + 6, my + ch - 28), led, fill=(60, 60, 60), font=f_sm)
        for k in range(4):
            x = mx + k * cw
            d.text((x + 14, my + 14), chip, fill=(0, 0, 0), font=f_big)
            d.text((x + 10, my + 44), f"DIG{dig0 + k}", fill=(0, 0, 0), font=f_sm)
img.save(OUT / "board-digit-map.png")

# 8. assembly drawing: 8 boards, back view (wiring side)
MM = 4.5                                   # px per mm
BW, BH = int(60.34 * MM), int(43.15 * MM)  # board outline
GX, GY = 70, 120                           # grid origin
GAP = 6
PCB, PCB_EDGE = (24, 96, 58), (12, 60, 34)
CHIP, GOLD = (25, 25, 28), (214, 178, 70)
DATA, PWR, GNDC, I2C, SIG = (235, 190, 20), (220, 40, 40), (30, 30, 30), (150, 80, 210), (40, 120, 220)
f_t = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 22)
f_b = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 15)
f_s = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 13)
img = Image.new("RGB", (GX + 4 * BW + 3 * GAP + 360, GY + 2 * BH + GAP + 110), (255, 255, 255))
d = ImageDraw.Draw(img)


def mm(x, y):
    return x * MM, y * MM


def board_origin(n):
    """Board n (1..8, numbered in chain order, front view) -> top-left px, back view."""
    by, bx_front = (n - 1) // 4, (n - 1) % 4
    col = 3 - bx_front                      # mirrored: back view
    return GX + col * (BW + GAP), GY + by * (BH + GAP)


def pin_xy(n, header, pin):
    ox, oy = board_origin(n)
    x = 58.8 if header == "H1" else 1.5
    y = 18.5 + (pin - 1) * 2.54
    return ox + x * MM, oy + y * MM


def chip(ox, oy, cx, cy, vertical):
    w, h = (7.8, 15.2) if vertical else (15.2, 7.8)
    x0, y0 = ox + (cx - w / 2) * MM, oy + (cy - h / 2) * MM
    d.rectangle([x0, y0, x0 + w * MM, y0 + h * MM], fill=CHIP)
    for k in range(12):
        if vertical:
            yy = y0 + (0.6 + k * 1.27) * MM
            d.line([x0 - 5, yy, x0, yy], fill=(170, 170, 170), width=2)
            d.line([x0 + w * MM, yy, x0 + w * MM + 5, yy], fill=(170, 170, 170), width=2)
        else:
            xx = x0 + (0.6 + k * 1.27) * MM
            d.line([xx, y0 - 5, xx, y0], fill=(170, 170, 170), width=2)
            d.line([xx, y0 + h * MM, xx, y0 + h * MM + 5], fill=(170, 170, 170), width=2)


for n in range(1, 9):
    ox, oy = board_origin(n)
    d.rectangle([ox, oy, ox + BW, oy + BH], fill=PCB, outline=PCB_EDGE, width=2)
    chip(ox, oy, 30.1, 12.6, True)    # U1
    chip(ox, oy, 30.1, 31.2, True)    # U2
    chip(ox, oy, 11.8, 14.3, False)   # U3
    for hdr in ("H1", "H2"):
        for pin in range(1, 11):
            x, y = pin_xy(n, hdr, pin)
            d.rectangle([x - 4, y - 4, x + 4, y + 4], fill=GOLD)
    d.text((ox + 37 * MM, oy + 38.5 * MM), f"Board {n}", fill=(255, 255, 255), font=f_b)
    x, y = pin_xy(n, "H1", 1)
    d.text((x - 82, y - 24), "H1 in", fill=(255, 255, 255), font=f_s)
    x, y = pin_xy(n, "H2", 1)
    d.text((x - 4, y - 26), "H2 out", fill=(255, 255, 255), font=f_s)

# 1:1 links between neighbours in a row (H2 of board n -> H1 of board n+1)
for n in (1, 2, 3, 5, 6, 7):
    x1, y1 = pin_xy(n, "H2", 1)
    x2, _ = pin_xy(n + 1, "H1", 1)
    _, y10 = pin_xy(n, "H2", 10)
    d.rectangle([x2 - 2, y1 - 6, x1 + 2, y10 + 6], outline=DATA, width=4)

# long cable: board 4 H2 -> board 5 H1
pts = []
for pin, off in ((4, 0), (6, 6), (7, 12)):
    xa, ya = pin_xy(4, "H2", pin)
    xb, yb = pin_xy(5, "H1", pin)
    lx = GX - 30 - off
    by_ = GY + 2 * BH + GAP + 30 + off
    rx = GX + 4 * BW + 3 * GAP + 22 + off
    d.line([(xa, ya), (lx, ya), (lx, by_), (rx, by_), (rx, yb), (xb, yb)], fill=DATA, width=3)
d.text((GX + 380, GY + 2 * BH + GAP + 52), "Cable: board 4 H2 -> board 5 H1 (DIN/DOUT, CS, CLK, GND)", fill=(0, 0, 0), font=f_s)

# power rails per row with a drop to every board
RX = GX + 4 * BW + 3 * GAP
PSU = (RX + 120, GY + 2 * BH + GAP - 60)
for row in (0, 1):
    _, oy = board_origin(1 + row * 4)
    yr, yg = oy + 6 * MM, oy + 8.5 * MM
    d.line([GX + 6, yr, RX + 70 + row * 10, yr], fill=PWR, width=4)
    d.line([GX + 6, yg, RX + 60 + row * 10, yg], fill=GNDC, width=4)
    d.line([RX + 70 + row * 10, yr, RX + 70 + row * 10, PSU[1]], fill=PWR, width=4)
    d.line([RX + 60 + row * 10, yg, RX + 60 + row * 10, PSU[1] + 30], fill=GNDC, width=4)
    for n in range(1 + row * 4, 5 + row * 4):
        x1, y1 = pin_xy(n, "H1", 1)
        x10, y10 = pin_xy(n, "H1", 10)
        d.line([x1 - 14, yr, x1 - 14, y1, x1, y1], fill=PWR, width=3)
        d.line([x1 - 22, yg, x1 - 22, y10, x10, y10], fill=GNDC, width=3)
        d.ellipse([x1 - 18, yr - 4, x1 - 10, yr + 4], fill=PWR)
        d.ellipse([x1 - 26, yg - 4, x1 - 18, yg + 4], fill=GNDC)
d.line([RX + 70, PSU[1], PSU[0], PSU[1]], fill=PWR, width=4)
d.line([RX + 70, PSU[1] + 30, PSU[0], PSU[1] + 30], fill=GNDC, width=4)
d.rectangle([PSU[0], PSU[1] - 22, PSU[0] + 150, PSU[1] + 52], fill=(245, 245, 245), outline=(0, 0, 0), width=2)
d.text((PSU[0] + 12, PSU[1] - 12), "5 V supply", fill=(0, 0, 0), font=f_b)
d.text((PSU[0] + 12, PSU[1] + 14), "2-3 A or more", fill=(0, 0, 0), font=f_s)

# controller, level shifter, sensor
MCU = (RX + 150, GY - 10)
LS = (RX + 110, GY + 88)
SEN = (RX + 150, GY + 235)
d.rectangle([MCU[0], MCU[1], MCU[0] + 170, MCU[1] + 70], fill=(30, 60, 120), outline=(0, 0, 0), width=2)
d.text((MCU[0] + 12, MCU[1] + 10), "Controller", fill=(255, 255, 255), font=f_b)
d.text((MCU[0] + 12, MCU[1] + 38), "ESP8266 / ESP32", fill=(255, 255, 255), font=f_s)
for k, (pin, name) in enumerate(((4, "DIN"), (6, "CS"), (7, "CLK"))):
    x, y = pin_xy(1, "H1", pin)
    xm = MCU[0] + 40 + k * 30
    d.line([(xm, MCU[1] + 70), (xm, LS[1])], fill=SIG, width=3)
    yy = LS[1] + 18 + k * 14
    d.line([(LS[0], yy), (x, yy), (x, y)] if abs(yy - y) > 1 else [(LS[0], yy), (x, y)], fill=SIG, width=3)
d.text((LS[0] - 100, LS[1] + 64), "DIN, CS, CLK", fill=SIG, font=f_s)
d.rectangle([SEN[0], SEN[1], SEN[0] + 170, SEN[1] + 60], fill=(120, 70, 170), outline=(0, 0, 0), width=2)
d.text((SEN[0] + 12, SEN[1] + 8), "Sensor board", fill=(255, 255, 255), font=f_b)
d.text((SEN[0] + 12, SEN[1] + 34), "AHT20 + BMP280", fill=(255, 255, 255), font=f_s)
d.line([(MCU[0] + 150, MCU[1] + 70), (MCU[0] + 150, SEN[1])], fill=I2C, width=3)
d.line([(MCU[0] + 160, MCU[1] + 70), (MCU[0] + 160, SEN[1])], fill=I2C, width=3)
d.text((MCU[0] + 112, SEN[1] - 22), "I2C", fill=I2C, font=f_s)

d.rectangle([LS[0], LS[1], LS[0] + 215, LS[1] + 66], fill=(250, 250, 235), outline=(0, 0, 0), width=2)
d.text((LS[0] + 10, LS[1] + 8), "Level shifter", fill=(0, 0, 0), font=f_b)
d.text((LS[0] + 10, LS[1] + 38), "3.3 V -> 5 V (recommended)", fill=(0, 0, 0), font=f_s)

# title and legend
d.text((GX, 14), "Assembly, back view (wiring side)", fill=(0, 0, 0), font=f_t)
d.text((GX, 46), "Board numbers = chain order. From the front, board 1 is top-left.", fill=(60, 60, 60), font=f_s)
lx = GX
for col, label in ((DATA, "Board-to-board link / cable"), (SIG, "SPI from controller"),
                   (PWR, "5 V"), (GNDC, "GND"), (I2C, "I2C")):
    d.line([lx, 84, lx + 30, 84], fill=col, width=5)
    d.text((lx + 36, 76), label, fill=(0, 0, 0), font=f_s)
    lx += 60 + int(d.textlength(label, font=f_s))
img.save(OUT / "assembly.png")

# 9. firmware fonts: full charset preview
for name, fnt_ in [("font1", FONT1), ("font2", FONT2)]:
    chars = [chr(c) for c in range(ord("!"), ord("~") + 1)]
    gs = [fnt_.glyph(c) for c in chars]
    line_w, rows, row, x = 900, [], [], 0
    for g in gs:
        if x + g.shape[1] + 3 > line_w:
            rows.append(row); row, x = [], 0
        row.append(g); x += g.shape[1] + 3
    rows.append(row)
    S = 2
    img = Image.new("RGB", (line_w * S, len(rows) * 36 * S), (255, 255, 255))
    pa = img.load()
    for ri, row in enumerate(rows):
        x = 0
        for g in row:
            for i in range(g.shape[0]):
                for j in range(g.shape[1]):
                    if g[i, j]:
                        for a in range(S):
                            for b in range(S):
                                pa[(x + j) * S + a, (ri * 36 + i) * S + b] = (20, 20, 20)
            x += g.shape[1] + 3
    img.save(OUT / f"{name}-charset.png")

print("done", sorted(p.name for p in OUT.iterdir()))
