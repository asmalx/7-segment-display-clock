#ifndef MAX7219_H
#define MAX7219_H

#include "imax7219driver.h"
#include <Arduino.h>
#include <SPI.h>

// The MAX7219 chain on the SPI pins of board-config.h.
class Max7219Driver : public IMax7219Driver {
private:
    const SPISettings settings;
    SPIClass *spi;

public:
    // No hardware access here: global objects are constructed before the
    // Arduino core is ready. connect() starts the bus.
    explicit Max7219Driver(uint32_t clockHz);

    void connect() override;
    void beginData() override;
    void endData() override;
    void sendData(uint8_t digitAddress, uint8_t value) override;
};

#endif
