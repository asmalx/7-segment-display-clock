#include <gtest/gtest.h>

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

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
