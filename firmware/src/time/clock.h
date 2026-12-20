#pragma once
#include <Arduino.h>
#include <time.h>

#include "time-keeper.h"

#if defined(ESP8266)
#include <Ticker.h>
#elif defined(ESP32)
#include <driver/timer.h>
#endif

/*
Software clock driven by a 250 ms timer.

It keeps UTC seconds. getTime() converts to local time with the TZ rule
set by setenv("TZ", ...) / configTime(). The clock is only changed by
setEpoch() and stepEpoch(): see TimeKeeper. Resolution: 250 ms.
*/
class HardwareClock : public IEpochClock {
private:
    static HardwareClock* instance;

    volatile time_t epoch = 0;
    volatile uint8_t flag250 = 0;

    // never set: the running time for the drift measurement
    volatile uint32_t ticks = 0;          // 250 ms ticks since start
    volatile uint32_t lastTickMicros = 0; // micros() at the last tick

#if defined(ESP8266)
    Ticker ticker;
#elif defined(ESP32)
    hw_timer_t* timer = nullptr;
    portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
#endif

    static void IRAM_ATTR onTickISR();

public:
    HardwareClock();

    // Starts the 250 ms timer. The time is unknown (epoch 0) until setEpoch().
    void initialize();

    // local time
    tm getTime();

    // 0..3: quarter of the current second
    uint8_t event250millis();

    // IEpochClock: UTC seconds
    time_t getEpoch() override;
    void setEpoch(time_t utc, uint32_t micros) override;
    void stepEpoch(int32_t seconds) override;
    int64_t runningUs() override;
};
