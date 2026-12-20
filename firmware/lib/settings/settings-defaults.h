#pragma once

#include <stdint.h>

/*
Default values of the settings that can be changed on the web page. They
are used on first start and for fields that an older settings record does
not have.
*/

// POSIX TZ rule: Eastern European Time with daylight saving time.
// Examples: "CET-1CEST,M3.5.0,M10.5.0/3" (Central Europe), "GMT0BST,M3.5.0/1,M10.5.0" (UK)
constexpr const char *DEFAULT_TIME_ZONE = "EET-2EEST,M3.5.0/3,M10.5.0/4";

// 0 (dimmest) .. MAX_BRIGHTNESS (brightest)
constexpr uint8_t MAX_BRIGHTNESS = 15;
constexpr uint8_t DEFAULT_BRIGHTNESS = 0;

// night dimming: from and to hour 0..MAX_HOUR; the same hour twice = off
constexpr uint8_t MAX_HOUR = 23;
constexpr uint8_t DEFAULT_NIGHT_BRIGHTNESS = 0;
constexpr uint8_t DEFAULT_NIGHT_FROM_HOUR = 0;
constexpr uint8_t DEFAULT_NIGHT_TO_HOUR = 0;

// display views and how many seconds each one is shown (0 = not shown)
enum View : uint8_t { VIEW_CLOCK, VIEW_TEMPERATURE, VIEW_HUMIDITY, VIEW_PRESSURE, VIEW_COUNT };
constexpr uint8_t DEFAULT_VIEW_SECONDS[VIEW_COUNT] = {60, 10, 10, 5};
