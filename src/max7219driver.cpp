#include "max7219driver.h"

Max7219Driver::Max7219Driver(const SPISettings spiSettings,
                             uint8_t chipSelectPin,
                             uint8_t sclkPin,
                             uint8_t misoPin,
                             uint8_t mosiPin)
    : mCS(chipSelectPin),
      mo(mosiPin),
      mi(misoPin),
      clk(sclkPin),
      settings(spiSettings)
{
    // No hardware access here: global objects are constructed before the
    // Arduino core and the SPI object are ready. connect() starts the bus.
#if defined(ESP32)
    hspi = new SPIClass(VSPI); // VSPI with custom pins (see connect())
#elif defined(ESP8266)
    hspi = &SPI; // ESP8266 has one SPI bus: CLK=14, MISO=12, MOSI=13
#endif
}

void Max7219Driver::connect() {
#if defined(ESP32)
    hspi->begin(clk, mi, mo, mCS);
#else
    hspi->begin();
#endif

    pinMode(mCS, OUTPUT);
    digitalWrite(mCS, HIGH);
}

void Max7219Driver::beginData() {
    hspi->beginTransaction(settings);
    digitalWrite(mCS, LOW);
}

void Max7219Driver::endData() {
    digitalWrite(mCS, HIGH);
    delayMicroseconds(1);
    hspi->endTransaction();
}

void Max7219Driver::sendData(uint8_t digitAddress, uint8_t value) {
    hspi->transfer(digitAddress);
    hspi->transfer(value);
}
