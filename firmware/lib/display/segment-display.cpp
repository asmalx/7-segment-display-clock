#include "segment-display.h"

SegmentDisplayDriver::SegmentDisplayDriver(IMax7219Driver *max7219driver) : driver(max7219driver)
{
  memset(bitmapBuffer, 0, sizeof(bitmapBuffer));
  memset(rawBuffer, 0, sizeof(rawBuffer));
}

void SegmentDisplayDriver::begin()
{
  driver->connect();
  update();
}

/*
Returns "real" digit position in the raw display buffer
for normal (row, col) coordinate pair.
*/
uint8_t SegmentDisplayDriver::encodeDigitPos(uint8_t row, uint8_t col)
{
  // from right to left, bottom to top
  row = BLOCKS_VERTICAL * BLOCK_ROWS - row - 1;
  col = BLOCKS_HORIZONTAL * BLOCK_COLS - col - 1;

  // coords inside block
  uint8_t digitX = col % BLOCK_COLS;
  uint8_t digitY = row % BLOCK_ROWS;

  // block coords
  uint8_t blockX = col / BLOCK_COLS;
  uint8_t blockY = row / BLOCK_ROWS;

  // selected block pos inside display
  uint16_t blockPos = (blockX + blockY * BLOCKS_HORIZONTAL) * BLOCK_COLS * BLOCK_ROWS;
  // digit pos inside selected block
  uint8_t digitPos = digitX + digitY * BLOCK_COLS;

  return digitPositionLookup[digitPos] + blockPos;
}

void SegmentDisplayDriver::flush()
{
  // iterate over digits rows and cols
  for (uint8_t i = 0; i < BLOCKS_VERTICAL * BLOCK_ROWS; i++)
  {
    for (uint8_t j = 0; j < BLOCKS_HORIZONTAL * BLOCK_COLS; j++)
    {
      uint8_t digitIndex = this->encodeDigitPos(i, j);
      uint8_t encodedDigitValue = 0;

      // iterating over pixels inside one ij-digit
      for (uint8_t x = 0; x < PIXELS_ROWS; x++)
      {
        for (uint8_t y = 0; y < PIXELS_COLS; y++)
        {
          uint8_t pxl = bitmapBuffer[j * PIXELS_COLS + y + (i * PIXELS_ROWS + x) * PIXELS_COLS * BLOCKS_HORIZONTAL * BLOCK_COLS];
          if (pxl > 0)
            encodedDigitValue |= this->valueForPixelLookup[x][y];
        }
      }
      this->rawBuffer[digitIndex] = encodedDigitValue;
    }
  }
}

void SegmentDisplayDriver::sendToAllChips(uint8_t address, uint8_t value)
{
  driver->beginData();
  for (uint8_t j = 0; j < CHIPS_COUNT; j++)
    driver->sendData(address, value);
  driver->endData();
}

void SegmentDisplayDriver::configure()
{
  sendToAllChips(MAX7219_REG_DISPLAY_TEST, 0x00); // test mode off
  sendToAllChips(MAX7219_REG_DECODE_MODE, 0x00);  // raw segments, no BCD decode
  sendToAllChips(MAX7219_REG_INTENSITY, brightness);
  sendToAllChips(MAX7219_REG_SCAN_LIMIT, 0x07);   // scan all 8 digits
  sendToAllChips(MAX7219_REG_SHUTDOWN, 0x01);     // normal operation
}

void SegmentDisplayDriver::setBrightness(uint8_t level)
{
  if (level > MAX7219_MAX_INTENSITY)
    level = MAX7219_MAX_INTENSITY;
  brightness = level;
  sendToAllChips(MAX7219_REG_INTENSITY, brightness);
}

void SegmentDisplayDriver::clear()
{
  memset(bitmapBuffer, 0, sizeof(bitmapBuffer));
  memset(rawBuffer, 0, sizeof(rawBuffer));
}

void SegmentDisplayDriver::update()
{
  flush();
  configure();

  // for each digit address k and for each chip i:
  for (uint8_t k = 0; k < 8; k++)
  {
    driver->beginData();
    for (uint8_t i = 0; i < CHIPS_COUNT; i++)
      driver->sendData(MAX7219_REG_DIGIT0 + k, rawBuffer[i * 8 + k]);
    driver->endData();
  }
}

uint16_t SegmentDisplayDriver::textWidth(const char *str, IFont *font, uint8_t spacingPixels)
{
  uint16_t width = 0;
  for (uint8_t idx = 0; str[idx] != '\0'; idx++)
  {
    if (idx > 0)
      width += spacingPixels;
    width += font->getSymbolWidth(str[idx]);
  }
  return width;
}

uint8_t SegmentDisplayDriver::fitSpacing(const char *str, IFont *font, uint8_t spacing, uint16_t width)
{
  while (spacing > 1 && textWidth(str, font, spacing) > width)
    spacing--;
  return spacing;
}

// puts a text, (xPos, yPos) - top left corner in pixels
void SegmentDisplayDriver::putText(const char *str, IFont *font, uint8_t xPos, uint8_t yPos, uint8_t spacingPixels)
{
  uint16_t x = xPos;
  for (uint8_t idx = 0; str[idx] != '\0'; idx++)
  {
    if (x >= pixelsWidth || yPos >= pixelsHeight)
      break; // the rest of the text is outside the display
    font->drawSymbol(str[idx], (uint8_t)x, yPos, pixelsWidth - 1, pixelsHeight - 1, bitmapBuffer);
    x += font->getSymbolWidth(str[idx]) + spacingPixels;
  }
}

// one pixel of the bitmap; outside the display: ignored
void SegmentDisplayDriver::setPixel(uint8_t xPos, uint8_t yPos, bool set)
{
  if (xPos >= pixelsWidth || yPos >= pixelsHeight)
    return;
  bitmapBuffer[xPos + pixelsWidth * yPos] = set ? 1 : 0;
}

void SegmentDisplayDriver::copyTo(PackedBitmap &out) const
{
  static_assert(PackedBitmap::WIDTH == pixelsWidth && PackedBitmap::HEIGHT == pixelsHeight, "same size");
  for (uint16_t y = 0; y < pixelsHeight; y++)
    for (uint16_t x = 0; x < pixelsWidth; x++)
      out.set(x, y, bitmapBuffer[x + pixelsWidth * y] != 0);
}

void SegmentDisplayDriver::copyFrom(const PackedBitmap &in)
{
  for (uint16_t y = 0; y < pixelsHeight; y++)
    for (uint16_t x = 0; x < pixelsWidth; x++)
      bitmapBuffer[x + pixelsWidth * y] = in.get(x, y) ? 1 : 0;
}
