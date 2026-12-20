#ifndef SPI_DISPLAY_H
#define SPI_DISPLAY_H

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "font.h"
#include "imax7219driver.h"

/*
The display as a bitmap of 128 x 36 pixels (4 x 6 pixels per digit).

Drawing (putText, setPixel, putDigit) only changes the buffers. update()
encodes the bitmap into one segment byte per digit, in the order of the
MAX7219 chain (see encodeDigitPos), and sends the frame.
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

// MAX7219 registers
#define MAX7219_REG_DIGIT0 0x01
#define MAX7219_REG_DECODE_MODE 0x09
#define MAX7219_REG_INTENSITY 0x0A
#define MAX7219_REG_SCAN_LIMIT 0x0B
#define MAX7219_REG_SHUTDOWN 0x0C
#define MAX7219_REG_DISPLAY_TEST 0x0F

#define MAX7219_MAX_INTENSITY 0x0F

class SegmentDisplayDriver
{
private:
    uint8_t digitsWidth = BLOCKS_HORIZONTAL * BLOCK_COLS;
    uint16_t pixelsWidth = digitsWidth * PIXELS_COLS;
    uint16_t pixelsHeight = BLOCKS_VERTICAL * BLOCK_ROWS * PIXELS_ROWS;

    // what the application draws: one byte per virtual pixel
    uint8_t bitmapBuffer[BLOCKS_HORIZONTAL * BLOCKS_VERTICAL * BLOCK_COLS * BLOCK_ROWS * PIXELS_ROWS * PIXELS_COLS];

    // raw segments set with putDigit(), ORed over the encoded bitmap
    uint8_t digitOverlay[DIGITS_COUNT];

    // what the chips get: one segment byte per digit, in chain order
    uint8_t rawBuffer[DIGITS_COUNT];

    uint8_t brightness = 0;

    IMax7219Driver *driver; // not owned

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

    // Decode digit position in raw buffer based on row and column
    uint8_t encodeDigitPos(uint8_t row, uint8_t col);

    // rebuilds rawBuffer from bitmapBuffer and digitOverlay
    void flush();

    // write one register with the same value to all chips
    void sendToAllChips(uint8_t address, uint8_t value);

public:
    // Does not touch the hardware. Call begin() from setup().
    explicit SegmentDisplayDriver(IMax7219Driver *max7219driver);

    // Connects the bus, configures all chips and sends an empty frame.
    void begin();

    // Sends all control registers (test, decode, intensity, scan limit, shutdown).
    void configure();

    // 0 (dimmest) .. 15 (brightest). The value is kept and sent with every frame.
    void setBrightness(uint8_t level);
    uint8_t getBrightness() { return brightness; }

    void clear();

    // Sends one frame: all control registers, then the 8 digit registers.
    // Rewriting the control registers every frame repairs chips whose
    // registers were corrupted by noise on the chain.
    void update();

    // width in pixels of str drawn with font and spacing (no spacing after the last symbol)
    static uint16_t textWidth(const char *str, IFont *font, uint8_t spacingPixels);

    void putText(const char *str, IFont *font, uint8_t xPos, uint8_t yPos, uint8_t spacingPixels);
    void putDigit(uint8_t digitValue, uint8_t iPos, uint8_t jPos);
    void setPixel(uint8_t xPos, uint8_t yPos, bool set);

    uint16_t displayPixelsWidth() { return pixelsWidth; }
    uint16_t displayPixelsHeight() { return pixelsHeight; }
    uint8_t displayDigitsWidth() { return digitsWidth; }

    friend class SegmentDisplayDriverTest;
};

#endif // SPI_DISPLAY_H
