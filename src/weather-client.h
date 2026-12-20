#pragma once

#include <Arduino.h>

#include "application-config.h"
#include "logger.h"

/*
Current outdoor weather from Open-Meteo (free, no key, plain HTTP) for the
location in the settings. Fetched every 15 minutes in station mode, again
after 2 minutes if it failed. Nothing is fetched while the location is
0/0 (not set).

A fetch blocks the loop for up to about 3 s (usually some 100 ms).
*/
class WeatherClient
{
public:
    WeatherClient(const ApplicationConfig &config, Logger &logger) : config(config), logger(logger) {}

    // call in loop()
    void loop();

    // a result of the last 2 hours
    bool hasData() const;

    float temperature() const { return temperatureC; }
    int code() const { return weatherCode; } // WMO weather code
    uint32_t ageMinutes() const { return (millis() - lastSuccessMs) / 60000; }

private:
    static const uint32_t INTERVAL_MS = 15UL * 60 * 1000;
    static const uint32_t RETRY_MS = 2UL * 60 * 1000;
    static const uint32_t MAX_AGE_MS = 2UL * 3600 * 1000;
    static const uint16_t TIMEOUT_MS = 3000;

    const ApplicationConfig &config;
    Logger &logger;

    bool have = false;
    float temperatureC = NAN;
    int weatherCode = -1;
    uint32_t lastSuccessMs = 0;
    uint32_t nextFetchMs = 10000; // first fetch 10 s after start
    float fetchedLat = 0, fetchedLon = 0;

    bool fetch(float lat, float lon);
};
