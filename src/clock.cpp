#include "clock.h"

HardwareClock* HardwareClock::instance = nullptr;

// -------------------------------------------------------------

HardwareClock::HardwareClock() {
    instance = this;
}

// -------------------------------------------------------------

void HardwareClock::initialize() {
    flag250 = 0;

#if defined(ESP8266)
    // 250 ms periodic ISR
    ticker.attach_ms(250, HardwareClock::onTickISR);

#elif defined(ESP32)
    // Use hardware timer
    timer = timerBegin(0, 80, true);         // 80 MHz / 80 = 1 MHz
    timerAttachInterrupt(timer, HardwareClock::onTickISR, true);
    timerAlarmWrite(timer, 250000, true);    // 250 ms
    timerAlarmEnable(timer);
#endif
}

// -------------------------------------------------------------

#if defined(ESP32)
void IRAM_ATTR HardwareClock::onTickISR()
#elif defined(ESP8266)
void HardwareClock::onTickISR()
#endif
{
    if (!instance) return;

#if defined(ESP32)
    portENTER_CRITICAL_ISR(&instance->mux);
#endif

    instance->flag250++;
    if (instance->flag250 >= 4) {
        instance->epoch++;
        instance->flag250 = 0;
    }

#if defined(ESP32)
    portEXIT_CRITICAL_ISR(&instance->mux);
#endif
}

// -------------------------------------------------------------

tm HardwareClock::getTime() {
    time_t copy = getEpoch();
    tm t;
    localtime_r(&copy, &t);
    return t;
}

// -------------------------------------------------------------

uint8_t HardwareClock::event250millis() {
    uint8_t f;
#if defined(ESP32)
    portENTER_CRITICAL(&mux);
    f = flag250;
    portEXIT_CRITICAL(&mux);
#else
    noInterrupts();
    f = flag250;
    interrupts();
#endif
    return f;
}

// -------------------------------------------------------------

time_t HardwareClock::getEpoch() {
    time_t copy;
#if defined(ESP32)
    portENTER_CRITICAL(&mux);
    copy = epoch;
    portEXIT_CRITICAL(&mux);
#else
    noInterrupts();
    copy = epoch;
    interrupts();
#endif
    return copy;
}

// -------------------------------------------------------------

void HardwareClock::setEpoch(time_t utc) {
#if defined(ESP32)
    portENTER_CRITICAL(&mux);
    epoch = utc;
    flag250 = 0;
    portEXIT_CRITICAL(&mux);
#else
    noInterrupts();
    epoch = utc;
    flag250 = 0;
    interrupts();
#endif
}
