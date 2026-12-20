#ifndef IMAX7219_H
#define IMAX7219_H

#include <stdint.h>

// The MAX7219 chain. One burst (beginData .. endData) sends one register
// write to every chip, the last chip in the chain first.
class IMax7219Driver
{
public:
  virtual void connect() = 0;
  virtual void beginData() = 0;
  virtual void endData() = 0;
  virtual void sendData(uint8_t address, uint8_t value) = 0;
  virtual ~IMax7219Driver() {}
};

#endif // IMAX7219_H
