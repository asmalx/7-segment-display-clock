#include "time-keeper.h"

#include <math.h>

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

    clock.setEpoch(t, 0);
    clockWasSet();
    currentState = State::Restored;
    return true;
}

void TimeKeeper::clockWasSet()
{
    correctionStartUs = clock.runningUs();
    correctedSeconds = 0;
}

void TimeKeeper::correctDrift()
{
    // error since the clock was set: running time * rate, rounded to whole
    // seconds (the step comes at 0.5 s of error, so at most 0.5 s remain)
    const double elapsedUs = (double)(clock.runningUs() - correctionStartUs);
    const int32_t due = (int32_t)lround(elapsedUs * driftPpm() / 1e12);

    // a fast clock (+ppm) is stepped back
    if (due != correctedSeconds)
    {
        clock.stepEpoch(correctedSeconds - due);
        correctedSeconds = due;
    }
}

bool TimeKeeper::loop()
{
    time_t t;
    uint32_t micros = 0;
    if (!source.takeSyncedTime(t, micros))
    {
        // nothing new (for example no Wi-Fi): only the drift correction
        if (currentState != State::Unknown)
            correctDrift();
        return false;
    }

    if (!isPlausibleTime((int64_t)t) || micros > 999999)
    {
        rejectedCount++;
        return false;
    }

    drift.addSync((int64_t)t * 1000000 + micros, clock.runningUs());
    clock.setEpoch(t, micros);
    clockWasSet();
    currentState = State::Synced;
    lastSyncUs = clock.runningUs();
    syncCount++;
    return true;
}

TimeSnapshot TimeKeeper::snapshot()
{
    return makeTimeSnapshot(clock.getEpoch());
}

uint32_t TimeKeeper::secondsSinceSync() const
{
    // the 64-bit running time: millis() would wrap after 49.7 days
    return (uint32_t)((clock.runningUs() - lastSyncUs) / 1000000);
}
