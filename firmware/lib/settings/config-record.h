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

// a stored Wi-Fi network; an empty ssid is a free place
struct WifiNetwork {
    char ssid[33];       // up to 32 bytes (Wi-Fi limit), UTF-8
    char password[64];   // empty: open network
};

// how many networks are stored: the version 2 one and 3 more since version 5
static const size_t WIFI_NETWORKS = 4;

struct ApplicationConfigData {
    // version 2
    WifiNetwork wifi;    // the first network; see wifiNetwork()

    uint8_t reserved2[11]; // padding and an old weather location; not used

    // version 3
    char timeZone[48];   // POSIX TZ rule
    uint8_t brightness;  // 0..15
    uint8_t nightBrightness;
    uint8_t nightFromHour; // 0..23; from == to: no night dimming
    uint8_t nightToHour;
    uint8_t viewSeconds[VIEW_COUNT]; // 0 = view not shown

    // version 4
    float driftPpm;      // measured clock rate error, + = fast; -500..500

    // version 5
    WifiNetwork moreWifi[WIFI_NETWORKS - 1];
};

// network i (0..WIFI_NETWORKS-1). The used places come first, without gaps.
WifiNetwork &wifiNetwork(ApplicationConfigData &d, size_t i);
const WifiNetwork &wifiNetwork(const ApplicationConfigData &d, size_t i);
size_t wifiNetworkCount(const ApplicationConfigData &d);

// Stores a network; a known name gets the new password. Returns nullptr,
// or a message for the user (nothing changed then).
const char *addWifiNetwork(ApplicationConfigData &d, const char *ssid, const char *password);

// the index of a stored network, -1 if not stored
int findWifiNetwork(const ApplicationConfigData &d, const char *ssid);

// removes network i; the ones after it move up
void removeWifiNetwork(ApplicationConfigData &d, size_t i);

/*
The order to try the stored networks at startup: the ones a scan found,
strongest signal first (a name found twice counts with its best signal),
then the others in stored order (a hidden network is not in a scan).
Returns how many indexes were written to `order`: all stored networks.
*/
size_t wifiConnectOrder(const ApplicationConfigData &d, const char *const *foundSsid,
                        const int32_t *foundRssi, size_t found, uint8_t *order);

struct StoredConfig {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    ApplicationConfigData data;
    uint32_t checksum;
};

// default settings: no Wi-Fi, settings-defaults.h
void configDefaults(ApplicationConfigData &out);

// fills magic, version, size and checksum
StoredConfig sealConfig(const ApplicationConfigData &data);

enum class ConfigLoadResult : uint8_t {
    Valid,     // record intact
    Migrated,  // readable, but not the current version and size: rewrite it once
    Defaults,  // blank or damaged: defaults used
};

/*
Reads the EEPROM content (at least sizeof(StoredConfig) bytes).
`out` always gets usable settings: strings are terminated, numbers valid.
*/
ConfigLoadResult loadConfig(const uint8_t *eeprom, size_t length, ApplicationConfigData &out);

// a network name: 1..32 bytes of valid UTF-8, no control characters
bool isValidSsid(const char *ssid);

// empty (open network) or 8..63 printable characters (WPA2)
bool isValidPassword(const char *password);

// strict whole number 0..max, such as "12"; false for text, empty, signs
bool parseNumber(const char *text, uint8_t max, uint8_t &out);

// a POSIX TZ rule such as "CET-1CEST,M3.5.0,M10.5.0/3": 3..47 characters
// from the TZ syntax, starting with a zone name
bool isValidTimeZone(const char *tz);

// a clock rate error that a crystal can have: -500..500 ppm, not NaN
bool isValidDrift(float ppm);

// nullptr if all settings are valid, else a message for the user
const char *settingsError(const ApplicationConfigData &d);
