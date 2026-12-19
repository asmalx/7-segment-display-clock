#pragma once

#include <stddef.h>
#include <stdint.h>

/*
AHT20 temperature/humidity sensor protocol (no Arduino, no I2C access).

Measurement: write TRIGGER (0xAC 0x33 0x00), wait at least 80 ms, read a
7-byte frame: status, 5 data bytes, CRC-8 (poly 0x31, init 0xFF).
*/
namespace aht20
{
    static const uint8_t ADDRESS = 0x38;

    static const uint8_t CMD_TRIGGER[3] = {0xAC, 0x33, 0x00};
    static const uint8_t CMD_CALIBRATE[3] = {0xBE, 0x08, 0x00};

    static const uint8_t STATUS_BUSY = 0x80;
    static const uint8_t STATUS_CALIBRATED = 0x08;

    static const size_t FRAME_SIZE = 7;

    enum class Result : uint8_t
    {
        Ok,
        Busy,   // measurement not finished (also: no answer, the bus reads 0xFF)
        BadCrc, // corrupted frame
    };

    uint8_t crc8(const uint8_t *data, size_t length);

    // temperature in Celsius, humidity in percent
    Result parse(const uint8_t frame[FRAME_SIZE], float &temperature, float &humidity);
}
