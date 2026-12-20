#include "weather-parse.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// the value after "key": inside [from, end); nullptr if missing
static const char *valueOf(const char *from, const char *end, const char *key)
{
    const size_t keyLength = strlen(key);
    for (const char *p = strstr(from, key); p && p < end; p = strstr(p + 1, key))
    {
        // "key" followed by optional spaces and ':'
        if (p == from || p[-1] != '"' || p[keyLength] != '"')
            continue;
        const char *v = p + keyLength + 1;
        while (*v == ' ')
            v++;
        if (*v != ':')
            continue;
        v++;
        while (*v == ' ')
            v++;
        return v < end ? v : nullptr;
    }
    return nullptr;
}

bool parseCurrentWeather(const char *json, float &temperatureC, int &weatherCode)
{
    const char *current = valueOf(json, json + strlen(json), "current");
    if (!current || *current != '{')
        return false;
    const char *end = strchr(current, '}');
    if (!end)
        return false;

    const char *t = valueOf(current, end, "temperature_2m");
    const char *c = valueOf(current, end, "weather_code");
    if (!t || !c)
        return false;

    char *stop;
    const double temperature = strtod(t, &stop);
    if (stop == t || isnan(temperature) || temperature < -90.0 || temperature > 60.0)
        return false;
    const long code = strtol(c, &stop, 10);
    if (stop == c || code < 0 || code > 99)
        return false;

    temperatureC = (float)temperature;
    weatherCode = (int)code;
    return true;
}
