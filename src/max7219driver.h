#ifndef MAX7219_H
#define MAX7219_H

#include "imax7219driver.h"
#include <Arduino.h>
#include <SPI.h>

class Max7219Driver : public IMax7219Driver {
private:
    const uint8_t mCS, mo, mi, clk;
    const SPISettings settings;
    SPIClass *hspi;

public:
    Max7219Driver(const SPISettings spiSettings,
                  uint8_t chipSelectPin,
                  uint8_t sclkPin,
                  uint8_t misoPin,
                  uint8_t mosiPin);

    void connect() override;
    void beginData() override;
    void endData() override;
    void sendData(uint8_t digitAddress, uint8_t value) override;
};

#endif
