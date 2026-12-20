#include "time/rtc-store.h"

#include <Arduino.h>

#if defined(ESP8266)

extern "C" {
#include <user_interface.h> // rst_info, REASON_*
}

bool resetKeepsTime()
{
    switch (ESP.getResetInfoPtr()->reason)
    {
    case REASON_WDT_RST:
    case REASON_EXCEPTION_RST:
    case REASON_SOFT_WDT_RST:
    case REASON_SOFT_RESTART:
        return true;
    default: // power-on, reset button / upload, deep sleep
        return false;
    }
}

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

#include <esp_system.h>

bool resetKeepsTime()
{
    switch (esp_reset_reason())
    {
    case ESP_RST_SW:
    case ESP_RST_PANIC:
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
        return true;
    default: // power-on, reset button / upload, brownout, deep sleep
        return false;
    }
}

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
