#pragma once
#include <Arduino.h>
#include <EEPROM.h>

#include "config-record.h"

// The settings in EEPROM (format: lib/settings/config-record.h).
class ApplicationConfig {
private:
    static const int EEPROM_ADDR = 0;
    static const int EEPROM_SIZE = 512;

    ApplicationConfigData data;

    void save();

public:
    ApplicationConfig();

    // loads the settings from EEPROM (defaults if blank or damaged)
    void initialize();

    const ApplicationConfigData &get() const { return data; }

    void setWiFi(const char *ssid, const char *password);

    // Checks and saves all settings. Returns nullptr on success, else a
    // message for the user (nothing is changed then).
    const char *update(const ApplicationConfigData &candidate);
};
