#pragma once

#include <stdint.h>

/*
Fixed application settings. Settings that can be changed on the web page
are stored in EEPROM (application-config.h).
*/

// POSIX TZ rule: Eastern European Time with daylight saving time.
// Examples: "CET-1CEST,M3.5.0,M10.5.0/3" (Central Europe), "GMT0BST,M3.5.0/1,M10.5.0" (UK)
constexpr const char *TIME_ZONE = "EET-2EEST,M3.5.0/3,M10.5.0/4";
constexpr const char *NTP_SERVER = "pool.ntp.org";

// setup access point, started when the stored network cannot be reached
constexpr const char *AP_SSID = "ClockSetup";
constexpr const char *AP_PASSWORD = "11111111";

// name on the home network: http://clock.local
constexpr const char *HOSTNAME = "clock";

// Firmware update over Wi-Fi: the web page http://clock.local/update and
// PlatformIO (env:*_ota, upload_flags in platformio.ini). Change the
// password before the first upload, in both places.
constexpr const char *UPDATE_USER = "admin";
constexpr const char *UPDATE_PASSWORD = "clock-update";

// 0 (dimmest) .. 15 (brightest)
constexpr uint8_t DISPLAY_BRIGHTNESS = 0;

// display views and how many seconds each one is shown
enum View : uint8_t { VIEW_CLOCK, VIEW_TEMPERATURE, VIEW_HUMIDITY, VIEW_PRESSURE, VIEW_COUNT };
constexpr uint8_t VIEW_SECONDS[VIEW_COUNT] = {60, 10, 10, 5};
