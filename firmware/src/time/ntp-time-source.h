#pragma once

#include "time-keeper.h"

/*
SNTP in the background. The SDK synchronizes the system time (about once
per hour) when Wi-Fi is connected. Without Wi-Fi nothing happens and
takeSyncedTime() returns false.
*/
class NtpTimeSource : public ITimeSource
{
public:
    // tz: POSIX TZ rule, for example "EET-2EEST,M3.5.0/3,M10.5.0/4"
    void begin(const char *tz, const char *server);

    bool takeSyncedTime(time_t &out, uint32_t &micros) override;

private:
    static volatile bool synced;
};
