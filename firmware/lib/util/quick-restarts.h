#pragma once

#include <stdint.h>

/*
Three quick power cycles start the Wi-Fi setup access point, also when a
stored network is in range: so a new network can be added without one.

A file that survives power loss counts the starts. The application stores
countQuickRestart()'s result at startup and 0 after QUICK_RESTART_MS of
running, so only starts that follow each other quickly add up.
*/
static const uint8_t QUICK_RESTARTS_FOR_SETUP = 3;
static const uint32_t QUICK_RESTART_MS = 10000;

// stored: the count read at startup (0 if there is none). Returns the value to store.
inline uint8_t countQuickRestart(uint8_t stored, bool &forceSetup)
{
    const uint8_t count = stored < QUICK_RESTARTS_FOR_SETUP ? stored + 1 : 1;
    forceSetup = count >= QUICK_RESTARTS_FOR_SETUP;
    return forceSetup ? 0 : count;
}
