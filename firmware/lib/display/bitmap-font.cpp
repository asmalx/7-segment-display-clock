#include "bitmap-font.h"

bool Font::hasSymbol(char c) const {
  const uint8_t u = (uint8_t)c; // char may be signed: non-ASCII is negative
  return symbolsHeight > 0 && u >= (uint8_t)FIRST_CHAR && u <= (uint8_t)lastChar;
}

uint16_t Font::symbolStart(char c) const {
  return pgm_read_word(&offsets[(uint8_t)c - (uint8_t)FIRST_CHAR]);
}

uint16_t Font::symbolBytes(char c) const {
  const uint8_t idx = (uint8_t)c - (uint8_t)FIRST_CHAR;
  return pgm_read_word(&offsets[idx + 1]) - pgm_read_word(&offsets[idx]);
}

uint8_t Font::getSymbolWidth(char c) {
  if (!hasSymbol(c))
    return symbolsHeight / SPACE_WIDTH_DIVISOR; // space and unknown characters
  return (uint8_t)((symbolBytes(c) * 8u) / symbolsHeight);
}

uint8_t Font::getSymbolsHeight(char) {
  return symbolsHeight;
}

bool Font::drawSymbol(char c, uint8_t xPos, uint8_t yPos, uint8_t xMax, uint8_t yMax, uint8_t *arr) {
  const uint8_t width = getSymbolWidth(c);
  if (xPos > xMax || yPos > yMax)
    return width == 0 || symbolsHeight == 0;

  // xMax and yMax are indexes: the area has (max - pos + 1) pixels
  const uint16_t rowsFree = (uint16_t)(yMax - yPos) + 1;
  const uint16_t colsFree = (uint16_t)(xMax - xPos) + 1;
  const bool fits = symbolsHeight <= rowsFree && width <= colsFree;

  if (!hasSymbol(c))
    return fits; // nothing to draw

  const uint16_t rows = symbolsHeight < rowsFree ? symbolsHeight : rowsFree;
  const uint16_t cols = width < colsFree ? width : colsFree;
  const uint16_t start = symbolStart(c);
  const uint16_t rowLength = (uint16_t)xMax + 1;

  for (uint16_t i = 0; i < rows; i++) {
    for (uint16_t j = 0; j < cols; j++) {
      const uint16_t pixel = i + j * symbolsHeight;
      const bool on = (pgm_read_byte(bitmap + start + pixel / 8) >> (pixel % 8)) & 1;
      arr[(i + yPos) * rowLength + j + xPos] = on ? 1 : 0;
    }
  }
  return fits;
}
