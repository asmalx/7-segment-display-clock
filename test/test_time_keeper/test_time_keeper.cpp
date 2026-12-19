#include <gtest/gtest.h>

#include <deque>

#include "time-keeper.h"

/*
===================================================================
                        Test doubles
===================================================================
*/

class FakeClock : public IEpochClock
{
public:
    time_t epoch = 0;
    int sets = 0;

    time_t getEpoch() override { return epoch; }
    void setEpoch(time_t utc) override
    {
        epoch = utc;
        sets++;
    }
};

// Delivers queued synchronizations. An empty queue means "no network".
class FakeTimeSource : public ITimeSource
{
public:
    std::deque<time_t> pending;

    bool takeSyncedTime(time_t &out) override
    {
        if (pending.empty())
            return false;
        out = pending.front();
        pending.pop_front();
        return true;
    }
};

static const time_t T_2025 = 1750000000; // 2025-06-15 15:06:40 UTC

class TimeKeeperTest : public ::testing::Test
{
protected:
    FakeClock clock;
    FakeTimeSource source;
    TimeKeeper keeper{clock, source};
};

/*
===================================================================
                        Plausibility
===================================================================
*/

TEST(PlausibleTime, acceptsCurrentYears)
{
    EXPECT_TRUE(isPlausibleTime(1704067200));  // 2024-01-01
    EXPECT_TRUE(isPlausibleTime(T_2025));
    EXPECT_TRUE(isPlausibleTime(4102444799LL)); // 2099-12-31 23:59:59
}

TEST(PlausibleTime, rejectsUnsetAndGarbageValues)
{
    EXPECT_FALSE(isPlausibleTime(0));            // 1970: SNTP not synced yet
    EXPECT_FALSE(isPlausibleTime(-1));
    EXPECT_FALSE(isPlausibleTime(1704067199));   // 2023-12-31 23:59:59
    EXPECT_FALSE(isPlausibleTime(4102444800LL)); // 2100
    EXPECT_FALSE(isPlausibleTime(-2208988800LL)); // 1900: mktime() of an empty tm
}

/*
===================================================================
                        No network: the clock is never changed
===================================================================
*/

TEST_F(TimeKeeperTest, unknownAtPowerOn)
{
    EXPECT_EQ(keeper.state(), TimeKeeper::State::Unknown);
    EXPECT_FALSE(keeper.isTimeKnown());
    EXPECT_FALSE(keeper.hasSynced());
}

TEST_F(TimeKeeperTest, withoutTimeSourceTheClockIsNeverChanged)
{
    clock.epoch = T_2025;
    keeper.restore(makeTimeSnapshot(T_2025));
    clock.sets = 0;

    // one day of loops every 50 ms with no network
    for (uint32_t ms = 0; ms < 24u * 3600u * 1000u; ms += 50)
        EXPECT_FALSE(keeper.loop(ms));

    EXPECT_EQ(clock.sets, 0);
    EXPECT_EQ(clock.epoch, T_2025);
    EXPECT_EQ(keeper.state(), TimeKeeper::State::Restored);
}

TEST_F(TimeKeeperTest, invalidSyncResultsAreRejected)
{
    clock.epoch = T_2025;
    keeper.restore(makeTimeSnapshot(T_2025));
    clock.sets = 0;

    source.pending = {0, -1, 86400, 1000000000, (time_t)-2208988800LL};
    for (int i = 0; i < 5; i++)
        EXPECT_FALSE(keeper.loop(1000 * i));

    EXPECT_EQ(clock.sets, 0);
    EXPECT_EQ(clock.epoch, T_2025);
    EXPECT_EQ(keeper.rejectedSamples(), 5u);
    EXPECT_FALSE(keeper.hasSynced());
}

/*
===================================================================
                        Synchronization
===================================================================
*/

TEST_F(TimeKeeperTest, validSyncSetsTheClockOnce)
{
    source.pending = {T_2025};

    EXPECT_TRUE(keeper.loop(5000));
    EXPECT_FALSE(keeper.loop(5050)); // no new sync

    EXPECT_EQ(clock.epoch, T_2025);
    EXPECT_EQ(clock.sets, 1);
    EXPECT_EQ(keeper.state(), TimeKeeper::State::Synced);
    EXPECT_TRUE(keeper.isTimeKnown());
    EXPECT_EQ(keeper.syncs(), 1u);
}

