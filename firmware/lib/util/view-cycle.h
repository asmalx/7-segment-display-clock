#pragma once

#include <stdint.h>

/*
Rotates through the display views (clock, temperature, ...). Each view is
shown for its duration in seconds; a view with 0 seconds is skipped. Call
tick() once per second. The durations are read on every tick, so a change
applies at once.
*/
class ViewCycle
{
public:
    // starts with the first view that is shown
    ViewCycle(const uint8_t *durationsSeconds, uint8_t views)
        : durations(durationsSeconds), views(views)
    {
        while (view + 1 < views && durations[view] == 0)
            view++;
    }

    uint8_t current() const { return view; }

    // one second passed; returns true when a new view period starts
    bool tick()
    {
        if (++seconds < durations[view])
            return false;
        seconds = 0;

        // the next view that is shown; the same one if no other is
        uint8_t next = view;
        for (uint8_t i = 0; i < views; i++)
        {
            next = (next + 1) % views;
            if (durations[next] > 0)
                break;
        }
        view = next;
        return true;
    }

private:
    const uint8_t *durations;
    uint8_t views;
    uint8_t view = 0;
    uint8_t seconds = 0;
};

// true if hour (0..23) is in [from, to), across midnight if from > to.
// from == to: never.
inline bool isInHours(uint8_t hour, uint8_t from, uint8_t to)
{
    if (from == to)
        return false;
    if (from < to)
        return hour >= from && hour < to;
    return hour >= from || hour < to;
}
