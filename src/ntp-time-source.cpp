#include "ntp-time-source.h"

#include <Arduino.h>
#include <time.h>

#if defined(ESP8266)
#include <coredecls.h> // settimeofday_cb()
#elif defined(ESP32)
#include <esp_sntp.h>
#endif

volatile bool NtpTimeSource::synced = false;

void NtpTimeSource::begin(const char *tz, const char *server)
{
#if defined(ESP8266)
    settimeofday_cb([](bool fromSntp) {
        if (fromSntp)
            synced = true;
    });
    configTime(tz, server); // sets TZ, starts SNTP, does not block
#elif defined(ESP32)
    sntp_set_time_sync_notification_cb([](struct timeval *) { synced = true; });
    configTzTime(tz, server); // sets TZ, starts SNTP, does not block
#endif
}

bool NtpTimeSource::takeSyncedTime(time_t &out)
{
    if (!synced)
        return false;
    synced = false;
    out = time(nullptr);
    return true;
}
