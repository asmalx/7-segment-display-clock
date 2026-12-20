#include "config-record.h"

#include <math.h>
#include <string.h>

static const uint32_t CONFIG_MAGIC = 0xC10C5E77;
static const uint16_t CONFIG_VERSION = 1;

// layout documented in README 7.8; same on ESP8266, ESP32 and the PC
static_assert(offsetof(StoredConfig, data) == 8, "record layout");
static_assert(offsetof(StoredConfig, checksum) == 112, "record layout");
static_assert(sizeof(StoredConfig) == 116, "record layout");

// FNV-1a over the record without the checksum field
static uint32_t checksumOf(const StoredConfig &c)
{
    const uint8_t *p = (const uint8_t *)&c;
    const size_t n = offsetof(StoredConfig, checksum);
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

void configDefaults(ApplicationConfigData &out)
{
    memset(&out, 0, sizeof(out));
}

StoredConfig sealConfig(const ApplicationConfigData &data)
{
    StoredConfig c;
    memset(&c, 0, sizeof(c)); // defined padding bytes for the checksum
    c.magic = CONFIG_MAGIC;
    c.version = CONFIG_VERSION;
    c.size = sizeof(StoredConfig);
    c.data = data;
    c.checksum = checksumOf(c);
    return c;
}

static bool isTerminated(const char *s, size_t size)
{
    return memchr(s, '\0', size) != nullptr;
}

bool isValidSsid(const char *ssid)
{
    size_t n = 0;
    for (; n < sizeof(ApplicationConfigData::ssid) && ssid[n] != '\0'; n++)
        if ((uint8_t)ssid[n] < 0x20 || (uint8_t)ssid[n] > 0x7E)
            return false;
    return n > 0 && n < sizeof(ApplicationConfigData::ssid);
}

bool isValidPassword(const char *password)
{
    size_t n = 0;
    for (; password[n] != '\0'; n++)
    {
        if (n >= sizeof(ApplicationConfigData::password) - 1)
            return false;
        if ((uint8_t)password[n] < 0x20 || (uint8_t)password[n] > 0x7E)
            return false;
    }
    return n == 0 || n >= 8;
}

bool parseCoordinate(const char *text, float &out)
{
    const char *p = text;
    while (*p == ' ')
        p++;
    if (*p == '+' || *p == '-')
        p++;

    double value = 0.0, scale = 1.0;
    bool digits = false, dot = false;
    for (; *p != '\0' && *p != ' '; p++)
    {
        if (*p >= '0' && *p <= '9')
        {
            digits = true;
            if (dot)
                value += (*p - '0') * (scale /= 10.0);
            else if (value < 1000.0) // larger is out of range anyway
                value = value * 10.0 + (*p - '0');
        }
        else if ((*p == '.' || *p == ',') && !dot)
            dot = true;
        else
            return false;
    }
    while (*p == ' ')
        p++;
    if (!digits || *p != '\0')
        return false;

    while (*text == ' ')
        text++;
    out = (float)(*text == '-' ? -value : value);
    return true;
}

bool isValidLocation(float lat, float lon)
{
    return !isnan(lat) && !isnan(lon) && lat >= -90.0f && lat <= 90.0f && lon >= -180.0f && lon <= 180.0f;
}

// makes the settings usable whatever the source: terminated strings, valid numbers
static void sanitize(ApplicationConfigData &d)
{
    d.ssid[sizeof(d.ssid) - 1] = '\0';
    d.password[sizeof(d.password) - 1] = '\0';
    if (!isValidSsid(d.ssid))
        memset(d.ssid, 0, sizeof(d.ssid));
    if (!isValidLocation(d.weatherLat, d.weatherLon))
    {
        d.weatherLat = 0.0f;
        d.weatherLon = 0.0f;
    }
}

// the layout used before the record format: ApplicationConfigData at address 0
static bool looksLikeLegacy(const ApplicationConfigData &d)
{
    return isTerminated(d.ssid, sizeof(d.ssid)) &&
           isTerminated(d.password, sizeof(d.password)) &&
           isValidSsid(d.ssid);
}

ConfigLoadResult loadConfig(const uint8_t *eeprom, size_t length, ApplicationConfigData &out)
{
    configDefaults(out);
    if (length < sizeof(StoredConfig))
        return ConfigLoadResult::Defaults;

    StoredConfig c;
    memcpy(&c, eeprom, sizeof(c));
    if (c.magic == CONFIG_MAGIC && c.version == CONFIG_VERSION &&
        c.size == sizeof(StoredConfig) && c.checksum == checksumOf(c))
    {
        out = c.data;
        sanitize(out);
        return ConfigLoadResult::Valid;
    }

    ApplicationConfigData legacy;
    memcpy(&legacy, eeprom, sizeof(legacy));
    if (looksLikeLegacy(legacy))
    {
        out = legacy;
        sanitize(out);
        return ConfigLoadResult::Migrated;
    }

    return ConfigLoadResult::Defaults;
}
