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

#if defined(ESP32)
    // Use VSPI by default (works with custom pins)
    hspi = new SPIClass(VSPI);
    hspi->begin(clk, mi, mo, mCS);

#elif defined(ESP8266)
    // ESP8266 has one SPI bus; use global SPI instance
    hspi = &SPI;
    hspi->begin();  // pins are fixed: CLK=14, MISO=12, MOSI=13
    // Custom pins on ESP8266 require software SPI (not recommended)
#endif

    pinMode(mCS, OUTPUT);
    digitalWrite(mCS, HIGH);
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
