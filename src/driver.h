#ifndef SPI_DISPLAY_H
#define SPI_DISPLAY_H

#include <stdint.h>
#include <stdbool.h>
#include <Arduino.h>

#include "font.h"
#include "imax7219driver.h"

/*
Decoders for transorming data to 7seg display format. Module represents an
interface for 7seg display.

Due to specifics of 7seg display design, adressing segments is tricky.
There are 2 main methods:

1. encodeDigitPos(i,j) - allows to access ij-th digit on display. Returns an index of
uint8 buffer, which represents state of selected digit.

2. encodeBitmap(bitmap, display_buffer) - converts regular image bitmap into display buffer data

*/

// display 'blocks' structure
#define BLOCKS_VERTICAL 2
#define BLOCKS_HORIZONTAL 4

// display-block config (block is one pcb unit)
#define BLOCK_ROWS 3 // 7-seg digits vertically
#define BLOCK_COLS 8 // 7-seg digits horizontally

// pixels grid per one 7-seg digit
#define PIXELS_ROWS 6 // vertical pixels per 7-seg digit
#define PIXELS_COLS 4 // horizontal pixels per 7-seg digit

#define DIGITS_COUNT (BLOCKS_HORIZONTAL * BLOCKS_VERTICAL * BLOCK_COLS * BLOCK_ROWS)

#define CHIPS_COUNT (DIGITS_COUNT / 8) // max7219 chips count, = totalDigits / 8

class SegmentDisplayDriver
{
private:
    uint8_t digitsWidth = BLOCKS_HORIZONTAL * BLOCK_COLS;
    uint16_t pixelsWidth = digitsWidth * PIXELS_COLS;
    uint16_t pixelsHeight = BLOCKS_VERTICAL * BLOCK_ROWS * PIXELS_ROWS;

    uint8_t bitmapBuffer[BLOCKS_HORIZONTAL * BLOCKS_VERTICAL * BLOCK_COLS * BLOCK_ROWS * PIXELS_ROWS * PIXELS_COLS];

    uint8_t rawBuffer[BLOCKS_HORIZONTAL * BLOCKS_VERTICAL * BLOCK_COLS * BLOCK_ROWS];

    IMax7219Driver *driver;

    /*
    Display is made from blocks (pcb units),
    Each block has six (6) 4-digit indicators.
    Hence the order of digits in the block
    context is not sequential and must be mapped
    to provide proper indexation over whole display.
    */
    const uint8_t digitPositionLookup[BLOCK_ROWS * BLOCK_COLS] = {
        15, 14, 13, 12, 11, 10, 9, 8,
        3, 2, 1, 0, 23, 22, 21, 20,
        7, 6, 5, 4, 19, 18, 17, 16};

    /*
    Mapping from uniform grid bitmap
    to 7-seg digit segment
    'pixel' ---> 'segment'
    */
    const uint8_t valueForPixelLookup[PIXELS_ROWS][PIXELS_COLS] = {
        {0, 64, 0, 0},  // 0
        {2, 0, 32, 0},  // 1
        {0, 1, 0, 0},   // 2
        {4, 0, 16, 0},  // 3
        {0, 8, 128, 0}, // 4
        {0, 0, 0, 0}    // 5
    };
    // adress --> value
    const uint8_t initCommands[5][2] = {
        {0x0F, 0x00}, // Disable test mode
        {0x09, 0x00}, // Disable decode mode
        {0x0A, 0x00}, // Set brightness to minimum
        {0x0B, 0x07}, // Enable full display
        {0x0C, 0x01}  // Turn on the display
    };

    // Decode digit position in raw buffer based on row and column
    uint8_t encodeDigitPos(uint8_t row, uint8_t col);

    /*
     takes bitmap array[BLOCKS_VERTICAL * BLOCK_ROWS * PIXELS_ROWS * BLOCKS_HORIZONTAL * BLOCK_COLS * PIXELS_COLS] (flattened, rows-by-rows)
      and converts it to 7seg display data buffer [BLOCKS_VERTICAL * BLOCK_ROWS * BLOCKS_HORIZONTAL * BLOCK_COLS].
    */
    void encodeBitmap(uint8_t *inputBitmapFlat);

public:
    SegmentDisplayDriver(IMax7219Driver *max7219driver);
    ~SegmentDisplayDriver();

    void configure();
    void setBrightness(uint8_t brighntess);

    void clear();
    void update();

    void putText(char *str, IFont *font, uint8_t xPos, uint8_t yPos, uint8_t spacingPixels);
    void putDigit(uint8_t digitValue, uint8_t iPos, uint8_t jPos);
    void setPixel(uint8_t xPos, uint8_t yPos,  bool set);

    uint16_t displayPixelsWidth() { return pixelsWidth; }
    uint8_t displayDigitsWidth() { return digitsWidth; }

    friend class SegmentDisplayDriverTest;
};

#endif // SPI_DISPLAY_H
