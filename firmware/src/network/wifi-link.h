#pragma once

#if defined(ESP32)
#include <WiFi.h>
#else
#include <ESP8266WiFi.h>
#endif

#include "settings/application-config.h"
#include "logger.h"

/*
The Wi-Fi connection.

- A network is stored: connect to it as a station.
- No network is stored, or it cannot be reached: start the setup access
  point (AP_SSID). The stored network is still retried in the background;
  when it connects, the clock restarts in station mode.
*/
class WifiLink
{
public:
    WifiLink(ApplicationConfig &cfg, Logger &log) : config(cfg), logger(log) {}

    // Connects (blocks for up to 15 s) or starts the setup access point.
    // Returns true in station mode.
    bool begin();

    // call in the main loop
    void loop();

private:
    ApplicationConfig &config;
    Logger &logger;

    bool connect();
    void startAccessPoint();
    void retryStoredNetwork();

    // setup AP is running while the stored network is retried
    bool retrying = false;
    bool retryActive = false;
    uint32_t retryChangedMs = 0;

    // The station scans all channels while it searches the network, and the
    // AP shares the radio: phones on the setup AP drop. So the station tries
    // only in short windows, and never while a phone is on the setup AP.
    static const uint32_t RETRY_WINDOW_MS = 15000;
    static const uint32_t RETRY_PAUSE_MS = 120000;
};
