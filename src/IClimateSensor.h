#pragma once
#include <Arduino.h>

struct EnvSample {
    float temperature;   // Celsius
    float humidity;      // Percent
    float pressure;      // hPa
};

class IEnvSensor {
public:
    virtual void initialize() = 0;
    virtual void update() = 0;      // call periodically (e.g., 1 Hz)
    virtual void reset() = 0;

    virtual float getTemperature() = 0;
    virtual float getHumidity() = 0;
    virtual float getPressure() = 0;

    // number of stored history samples
    virtual uint8_t historySize() = 0;
    // idx 0 is the oldest sample, historySize() - 1 the newest
    virtual EnvSample getHistory(uint8_t idx) = 0;

    virtual ~IEnvSensor() {}
};
