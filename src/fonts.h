#ifndef FONTS_H
#define FONTS_H

#include "font.h"
#include <stdint.h>
#include <stdbool.h>
#include "pgm-compat.h"

/*
Bitmap fonts in flash memory.

Each symbol is a bitmap of `height` rows and W columns, stored column by
column (top to bottom, then left to right), 8 pixels per byte, LSB first:

    pixel (row i, column j) = bit (p % 8) of byte (p / 8), p = i + j * height

The last byte of a symbol is padded with zero bits, so
    bytes = ceil(height * W / 8)   and   W = bytes * 8 / height.
The second formula is exact only for height >= 8 (less than one column of
padding). A symbol with 0 bytes is empty (width 0).

`offsets` has one entry per symbol plus one end entry:

    const uint16_t fontOffsets1[] PROGMEM = {
        0,      // char '!', 29 bytes
        29,     // char '"', 54 bytes
        ...
        8887,   // end of array = size of the bitmap
    };

The symbols are the printable ASCII characters '!' .. lastChar. A space and
characters without a symbol are drawn empty, SPACE_WIDTH_DIVISOR of the
height wide.
*/
class Font : public IFont {
public:
    static constexpr char FIRST_CHAR = '!';
    static constexpr char LAST_CHAR = '~';
    static constexpr uint8_t SPACE_WIDTH_DIVISOR = 4;

    Font(const uint8_t *bitmap, const uint16_t *offsets, uint8_t symbolHeightPixels, char lastChar = LAST_CHAR)
        : bitmap(bitmap), offsets(offsets), symbolsHeight(symbolHeightPixels), lastChar(lastChar) {}

    // true if the font has a bitmap for c
    bool hasSymbol(char c) const;

    // width of the symbol in pixels
    uint8_t getSymbolWidth(char c) override;

    uint8_t getSymbolsHeight(char c) override;

    /*
    Draws the symbol with its top left corner at (xPos, yPos) into arr.
    - xMax, yMax: largest column and row index of arr (inclusive)
    - arr: (yMax + 1) rows of (xMax + 1) pixels, row by row
    Pixels outside arr are cut off.

    Returns true if the whole symbol fits into arr.
    */
    bool drawSymbol(char c, uint8_t xPos, uint8_t yPos, uint8_t xMax, uint8_t yMax, uint8_t *arr) override;

private:
    const uint8_t *bitmap;    // in flash
    const uint16_t *offsets;  // in flash
    uint8_t symbolsHeight;
    char lastChar;

    uint16_t symbolStart(char c) const;
    uint16_t symbolBytes(char c) const;
};

extern const uint8_t fontBitmap1[], fontBitmap2[];
extern const uint16_t fontOffsets1[], fontOffsets2[];

// sizes of the bitmaps, to check them against the offsets
extern const uint16_t fontBitmap1Size, fontBitmap2Size;

#endif // FONTS_H
