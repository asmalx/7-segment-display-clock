#include <gtest/gtest.h>

#include <math.h>

#include "sensor-filter.h"

// pressure in hPa: BMP280 range 300..1100, max 5 hPa change per sample
static SensorFilter pressureFilter() { return SensorFilter(300.0f, 1100.0f, 5.0f); }

TEST(SensorFilter, unknownWithoutSamples)
{
    SensorFilter f = pressureFilter();
    EXPECT_FALSE(f.isValid());
    EXPECT_TRUE(isnan(f.value()));
}

TEST(SensorFilter, firstValidSampleIsTheValue)
{
    SensorFilter f = pressureFilter();
    EXPECT_TRUE(f.add(1013.2f));
    EXPECT_TRUE(f.isValid());
    EXPECT_FLOAT_EQ(f.value(), 1013.2f);
}

TEST(SensorFilter, outOfRangeAndNanAreRejected)
{
    // values seen from a BMP280 that is not initialized or misread
    SensorFilter f = pressureFilter();
    const float bad[] = {NAN, 0.0f, -123.0f, -21474836.0f, 299.9f, 1100.1f, 42949672.0f, INFINITY, -INFINITY};
    for (float v : bad)
        EXPECT_FALSE(f.add(v)) << v;

    EXPECT_FALSE(f.isValid());
    EXPECT_EQ(f.rejected(), sizeof(bad) / sizeof(bad[0]));
}

TEST(SensorFilter, badSamplesDoNotChangeAValidValue)
{
    SensorFilter f = pressureFilter();
    for (int i = 0; i < 5; i++)
        f.add(1000.0f);

    f.add(NAN);
    f.add(-5.0f);
    f.add(70000.0f);

    EXPECT_FLOAT_EQ(f.value(), 1000.0f);
}

TEST(SensorFilter, singleSpikeInRangeIsRemoved)
{
    SensorFilter f = pressureFilter();
    for (int i = 0; i < 5; i++)
        f.add(1000.0f);

    EXPECT_FALSE(f.add(1090.0f)); // in range, but a jump of 90 hPa in 1 s
    f.add(1000.0f);
    EXPECT_FLOAT_EQ(f.value(), 1000.0f);
}

TEST(SensorFilter, medianSmoothsNoise)
{
    SensorFilter f = pressureFilter();
    const float samples[] = {1000.0f, 1001.0f, 999.0f, 1000.5f, 999.5f, 1004.0f, 1000.0f};
    for (float v : samples)
        f.add(v);
    EXPECT_NEAR(f.value(), 1000.0f, 0.5f);
}

TEST(SensorFilter, realStepChangeIsAcceptedAfterConfirmation)
{
    // for example: the first readings came while the sensor was warming up
    SensorFilter f = pressureFilter();
    for (int i = 0; i < 9; i++)
        f.add(950.0f);

    for (int i = 0; i < SensorFilter::CONFIRM_SAMPLES - 1; i++)
    {
        EXPECT_FALSE(f.add(1012.0f + 0.1f * i));
        EXPECT_FLOAT_EQ(f.value(), 950.0f);
    }
    EXPECT_TRUE(f.add(1012.4f));
    EXPECT_NEAR(f.value(), 1012.2f, 0.01f);
}

TEST(SensorFilter, inconsistentOutliersAreNotAccepted)
{
    SensorFilter f = pressureFilter();
    for (int i = 0; i < 9; i++)
        f.add(1000.0f);

    // random garbage in range, far from the value and from each other
    const float noise[] = {400.0f, 1090.0f, 650.0f, 820.0f, 1080.0f, 330.0f, 900.0f, 500.0f};
    for (float v : noise)
        f.add(v);

    EXPECT_FLOAT_EQ(f.value(), 1000.0f);
}

TEST(SensorFilter, slowChangeIsFollowed)
{
    SensorFilter f = pressureFilter();
    float p = 1000.0f;
    for (int i = 0; i < 200; i++)
    {
        f.add(p);
        p += 0.2f; // weather front: steady rise
    }
    EXPECT_NEAR(f.value(), p, 2.0f);
}

TEST(SensorFilter, valueBecomesUnknownAfterRepeatedFailures)
{
    SensorFilter f = pressureFilter();
    f.add(1000.0f);

    for (int i = 0; i < SensorFilter::MAX_FAILURES - 1; i++)
    {
        f.addFailure();
        EXPECT_TRUE(f.isValid());
    }
    f.addFailure();
    EXPECT_FALSE(f.isValid());
    EXPECT_TRUE(isnan(f.value()));

    // the sensor comes back
    EXPECT_TRUE(f.add(1001.0f));
    EXPECT_FLOAT_EQ(f.value(), 1001.0f);
}

TEST(SensorFilter, successfulReadResetsTheFailureCount)
{
    SensorFilter f = pressureFilter();
    f.add(1000.0f);
    for (int round = 0; round < 5; round++)
    {
        for (int i = 0; i < SensorFilter::MAX_FAILURES - 1; i++)
            f.addFailure();
        f.add(1000.0f);
    }
    EXPECT_TRUE(f.isValid());
}

TEST(SensorFilter, temperatureAndHumidityRanges)
{
    SensorFilter t(-40.0f, 85.0f, 2.0f);
    EXPECT_TRUE(t.add(-12.5f));
    EXPECT_FALSE(t.add(-45.0f));

    SensorFilter h(0.0f, 100.0f, 10.0f);
    EXPECT_TRUE(h.add(0.0f));
    EXPECT_FALSE(h.add(100.5f));
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
