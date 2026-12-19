#include <gtest/gtest.h>

#include "ring-history.h"

TEST(RingHistory, emptyAtStart)
{
    RingHistory<int, 4> h;
    EXPECT_EQ(h.size(), 0u);
    EXPECT_EQ(h.capacity(), 4u);
}

TEST(RingHistory, oldestFirstBeforeWrap)
{
    RingHistory<int, 4> h;
    h.push(1);
    h.push(2);
    ASSERT_EQ(h.size(), 2u);
    EXPECT_EQ(h.at(0), 1);
    EXPECT_EQ(h.at(1), 2);
}

// the old getHistory(idx) returned the raw slot: after a wrap, index 0
// was a recent sample, not the oldest
TEST(RingHistory, oldestFirstAfterWrap)
{
    RingHistory<int, 4> h;
    for (int v = 1; v <= 10; v++)
        h.push(v);
    ASSERT_EQ(h.size(), 4u);
    EXPECT_EQ(h.at(0), 7);
    EXPECT_EQ(h.at(1), 8);
    EXPECT_EQ(h.at(2), 9);
    EXPECT_EQ(h.at(3), 10);
}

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

TEST(RingHistory, clear)
{
    RingHistory<int, 3> h;
    h.push(1);
    h.push(2);
    h.clear();
    EXPECT_EQ(h.size(), 0u);
    h.push(5);
    EXPECT_EQ(h.at(0), 5);
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
