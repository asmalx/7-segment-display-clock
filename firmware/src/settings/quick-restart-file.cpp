#include "settings/quick-restart-file.h"

#include <LittleFS.h>

static const char *QUICK_RESTARTS_PATH = "/quick-restarts";

static bool fileSystemReady()
{
    static int8_t ready = -1; // not mounted yet
    if (ready < 0)
#ifdef ESP32
        ready = LittleFS.begin(true); // formats a blank partition
#else
        ready = LittleFS.begin(); // formats a blank partition
#endif
    return ready == 1;
}

uint8_t readQuickRestarts()
{
    if (!fileSystemReady() || !LittleFS.exists(QUICK_RESTARTS_PATH))
        return 0;
    File file = LittleFS.open(QUICK_RESTARTS_PATH, "r");
    const int value = file ? file.read() : -1;
    file.close();
    return value < 0 ? 0 : (uint8_t)value;
}

void writeQuickRestarts(uint8_t value)
{
    if (!fileSystemReady())
        return;
    File file = LittleFS.open(QUICK_RESTARTS_PATH, "w");
    if (file)
    {
        file.write(value);
        file.close();
    }
}
