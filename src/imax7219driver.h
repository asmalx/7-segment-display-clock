#ifndef IMAX7219_H
#define IMAX7219_H

#include <stdint.h>

class IMax7219Driver
{
public:
  virtual void connect() = 0;

  virtual void disconnect() = 0;

  virtual void beginData() = 0;

  virtual void endData() = 0;

  virtual void sendByte(uint8_t address, uint8_t value) = 0;

  virtual void sendData(uint8_t address, uint8_t value) = 0;

  virtual ~IMax7219Driver() {}
};

#endif // IMAX7219_H