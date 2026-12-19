// DataFormatter.h
#pragma once
#include <Arduino.h>

class DataFormatter
{
public:
    DataFormatter() {}
    // Convert temp + weatherCode into printable string
    String formatWeather(float temp, const String &code)
    {
        // Example: "22C ☀"
        return String((int)temp) + "C";
    }

    String formatTime(tm timeinfo, char separator=':')
    {
        char buf[6]; // "HH:MM" + null
        snprintf(buf, sizeof(buf), "%02d%c%02d", timeinfo.tm_hour, separator, timeinfo.tm_min);
        return String(buf);
    }
};
