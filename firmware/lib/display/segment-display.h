#ifndef SEGMENT_DISPLAY_H
#define SEGMENT_DISPLAY_H

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "display-geometry.h"
#include "font.h"
#include "imax7219driver.h"
#include "packed-bitmap.h"

/*
The display as a bitmap of 128 x 36 pixels (4 x 6 pixels per digit).

Drawing (putText, setPixel) only changes the buffers. update()
encodes the bitmap into one segment byte per digit, in the order of the
MAX7219 chain (see encodeDigitPos), and sends the frame.
*/

class SegmentDisplayDriver
{
private:
    static constexpr uint16_t pixelsWidth = BLOCKS_HORIZONTAL * BLOCK_COLS * PIXELS_COLS;
    static constexpr uint16_t pixelsHeight = BLOCKS_VERTICAL * BLOCK_ROWS * PIXELS_ROWS;

    // what the application draws: one byte per virtual pixel
    uint8_t bitmapBuffer[BLOCKS_HORIZONTAL * BLOCKS_VERTICAL * BLOCK_COLS * BLOCK_ROWS * PIXELS_ROWS * PIXELS_COLS];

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

    // rebuilds rawBuffer from bitmapBuffer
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

    // the spacing from `spacing` down to 1 at which str fits in `width` pixels
    // (1 if it never fits): proportional digits make some times wider
    static uint8_t fitSpacing(const char *str, IFont *font, uint8_t spacing, uint16_t width);

    void putText(const char *str, IFont *font, uint8_t xPos, uint8_t yPos, uint8_t spacingPixels);
    void setPixel(uint8_t xPos, uint8_t yPos, bool set);

    // the whole bitmap to and from 1 bit per pixel (for transitions)
    void copyTo(PackedBitmap &out) const;
    void copyFrom(const PackedBitmap &in);

    uint16_t displayPixelsWidth() { return pixelsWidth; }

    friend class SegmentDisplayDriverTest;
};

#endif // SEGMENT_DISPLAY_H
