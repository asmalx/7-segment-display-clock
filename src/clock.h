#pragma once
#include <Arduino.h>
#include <time.h>

#if defined(ESP8266)
#include <Ticker.h>
#elif defined(ESP32)
#include <driver/timer.h>
#endif

class HardwareClock {
private:
    static HardwareClock* instance;

    volatile time_t epoch = 0;
    volatile uint8_t flag250 = 0;

#if defined(ESP8266)
    Ticker ticker;
#elif defined(ESP32)
    hw_timer_t* timer = nullptr;
    portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
#endif

    // ISR handler
#if defined(ESP32)
    static void IRAM_ATTR onTickISR();
#elif defined(ESP8266)
    static void onTickISR();
#endif

public:
    HardwareClock();
    void initialize();
    void begin(const tm& t);

    tm getTime();
    uint8_t event250millis();
    void correctTime(const tm& t);
};
