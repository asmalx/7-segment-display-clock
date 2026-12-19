#include "driver.h"

SegmentDisplayDriver::SegmentDisplayDriver(IMax7219Driver *max7219driver) : driver(max7219driver)
{

  // Initialize the array to zero
  memset(bitmapBuffer, 0, sizeof(bitmapBuffer));
  memset(rawBuffer, 0, sizeof(rawBuffer));

  driver->connect();
  configure();
}

SegmentDisplayDriver::~SegmentDisplayDriver()
{
  delete driver;
}

/*
Returns "real" digit position in the raw display buffer
for normal (row, col) coordinate pair.
*/
// TODO: to uint16_t, otherwise will break on bigger displays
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

/*
Encodes flat display pixels buffer into raw diplay array.
*/
void SegmentDisplayDriver::encodeBitmap(uint8_t *inputBitmapFlat)
{
  noInterrupts();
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

          uint8_t pxl = inputBitmapFlat[j * PIXELS_COLS + y + (i * PIXELS_ROWS + x) * PIXELS_COLS * BLOCKS_HORIZONTAL * BLOCK_COLS];
          if (pxl > 0)
            encodedDigitValue |= this->valueForPixelLookup[x][y];
        }
      }
      this->rawBuffer[digitIndex] = encodedDigitValue;
    }
  }
  // modify buffer
  interrupts();
}

void SegmentDisplayDriver::configure()
{
  noInterrupts();
  // initialize all microchips with all commands
  for (uint8_t i = 0; i < 5; i++)
  {
    driver->beginData();

    for (uint8_t j = 0; j < CHIPS_COUNT; j++)
      driver->sendData(initCommands[i][0], initCommands[i][1]);

    driver->endData();
    interrupts();
  };
}

void SegmentDisplayDriver::setBrightness(uint8_t brighntess)
{
  noInterrupts();
  driver->beginData();

  for (uint8_t j = 0; j < CHIPS_COUNT; j++)
    driver->sendData(0x0A, brighntess);

  driver->endData();
  interrupts();
}

void SegmentDisplayDriver::clear()
{
  memset(rawBuffer, 0, sizeof(rawBuffer));
  memset(bitmapBuffer, 0, sizeof(bitmapBuffer));
}

void SegmentDisplayDriver::update()
{
  noInterrupts();
  // for each digit adress k and for each chip i:
  for (uint8_t k = 0; k < 8; k++)
  {
    driver->beginData();
    for (uint8_t i = 0; i < CHIPS_COUNT; i++)
      driver->sendData(k + 1, *(rawBuffer + i * 8 + k));

    driver->endData();
  }
  interrupts();
}

// puts a text  (i,j) - start pos row, col
// bool putText(char* text, Font font, uint8_t iPos, uint8_t jPos, uint8_t* displayEncodedFlatBuffer);
void SegmentDisplayDriver::putText(char *str, IFont *font, uint8_t xPos, uint8_t yPos, uint8_t spacingPixels = 2)
{
  uint8_t idx = 0;
  uint16_t xShift = 0;
  // TODO: || xShift > displayWidth
  while (str[idx] != '\0' && str[idx] != NULL)
  {
    font->drawSymbol(str[idx], xPos + xShift, yPos, pixelsWidth - 1, pixelsHeight - 1, bitmapBuffer);
    xShift += font->getSymbolWidth(str[idx]) + spacingPixels;
    idx++;
  };
  encodeBitmap(bitmapBuffer);
}

// sets 7-segment digit at pos
void SegmentDisplayDriver::putDigit(uint8_t digitValue, uint8_t iPos, uint8_t jPos)
{
  if (iPos < BLOCK_ROWS * BLOCKS_VERTICAL && jPos < BLOCK_COLS * BLOCKS_HORIZONTAL)
    rawBuffer[encodeDigitPos(iPos, jPos)] |= digitValue; // TODO: add MODE
}

void SegmentDisplayDriver::setPixel(uint8_t xPos, uint8_t yPos, bool set)
{
  if (set)
    bitmapBuffer[xPos + pixelsWidth * yPos] = 1;
  else
    bitmapBuffer[xPos + pixelsWidth * yPos] = 0;
  encodeBitmap(bitmapBuffer);
}
