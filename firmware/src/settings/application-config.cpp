#include "settings/application-config.h"

static_assert(sizeof(StoredConfig) <= 512, "settings record does not fit into EEPROM_SIZE");

ApplicationConfig::ApplicationConfig()
{
    configDefaults(data);
}

void ApplicationConfig::initialize()
{
    EEPROM.begin(EEPROM_SIZE);

    // the whole area: a record from a newer firmware can be longer
    uint8_t raw[EEPROM_SIZE];
    for (int i = 0; i < EEPROM_SIZE; i++)
        raw[i] = EEPROM.read(EEPROM_ADDR + i);

    if (loadConfig(raw, sizeof(raw), data) == ConfigLoadResult::Migrated)
        save(); // write the current record format once
}

void ApplicationConfig::save()
{
    StoredConfig record = sealConfig(data);
    EEPROM.put(EEPROM_ADDR, record);
    EEPROM.commit();
}

void ApplicationConfig::setWiFi(const char *ssid, const char *password)
{
    memset(data.ssid, 0, sizeof(data.ssid));
    memset(data.password, 0, sizeof(data.password));

    strncpy(data.ssid, ssid, sizeof(data.ssid) - 1);
    strncpy(data.password, password, sizeof(data.password) - 1);

    save();
}

const char *ApplicationConfig::update(const ApplicationConfigData &candidate)
{
    const char *error = settingsError(candidate);
    if (error)
        return error;
    data = candidate;
    save();
    return nullptr;
}
