#include "weather-client.h"
#include "weather-parse.h"

#if defined(ESP32)
#include <WiFi.h>
#include <HTTPClient.h>
#elif defined(ESP8266)
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#endif

bool WeatherClient::hasData() const
{
    return have && millis() - lastSuccessMs < MAX_AGE_MS;
}

void WeatherClient::loop()
{
    if (WiFi.getMode() != WIFI_STA || WiFi.status() != WL_CONNECTED)
        return;

    const ApplicationConfigData &c = config.get();
    if (c.weatherLat == 0.0f && c.weatherLon == 0.0f)
        return; // no location set

    // a new location: fetch at once
    const bool moved = c.weatherLat != fetchedLat || c.weatherLon != fetchedLon;
    if (!moved && (int32_t)(millis() - nextFetchMs) < 0)
        return;

    fetchedLat = c.weatherLat;
    fetchedLon = c.weatherLon;
    const bool ok = fetch(c.weatherLat, c.weatherLon);
    nextFetchMs = millis() + (ok ? INTERVAL_MS : RETRY_MS);
}

bool WeatherClient::fetch(float lat, float lon)
{
    const String url = "http://api.open-meteo.com/v1/forecast?latitude=" + String(lat, 4) +
                       "&longitude=" + String(lon, 4) + "&current=temperature_2m,weather_code";
    WiFiClient client;
    HTTPClient http;
    http.setTimeout(TIMEOUT_MS);
#if defined(ESP32)
    http.setConnectTimeout(TIMEOUT_MS);
#endif
    if (!http.begin(client, url))
        return false;

    const int status = http.GET();
    bool ok = false;
    if (status == 200)
    {
        const String body = http.getString();
        float t;
        int code;
        ok = parseCurrentWeather(body.c_str(), t, code);
        if (ok)
        {
            temperatureC = t;
            weatherCode = code;
            have = true;
            lastSuccessMs = millis();
        }
    }
    http.end();

    if (!ok)
        logger.warn("Weather: request failed, HTTP " + String(status));
    return ok;
}
