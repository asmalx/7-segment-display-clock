#include "time-keeper.h"

static const uint32_t SNAPSHOT_MAGIC = 0x7C10C4A5;

bool isPlausibleTime(int64_t t)
{
    return t >= TIME_VALID_FROM && t <= TIME_VALID_UNTIL;
}

static uint32_t snapshotChecksum(const TimeSnapshot &s)
{
    // simple mix, enough to detect random RTC memory content
    uint32_t c = 0x5A5A5A5A;
    c = (c ^ s.magic) * 16777619u;
    c = (c ^ s.epochLow) * 16777619u;
    c = (c ^ s.epochHigh) * 16777619u;
    return c;
}

TimeSnapshot makeTimeSnapshot(time_t utc)
{
    TimeSnapshot s;
    uint64_t v = (uint64_t)(int64_t)utc;
    s.magic = SNAPSHOT_MAGIC;
    s.epochLow = (uint32_t)(v & 0xFFFFFFFFu);
    s.epochHigh = (uint32_t)(v >> 32);
    s.checksum = snapshotChecksum(s);
    return s;
}

bool readTimeSnapshot(const TimeSnapshot &snapshot, time_t &out)
{
    if (snapshot.magic != SNAPSHOT_MAGIC || snapshot.checksum != snapshotChecksum(snapshot))
        return false;

    int64_t t = (int64_t)(((uint64_t)snapshot.epochHigh << 32) | snapshot.epochLow);
    if (!isPlausibleTime(t) || (int64_t)(time_t)t != t)
        return false; // implausible or does not fit into time_t

    out = (time_t)t;
    return true;
}

TimeKeeper::TimeKeeper(IEpochClock &clock, ITimeSource &source) : clock(clock), source(source) {}

bool TimeKeeper::restore(const TimeSnapshot &snapshot)
{
    time_t t;
    if (!readTimeSnapshot(snapshot, t))
        return false;

    clock.setEpoch(t);
    currentState = State::Restored;
    return true;
}

bool TimeKeeper::loop(uint32_t nowMs)
{
    time_t t;
    if (!source.takeSyncedTime(t))
        return false; // nothing new (for example no Wi-Fi): keep the clock as it is

    if (!isPlausibleTime((int64_t)t))
    {
        rejectedCount++;
        return false;
    }

    clock.setEpoch(t);
    currentState = State::Synced;
    lastSyncMs = nowMs;
    syncCount++;
    return true;
}

TimeSnapshot TimeKeeper::snapshot()
{
    return makeTimeSnapshot(clock.getEpoch());
}

uint32_t TimeKeeper::secondsSinceSync(uint32_t nowMs) const
{
    // unsigned subtraction is correct across the millis() overflow
    return (nowMs - lastSyncMs) / 1000;
}
