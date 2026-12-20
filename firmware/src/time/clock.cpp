#include "time/clock.h"

HardwareClock* HardwareClock::instance = nullptr;

// time_t can be 64-bit (ESP8266): reading or writing it may not be atomic
#if defined(ESP32)
#define CLOCK_LOCK() portENTER_CRITICAL(&mux)
#define CLOCK_UNLOCK() portEXIT_CRITICAL(&mux)
#else
#define CLOCK_LOCK() noInterrupts()
#define CLOCK_UNLOCK() interrupts()
#endif

HardwareClock::HardwareClock() {
    instance = this;
}

void HardwareClock::initialize() {
#if defined(ESP8266)
    ticker.attach_ms(250, HardwareClock::onTickISR);
#elif defined(ESP32)
    timer = timerBegin(0, 80, true);         // 80 MHz / 80 = 1 MHz
    timerAttachInterrupt(timer, HardwareClock::onTickISR, true);
    timerAlarmWrite(timer, 250000, true);    // 250 ms
    timerAlarmEnable(timer);
#endif
}

void IRAM_ATTR HardwareClock::onTickISR() {
#if defined(ESP32)
    portENTER_CRITICAL_ISR(&instance->mux);
#endif
    instance->ticks++;
    instance->lastTickMicros = micros();
    if (++instance->flag250 >= 4) {
        instance->epoch++;
        instance->flag250 = 0;
    }
#if defined(ESP32)
    portEXIT_CRITICAL_ISR(&instance->mux);
#endif
}

tm HardwareClock::getTime() {
    time_t copy = getEpoch();
    tm t;
    localtime_r(&copy, &t);
    return t;
}

uint8_t HardwareClock::event250millis() {
    return flag250; // one byte: atomic
}

time_t HardwareClock::getEpoch() {
    CLOCK_LOCK();
    time_t copy = epoch;
    CLOCK_UNLOCK();
    return copy;
}

int64_t HardwareClock::runningUs() {
    CLOCK_LOCK();
    const uint32_t t = ticks;
    const uint32_t since = micros() - lastTickMicros;
    CLOCK_UNLOCK();
    // the ticks give the rate; micros() only the position inside one tick
    return (int64_t)t * 250000 + (since < 250000 ? since : 249999);
}

// The quarter counter gets the fraction of the second, so the next second
// starts within 250 ms of the true one (before: up to 1 s late).
void HardwareClock::setEpoch(time_t utc, uint32_t micros) {
    CLOCK_LOCK();
    epoch = utc;
    flag250 = micros < 1000000 ? micros / 250000 : 0;
    CLOCK_UNLOCK();
}

// Keeps the quarter counter: a drift step moves exactly whole seconds.
// (A step with setEpoch() lost 0.375 s on average.)
void HardwareClock::stepEpoch(int32_t seconds) {
    CLOCK_LOCK();
    epoch += seconds;
    CLOCK_UNLOCK();
}
