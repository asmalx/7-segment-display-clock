#pragma once

#include <stdint.h>

/*
Pins and buses. Change this file for a different board or wiring.
*/

#if defined(ESP32)
// VSPI with custom pins
constexpr uint8_t PIN_DISPLAY_CS = 16;
constexpr uint8_t PIN_DISPLAY_SCK = 14;
constexpr uint8_t PIN_DISPLAY_MISO = 19; // not connected: the MAX7219 does not answer
constexpr uint8_t PIN_DISPLAY_MOSI = 23;
#elif defined(ESP8266)
// The ESP8266 has one SPI bus with fixed pins: SCK = GPIO14, MOSI = GPIO13.
// Only the chip select pin can be chosen.
constexpr uint8_t PIN_DISPLAY_CS = 16;
#endif

// MAX7219: up to 10 MHz. A slow clock is more robust on the chain of 24
// chips with board-to-board wires.
constexpr uint32_t DISPLAY_SPI_HZ = 500000;

// I2C bus of the AHT20 and BMP280
constexpr uint8_t PIN_I2C_SDA = 4;
constexpr uint8_t PIN_I2C_SCL = 5;

// 74880 is the boot ROM's speed on the ESP8266: its boot messages and the
// log are readable with one setting
constexpr uint32_t SERIAL_BAUD = 74880;