TEST_F(TimeKeeperTest, laterSyncCorrectsDrift)
{
    source.pending = {T_2025};
    keeper.loop(0);
    clock.epoch += 3600 + 7; // one hour later, the clock is 7 s fast

    source.pending = {T_2025 + 3600};
    EXPECT_TRUE(keeper.loop(3600 * 1000));
    EXPECT_EQ(clock.epoch, T_2025 + 3600);
    EXPECT_EQ(keeper.syncs(), 2u);
}

TEST_F(TimeKeeperTest, networkLossAfterSyncKeepsTheClock)
{
    source.pending = {T_2025};
    keeper.loop(0);
    clock.epoch = T_2025 + 600; // the clock runs on

    for (uint32_t ms = 1000; ms < 3600u * 1000u; ms += 50)
        keeper.loop(ms);

    EXPECT_EQ(clock.epoch, T_2025 + 600);
    EXPECT_EQ(keeper.state(), TimeKeeper::State::Synced);
}

TEST_F(TimeKeeperTest, secondsSinceSync)
{
    source.pending = {T_2025};
    keeper.loop(10000);
    EXPECT_EQ(keeper.secondsSinceSync(10000), 0u);
    EXPECT_EQ(keeper.secondsSinceSync(70000), 60u);
}

TEST_F(TimeKeeperTest, secondsSinceSyncAcrossMillisOverflow)
{
    source.pending = {T_2025};
    keeper.loop(0xFFFFFFFFu - 4999); // 5 s before millis() wraps
    EXPECT_EQ(keeper.secondsSinceSync(5000), 10u);
}

/*
===================================================================
                        Snapshot (survives software resets)
===================================================================
*/

TEST(TimeSnapshotTest, roundTrip)
{
    time_t out = 0;
    EXPECT_TRUE(readTimeSnapshot(makeTimeSnapshot(T_2025), out));
    EXPECT_EQ(out, T_2025);
}

TEST(TimeSnapshotTest, randomMemoryIsRejected)
{
    // RTC memory after power-on holds random data
    const TimeSnapshot patterns[] = {
        {0, 0, 0, 0},
        {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF},
        {0x12345678, (uint32_t)T_2025, 0, 0x9ABCDEF0},
    };
    for (const TimeSnapshot &s : patterns)
    {
        time_t out = 42;
        EXPECT_FALSE(readTimeSnapshot(s, out));
        EXPECT_EQ(out, 42);
    }
}

TEST(TimeSnapshotTest, corruptedSnapshotIsRejected)
{
    TimeSnapshot s = makeTimeSnapshot(T_2025);
    s.epochLow ^= 0x100; // one bit changed
    time_t out;
    EXPECT_FALSE(readTimeSnapshot(s, out));
}

TEST(TimeSnapshotTest, implausibleTimeIsRejected)
{
    time_t out;
    EXPECT_FALSE(readTimeSnapshot(makeTimeSnapshot(0), out));
}

TEST_F(TimeKeeperTest, restoreFromValidSnapshot)
{
    EXPECT_TRUE(keeper.restore(makeTimeSnapshot(T_2025)));
    EXPECT_EQ(clock.epoch, T_2025);
    EXPECT_EQ(keeper.state(), TimeKeeper::State::Restored);
    EXPECT_TRUE(keeper.isTimeKnown());
    EXPECT_FALSE(keeper.hasSynced());
}

TEST_F(TimeKeeperTest, restoreFromInvalidSnapshotLeavesClockUnknown)
{
    TimeSnapshot garbage = {1, 2, 3, 4};
    EXPECT_FALSE(keeper.restore(garbage));
    EXPECT_EQ(clock.sets, 0);
    EXPECT_EQ(keeper.state(), TimeKeeper::State::Unknown);
}

TEST_F(TimeKeeperTest, snapshotHoldsTheCurrentClock)
{
    clock.epoch = T_2025 + 123;
    time_t out;
    ASSERT_TRUE(readTimeSnapshot(keeper.snapshot(), out));
    EXPECT_EQ(out, T_2025 + 123);
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
