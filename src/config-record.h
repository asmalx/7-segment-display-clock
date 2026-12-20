#pragma once

#include <stdint.h>
#include <stddef.h>

/*
Settings stored in EEPROM (no Arduino dependency).

A record has a magic number, a version and a checksum. A blank (0xFF) or
damaged EEPROM is detected and gives default settings, so the device
starts the Wi-Fi setup instead of reading garbage as a network name.
*/

struct ApplicationConfigData {
    char ssid[33];       // up to 32 bytes (Wi-Fi limit), UTF-8
    char password[64];

    float weatherLat;
    float weatherLon;
};

struct StoredConfig {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    ApplicationConfigData data;
    uint32_t checksum;
};

// default settings: no Wi-Fi, location 0/0
void configDefaults(ApplicationConfigData &out);

// fills magic, version, size and checksum
StoredConfig sealConfig(const ApplicationConfigData &data);

enum class ConfigLoadResult : uint8_t {
    Valid,     // record intact
    Migrated,  // older format (version 1 record, or no header at all), accepted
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
