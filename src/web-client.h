#ifndef WEB_CLIENT_H
#define WEB_CLIENT_H

// ESP32
#if defined(ESP32) || defined(ARDUINO_ARCH_ESP32)

    #include <WiFi.h>
    #include <WebServer.h>
    #include <HTTPClient.h>
    #include <ESPmDNS.h>
    typedef WebServer WebServer_t;

// ESP8266
#elif defined(ESP8266) || defined(ARDUINO_ARCH_ESP8266)

    #include <ESP8266WiFi.h>
    #include <ESP8266WebServer.h>
    #include <ESP8266HTTPClient.h>
    #include <ESP8266mDNS.h>
    typedef ESP8266WebServer WebServer_t;

#endif

#include <functional>

#include "application-config.h"
#include "logger.h"
#include "formatter.h"

class EthernetClient
{
private:
    ApplicationConfig &config;
    Logger &logger;
    WebServer_t server;
    DataFormatter fmt;

    // text for the time part of /status
    std::function<String()> timeStatus;

    // AP SSID/pass
    static constexpr const char *AP_SSID = "ClockSetup";
    static constexpr const char *AP_PASSWORD = "11111111";

    // STA hostname (mDNS)
    static constexpr const char *STA_HOSTNAME = "clock";

    // Paths
    static constexpr const char *PATH_WIFI_SETUP = "/setup";    // AP mode WiFi form
    static constexpr const char *PATH_STATUS = "/status";       // STA
    static constexpr const char *PATH_CONFIGURE = "/configure"; // STA

    // --- helpers ---
    bool hasStoredWiFi() const;
    bool tryConnectSTA();    // only connects, no HTTP
    void startSTAHttp();     // STA HTTP + mDNS
    void startAP();          // AP WiFi + HTTP (and STA retry if WiFi is stored)

    // setup AP is running while the stored network is retried
    bool apWithStaRetry = false;
    bool staRetryActive = false;
    uint32_t staRetryChangedMs = 0;
    bool staMode = false;

    // The station scans all channels while it searches the network, and the
    // AP shares the radio: phones on the setup AP drop. So the station tries
    // only in short windows, and never while a phone is on the setup AP.
    static const uint32_t STA_RETRY_WINDOW_MS = 15000;
    static const uint32_t STA_RETRY_PAUSE_MS = 120000;

    void retryStoredNetwork();
    void setupAPHandlers();  // /, /setup
    void setupSTAHandlers(); // /status, /configure, /

public:
    EthernetClient(ApplicationConfig &cfg, Logger &log)
        : config(cfg), logger(log), server(80) {}

    // initialize all networking logic:
    //   1) try STA
    //   2) if fail → AP provisioning
    void initialize();

    // must be called in main loop
    void loop();

    // provides the time lines for /status
    void setTimeStatusProvider(std::function<String()> provider) { timeStatus = provider; }
};

#endif // WEB_CLIENT_H
