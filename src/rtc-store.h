#pragma once

#include "time-keeper.h"

/*
Keeps a TimeSnapshot in RTC memory. The content survives every reset
except a power loss, also the reset button and a firmware upload. The time
is only valid after a reset that takes a moment: see resetKeepsTime().
*/

// true after a software restart, watchdog reset or crash. False after
// power-on, the reset button, an upload or deep sleep: the chip may have
// been stopped for any time, so the snapshot time would be wrong.
bool resetKeepsTime();

bool loadTimeSnapshot(TimeSnapshot &out);
void saveTimeSnapshot(const TimeSnapshot &snapshot);
