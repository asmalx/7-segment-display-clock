#include "application-config.h"

static_assert(sizeof(StoredConfig) <= 512, "settings record does not fit into EEPROM");

ApplicationConfig::ApplicationConfig()
{
    configDefaults(data);
}

void ApplicationConfig::initialize()
{
    EEPROM.begin(EEPROM_SIZE);
    load();
}

void ApplicationConfig::load()
{
    uint8_t raw[sizeof(StoredConfig)];
    for (size_t i = 0; i < sizeof(raw); i++)
        raw[i] = EEPROM.read(EEPROM_ADDR + i);

    lastLoad = loadConfig(raw, sizeof(raw), data);
    if (lastLoad == ConfigLoadResult::Migrated)
        save(); // write the new record format once
}

void ApplicationConfig::save()
{
    StoredConfig record = sealConfig(data);
    EEPROM.put(EEPROM_ADDR, record);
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

bool ApplicationConfig::setWeather(float lat, float lon)
{
    if (!isValidLocation(lat, lon))
        return false;
    data.weatherLat = lat;
    data.weatherLon = lon;
    save();
    return true;
}
