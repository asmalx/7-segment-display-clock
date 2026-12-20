#pragma once

#include <stdint.h>
#include <time.h>

/*
Time keeping without hardware dependencies.

The clock is changed only by a valid time from a time source (NTP) or by
a valid snapshot after a software reset. When no source is available
(no Wi-Fi), the clock keeps running and nothing changes it.
*/

// First and last accepted UTC time: 2024-01-01 00:00:00 .. 2099-12-31 23:59:59
// (64-bit: time_t is 32-bit on some platforms)
// ESP32 with Arduino-ESP32 2.x has a 32-bit time_t: there the time only
// works until 2038-01-19. Later samples are not representable and rejected.
static const int64_t TIME_VALID_FROM = 1704067200LL;
static const int64_t TIME_VALID_UNTIL = 4102444799LL;

// true if t can be a real current time (not 1970, not garbage)
bool isPlausibleTime(int64_t t);

// The running clock (UTC seconds).
class IEpochClock
{
public:
    virtual time_t getEpoch() = 0;
    virtual void setEpoch(time_t utc) = 0;
    virtual ~IEpochClock() {}
};

// A source of precise time, for example SNTP.
class ITimeSource
{
public:
    // Returns true once for each new synchronization, with the UTC time in `out`.
    virtual bool takeSyncedTime(time_t &out) = 0;
    virtual ~ITimeSource() {}
};

/*
Snapshot of the clock that survives a software reset (crash, watchdog,
ESP.restart()). It is stored in RTC memory, which is lost on power-off.
*/
struct TimeSnapshot
{
    uint32_t magic;
    uint32_t epochLow;
    uint32_t epochHigh;
    uint32_t checksum;
};

TimeSnapshot makeTimeSnapshot(time_t utc);

// true and `out` set if the snapshot is intact and holds a plausible time
bool readTimeSnapshot(const TimeSnapshot &snapshot, time_t &out);

class TimeKeeper
{
public:
    enum class State : uint8_t
    {
        Unknown,  // no valid time since power-on
        Restored, // time restored from a snapshot, not synchronized yet
        Synced,   // time from the time source
    };

    TimeKeeper(IEpochClock &clock, ITimeSource &source);

    // Call once at startup with the snapshot from RTC memory.
    // Returns true if the time was restored.
    bool restore(const TimeSnapshot &snapshot);

    // Call often (every loop). nowMs is millis().
    // Returns true if the clock was set from the time source.
    bool loop(uint32_t nowMs);

    // Snapshot of the current time, to store in RTC memory.
    TimeSnapshot snapshot();

    State state() const { return currentState; }
    bool isTimeKnown() const { return currentState != State::Unknown; }

    bool hasSynced() const { return syncCount > 0; }
    uint32_t secondsSinceSync(uint32_t nowMs) const;
    uint32_t syncs() const { return syncCount; }
    uint32_t rejectedSamples() const { return rejectedCount; }

private:
    IEpochClock &clock;
    ITimeSource &source;
    State currentState = State::Unknown;
    uint32_t lastSyncMs = 0;
    uint32_t syncCount = 0;
    uint32_t rejectedCount = 0;
};
