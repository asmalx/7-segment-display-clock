#pragma once
#include <stdint.h>

// The quick-restart count (lib/util/quick-restarts.h) in a file on the flash
// file system (LittleFS). A power cut while it is written keeps the old or
// the new value, and never touches the settings: the clock is switched off
// on purpose at this time. Without a file system the count is 0, so only
// the quick-restart gesture is lost.
uint8_t readQuickRestarts();
void writeQuickRestarts(uint8_t value);
