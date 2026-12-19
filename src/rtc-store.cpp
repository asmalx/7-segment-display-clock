#include "rtc-store.h"

#include <Arduino.h>

#if defined(ESP8266)

// RTC user memory is addressed in 4-byte blocks. The first 128 bytes are
// used by the OTA boot loader, so start after them.
static const uint32_t SNAPSHOT_BLOCK = 64;

bool loadTimeSnapshot(TimeSnapshot &out)
{
    return ESP.rtcUserMemoryRead(SNAPSHOT_BLOCK, (uint32_t *)&out, sizeof(out));
}

void saveTimeSnapshot(const TimeSnapshot &snapshot)
{
    ESP.rtcUserMemoryWrite(SNAPSHOT_BLOCK, (uint32_t *)&snapshot, sizeof(snapshot));
}

#elif defined(ESP32)

// RTC slow memory, not initialized at boot: keeps its content over resets
RTC_NOINIT_ATTR static TimeSnapshot rtcSnapshot;

bool loadTimeSnapshot(TimeSnapshot &out)
{
    out = rtcSnapshot;
    return true;
}

void saveTimeSnapshot(const TimeSnapshot &snapshot)
{
    rtcSnapshot = snapshot;
}

#endif
