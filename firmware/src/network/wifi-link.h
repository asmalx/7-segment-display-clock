#pragma once

#if defined(ESP32)
#include <WiFi.h>
#else
#include <ESP8266WiFi.h>
#endif

#include "settings/application-config.h"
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
    uint32_t changedMs = 0;
    bool retryActive = false; // AP mode: the station is trying a network
    uint32_t lostMs = 0;      // station mode: when the connection was lost, 0 = connected
    uint32_t pauseMs = RETRY_PAUSE_MS; // AP mode: before the next retry

    bool connectAtStartup();
    bool connect(uint8_t network);
    void startNetwork(uint8_t network);
    void startAccessPoint();
    void retryInAccessPoint();
    void watchStation();

    static const uint32_t CONNECT_TIMEOUT_MS = 10000;

    // The station scans all channels while it searches the network, and the
    // AP shares the radio: phones on the setup AP drop. So the station tries
    // only in short windows, and never while a phone is on the setup AP.
    static const uint32_t RETRY_WINDOW_MS = 15000;
    static const uint32_t RETRY_PAUSE_MS = 120000;
    static const uint32_t FORCED_SETUP_MS = 600000;

    static const uint32_t LOST_BEFORE_SWITCH_MS = 60000;
    static const uint32_t SWITCH_EVERY_MS = 20000;
};
