#ifndef FONTS_H
#define FONTS_H

#include "font.h"
#include <stdint.h>
#include <stdbool.h>
#include <pgmspace.h> // Required for PROGMEM operations

/*
TODO: fix description
Fonts and their interface are located here.
Fonts are represented by bitmap for each ASCII symbol,
vertically encoded into byte array with metadata.

fontBitmap is uint8 array[ASCII_LENGTH]
fontOffsets is uint16 array[ASCII_LENGTH+1]

Example is given below:

// Font data (pixel values for each character)
const uint8_t font1Data[] PROGMEM = {
    0x00, 0x11, ..., 0x22,       // Data for '!' (28 bytes)
    0x33, 0xff, ..., 0x44,       // Data for '"' (48 bytes)
    .....................
};

const uint8_t font1SymbolHeight 32; // height of char in pixels

// Metadata: Start index and length for each character
const uint16_t fontOffsets1[] PROGMEM = {
    0,      // 0, char '!', starts at index 0, len 28
    28,     // 1, char '"', starts at index 28, len 48
    ................................................
    5676,   // end of array.
    };
*/

class Font : public IFont {
private:
    static constexpr char ASCII_START = '!'; // First character in the ASCII_CHARS array

    const uint8_t* bitmap;    // Bitmap stored in flash memory
    const uint16_t* metadata; // Metadata stored in flash memory

        uint8_t symbolsHeight;

    /*
     * Retrieves the starting index of the character in the bitmap array.
     */
    uint16_t getIndexOfChar(char c)
    {
        return pgm_read_word(&metadata[c - ASCII_START]);
    }

    /*
     * Retrieves the number of bytes required to store the character in the bitmap.
     */
    uint8_t getBytesLengthOfChar(char c)
    {
        return pgm_read_word(&metadata[c - ASCII_START + 1]) - pgm_read_word(&metadata[c - ASCII_START]);
    }

public:

    Font(const uint8_t *encodedBitmap, const uint16_t *fontMetadata, uint8_t symbolHeightPixels)
        : bitmap(encodedBitmap), metadata(fontMetadata), symbolsHeight(symbolHeightPixels) {}

    /*
    Width of symbol in pixels
    */
    uint8_t getSymbolWidth(char c) override;

    
    uint8_t getSymbolsHeight(char c) override;

    /*
    - xPos, yPos - position of left top corner of text
    - xMax, yMax - max indexes of display (from 0)
    - arr is array[H * W], so H >= yMax, W >= xMax, rows-by-rows, flattened matrix

    returns false, if symbol didn't fit into bitmap buffer
    */
    bool drawSymbol(char c, uint8_t xPos, uint8_t yPos, uint8_t xMax, uint8_t yMax, uint8_t *arr) override;

    ~Font() override;
};


extern const uint8_t fontBitmap1[], fontBitmap2[];
extern const uint16_t fontOffsets1[], fontOffsets2[];



#endif // FONTS_H
