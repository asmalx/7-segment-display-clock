#include "application-config.h"

ApplicationConfig::ApplicationConfig()
{
    memset(&data, 0, sizeof(data));
}

void ApplicationConfig::initialize()
{
    EEPROM.begin(EEPROM_SIZE);
    load();
}

void ApplicationConfig::load()
{
    EEPROM.get(EEPROM_ADDR, data);
}

void ApplicationConfig::save()
{
    EEPROM.put(EEPROM_ADDR, data);
    EEPROM.commit();
}

ApplicationConfigData &ApplicationConfig::get()
{
    return data;
}

void ApplicationConfig::setWiFi(const char *ssid, const char *password)
{
    memset(data.ssid, 0, sizeof(data.ssid));
    memset(data.password, 0, sizeof(data.password));

    strncpy(data.ssid, ssid, sizeof(data.ssid) - 1);
    strncpy(data.password, password, sizeof(data.password) - 1);

    save();
}

void ApplicationConfig::setWeather(float lat, float lon)
{
    data.weatherLat = lat;
    data.weatherLon = lon;
    save();
}
