#pragma once

#include <stdint.h>

/*
Size of the display. Change these for a different number of boards: the
chip order on one board (digitPositionLookup in segment-display.h) stays
the same.
*/

// boards (PCB units) on the display
constexpr uint8_t BLOCKS_VERTICAL = 2;
constexpr uint8_t BLOCKS_HORIZONTAL = 4;

// 7-segment digits on one board
constexpr uint8_t BLOCK_ROWS = 3;
constexpr uint8_t BLOCK_COLS = 8;

// pixels on one 7-segment digit
constexpr uint8_t PIXELS_ROWS = 6;
constexpr uint8_t PIXELS_COLS = 4;

constexpr uint16_t DIGITS_COUNT = BLOCKS_HORIZONTAL * BLOCKS_VERTICAL * BLOCK_COLS * BLOCK_ROWS;

// MAX7219 chips: 8 digits each
constexpr uint8_t CHIPS_COUNT = DIGITS_COUNT / 8;

static_assert(DIGITS_COUNT <= 255, "digit positions are uint8_t: see encodeDigitPos()");
