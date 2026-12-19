#ifndef MAX7219_H
#define MAX7219_H

#include "imax7219driver.h"
#include <Arduino.h>
#include <SPI.h>

class Max7219Driver : public IMax7219Driver {
private:
    const uint8_t mCS, mo, mi, clk;
    const SPISettings settings;

#if defined(ESP32)
    SPIClass *hspi;
#else
    SPIClass *hspi; // will point to global SPI
#endif

public:
    Max7219Driver(const SPISettings spiSettings,
                  uint8_t chipSelectPin,
                  uint8_t sclkPin,
                  uint8_t misoPin,
                  uint8_t mosiPin);

    ~Max7219Driver() override;

    void connect() override;
    void disconnect() override;
    void beginData() override;
    void endData() override;
    void sendByte(uint8_t digitAddress, uint8_t value) override;
    void sendData(uint8_t digitAddress, uint8_t value) override;
};

#endif
