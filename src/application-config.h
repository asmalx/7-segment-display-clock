#pragma once
#include <Arduino.h>
#include <EEPROM.h>

#include "config-record.h"

class ApplicationConfig {
private:
    static const int EEPROM_ADDR = 0;
    static const int EEPROM_SIZE = 512;   // enough for future expansions, but consider to extend

    ApplicationConfigData data;
    ConfigLoadResult lastLoad = ConfigLoadResult::Defaults;

public:
    ApplicationConfig();

    void initialize();     // initializes EEPROM and loads stored data
    void load();      // loads settings from EEPROM (defaults if blank or damaged)
    void save();      // writes data to EEPROM

    ApplicationConfigData& get();
    ConfigLoadResult loadResult() const { return lastLoad; }

    void setWiFi(const char* ssid, const char* password);

    // returns false (and changes nothing) for an invalid location
    bool setWeather(float lat, float lon);
};
