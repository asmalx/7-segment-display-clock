#ifndef IFONT_H
#define IFONT_H

#include <stdint.h>
#include <stdbool.h>

class IFont
{

public:
    virtual uint8_t getSymbolsHeight(char c) = 0;
    virtual uint8_t getSymbolWidth(char c) = 0;

    /*
    Draws symbol c with its top left corner at (xPos, yPos).
    - xMax, yMax: largest column and row index of arr (inclusive)
    - arr: (yMax + 1) rows of (xMax + 1) pixels, row by row
    Pixels outside arr are cut off. Returns true if the whole symbol fits.
    */
    virtual bool drawSymbol(char c, uint8_t xPos, uint8_t yPos, uint8_t xMax, uint8_t yMax, uint8_t *arr) = 0;
    virtual ~IFont(){};
};


#endif // IFONT_H
