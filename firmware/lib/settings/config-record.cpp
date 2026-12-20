#include "config-record.h"

#include <math.h>
#include <string.h>

static const uint32_t CONFIG_MAGIC = 0xC10C5E77;
static const uint16_t CONFIG_VERSION = 5;

// layout documented in README 7.8; same on ESP8266, ESP32 and the PC
static_assert(offsetof(StoredConfig, data) == 8, "record layout");
static_assert(offsetof(ApplicationConfigData, timeZone) == 108, "version 2 fields end at 108");
static_assert(offsetof(ApplicationConfigData, driftPpm) == 164, "version 3 fields end at 164");
static_assert(offsetof(ApplicationConfigData, moreWifi) == 168, "version 4 fields end at 168");
static_assert(sizeof(StoredConfig) == 472, "record layout");
static_assert(offsetof(StoredConfig, checksum) == sizeof(StoredConfig) - 4, "checksum is the last field");

// the oldest record that is read by its size: version 2, 120 bytes
static const uint16_t SIZED_RECORD_MIN_VERSION = 2;
static const size_t SIZED_RECORD_MIN_SIZE = 8 + 108 + 4;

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
    strncpy(out.timeZone, DEFAULT_TIME_ZONE, sizeof(out.timeZone) - 1);
    out.brightness = DEFAULT_BRIGHTNESS;
    out.nightBrightness = DEFAULT_NIGHT_BRIGHTNESS;
    out.nightFromHour = DEFAULT_NIGHT_FROM_HOUR;
    out.nightToHour = DEFAULT_NIGHT_TO_HOUR;
    memcpy(out.viewSeconds, DEFAULT_VIEW_SECONDS, sizeof(out.viewSeconds));
    out.driftPpm = 0.0f;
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
        if (n >= sizeof(WifiNetwork::password) - 1)
            return false;
        if ((uint8_t)password[n] < 0x20 || (uint8_t)password[n] > 0x7E)
            return false;
    }
    return n == 0 || n >= 8;
}

bool parseNumber(const char *text, uint8_t max, uint8_t &out)
{
    unsigned value = 0;
    size_t n = 0;
    for (; text[n] != '\0'; n++)
    {
        if (text[n] < '0' || text[n] > '9' || n >= 3)
            return false;
        value = value * 10 + (text[n] - '0');
    }
    if (n == 0 || value > max)
        return false;
    out = (uint8_t)value;
    return true;
}

bool isValidDrift(float ppm)
{
    return !isnan(ppm) && ppm >= -500.0f && ppm <= 500.0f;
}

bool isValidTimeZone(const char *tz)
{
    if (!((tz[0] >= 'A' && tz[0] <= 'Z') || (tz[0] >= 'a' && tz[0] <= 'z') || tz[0] == '<'))
        return false;
    size_t n = 0;
    bool digit = false, quoted = false;
    for (; tz[n] != '\0'; n++)
    {
        const char c = tz[n];
        if (n >= sizeof(ApplicationConfigData::timeZone) - 1)
            return false;
        if (c == '<' || c == '>')
        {
            if (quoted != (c == '>'))
                return false; // <name> in pairs: "<+03>-3"
            quoted = !quoted;
        }
        else if (c >= '0' && c <= '9')
            digit = true;
        else if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || strchr("+-:,./", c)))
            return false;
    }
    return n >= 3 && digit && !quoted; // a zone name and an offset at least
}

const char *settingsError(const ApplicationConfigData &d)
{
    if (!isValidTimeZone(d.timeZone))
        return "Time zone: a POSIX TZ rule, for example CET-1CEST,M3.5.0,M10.5.0/3.";
    if (d.brightness > 15 || d.nightBrightness > 15)
        return "Brightness: 0 to 15.";
    if (d.nightFromHour > 23 || d.nightToHour > 23)
        return "Night hours: 0 to 23.";
    if (!isValidDrift(d.driftPpm))
        return "Clock drift: -500 to 500 ppm.";
    for (uint8_t v = 0; v < VIEW_COUNT; v++)
        if (d.viewSeconds[v] > 0)
            return nullptr;
    return "Views: at least one view needs more than 0 seconds.";
}

// makes the settings usable whatever the source: terminated strings, valid
// values (a bad field gets its default)
static void sanitize(ApplicationConfigData &d)
{
    ApplicationConfigData defaults;
    configDefaults(defaults);

    // a damaged or empty place is dropped, the networks after it move up
    for (size_t i = WIFI_NETWORKS; i-- > 0;)
    {
        WifiNetwork &n = wifiNetwork(d, i);
        n.ssid[sizeof(n.ssid) - 1] = '\0';
        n.password[sizeof(n.password) - 1] = '\0';
        if (!isValidSsid(n.ssid) || !isValidPassword(n.password))
            removeWifiNetwork(d, i);
    }
    memset(d.reserved2, 0, sizeof(d.reserved2));
    if (!isTerminated(d.timeZone, sizeof(d.timeZone)) || !isValidTimeZone(d.timeZone))
        memcpy(d.timeZone, defaults.timeZone, sizeof(d.timeZone));
    if (d.brightness > 15)
        d.brightness = defaults.brightness;
    if (d.nightBrightness > 15)
        d.nightBrightness = defaults.nightBrightness;
    if (d.nightFromHour > 23 || d.nightToHour > 23)
    {
        d.nightFromHour = defaults.nightFromHour;
        d.nightToHour = defaults.nightToHour;
    }
    if (!isValidDrift(d.driftPpm))
        d.driftPpm = defaults.driftPpm;
    if (settingsError(d) != nullptr) // only the views can still be wrong
        memcpy(d.viewSeconds, defaults.viewSeconds, sizeof(d.viewSeconds));
}

