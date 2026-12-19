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

    virtual uint8_t historySize() = 0;
    virtual EnvSample getHistory(uint8_t idx) = 0;

    virtual ~IEnvSensor() {}
};
