#include <gtest/gtest.h>

#include "wifi-schedule.h"

using A = WifiAction;
static const uint32_t S = 1000;

/*
===================================================================
                Setup access point: retrying the stored networks
===================================================================
*/

TEST(WifiScheduleAccessPoint, triesForAWindowAfterEachPause)
{
    WifiSchedule w;
    w.accessPointStarted(0, false);
    EXPECT_EQ(w.accessPoint(119 * S, false), A::None);
    EXPECT_EQ(w.accessPoint(120 * S, false), A::TryNext);   // after 2 min
    EXPECT_EQ(w.accessPoint(134 * S, false), A::None);
    EXPECT_EQ(w.accessPoint(135 * S, false), A::StopTrying); // 15 s window
    EXPECT_EQ(w.accessPoint(254 * S, false), A::None);
    EXPECT_EQ(w.accessPoint(255 * S, false), A::TryNext);   // 2 min pause again
}

TEST(WifiScheduleAccessPoint, neverTriesWhileAPhoneIsOnTheAccessPoint)
{
    WifiSchedule w;
    w.accessPointStarted(0, false);
    for (uint32_t t = 0; t < 3600 * S; t += S)
        ASSERT_EQ(w.accessPoint(t, true), A::None) << t;
    EXPECT_EQ(w.accessPoint(3600 * S, false), A::TryNext); // the phone left
}

TEST(WifiScheduleAccessPoint, aPhoneThatJoinsStopsATryAtOnce)
{
    WifiSchedule w;
    w.accessPointStarted(0, false);
    ASSERT_EQ(w.accessPoint(120 * S, false), A::TryNext);
    EXPECT_EQ(w.accessPoint(121 * S, true), A::StopTrying);
    EXPECT_EQ(w.accessPoint(300 * S, true), A::None);
    EXPECT_EQ(w.accessPoint(301 * S, false), A::TryNext); // pause counted from the stop
}

TEST(WifiScheduleAccessPoint, forcedSetupWaits10MinutesFirst)
{
    WifiSchedule w;
    w.accessPointStarted(0, true);
    EXPECT_EQ(w.accessPoint(599 * S, false), A::None);
    EXPECT_EQ(w.accessPoint(600 * S, false), A::TryNext);
    EXPECT_EQ(w.accessPoint(615 * S, false), A::StopTrying);
    EXPECT_EQ(w.accessPoint(735 * S, false), A::TryNext); // then the normal 2 min
}

TEST(WifiScheduleAccessPoint, acrossTheMillisOverflow)
{
    WifiSchedule w;
    const uint32_t start = 0xFFFFFFFFu - 60 * S;
    w.accessPointStarted(start, false);
    EXPECT_EQ(w.accessPoint(start + 119 * S, false), A::None);
    EXPECT_EQ(w.accessPoint(start + 120 * S, false), A::TryNext); // wrapped value
}

/*
===================================================================
                Station mode: switching networks
===================================================================
*/

TEST(WifiScheduleStation, connectedDoesNothing)
{
    WifiSchedule w;
    for (uint32_t t = 0; t < 600 * S; t += S)
        ASSERT_EQ(w.station(t, true, 3), A::None);
}

TEST(WifiScheduleStation, switchesAfterAMinuteThenEvery20Seconds)
{
    WifiSchedule w;
    const uint32_t t0 = 1000 * S;
    EXPECT_EQ(w.station(t0, false, 3), A::Lost); // once
    EXPECT_EQ(w.station(t0 + S, false, 3), A::None);
    EXPECT_EQ(w.station(t0 + 59 * S, false, 3), A::None);
    EXPECT_EQ(w.station(t0 + 60 * S, false, 3), A::TryNext);
    EXPECT_EQ(w.station(t0 + 79 * S, false, 3), A::None);
    EXPECT_EQ(w.station(t0 + 80 * S, false, 3), A::TryNext);
    EXPECT_EQ(w.station(t0 + 81 * S, true, 3), A::Reconnected);
    EXPECT_EQ(w.station(t0 + 82 * S, true, 3), A::None);
}

TEST(WifiScheduleStation, aNewLossWaitsAMinuteAgain)
{
    WifiSchedule w;
    w.station(0, false, 2);
    ASSERT_EQ(w.station(60 * S, false, 2), A::TryNext);
    w.station(61 * S, true, 2);
    EXPECT_EQ(w.station(100 * S, false, 2), A::Lost);
    EXPECT_EQ(w.station(159 * S, false, 2), A::None);
    EXPECT_EQ(w.station(160 * S, false, 2), A::TryNext);
}

TEST(WifiScheduleStation, oneNetworkIsNeverSwitched)
{
    WifiSchedule w;
    EXPECT_EQ(w.station(0, false, 1), A::Lost);
    for (uint32_t t = S; t < 3600 * S; t += S)
        ASSERT_EQ(w.station(t, false, 1), A::None) << t; // the system reconnects by itself
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
