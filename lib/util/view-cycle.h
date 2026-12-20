#pragma once

#include <stdint.h>

/*
Rotates through the display views (clock, temperature, ...). Each view is
shown for its duration in seconds. Call tick() once per second.
*/
class ViewCycle
{
public:
    ViewCycle(const uint8_t *durationsSeconds, uint8_t views)
        : durations(durationsSeconds), views(views) {}

    uint8_t current() const { return view; }

    // one second passed; returns true if the view changed
    bool tick()
    {
        if (++seconds < durations[view])
            return false;
        seconds = 0;
        view = (view + 1) % views;
        return true;
    }

private:
    const uint8_t *durations;
    uint8_t views;
    uint8_t view = 0;
    uint8_t seconds = 0;
};
