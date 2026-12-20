#include <gtest/gtest.h>

#include <vector>

#include "quick-restarts.h"

// the stored byte over a sequence of starts; true where setup is forced
static std::vector<bool> starts(uint8_t stored, int n, bool runLongEachTime)
{
    std::vector<bool> forced;
    for (int i = 0; i < n; i++)
    {
        bool force = false;
        stored = countQuickRestart(stored, force);
        forced.push_back(force);
        if (runLongEachTime)
            stored = 0; // ran for QUICK_RESTART_MS
    }
    return forced;
}

TEST(QuickRestarts, thirdQuickStartForcesSetup)
{
    EXPECT_EQ(starts(0, 3, false), (std::vector<bool>{false, false, true}));
}

TEST(QuickRestarts, countStartsAgainAfterForcing)
{
    EXPECT_EQ(starts(0, 6, false), (std::vector<bool>{false, false, true, false, false, true}));
}

TEST(QuickRestarts, normalStartsNeverForce)
{
    EXPECT_EQ(starts(0, 5, true), std::vector<bool>(5, false));
}

TEST(QuickRestarts, newChipAndGarbageCountAsTheFirstStart)
{
    for (int stored : {0xFF, 3, 200})
    {
        bool force = true;
        EXPECT_EQ(countQuickRestart((uint8_t)stored, force), 1) << stored;
        EXPECT_FALSE(force);
    }
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
