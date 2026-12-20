#ifndef WIFI_PORTAL_H
#define WIFI_PORTAL_H

// ESP32
#if defined(ESP32) || defined(ARDUINO_ARCH_ESP32)

    #include <WiFi.h>
    #include <WebServer.h>
    #include <ESPmDNS.h>
    #include <HTTPUpdateServer.h>
    #include <Update.h>
    typedef WebServer WebServer_t;
    typedef HTTPUpdateServer UpdateServer_t;

// ESP8266
#elif defined(ESP8266) || defined(ARDUINO_ARCH_ESP8266)

    #include <ESP8266WiFi.h>
    #include <ESP8266WebServer.h>
    #include <ESP8266mDNS.h>
    #include <ESP8266HTTPUpdateServer.h>
    #include <Updater.h>
    typedef ESP8266WebServer WebServer_t;
    typedef ESP8266HTTPUpdateServer UpdateServer_t;

#endif

#include "application-config.h"
#include "logger.h"

/*
Wi-Fi and the web pages.

- Station mode with the stored network: status and settings pages,
  http://clock.local, firmware update (web page /update and PlatformIO)
- Setup access point (AP_SSID) when no network is stored or it cannot be
  reached: a form for the network name and password
*/
class WifiPortal
{
private:
    ApplicationConfig &config;
    Logger &logger;
    WebServer_t server;
    UpdateServer_t updateServer;

    // text for the time part of /status
    String (*timeStatus)() = nullptr;

    // JSON for /api/status and the start page
    String (*statusJson)() = nullptr;

    // Paths
    static constexpr const char *PATH_WIFI_SETUP = "/setup";    // AP mode WiFi form
    static constexpr const char *PATH_STATUS = "/status";       // STA
    static constexpr const char *PATH_CONFIGURE = "/configure"; // STA
    static constexpr const char *PATH_UPDATE = "/update";       // STA
    static constexpr const char *PATH_API_STATUS = "/api/status"; // STA

    // --- helpers ---
    bool hasStoredWiFi() const;
    bool tryConnectSTA();    // only connects, no HTTP
    void startSTAHttp();     // STA HTTP, mDNS, firmware update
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
    void setupSTAHandlers(); // /, /api/status, /status, /configure
    void handleSettings();
    const char *readSettingsForm(ApplicationConfigData &d);

public:
    WifiPortal(ApplicationConfig &cfg, Logger &log)
        : config(cfg), logger(log), server(80) {}

    // initialize all networking logic:
    //   1) try STA
    //   2) if fail → AP provisioning
    void initialize();

    // must be called in main loop
    void loop();

    // provides the time lines for /status
    // call before initialize()
    void setTimeStatusProvider(String (*provider)()) { timeStatus = provider; }
    void setStatusJsonProvider(String (*provider)()) { statusJson = provider; }

    // Called while a firmware update is written, from inside loop(): the
    // main loop does not run then. total can be the free space, not the
    // size of the new firmware (web upload on the ESP8266).
    void setUpdateProgress(void (*progress)(size_t done, size_t total)) { Update.onProgress(progress); }
};

#endif // WIFI_PORTAL_H
