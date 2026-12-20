#pragma once

#include <stdint.h>
#include <stddef.h>

#include "settings-defaults.h"

/*
Settings stored in EEPROM (no Arduino dependency).

A record has a magic number, a version, its size and a checksum at its
end. A blank (0xFF) or damaged EEPROM is detected and gives default
settings, so the device starts the Wi-Fi setup instead of reading garbage
as a network name.

New fields are only added at the end of ApplicationConfigData. A shorter
record from an older firmware (version 2 or later) is then still valid:
its fields are read, the new ones get their defaults.
*/

struct ApplicationConfigData {
    // version 2
    char ssid[33];       // up to 32 bytes (Wi-Fi limit), UTF-8
    char password[64];

    float weatherLat;
    float weatherLon;

    // version 3
    char timeZone[48];   // POSIX TZ rule
    uint8_t brightness;  // 0..15
    uint8_t nightBrightness;
    uint8_t nightFromHour; // 0..23; from == to: no night dimming
    uint8_t nightToHour;
    uint8_t viewSeconds[4]; // clock .. pressure; 0 = view not shown

    // version 4
    float driftPpm;      // measured clock rate error, + = fast; -500..500

    // version 5
    uint8_t outdoorSeconds; // the outdoor weather view; 0 = not shown
    uint8_t reserved5[3];   // zero
};

// seconds of view v (0 = not shown); the views are in two fields
uint8_t viewSecondsOf(const ApplicationConfigData &d, View v);
void setViewSeconds(ApplicationConfigData &d, View v, uint8_t seconds);

struct StoredConfig {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    ApplicationConfigData data;
    uint32_t checksum;
};

// default settings: no Wi-Fi, location 0/0, settings-defaults.h
void configDefaults(ApplicationConfigData &out);

// fills magic, version, size and checksum
StoredConfig sealConfig(const ApplicationConfigData &data);

enum class ConfigLoadResult : uint8_t {
    Valid,     // record intact
    Migrated,  // older format (an older or version 1 record, or no header at all), accepted
    Defaults,  // blank or damaged: defaults used
};

/*
Reads the EEPROM content (at least sizeof(StoredConfig) bytes).
`out` always gets usable settings: strings are terminated, numbers valid.
*/
ConfigLoadResult loadConfig(const uint8_t *eeprom, size_t length, ApplicationConfigData &out);

// latitude -90..90, longitude -180..180, not NaN
bool isValidLocation(float lat, float lon);

// a network name: 1..32 bytes of valid UTF-8, no control characters
bool isValidSsid(const char *ssid);

// empty (open network) or 8..63 printable characters (WPA2)
bool isValidPassword(const char *password);

// strict decimal number such as "50.45" or "-3.7"; false for text, empty, NaN
bool parseCoordinate(const char *text, float &out);

// strict whole number 0..max, such as "12"; false for text, empty, signs
bool parseNumber(const char *text, uint8_t max, uint8_t &out);

// a POSIX TZ rule such as "CET-1CEST,M3.5.0,M10.5.0/3": 3..47 characters
// from the TZ syntax, starting with a zone name
bool isValidTimeZone(const char *tz);

// a clock rate error that a crystal can have: -500..500 ppm, not NaN
bool isValidDrift(float ppm);

// nullptr if all settings are valid, else a message for the user
const char *settingsError(const ApplicationConfigData &d);
