#pragma once

#if defined(ESP32)
#include <WiFi.h>
#else
#include <ESP8266WiFi.h>
#endif

#include "settings/application-config.h"
#include "wifi-schedule.h"
#include "logger.h"

/*
The Wi-Fi connection, with up to WIFI_NETWORKS stored networks.

- Startup: scan, then try the stored networks that were found, strongest
  signal first, then the others (hidden networks are not in a scan).
- None connects (or none is stored): start the setup access point
  (AP_SSID). The stored networks are retried in turn in the background,
  hidden ones too; when one connects, the clock restarts in station mode.
- Station mode, network lost for 1 min: try the next stored network every
  20 s until one connects.
- Forced setup (3 quick power cycles, quick-restarts.h): the setup access
  point without trying the stored networks; the retry starts after 10 min.
The timing is in lib/network/wifi-schedule.h (tested); this class does the
Wi-Fi calls.
*/
class WifiLink
{
public:
    WifiLink(ApplicationConfig &cfg, Logger &log) : config(cfg), logger(log) {}

    // Connects (blocks for a scan and up to 10 s per stored network) or starts the
    // setup access point. Returns true in station mode.
    bool begin(bool forceSetup);

    // call in the main loop
    void loop();

private:
    ApplicationConfig &config;
    Logger &logger;

    bool station = false;
    uint8_t current = 0; // the network tried last
    WifiSchedule schedule;

    bool connectAtStartup();
    bool connect(uint8_t network);
    void startNetwork(uint8_t network);
    void startNextNetwork();
    void startAccessPoint(bool forced);
    void retryInAccessPoint();
    void watchStation();

    static const uint32_t CONNECT_TIMEOUT_MS = 10000;
};
