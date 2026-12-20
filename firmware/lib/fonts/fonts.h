#pragma once

#include <stdint.h>
#include "pgm-compat.h"

/*
The built-in fonts, in flash (format: bitmap-font.h). font1.cpp and
font2.cpp are written by the font generator (font-generator/, README 8.3).

- Font 1: the clock digits
- Font 2: the sensor values and text
*/

static const uint8_t FONT1_HEIGHT = 33;
static const uint8_t FONT2_HEIGHT = 33;

extern const uint8_t fontBitmap1[], fontBitmap2[];
extern const uint16_t fontOffsets1[], fontOffsets2[];

// sizes of the bitmaps, to check them against the offsets
extern const uint16_t fontBitmap1Size, fontBitmap2Size;
