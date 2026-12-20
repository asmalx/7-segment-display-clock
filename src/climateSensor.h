#pragma once

#include "ring-history.h"
#include "sensor-filter.h"
#include <Arduino.h>
#include <Wire.h>

#include <Adafruit_BMP280.h>

/*
AHT20 (temperature, humidity) + BMP280 (pressure) on one I2C bus.

All readings go through SensorFilter: range check, median, spike
rejection. A value is NaN while it is unknown (sensor missing or failing).
A sensor that is not found is searched again every 30 s.

Nothing here waits for a sensor: the AHT20 measurement is started in one
update() and read in the next (1 s later). A sensor that stops answering
cannot block the main loop.
*/
struct EnvSample {
    float temperature;   // Celsius
    float humidity;      // percent
    float pressure;      // hPa
};

class EnvSensorAHT20BMP280 {
private:
    static const uint8_t SDA_PIN = 4;
    static const uint8_t SCL_PIN = 5;
    static const uint32_t INIT_RETRY_MS = 30000;

    // Sensors
    Adafruit_BMP280 bmp280;
    bool ahtMeasuring = false; // a measurement was started, read it next time
    bool ahtReady = false;
    bool bmpReady = false;
    uint32_t lastInitTryMs = 0;

    // Filters: valid range from the datasheets, max change per sample (1 s)
    SensorFilter temperature{-40.0f, 85.0f, 2.0f};
    SensorFilter humidity{0.0f, 100.0f, 10.0f};
    SensorFilter pressure{300.0f, 1100.0f, 5.0f};

    // 24-hour history
    static const uint8_t HISTORY = 64;
    RingHistory<EnvSample, HISTORY> history;

    // history timer
    uint32_t lastHistoryMillis = 0;
    const uint32_t historyPeriod = 24UL * 3600000UL / HISTORY;

    bool initAht();
    bool ahtWrite(const uint8_t *cmd, uint8_t length);
    bool ahtRead(uint8_t *data, uint8_t length);
    bool initBmp();
    void readAht();
    void readBmp();

public:
    void initialize();

    // call once per second
    void update();

    // NaN while unknown
    float getTemperature() { return temperature.value(); }
    float getHumidity()    { return humidity.value(); }
    float getPressure()    { return pressure.value(); }

    bool isAhtReady() const { return ahtReady; }
    bool isBmpReady() const { return bmpReady; }

    // samples of the last 24 hours, at(0) is the oldest
    const RingHistory<EnvSample, HISTORY> &getHistory() const { return history; }
};
