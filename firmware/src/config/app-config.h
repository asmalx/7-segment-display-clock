#pragma once

#include <stdint.h>

/*
Fixed application settings. The settings on the web page (time zone,
brightness, night hours, views) are stored in EEPROM; their defaults are in
lib/settings/settings-defaults.h.
*/

constexpr const char *NTP_SERVER = "pool.ntp.org";

// setup access point, started when the stored network cannot be reached
constexpr const char *AP_SSID = "ClockSetup";
constexpr const char *AP_PASSWORD = "11111111";

// name on the home network: http://clock.local
constexpr const char *HOSTNAME = "clock";

