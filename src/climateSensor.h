#pragma once

#include "IClimateSensor.h"
#include "sensor-filter.h"
#include <Arduino.h>
#include <Wire.h>

#include <Adafruit_AHTX0.h>
#include <Adafruit_BMP280.h>

/*
AHT20 (temperature, humidity) + BMP280 (pressure) on one I2C bus.

All readings go through SensorFilter: range check, median, spike
rejection. A value is NaN while it is unknown (sensor missing or failing).
A sensor that is not found is searched again every 30 s.
*/
class EnvSensorAHT20BMP280 : public IEnvSensor {
private:
    static const uint8_t SDA_PIN = 4;
    static const uint8_t SCL_PIN = 5;
    static const uint32_t INIT_RETRY_MS = 30000;

    // Sensors
    Adafruit_AHTX0 aht20;
    Adafruit_BMP280 bmp280;
    bool ahtReady = false;
    bool bmpReady = false;
    uint32_t lastInitTryMs = 0;

    // Filters: valid range from the datasheets, max change per sample (1 s)
    SensorFilter temperature{-40.0f, 85.0f, 2.0f};
    SensorFilter humidity{0.0f, 100.0f, 10.0f};
    SensorFilter pressure{300.0f, 1100.0f, 5.0f};

    // 24-hour history
    static const uint8_t HISTORY = 64;
    EnvSample history[HISTORY];
    uint8_t historyPos = 0;

    // history timer
    uint32_t lastHistoryMillis = 0;
    const uint32_t historyPeriod = 24UL * 3600000UL / HISTORY;

    bool initAht();
    bool initBmp();
    void readAht();
    void readBmp();
    void appendHistory(const EnvSample& s);

public:
    void initialize() override;
    void update() override;
    void reset() override;

    // NaN while unknown
    float getTemperature() override { return temperature.value(); }
    float getHumidity()    override { return humidity.value(); }
    float getPressure()    override { return pressure.value(); }

    bool isAhtReady() const { return ahtReady; }
    bool isBmpReady() const { return bmpReady; }

    uint8_t historySize() override { return HISTORY; }
    EnvSample getHistory(uint8_t idx) override;
};
