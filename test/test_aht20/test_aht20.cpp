#include <gtest/gtest.h>

#include <string.h>

#include "aht20-protocol.h"

// builds a frame like the sensor does
static void makeFrame(uint8_t status, uint32_t rawHumidity, uint32_t rawTemperature, uint8_t frame[7])
{
    frame[0] = status;
    frame[1] = (uint8_t)(rawHumidity >> 12);
    frame[2] = (uint8_t)(rawHumidity >> 4);
    frame[3] = (uint8_t)(((rawHumidity & 0x0F) << 4) | ((rawTemperature >> 16) & 0x0F));
    frame[4] = (uint8_t)(rawTemperature >> 8);
    frame[5] = (uint8_t)rawTemperature;
    frame[6] = aht20::crc8(frame, 6);
}

// standard check value of CRC-8, poly 0x31, init 0xFF, no reflection
TEST(Aht20, crcCheckValue)
{
    const uint8_t text[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    EXPECT_EQ(aht20::crc8(text, sizeof(text)), 0xF7);
}

TEST(Aht20, parsesValues)
{
    uint8_t frame[7];
    // 50 % and 25 C: raw = value / range * 2^20
    makeFrame(0x1C, 524288, (uint32_t)((25.0 + 50.0) / 200.0 * 1048576), frame);
    float t = 0, h = 0;
    ASSERT_EQ(aht20::parse(frame, t, h), aht20::Result::Ok);
    EXPECT_NEAR(h, 50.0f, 0.001f);
    EXPECT_NEAR(t, 25.0f, 0.001f);
}

TEST(Aht20, rangeLimits)
{
    uint8_t frame[7];
    float t = 0, h = 0;
    makeFrame(0x18, 0, 0, frame);
    ASSERT_EQ(aht20::parse(frame, t, h), aht20::Result::Ok);
    EXPECT_FLOAT_EQ(h, 0.0f);
    EXPECT_FLOAT_EQ(t, -50.0f);

    makeFrame(0x18, 0xFFFFF, 0xFFFFF, frame);
    ASSERT_EQ(aht20::parse(frame, t, h), aht20::Result::Ok);
    EXPECT_NEAR(h, 100.0f, 0.001f);
    EXPECT_NEAR(t, 150.0f, 0.001f);
}

TEST(Aht20, busyFrameIsNotAValue)
{
    uint8_t frame[7];
    makeFrame(0x98, 524288, 400000, frame);
    float t = 1, h = 2;
    EXPECT_EQ(aht20::parse(frame, t, h), aht20::Result::Busy);
    EXPECT_FLOAT_EQ(t, 1);
    EXPECT_FLOAT_EQ(h, 2);
}

// a sensor that does not answer: the I2C bus reads 0xFF
TEST(Aht20, noAnswerIsBusy)
{
    uint8_t frame[7];
    memset(frame, 0xFF, sizeof(frame));
    float t, h;
    EXPECT_EQ(aht20::parse(frame, t, h), aht20::Result::Busy);
}

TEST(Aht20, everySingleBitErrorIsDetected)
{
    uint8_t good[7];
    makeFrame(0x1C, 400000, 300000, good);
    for (int bit = 8; bit < 7 * 8; bit++) // status bit errors may look busy instead
    {
        uint8_t frame[7];
        memcpy(frame, good, sizeof(frame));
        frame[bit / 8] ^= (uint8_t)(1 << (bit % 8));
        float t, h;
        ASSERT_EQ(aht20::parse(frame, t, h), aht20::Result::BadCrc) << "bit " << bit;
    }
}

TEST(Aht20, zeroFrameIsRejected)
{
    uint8_t frame[7] = {0};
    float t, h;
    EXPECT_EQ(aht20::parse(frame, t, h), aht20::Result::BadCrc);
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
