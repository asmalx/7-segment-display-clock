#pragma once
#include <Arduino.h>
#include <EEPROM.h>


struct ApplicationConfigData {
    char ssid[32];
    char password[64];

    float weatherLat;
    float weatherLon;
};

class ApplicationConfig {
private:
    static const int EEPROM_ADDR = 0;
    static const int EEPROM_SIZE = 512;   // enough for future expansions, but consider to extend

    ApplicationConfigData data;

public:
    ApplicationConfig();

    void initialize();     // initializes EEPROM and loads stored data
    void load();      // loads WifiConfigData from EEPROM
    void save();      // writes data to EEPROM

    ApplicationConfigData& get();

    void setWiFi(const char* ssid, const char* password);
    void setWeather(float lat, float lon);
};
