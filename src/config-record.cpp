#include "config-record.h"

#include <math.h>
#include <string.h>

static const uint32_t CONFIG_MAGIC = 0xC10C5E77;
static const uint16_t CONFIG_VERSION = 2;

// layout documented in README 7.8; same on ESP8266, ESP32 and the PC
static_assert(offsetof(StoredConfig, data) == 8, "record layout");
static_assert(offsetof(StoredConfig, checksum) == 116, "record layout");
static_assert(sizeof(StoredConfig) == 120, "record layout");

// Older formats, read only to migrate them.
// Before the record format: this struct at address 0. Version 1: in a record.
struct ConfigDataV1 {
    char ssid[32];
    char password[64];
    float weatherLat;
    float weatherLon;
};

struct StoredConfigV1 {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    ConfigDataV1 data;
    uint32_t checksum;
};
static_assert(sizeof(StoredConfigV1) == 116, "version 1 layout");

// FNV-1a over the record bytes before the checksum field
static uint32_t checksumOf(const void *record, size_t checksumOffset)
{
    const uint8_t *p = (const uint8_t *)record;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < checksumOffset; i++)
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
    c.checksum = checksumOf(&c, offsetof(StoredConfig, checksum));
    return c;
}

static bool isTerminated(const char *s, size_t size)
{
    return memchr(s, '\0', size) != nullptr;
}

bool isValidSsid(const char *ssid)
{
    const uint8_t *p = (const uint8_t *)ssid;
    size_t n = 0;
    while (n <= 32 && p[n] != 0)
    {
        const uint8_t c = p[n];
        if (c < 0x20 || c == 0x7F)
            return false; // control character
        if (c < 0x80)
        {
            n++;
            continue;
        }
        // UTF-8 sequence: lead byte, then 1..3 continuation bytes
        size_t extra = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : 0;
        if (extra == 0 || c == 0xC0 || c == 0xC1 || c > 0xF4)
            return false;
        for (size_t k = 1; k <= extra; k++)
            if ((p[n + k] & 0xC0) != 0x80)
                return false; // also stops at the terminating 0
        n += 1 + extra;
    }
    return n > 0 && n <= 32;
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

// copies an older format into the current settings
static void fromV1(const ConfigDataV1 &old, ApplicationConfigData &out)
{
    configDefaults(out);
    memcpy(out.ssid, old.ssid, sizeof(old.ssid));
    memcpy(out.password, old.password, sizeof(old.password));
    out.ssid[sizeof(old.ssid) - 1] = '\0';
    out.password[sizeof(old.password) - 1] = '\0';
    out.weatherLat = old.weatherLat;
    out.weatherLon = old.weatherLon;
}

// raw ConfigDataV1 at address 0, as the firmware before the record format wrote it
static bool looksLikeUnversioned(const ConfigDataV1 &d)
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
    if (c.magic == CONFIG_MAGIC && c.version == CONFIG_VERSION && c.size == sizeof(StoredConfig) &&
        c.checksum == checksumOf(&c, offsetof(StoredConfig, checksum)))
    {
        out = c.data;
        sanitize(out);
        return ConfigLoadResult::Valid;
    }

    StoredConfigV1 v1;
    memcpy(&v1, eeprom, sizeof(v1));
    if (v1.magic == CONFIG_MAGIC && v1.version == 1 && v1.size == sizeof(StoredConfigV1) &&
        v1.checksum == checksumOf(&v1, offsetof(StoredConfigV1, checksum)))
    {
        fromV1(v1.data, out);
        sanitize(out);
        return ConfigLoadResult::Migrated;
    }

    ConfigDataV1 unversioned;
    memcpy(&unversioned, eeprom, sizeof(unversioned));
    if (looksLikeUnversioned(unversioned))
    {
        fromV1(unversioned, out);
        sanitize(out);
        return ConfigLoadResult::Migrated;
    }

    return ConfigLoadResult::Defaults;
}
