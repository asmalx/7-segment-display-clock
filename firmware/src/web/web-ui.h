#pragma once

#if defined(ESP32)
#include <WebServer.h>
#include <ESPmDNS.h>
typedef WebServer WebServer_t;
#else
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
typedef ESP8266WebServer WebServer_t;
#endif

#include "settings/application-config.h"
#include "logger.h"

/*
The web pages.

Station mode, http://clock.local:
  /            start page (live values, 24 h charts)
  /api/status  the start page data as JSON
  /configure   settings form
  /wifi        stored networks: add, remove
  /status      log history (plain text)

Setup access point:
  /            stored networks: add (then restart), remove
*/
class WebUi
{
public:
    // statusJson gives the /api/status body
    WebUi(ApplicationConfig &cfg, Logger &log, String (*statusJson)())
        : config(cfg), logger(log), statusJson(statusJson), server(80) {}

    void begin(bool station);

    // call in the main loop
    void loop();

private:
    ApplicationConfig &config;
    Logger &logger;
    String (*statusJson)();
    WebServer_t server;
    bool station = false;

    void handleWifi();
    void handleSettings();
    const char *readSettingsForm(ApplicationConfigData &d);
};
