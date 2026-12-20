#ifndef IMAX7219_H
#define IMAX7219_H

#include <stdint.h>

// MAX7219 registers
constexpr uint8_t MAX7219_REG_DIGIT0 = 0x01;
constexpr uint8_t MAX7219_REG_DECODE_MODE = 0x09;
constexpr uint8_t MAX7219_REG_INTENSITY = 0x0A;
constexpr uint8_t MAX7219_REG_SCAN_LIMIT = 0x0B;
constexpr uint8_t MAX7219_REG_SHUTDOWN = 0x0C;
constexpr uint8_t MAX7219_REG_DISPLAY_TEST = 0x0F;

constexpr uint8_t MAX7219_MAX_INTENSITY = 0x0F;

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
