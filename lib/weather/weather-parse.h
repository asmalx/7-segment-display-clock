#pragma once

#include <stdint.h>

/*
Reads the current weather from an Open-Meteo forecast response (no
Arduino, no JSON library). The request asks for
"current=temperature_2m,weather_code":

  {..., "current_units":{"temperature_2m":"°C", ...},
   "current":{"time":"...","interval":900,"temperature_2m":28.3,"weather_code":0}}

Only the "current" object is read: "current_units" has the same keys with
text values.
*/

// true and the values set if the response has a plausible current weather
bool parseCurrentWeather(const char *json, float &temperatureC, int &weatherCode);
