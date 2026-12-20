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
    int64_t running = 0;

    time_t getEpoch() override { return epoch; }
    void setEpoch(time_t utc) override
    {
        epoch = utc;
        sets++;
    }
    int64_t runningUs() override { return running; }
};

// Delivers queued synchronizations. An empty queue means "no network".
class FakeTimeSource : public ITimeSource
{
public:
    std::deque<time_t> pending;
    uint32_t micros = 0; // fraction of every result

    bool takeSyncedTime(time_t &out, uint32_t &us) override
    {
        if (pending.empty())
            return false;
        out = pending.front();
        us = micros;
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
                        Drift
===================================================================
*/

static const int64_t HOUR_US = 3600LL * 1000000;

TEST(DriftEstimator, noEstimateBeforeTheMinimumBaseline)
{
    DriftEstimator d;
    EXPECT_FALSE(d.addSync(0, 0));
    EXPECT_FALSE(d.addSync(11 * HOUR_US, 11 * HOUR_US + 1000));
    EXPECT_FALSE(d.hasEstimate());
}

TEST(DriftEstimator, measuresAFastAndASlowClock)
{
    DriftEstimator fast;
    fast.addSync(0, 0);
    // 20 ppm fast: 24 h true time, 24 h + 1.728 s counted
    EXPECT_TRUE(fast.addSync(24 * HOUR_US, 24 * HOUR_US + 1728000));
    EXPECT_NEAR(fast.ppm(), 20.0, 0.001);
    EXPECT_NEAR(fast.baselineHours(), 24.0, 0.001);

    DriftEstimator slow;
    slow.addSync(1000, 5000);
    EXPECT_TRUE(slow.addSync(1000 + 12 * HOUR_US, 5000 + 12 * HOUR_US - 432000)); // -10 ppm
    EXPECT_NEAR(slow.ppm(), -10.0, 0.001);
}

TEST(DriftEstimator, networkDelayIsSmallAgainstTheBaseline)
{
    DriftEstimator d;
    d.addSync(0, 0);
    // a perfect clock, but the second sync arrived 50 ms late
    d.addSync(12 * HOUR_US + 50000, 12 * HOUR_US);
    EXPECT_LT(d.ppm(), 0.0);
    EXPECT_GT(d.ppm(), -1.2); // 50 ms / 12 h = 1.16 ppm
}

TEST(DriftEstimator, implausibleRateRestartsTheBaseline)
{
    DriftEstimator d;
    d.addSync(0, 0);
    EXPECT_FALSE(d.addSync(12 * HOUR_US, 13 * HOUR_US)); // 83000 ppm
    EXPECT_FALSE(d.hasEstimate());
    // the baseline starts again at the last pair
    EXPECT_TRUE(d.addSync(24 * HOUR_US, 25 * HOUR_US + 432000)); // +10 ppm from there
    EXPECT_NEAR(d.ppm(), 10.0, 0.001);
}

TEST(DriftEstimator, timeGoingBackRestartsTheBaseline)
{
    DriftEstimator d;
    d.addSync(100 * HOUR_US, 0);
    EXPECT_FALSE(d.addSync(50 * HOUR_US, 13 * HOUR_US));
    EXPECT_FALSE(d.hasEstimate());
}

TEST(DriftEstimator, longBaselineRestartsAndFollowsAChange)
{
    DriftEstimator d;
    d.addSync(0, 0);
    EXPECT_TRUE(d.addSync(72 * HOUR_US, 72 * HOUR_US + 2592000)); // +10 ppm, restart
    // the next 12 h at +30 ppm
    EXPECT_TRUE(d.addSync(84 * HOUR_US, 84 * HOUR_US + 2592000 + 1296000));
    EXPECT_NEAR(d.ppm(), 30.0, 0.001);
}

TEST_F(TimeKeeperTest, storedDriftCorrectsTheClockWithoutNetwork)
{
    keeper.setStoredDrift(20.0f); // the clock gains 1 s every 50000 s
    source.pending = {T_2025};
    keeper.loop(0);
    ASSERT_EQ(clock.epoch, T_2025);

    // the clock runs on by itself (fast): 50000 s counted
    clock.running = 50000LL * 1000000;
    clock.epoch = T_2025 + 50001;
    keeper.loop(1000);
    EXPECT_EQ(clock.epoch, T_2025 + 50000);

    // again: each second of error is corrected once
    keeper.loop(2000);
    EXPECT_EQ(clock.epoch, T_2025 + 50000);
    clock.running = 100000LL * 1000000;
    clock.epoch = T_2025 + 100001;
    keeper.loop(3000);
    EXPECT_EQ(clock.epoch, T_2025 + 100000);
}

TEST_F(TimeKeeperTest, slowClockIsSteppedForward)
{
    keeper.setStoredDrift(-10.0f);
    source.pending = {T_2025};
    keeper.loop(0);
    clock.running = 100000LL * 1000000; // 1 s lost
    clock.epoch = T_2025 + 99999;
    keeper.loop(1000);
    EXPECT_EQ(clock.epoch, T_2025 + 100000);
}

TEST_F(TimeKeeperTest, noCorrectionWhileTheTimeIsUnknown)
{
    keeper.setStoredDrift(100.0f);
    clock.running = 100000LL * 1000000;
    keeper.loop(0);
    EXPECT_EQ(clock.sets, 0);
}

TEST_F(TimeKeeperTest, ownEstimateReplacesTheStoredDrift)
{
    keeper.setStoredDrift(50.0f);
    source.pending = {T_2025};
    keeper.loop(0);
    EXPECT_DOUBLE_EQ(keeper.driftPpm(), 50.0);

    // 12 h later the clock counted 12 h + 0.432 s: +10 ppm
    clock.running = 12 * HOUR_US + 432000;
    source.pending = {T_2025 + 12 * 3600};
    keeper.loop(1000);
    EXPECT_TRUE(keeper.driftEstimate().hasEstimate());
    EXPECT_NEAR(keeper.driftPpm(), 10.0, 0.001);
}

TEST_F(TimeKeeperTest, syncFractionIsUsed)
{
    source.micros = 500000;
    source.pending = {T_2025};
    keeper.loop(0);
    // 12 h later, synced at a whole second: the clock counted 0.5 s less
    clock.running = 12 * HOUR_US - 500000;
    source.micros = 0;
    source.pending = {T_2025 + 12 * 3600};
    keeper.loop(1000);
    EXPECT_NEAR(keeper.driftPpm(), 0.0, 0.001);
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
