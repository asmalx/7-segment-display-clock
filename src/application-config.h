#pragma once
#include <Arduino.h>
#include <EEPROM.h>

#include "config-record.h"

class ApplicationConfig {
private:
    static const int EEPROM_ADDR = 0;
    static const int EEPROM_SIZE = 512;

    ApplicationConfigData data;

public:
    ApplicationConfig();

    // loads the settings from EEPROM (defaults if blank or damaged)
    void initialize();
    void save();

    ApplicationConfigData& get();

    void setWiFi(const char* ssid, const char* password);

    // returns false (and changes nothing) for an invalid location
    bool setWeather(float lat, float lon);
};
