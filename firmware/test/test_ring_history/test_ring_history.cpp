#include <gtest/gtest.h>

#include "ring-history.h"

TEST(RingHistory, emptyAtStart)
{
    RingHistory<int, 4> h;
    EXPECT_EQ(h.size(), 0u);
}

// oldest first at every fill level, before and after the wrap (the old
// getHistory(idx) returned the raw slot: after a wrap, index 0 was recent)
TEST(RingHistory, everyFillLevelIsOrdered)
{
    RingHistory<int, 5> h;
    for (int n = 1; n <= 23; n++)
    {
        h.push(n);
        const size_t expected = n < 5 ? n : 5;
        ASSERT_EQ(h.size(), expected);
        for (size_t i = 0; i < h.size(); i++)
            ASSERT_EQ(h.at(i), n - (int)h.size() + 1 + (int)i) << "n=" << n << " i=" << i;
    }
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
