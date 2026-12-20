#include "display/max7219driver.h"
#include "config/board-config.h"

Max7219Driver::Max7219Driver(uint32_t clockHz)
    : settings(clockHz, MSBFIRST, SPI_MODE0)
{
#if defined(ESP32)
    spi = new SPIClass(VSPI);
#elif defined(ESP8266)
    spi = &SPI;
#endif
}

void Max7219Driver::connect() {
#if defined(ESP32)
    spi->begin(PIN_DISPLAY_SCK, PIN_DISPLAY_MISO, PIN_DISPLAY_MOSI, PIN_DISPLAY_CS);
#else
    spi->begin();
#endif
    pinMode(PIN_DISPLAY_CS, OUTPUT);
    digitalWrite(PIN_DISPLAY_CS, HIGH);
}

void Max7219Driver::beginData() {
    spi->beginTransaction(settings);
    digitalWrite(PIN_DISPLAY_CS, LOW);
}

void Max7219Driver::endData() {
    digitalWrite(PIN_DISPLAY_CS, HIGH);
    delayMicroseconds(1);
    spi->endTransaction();
}

void Max7219Driver::sendData(uint8_t digitAddress, uint8_t value) {
    spi->transfer(digitAddress);
    spi->transfer(value);
}
