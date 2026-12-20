#include "settings/application-config.h"

static_assert(sizeof(StoredConfig) <= 511, "settings record does not fit before the quick-restart byte");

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

uint8_t ApplicationConfig::quickRestarts() const
{
    return EEPROM.read(EEPROM_ADDR + EEPROM_SIZE - 1);
}

void ApplicationConfig::setQuickRestarts(uint8_t value)
{
    EEPROM.write(EEPROM_ADDR + EEPROM_SIZE - 1, value);
    EEPROM.commit();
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
