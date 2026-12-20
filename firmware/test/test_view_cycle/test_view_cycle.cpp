#include <gtest/gtest.h>

#include <vector>

#include "view-cycle.h"

static const uint8_t DURATIONS[] = {60, 10, 10, 5};

// the old loop used "seconds > limit": each view ran one second too long
TEST(ViewCycle, eachViewLastsExactlyItsDuration)
{
    ViewCycle v(DURATIONS, 4);
    for (int round = 0; round < 3; round++)
        for (uint8_t view = 0; view < 4; view++)
        {
            ASSERT_EQ(v.current(), view);
            for (uint8_t s = 1; s < DURATIONS[view]; s++)
            {
                ASSERT_FALSE(v.tick());
                ASSERT_EQ(v.current(), view);
            }
            ASSERT_TRUE(v.tick());
        }
}

TEST(ViewCycle, fullCycleIs85Seconds)
{
    ViewCycle v(DURATIONS, 4);
    int changes = 0;
    for (int s = 0; s < 85; s++)
        changes += v.tick();
    EXPECT_EQ(changes, 4);
    EXPECT_EQ(v.current(), 0);
}

TEST(ViewCycle, singleView)
{
    const uint8_t one[] = {2};
    ViewCycle v(one, 1);
    EXPECT_FALSE(v.tick());
    EXPECT_TRUE(v.tick());
    EXPECT_EQ(v.current(), 0);
}

TEST(ViewCycle, viewsWithZeroSecondsAreSkipped)
{
    const uint8_t d[] = {3, 0, 2, 0};
    ViewCycle v(d, 4);
    std::vector<uint8_t> seen;
    for (int s = 0; s < 10; s++)
    {
        v.tick();
        seen.push_back(v.current());
    }
    // 3 s view 0, 2 s view 2, ...
    EXPECT_EQ(seen, (std::vector<uint8_t>{0, 0, 2, 2, 0, 0, 0, 2, 2, 0}));
}

TEST(ViewCycle, onlyOneViewShownStaysOnIt)
{
    const uint8_t d[] = {0, 0, 4, 0};
    ViewCycle v(d, 4);
    EXPECT_EQ(v.current(), 2); // views with 0 s are not shown, also at the start
    for (int s = 0; s < 20; s++)
    {
        v.tick();
        ASSERT_EQ(v.current(), 2);
    }
}

TEST(ViewCycle, changedDurationAppliesAtOnce)
{
    uint8_t d[] = {60, 10};
    ViewCycle v(d, 2);
    v.tick();
    d[0] = 0; // the clock view is turned off while it is shown
    v.tick();
    EXPECT_EQ(v.current(), 1);
}

TEST(NightHours, sameHourMeansOff)
{
    for (uint8_t h = 0; h < 24; h++)
        EXPECT_FALSE(isInHours(h, 7, 7));
}

TEST(NightHours, withinOneDay)
{
    EXPECT_FALSE(isInHours(0, 1, 6));
    EXPECT_TRUE(isInHours(1, 1, 6));
    EXPECT_TRUE(isInHours(5, 1, 6));
    EXPECT_FALSE(isInHours(6, 1, 6));
}

TEST(NightHours, acrossMidnight)
{
    EXPECT_FALSE(isInHours(21, 22, 7));
    EXPECT_TRUE(isInHours(22, 22, 7));
    EXPECT_TRUE(isInHours(23, 22, 7));
    EXPECT_TRUE(isInHours(0, 22, 7));
    EXPECT_TRUE(isInHours(6, 22, 7));
    EXPECT_FALSE(isInHours(7, 22, 7));
    EXPECT_FALSE(isInHours(12, 22, 7));
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
