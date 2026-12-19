#ifndef IFONT_H
#define IFONT_H

#include <stdint.h>
#include <stdbool.h>

class IFont
{

    // TODO: better description
public:
    virtual uint8_t getSymbolsHeight(char c) = 0;
    virtual uint8_t getSymbolWidth(char c) = 0;

    /*
    - xPos, yPos - position of left top corner of text
    - xMax, yMax - max dimension indexes of display (from 0)
    - arr is array[H * W], so H >= yMax, W >= xMax, rows-by-rows, flattened matrix

    returns false, if symbol didn't fit into bitmap buffer
    */
   // FIXME: positions can overflow byte
    virtual bool drawSymbol(char c, uint8_t xPos, uint8_t yPos, uint8_t xMax, uint8_t yMax, uint8_t *arr) = 0;
    virtual ~IFont(){};
};


#endif // IFONT_H
