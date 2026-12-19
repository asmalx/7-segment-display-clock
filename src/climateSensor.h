#pragma once

#include "IClimateSensor.h"
#include <Arduino.h>
#include <Wire.h>

#include <Adafruit_AHTX0.h>          // NEW
#include <Adafruit_BMP280.h>         // unchanged

class EnvSensorAHT20BMP280 : public IEnvSensor {
private:
    // Sensors
    Adafruit_AHTX0 aht20;
    Adafruit_BMP280 bmp280;

    // Sliding window filter
    static const uint8_t K = 16;
    EnvSample window[K];
    uint8_t windowCount = 0;
    uint8_t windowPos   = 0;

    // Last filtered sample
    EnvSample filtered = {NAN, NAN, NAN};

    // 24-hour history
    static const uint8_t HISTORY = 64;
    EnvSample history[HISTORY];
    uint8_t historyPos = 0;

    // history timer
    uint32_t lastHistoryMillis = 0;
    const uint32_t historyPeriod = 24UL * 3600000UL / HISTORY;

    float computeAvg(const float arr[], uint8_t n);
    void appendHistory(const EnvSample& s);

public:
    void initialize() override;
    void update() override;
    void reset() override;

    float getTemperature() override { return filtered.temperature; }
    float getHumidity()    override { return filtered.humidity; }
    float getPressure()    override { return filtered.pressure; }

    uint8_t historySize() override { return HISTORY; }
    EnvSample getHistory(uint8_t idx) override;
};
