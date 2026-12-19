#include <gtest/gtest.h>

#include <string>

#include "log-history.h"

TEST(LogHistory, startsEmpty)
{
    LogHistory<64> h;
    EXPECT_STREQ(h.c_str(), "");
    EXPECT_EQ(h.size(), 0u);
}

TEST(LogHistory, keepsLinesInOrder)
{
    LogHistory<64> h;
    h.append("one\n");
    h.append("two\n");
    EXPECT_STREQ(h.c_str(), "one\ntwo\n");
}

TEST(LogHistory, dropsOldestWholeLines)
{
    LogHistory<16> h;
    h.append("aaaa\n");   // 5
    h.append("bbbb\n");   // 10
    h.append("cccc\n");   // 15
    h.append("dddd\n");   // needs 4 more: "aaaa\n" goes
    EXPECT_STREQ(h.c_str(), "bbbb\ncccc\ndddd\n");
}

TEST(LogHistory, neverExceedsCapacity)
{
    LogHistory<32> h;
    for (int i = 0; i < 1000; i++)
    {
        h.append(("line " + std::to_string(i) + "\n").c_str());
        ASSERT_LE(h.size(), 32u);
        ASSERT_EQ(std::string(h.c_str()).size(), h.size());
    }
    EXPECT_EQ(std::string(h.c_str()).substr(h.size() - 9), "line 999\n");
}

// the old logger looped forever on a line longer than the history
TEST(LogHistory, lineLongerThanCapacityKeepsItsEnd)
{
    LogHistory<16> h;
    h.append("old\n");
    std::string longLine(100, 'x');
    longLine += "END\n";
    h.append(longLine.c_str());

    EXPECT_EQ(h.size(), 16u);
    EXPECT_EQ(std::string(h.c_str()), longLine.substr(longLine.size() - 16));

    h.append("next\n");
    EXPECT_LE(h.size(), 16u);
    EXPECT_EQ(std::string(h.c_str()).substr(h.size() - 5), "next\n");
}

TEST(LogHistory, lineExactlyCapacity)
{
    LogHistory<8> h;
    h.append("1234567\n");
    EXPECT_STREQ(h.c_str(), "1234567\n");
    h.append("ab\n");
    EXPECT_STREQ(h.c_str(), "ab\n");
}

TEST(LogHistory, textWithoutNewlines)
{
    LogHistory<8> h;
    h.append("abcdef");
    h.append("ghij");
    EXPECT_LE(h.size(), 8u);
    EXPECT_EQ(std::string(h.c_str()).substr(h.size() - 4), "ghij");
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
