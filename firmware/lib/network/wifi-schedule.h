#pragma once

#include <stddef.h>
#include <stdint.h>

/*
When WifiLink tries which stored network: the timing rules without the
radio (no Arduino), so they are tested on the PC. WifiLink calls one of the
two functions in each loop and carries out the action.

Setup access point (AP) mode, with stored networks: the station tries the
next network for RETRY_WINDOW_MS after each pause (RETRY_PAUSE_MS; the first
FORCED_SETUP_MS after forced setup). The station scans all channels while
it searches, and the AP shares the radio: phones on the AP drop. So it
never tries while a phone is on the AP, and a phone that joins stops a try.

Station mode: after LOST_BEFORE_SWITCH_MS without a connection, the next
network every SWITCH_EVERY_MS (with one network the system reconnects by
itself).

The times are millis() values: the unsigned differences are correct across
its overflow.
*/
enum class WifiAction : uint8_t
{
    None,
    TryNext,     // start the next stored network
    StopTrying,  // AP mode: disconnect the station, the AP keeps running
    Lost,        // station mode: the connection was just lost
    Reconnected, // station mode: connected again after a loss
};

class WifiSchedule
{
public:
    static const uint32_t RETRY_WINDOW_MS = 15000;
    static const uint32_t RETRY_PAUSE_MS = 120000;
    static const uint32_t FORCED_SETUP_MS = 600000;
    static const uint32_t LOST_BEFORE_SWITCH_MS = 60000;
    static const uint32_t SWITCH_EVERY_MS = 20000;

    // the AP was started; forced: by the quick-restart gesture
    void accessPointStarted(uint32_t now, bool forced)
    {
        changedMs = now;
        trying = false;
        pauseMs = forced ? FORCED_SETUP_MS : RETRY_PAUSE_MS;
    }

    WifiAction accessPoint(uint32_t now, bool phoneOnAP)
    {
        if (trying && (phoneOnAP || now - changedMs >= RETRY_WINDOW_MS))
        {
            trying = false;
            changedMs = now;
            return WifiAction::StopTrying;
        }
        if (!trying && !phoneOnAP && now - changedMs >= pauseMs)
        {
            pauseMs = RETRY_PAUSE_MS;
            trying = true;
            changedMs = now;
            return WifiAction::TryNext;
        }
        return WifiAction::None;
    }

    WifiAction station(uint32_t now, bool connected, size_t networks)
    {
        if (connected)
        {
            const bool wasLost = lost;
            lost = false;
            return wasLost ? WifiAction::Reconnected : WifiAction::None;
        }
        if (!lost)
        {
            lost = true;
            lostMs = now;
            return WifiAction::Lost;
        }
        if (networks > 1 && now - lostMs >= LOST_BEFORE_SWITCH_MS && now - changedMs >= SWITCH_EVERY_MS)
        {
            changedMs = now;
            return WifiAction::TryNext;
        }
        return WifiAction::None;
    }

private:
    uint32_t changedMs = 0; // the last try started or stopped
    uint32_t pauseMs = RETRY_PAUSE_MS;
    bool trying = false;    // AP mode: the station is trying a network
    bool lost = false;      // station mode
    uint32_t lostMs = 0;
};
