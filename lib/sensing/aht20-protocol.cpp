#include "aht20-protocol.h"

namespace aht20
{
    uint8_t crc8(const uint8_t *data, size_t length)
    {
        uint8_t crc = 0xFF;
        for (size_t i = 0; i < length; i++)
        {
            crc ^= data[i];
            for (uint8_t bit = 0; bit < 8; bit++)
                crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
        }
        return crc;
    }

    Result parse(const uint8_t frame[FRAME_SIZE], float &temperature, float &humidity)
    {
        if (frame[0] & STATUS_BUSY)
            return Result::Busy;
        if (crc8(frame, FRAME_SIZE - 1) != frame[FRAME_SIZE - 1])
            return Result::BadCrc;

        const uint32_t rawHumidity = ((uint32_t)frame[1] << 12) | ((uint32_t)frame[2] << 4) | (frame[3] >> 4);
        const uint32_t rawTemperature = ((uint32_t)(frame[3] & 0x0F) << 16) | ((uint32_t)frame[4] << 8) | frame[5];

        humidity = rawHumidity * 100.0f / 1048576.0f;
        temperature = rawTemperature * 200.0f / 1048576.0f - 50.0f;
        return Result::Ok;
    }
}
