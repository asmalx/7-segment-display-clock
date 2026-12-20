#pragma once

#include "time-keeper.h"

/*
Keeps a TimeSnapshot in RTC memory. The content survives software resets
(crash, watchdog, ESP.restart()) but not a power loss.
*/
bool loadTimeSnapshot(TimeSnapshot &out);
void saveTimeSnapshot(const TimeSnapshot &snapshot);
