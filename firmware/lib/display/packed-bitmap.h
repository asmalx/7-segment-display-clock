#pragma once

#include <stdint.h>
#include <string.h>

#include "display-geometry.h"

// The display's pixels with 1 bit each (576 bytes for 128 x 36): a view
// kept for a transition.
class PackedBitmap
{
public:
    static constexpr uint16_t WIDTH = BLOCKS_HORIZONTAL * BLOCK_COLS * PIXELS_COLS;
    static constexpr uint16_t HEIGHT = BLOCKS_VERTICAL * BLOCK_ROWS * PIXELS_ROWS;

    bool get(uint16_t x, uint16_t y) const
    {
        const uint16_t i = x + y * WIDTH;
        return (bits[i >> 3] >> (i & 7)) & 1;
    }

    void set(uint16_t x, uint16_t y, bool on)
    {
        const uint16_t i = x + y * WIDTH;
        if (on)
            bits[i >> 3] |= (uint8_t)(1 << (i & 7));
        else
            bits[i >> 3] &= (uint8_t)~(1 << (i & 7));
    }

    void clear() { memset(bits, 0, sizeof(bits)); }

    bool operator==(const PackedBitmap &o) const { return memcmp(bits, o.bits, sizeof(bits)) == 0; }

private:
    uint8_t bits[WIDTH * HEIGHT / 8] = {};
};
