#include "max7219driver.h"

Max7219Driver::Max7219Driver(const SPISettings spiSettings,
                             uint8_t chipSelectPin,
                             uint8_t sclkPin,
                             uint8_t misoPin,
                             uint8_t mosiPin)
    : mCS(chipSelectPin),
      settings(spiSettings),
      mo(mosiPin),
      mi(misoPin),
      clk(sclkPin)
{
    // No hardware access here: global objects are constructed before the
    // Arduino core and the SPI object are ready. connect() starts the bus.
#if defined(ESP32)
    hspi = new SPIClass(VSPI); // VSPI with custom pins (see connect())
#elif defined(ESP8266)
    hspi = &SPI; // ESP8266 has one SPI bus: CLK=14, MISO=12, MOSI=13
#endif
}

Max7219Driver::~Max7219Driver() {
#if defined(ESP32)
    hspi->end();
    delete hspi;
#else
    // On ESP8266 do not delete global SPI instance
    hspi->end();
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

void Max7219Driver::disconnect() {
    hspi->end();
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

void Max7219Driver::sendByte(uint8_t digitAddress, uint8_t value) {
    beginData();
    sendData(digitAddress, value);
    endData();
}

void Max7219Driver::sendData(uint8_t digitAddress, uint8_t value) {
    hspi->transfer(digitAddress);
    hspi->transfer(value);
}
