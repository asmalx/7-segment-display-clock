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

    // the quick-restart counter: the last EEPROM byte, outside the record
    uint8_t quickRestarts() const;
    void setQuickRestarts(uint8_t value);

    // Checks and saves all settings. Returns nullptr on success, else a
    // message for the user (nothing is changed then).
    const char *update(const ApplicationConfigData &candidate);
};