ConfigLoadResult loadConfig(const uint8_t *eeprom, size_t length, ApplicationConfigData &out)
{
    configDefaults(out);
    if (length < SIZED_RECORD_MIN_SIZE)
        return ConfigLoadResult::Defaults;

    // header, data, checksum at the end of `size` bytes
    uint32_t magic, checksum;
    uint16_t version, size;
    memcpy(&magic, eeprom, 4);
    memcpy(&version, eeprom + 4, 2);
    memcpy(&size, eeprom + 6, 2);
    if (magic == CONFIG_MAGIC && version >= SIZED_RECORD_MIN_VERSION &&
        size >= SIZED_RECORD_MIN_SIZE && size <= length && size % 4 == 0)
    {
        memcpy(&checksum, eeprom + size - 4, 4);
        if (checksum == checksumOf(eeprom, size - 4))
        {
            // fields this record does not have keep their defaults
            const size_t stored = size - offsetof(StoredConfig, data) - 4;
            memcpy(&out, eeprom + offsetof(StoredConfig, data), stored < sizeof(out) ? stored : sizeof(out));
            sanitize(out);
            const bool current = version == CONFIG_VERSION && size == sizeof(StoredConfig);
            return current ? ConfigLoadResult::Valid : ConfigLoadResult::Migrated;
        }
    }

    return ConfigLoadResult::Defaults;
}

WifiNetwork &wifiNetwork(ApplicationConfigData &d, size_t i)
{
    return i == 0 ? d.wifi : d.moreWifi[i - 1];
}

const WifiNetwork &wifiNetwork(const ApplicationConfigData &d, size_t i)
{
    return i == 0 ? d.wifi : d.moreWifi[i - 1];
}

size_t wifiNetworkCount(const ApplicationConfigData &d)
{
    size_t n = 0;
    while (n < WIFI_NETWORKS && wifiNetwork(d, n).ssid[0] != '\0')
        n++;
    return n;
}

const char *addWifiNetwork(ApplicationConfigData &d, const char *ssid, const char *password)
{
    if (!isValidSsid(ssid))
        return "Network name: 1 to 32 bytes (letters outside ASCII take 2-4 bytes), no control characters.";
    if (!isValidPassword(password))
        return "Password: empty (open network) or 8 to 63 characters.";

    const int known = findWifiNetwork(d, ssid);
    const size_t i = known >= 0 ? (size_t)known : wifiNetworkCount(d);
    if (i == WIFI_NETWORKS)
        return "All places are used: remove a network first.";

    WifiNetwork &n = wifiNetwork(d, i);
    memset(&n, 0, sizeof(n));
    strcpy(n.ssid, ssid); // lengths checked above
    strcpy(n.password, password);
    return nullptr;
}

int findWifiNetwork(const ApplicationConfigData &d, const char *ssid)
{
    for (size_t i = 0; i < wifiNetworkCount(d); i++)
        if (strcmp(wifiNetwork(d, i).ssid, ssid) == 0)
            return (int)i;
    return -1;
}

void removeWifiNetwork(ApplicationConfigData &d, size_t i)
{
    for (; i + 1 < WIFI_NETWORKS; i++)
        wifiNetwork(d, i) = wifiNetwork(d, i + 1);
    memset(&wifiNetwork(d, WIFI_NETWORKS - 1), 0, sizeof(WifiNetwork));
}

size_t wifiConnectOrder(const ApplicationConfigData &d, const char *const *foundSsid,
                        const int32_t *foundRssi, size_t found, uint8_t *order)
{
    const size_t count = wifiNetworkCount(d);
    int32_t best[WIFI_NETWORKS];
    size_t n = 0;
    for (size_t i = 0; i < count; i++)
    {
        bool seen = false;
        for (size_t k = 0; k < found; k++)
            if (strcmp(foundSsid[k], wifiNetwork(d, i).ssid) == 0 && (!seen || foundRssi[k] > best[i]))
            {
                best[i] = foundRssi[k];
                seen = true;
            }
        if (!seen)
            continue;
        // insertion sort, strongest first; equal signals keep the stored order
        size_t at = n++;
        for (; at > 0 && best[order[at - 1]] < best[i]; at--)
            order[at] = order[at - 1];
        order[at] = (uint8_t)i;
    }

    // not found: perhaps hidden, or missed by the scan
    for (size_t i = 0; i < count; i++)
    {
        bool listed = false;
        for (size_t k = 0; k < n; k++)
            listed = listed || order[k] == i;
        if (!listed)
            order[n++] = (uint8_t)i;
    }
    return n;
}
