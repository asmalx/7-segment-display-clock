#include <gtest/gtest.h>

#include <math.h>
#include <string.h>

#include <string>
#include <vector>

#include "config-record.h"

static ApplicationConfigData sample()
{
    ApplicationConfigData d;
    configDefaults(d);
    strcpy(d.wifi.ssid, "HomeNet");
    strcpy(d.wifi.password, "secret123");
    return d;
}

// version 2: the same header, 108 bytes of data (ssid[33] .. weatherLon), checksum
struct OldRecordV2
{
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    char ssid[33];
    char password[64];
    float weatherLat;
    float weatherLon;
    uint32_t checksum;
};
static_assert(sizeof(OldRecordV2) == 120, "version 2 layout");

static uint32_t fnv(const void *data, size_t n)
{
    uint32_t h = 2166136261u;
    const uint8_t *p = (const uint8_t *)data;
    for (size_t i = 0; i < n; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

static OldRecordV2 sealV2(const char *ssid, const char *password, float lat, float lon)
{
    OldRecordV2 r;
    memset(&r, 0, sizeof(r));
    r.magic = 0xC10C5E77;
    r.version = 2;
    r.size = sizeof(OldRecordV2);
    strcpy(r.ssid, ssid);
    strcpy(r.password, password);
    r.weatherLat = lat;
    r.weatherLon = lon;
    r.checksum = fnv(&r, offsetof(OldRecordV2, checksum));
    return r;
}

static std::vector<uint8_t> eepromWith(const void *data, size_t n, uint8_t fill = 0xFF)
{
    std::vector<uint8_t> e(512, fill);
    memcpy(e.data(), data, n);
    return e;
}

TEST(ConfigRecord, roundTripWith32ByteUtf8Name)
{
    ApplicationConfigData d = sample();
    std::string name;
    for (int i = 0; i < 16; i++)
        name += "\xD0\x94";
    strcpy(d.wifi.ssid, name.c_str());
    StoredConfig rec = sealConfig(d);
    auto e = eepromWith(&rec, sizeof(rec));

    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Valid);
    EXPECT_EQ(std::string(out.wifi.ssid), name);
}

TEST(ConfigRecord, roundTrip)
{
    StoredConfig rec = sealConfig(sample());
    auto e = eepromWith(&rec, sizeof(rec));

    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Valid);
    EXPECT_STREQ(out.wifi.ssid, "HomeNet");
    EXPECT_STREQ(out.wifi.password, "secret123");
}

// a new chip: all 0xFF. The old firmware took that as a network name.
TEST(ConfigRecord, blankEepromGivesDefaults)
{
    std::vector<uint8_t> e(512, 0xFF);
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Defaults);
    EXPECT_STREQ(out.wifi.ssid, "");
    EXPECT_STREQ(out.wifi.password, "");
}

TEST(ConfigRecord, zeroEepromGivesDefaults)
{
    std::vector<uint8_t> e(512, 0x00);
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Defaults);
    EXPECT_STREQ(out.wifi.ssid, "");
}

TEST(ConfigRecord, anyFlippedBitIsDetected)
{
    StoredConfig rec = sealConfig(sample());
    for (size_t bit = 0; bit < sizeof(rec) * 8; bit++)
    {
        auto e = eepromWith(&rec, sizeof(rec));
        e[bit / 8] ^= (uint8_t)(1u << (bit % 8));
        ApplicationConfigData out;
        ASSERT_NE(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Valid) << "bit " << bit;
    }
}

// settings saved by the firmware before the record format: struct at address 0
TEST(ConfigRecord, tooShortBufferGivesDefaults)
{
    StoredConfig rec = sealConfig(sample());
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig((const uint8_t *)&rec, sizeof(rec) - 1, out), ConfigLoadResult::Defaults);
}

TEST(ConfigRecord, version2RecordKeepsItsFieldsAndGetsNewDefaults)
{
    OldRecordV2 old = sealV2("Дім", "secret123", 50.45f, 30.52f);
    std::vector<uint8_t> e = eepromWith(&old, sizeof(old));
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Migrated);
    EXPECT_STREQ(out.wifi.ssid, "Дім");
    EXPECT_STREQ(out.wifi.password, "secret123");

    // the 0xFF bytes after the old record are not read as new fields
    ApplicationConfigData defaults;
    configDefaults(defaults);
    EXPECT_STREQ(out.timeZone, defaults.timeZone);
    EXPECT_EQ(out.brightness, defaults.brightness);
    EXPECT_EQ(out.nightFromHour, defaults.nightFromHour);
    EXPECT_EQ(memcmp(out.viewSeconds, defaults.viewSeconds, sizeof(out.viewSeconds)), 0);
}

TEST(ConfigRecord, damagedVersion2RecordIsNotTrusted)
{
    OldRecordV2 old = sealV2("HomeNet", "secret123", 1.0f, 2.0f);
    old.password[0] ^= 1;
    std::vector<uint8_t> e = eepromWith(&old, sizeof(old));
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Defaults);
}

TEST(ConfigRecord, longerRecordFromANewerFirmwareKeepsKnownFields)
{
    // a newer firmware appended 8 bytes of fields
    StoredConfig rec = sealConfig(sample());
    std::vector<uint8_t> bytes(sizeof(rec) + 8, 0xAB);
    memcpy(bytes.data(), &rec, offsetof(StoredConfig, checksum));
    const uint16_t version = 99, size = (uint16_t)bytes.size();
    memcpy(bytes.data() + 4, &version, 2);
    memcpy(bytes.data() + 6, &size, 2);
    const uint32_t c = fnv(bytes.data(), size - 4);
    memcpy(bytes.data() + size - 4, &c, 4);

    std::vector<uint8_t> e = eepromWith(bytes.data(), bytes.size());
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Migrated);
    EXPECT_STREQ(out.wifi.ssid, "HomeNet");
    EXPECT_STREQ(out.timeZone, sample().timeZone);
}

TEST(ConfigRecord, version3RecordGetsTheDriftDefault)
{
    // version 3: the current record without driftPpm (176 bytes)
    ApplicationConfigData d = sample();
    d.brightness = 7;
    d.driftPpm = 12.5f;
    StoredConfig rec = sealConfig(d);
    std::vector<uint8_t> bytes(176);
    memcpy(bytes.data(), &rec, 172);
    const uint16_t version = 3, size = 176;
    memcpy(bytes.data() + 4, &version, 2);
    memcpy(bytes.data() + 6, &size, 2);
    const uint32_t c = fnv(bytes.data(), 172);
    memcpy(bytes.data() + 172, &c, 4);

    std::vector<uint8_t> e = eepromWith(bytes.data(), bytes.size());
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Migrated);
    EXPECT_EQ(out.brightness, 7);
    EXPECT_STREQ(out.wifi.ssid, "HomeNet");
    EXPECT_EQ(out.driftPpm, 0.0f); // not read from the 0xFF after the record
}

TEST(ConfigValidation, drift)
{
    EXPECT_TRUE(isValidDrift(0.0f));
    EXPECT_TRUE(isValidDrift(-500.0f));
    EXPECT_TRUE(isValidDrift(42.5f));
    EXPECT_FALSE(isValidDrift(500.1f));
    EXPECT_FALSE(isValidDrift(NAN));

    ApplicationConfigData d = sample();
    d.driftPpm = NAN;
    EXPECT_NE(settingsError(d), nullptr);
}

TEST(ConfigRecord, recordSizeBeyondTheBufferIsRejected)
{
    OldRecordV2 old = sealV2("HomeNet", "secret123", 1.0f, 2.0f);
    old.size = 600;
    std::vector<uint8_t> e = eepromWith(&old, sizeof(old));
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Defaults);
}

TEST(ConfigRecord, newFieldsRoundTrip)
{
    ApplicationConfigData d = sample();
    strcpy(d.timeZone, "CET-1CEST,M3.5.0,M10.5.0/3");
    d.brightness = 9;
    d.nightBrightness = 1;
    d.nightFromHour = 22;
    d.nightToHour = 7;
    const uint8_t views[VIEW_COUNT] = {30, 0, 5, 0};
    memcpy(d.viewSeconds, views, sizeof(views));

    StoredConfig rec = sealConfig(d);
    std::vector<uint8_t> e = eepromWith(&rec, sizeof(rec));
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Valid);
    EXPECT_EQ(memcmp(&out, &d, sizeof(d)), 0);
}

TEST(ConfigRecord, invalidNewFieldsGetDefaults)
{
    ApplicationConfigData d = sample();
    memset(d.timeZone, 'A', sizeof(d.timeZone)); // not terminated
    d.brightness = 16;
    d.nightToHour = 24;
    memset(d.viewSeconds, 0, sizeof(d.viewSeconds));

    StoredConfig rec = sealConfig(d);
    std::vector<uint8_t> e = eepromWith(&rec, sizeof(rec));
    ApplicationConfigData out, defaults;
    configDefaults(defaults);
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Valid);
    EXPECT_STREQ(out.wifi.ssid, "HomeNet"); // the valid fields stay
    EXPECT_STREQ(out.timeZone, defaults.timeZone);
    EXPECT_EQ(out.brightness, defaults.brightness);
    EXPECT_EQ(out.nightToHour, defaults.nightToHour);
    EXPECT_EQ(memcmp(out.viewSeconds, defaults.viewSeconds, sizeof(out.viewSeconds)), 0);
    EXPECT_EQ(settingsError(out), nullptr);
}

TEST(ConfigValidation, defaultsAreValid)
{
    ApplicationConfigData d;
    configDefaults(d);
    EXPECT_EQ(settingsError(d), nullptr);
}

TEST(ConfigValidation, settingsError)
{
    ApplicationConfigData d = sample();
    d.brightness = 16;
    EXPECT_NE(settingsError(d), nullptr);
    d = sample();
    d.nightBrightness = 16;
    EXPECT_NE(settingsError(d), nullptr);
    d = sample();
    d.nightFromHour = 24;
    EXPECT_NE(settingsError(d), nullptr);
    d = sample();
    d.nightToHour = 24;
    EXPECT_NE(settingsError(d), nullptr);
    d = sample();
    d.driftPpm = NAN;
    EXPECT_NE(settingsError(d), nullptr);
    d = sample();
    strcpy(d.timeZone, "");
    EXPECT_NE(settingsError(d), nullptr);
    d = sample();
    memset(d.viewSeconds, 0, sizeof(d.viewSeconds));
    EXPECT_NE(settingsError(d), nullptr);
    d.viewSeconds[VIEW_PRESSURE] = 1;
    EXPECT_EQ(settingsError(d), nullptr);
}

TEST(ConfigValidation, timeZone)
{
    EXPECT_TRUE(isValidTimeZone("UTC0"));
    EXPECT_TRUE(isValidTimeZone("EET-2EEST,M3.5.0/3,M10.5.0/4"));
    EXPECT_TRUE(isValidTimeZone("<+03>-3"));
    EXPECT_TRUE(isValidTimeZone("IST-5:30"));
    EXPECT_TRUE(isValidTimeZone("AEST-10AEDT,M10.1.0,M4.1.0/3"));

    EXPECT_FALSE(isValidTimeZone(""));
    EXPECT_FALSE(isValidTimeZone("UTC"));            // no offset
    EXPECT_FALSE(isValidTimeZone("-3"));             // no name
    EXPECT_FALSE(isValidTimeZone("CET-1 CEST"));     // space
    EXPECT_FALSE(isValidTimeZone("CET-1;"));         // not TZ syntax
    EXPECT_FALSE(isValidTimeZone("<+03-3"));         // unclosed quoted name
    EXPECT_FALSE(isValidTimeZone("CET>-1"));
    EXPECT_FALSE(isValidTimeZone("CET-1'"));
    EXPECT_FALSE(isValidTimeZone("CET-1_"));         // not TZ syntax, after the name
    EXPECT_FALSE(isValidTimeZone("CET-1["));
    EXPECT_FALSE(isValidTimeZone("CET-1{"));
    EXPECT_TRUE(isValidTimeZone("cet-1"));           // lower case names are allowed
    EXPECT_FALSE(isValidTimeZone("~CET-1"));
    EXPECT_FALSE(isValidTimeZone("[CET-1"));
    EXPECT_FALSE(isValidTimeZone("{CET-1"));
    EXPECT_FALSE(isValidTimeZone("CE"));             // too short
    EXPECT_FALSE(isValidTimeZone(std::string(47, 'A').append("1").c_str())); // too long
}

TEST(ConfigValidation, parseNumber)
{
    uint8_t v = 99;
    EXPECT_TRUE(parseNumber("0", 15, v));
    EXPECT_EQ(v, 0);
    EXPECT_TRUE(parseNumber("15", 15, v));
    EXPECT_EQ(v, 15);
    EXPECT_TRUE(parseNumber("255", 255, v));
    EXPECT_EQ(v, 255);

    v = 99;
    EXPECT_FALSE(parseNumber("16", 15, v));
    EXPECT_FALSE(parseNumber("", 15, v));
    EXPECT_FALSE(parseNumber("-1", 15, v));
    EXPECT_FALSE(parseNumber("+1", 15, v));
    EXPECT_FALSE(parseNumber("1.5", 15, v));
    EXPECT_FALSE(parseNumber("1 ", 15, v));
    EXPECT_FALSE(parseNumber("0001", 255, v));
    EXPECT_FALSE(parseNumber("256", 255, v));
    EXPECT_FALSE(parseNumber("/", 255, v)); // the characters next to the digits
    EXPECT_FALSE(parseNumber(":", 255, v));
    EXPECT_EQ(v, 99);
}

TEST(ConfigValidation, ssid)
{
    EXPECT_TRUE(isValidSsid("HomeNet"));
    EXPECT_TRUE(isValidSsid("12345678901234567890123456789012"));   // 32: Wi-Fi limit
    EXPECT_FALSE(isValidSsid("123456789012345678901234567890123")); // 33
    EXPECT_FALSE(isValidSsid(""));
    EXPECT_FALSE(isValidSsid("bad\x01name"));
    EXPECT_FALSE(isValidSsid("tab\tname"));
    EXPECT_FALSE(isValidSsid("\xFF\xFF"));

    // UTF-8: Cyrillic letters take 2 bytes each
    EXPECT_TRUE(isValidSsid("\xD0\x94\xD1\x96\xD0\xBC")); // 3 letters, 6 bytes
    std::string sixteen;
    for (int i = 0; i < 16; i++)
        sixteen += "\xD0\x94";
    EXPECT_TRUE(isValidSsid(sixteen.c_str()));                  // 32 bytes
    EXPECT_FALSE(isValidSsid((sixteen + "\xD0\x94").c_str()));  // 34 bytes
    EXPECT_TRUE(isValidSsid("Caf\xC3\xA9 \xF0\x9F\x93\xB6"));   // accent and emoji

    // broken UTF-8
    EXPECT_FALSE(isValidSsid("\xD0"));          // cut sequence
    EXPECT_FALSE(isValidSsid("\xD0" "A"));         // missing continuation
    EXPECT_FALSE(isValidSsid("\x94" "abc"));       // continuation without lead
    EXPECT_FALSE(isValidSsid("\xC0\x80"));      // overlong
    EXPECT_FALSE(isValidSsid("\xC1\xBF"));      // overlong
    EXPECT_FALSE(isValidSsid("\xF5\x80\x80\x80")); // beyond U+10FFFF
    EXPECT_FALSE(isValidSsid("\xF8\x80\x80\x80\x80")); // no such lead byte
    EXPECT_FALSE(isValidSsid("\xE2\x82"));      // cut 3-byte sequence
    EXPECT_FALSE(isValidSsid("del\x7F"));        // DEL is a control character
    EXPECT_TRUE(isValidSsid("\xE2\x82\xAC"));   // euro sign, 3 bytes
    EXPECT_TRUE(isValidSsid("\xF4\x8F\xBF\xBF")); // U+10FFFF, the last code point
}

TEST(ConfigValidation, password)
{
    EXPECT_TRUE(isValidPassword(""));
    EXPECT_TRUE(isValidPassword("12345678"));
    EXPECT_TRUE(isValidPassword(std::string(63, 'p').c_str()));
    EXPECT_FALSE(isValidPassword("1234567"));
    EXPECT_FALSE(isValidPassword(std::string(64, 'p').c_str()));
    EXPECT_FALSE(isValidPassword("tab\there1"));
    EXPECT_FALSE(isValidPassword("delete\x7F" "1"));
    EXPECT_FALSE(isValidPassword("caf\xC3\xA9" "1234")); // printable ASCII only
    EXPECT_TRUE(isValidPassword(" ~ spaces~ "));
}

TEST(ConfigValidation, driftLimits)
{
    EXPECT_TRUE(isValidDrift(-500.0f));
    EXPECT_TRUE(isValidDrift(500.0f));
    EXPECT_FALSE(isValidDrift(-500.1f));
    EXPECT_FALSE(isValidDrift(500.1f));
    EXPECT_FALSE(isValidDrift(INFINITY));
}

// a sealed record with a changed header, to test the header checks
static std::vector<uint8_t> recordWithHeader(uint32_t magic, uint16_t version, uint16_t size)
{
    std::vector<uint8_t> bytes(size, 0);
    StoredConfig rec = sealConfig(sample());
    memcpy(bytes.data(), &rec, size - 4 < sizeof(rec) - 4 ? size - 4 : sizeof(rec) - 4);
    memcpy(bytes.data(), &magic, 4);
    memcpy(bytes.data() + 4, &version, 2);
    memcpy(bytes.data() + 6, &size, 2);
    const uint32_t c = fnv(bytes.data(), size - 4);
    memcpy(bytes.data() + size - 4, &c, 4);
    return eepromWith(bytes.data(), bytes.size());
}

TEST(ConfigRecord, headerChecks)
{
    ApplicationConfigData out;
    const uint32_t magic = sealConfig(sample()).magic;
    EXPECT_EQ(loadConfig(recordWithHeader(magic, 5, 472).data(), 512, out), ConfigLoadResult::Valid);
    EXPECT_EQ(loadConfig(recordWithHeader(magic, 5, 472).data(), 100, out), ConfigLoadResult::Defaults); // buffer too short
    EXPECT_EQ(loadConfig(recordWithHeader(magic + 1, 5, 472).data(), 512, out), ConfigLoadResult::Defaults);
    EXPECT_EQ(loadConfig(recordWithHeader(magic, 1, 472).data(), 512, out), ConfigLoadResult::Defaults);
    EXPECT_EQ(loadConfig(recordWithHeader(magic, 5, 116).data(), 512, out), ConfigLoadResult::Defaults); // too short
    EXPECT_EQ(loadConfig(recordWithHeader(magic, 5, 474).data(), 512, out), ConfigLoadResult::Defaults); // not 4-aligned
    EXPECT_EQ(loadConfig(recordWithHeader(magic, 5, 468).data(), 512, out), ConfigLoadResult::Migrated); // current version, other size
    EXPECT_STREQ(out.wifi.ssid, "HomeNet");
}

TEST(ConfigRecord, badStoredValuesGetDefaults)
{
    ApplicationConfigData d = sample(), defaults;
    configDefaults(defaults);
    d.nightBrightness = 200;
    d.nightToHour = 30;
    d.driftPpm = 9999.0f;
    strcpy(d.wifi.password, "short"); // a network with a bad password is dropped
    StoredConfig rec = sealConfig(d);
    std::vector<uint8_t> e = eepromWith(&rec, sizeof(rec));

    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Valid);
    EXPECT_EQ(out.nightBrightness, defaults.nightBrightness);
    EXPECT_EQ(out.nightToHour, defaults.nightToHour);
    EXPECT_EQ(out.driftPpm, 0.0f);
    EXPECT_EQ(wifiNetworkCount(out), 0u);
    EXPECT_EQ(settingsError(out), nullptr);
}

TEST(ConfigRecord, version4RecordKeepsItsNetworkAndHasNoMore)
{
    // version 4: the record up to driftPpm (180 bytes)
    ApplicationConfigData d = sample();
    d.driftPpm = 12.5f;
    StoredConfig rec = sealConfig(d);
    std::vector<uint8_t> bytes(180);
    memcpy(bytes.data(), &rec, 176);
    const uint16_t version = 4, size = 180;
    memcpy(bytes.data() + 4, &version, 2);
    memcpy(bytes.data() + 6, &size, 2);
    const uint32_t c = fnv(bytes.data(), 176);
    memcpy(bytes.data() + 176, &c, 4);

    std::vector<uint8_t> e = eepromWith(bytes.data(), bytes.size());
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Migrated);
    EXPECT_FLOAT_EQ(out.driftPpm, 12.5f);
    EXPECT_EQ(wifiNetworkCount(out), 1u);
    EXPECT_STREQ(wifiNetwork(out, 0).ssid, "HomeNet");
    EXPECT_STREQ(wifiNetwork(out, 1).ssid, ""); // not read from the 0xFF after the record
}

TEST(ConfigRecord, allNetworksRoundTrip)
{
    ApplicationConfigData d = sample();
    ASSERT_EQ(addWifiNetwork(d, "Office", ""), nullptr);
    ASSERT_EQ(addWifiNetwork(d, "Дача", "password1"), nullptr);
    ASSERT_EQ(addWifiNetwork(d, "Phone", "hotspot99"), nullptr);

    StoredConfig rec = sealConfig(d);
    std::vector<uint8_t> e = eepromWith(&rec, sizeof(rec));
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Valid);
    EXPECT_EQ(wifiNetworkCount(out), 4u);
    EXPECT_STREQ(wifiNetwork(out, 3).ssid, "Phone");
    EXPECT_STREQ(wifiNetwork(out, 3).password, "hotspot99");
}

TEST(ConfigRecord, damagedNetworkIsDroppedAndTheOthersMoveUp)
{
    ApplicationConfigData d = sample();
    ASSERT_EQ(addWifiNetwork(d, "Office", ""), nullptr);
    ASSERT_EQ(addWifiNetwork(d, "Phone", "hotspot99"), nullptr);
    memset(wifiNetwork(d, 1).ssid, 0xFF, sizeof(WifiNetwork::ssid)); // not UTF-8, not terminated

    StoredConfig rec = sealConfig(d);
    std::vector<uint8_t> e = eepromWith(&rec, sizeof(rec));
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Valid);
    EXPECT_EQ(wifiNetworkCount(out), 2u);
    EXPECT_STREQ(wifiNetwork(out, 0).ssid, "HomeNet");
    EXPECT_STREQ(wifiNetwork(out, 1).ssid, "Phone");
}

TEST(ConfigRecord, networkAfterAGapIsKept)
{
    ApplicationConfigData d = sample();
    strcpy(wifiNetwork(d, 2).ssid, "Later"); // a gap at place 1
    StoredConfig rec = sealConfig(d);
    std::vector<uint8_t> e = eepromWith(&rec, sizeof(rec));
    ApplicationConfigData out;
    loadConfig(e.data(), e.size(), out);
    EXPECT_EQ(wifiNetworkCount(out), 2u);
    EXPECT_STREQ(wifiNetwork(out, 1).ssid, "Later");
}

TEST(WifiNetworks, addUpdatesAKnownNameAndStopsWhenFull)
{
    ApplicationConfigData d;
    configDefaults(d);
    EXPECT_EQ(wifiNetworkCount(d), 0u);

    EXPECT_EQ(addWifiNetwork(d, "A", "password1"), nullptr);
    EXPECT_EQ(addWifiNetwork(d, "A", "password2"), nullptr); // new password, same place
    EXPECT_EQ(wifiNetworkCount(d), 1u);
    EXPECT_STREQ(wifiNetwork(d, 0).password, "password2");

    EXPECT_EQ(addWifiNetwork(d, "B", ""), nullptr);
    EXPECT_EQ(addWifiNetwork(d, "C", ""), nullptr);
    EXPECT_EQ(addWifiNetwork(d, "D", ""), nullptr);
    EXPECT_NE(addWifiNetwork(d, "E", ""), nullptr);
    EXPECT_EQ(addWifiNetwork(d, "D", "password3"), nullptr); // known names still work when full
    EXPECT_EQ(wifiNetworkCount(d), WIFI_NETWORKS);
}

TEST(WifiNetworks, addRejectsBadInputAndChangesNothing)
{
    ApplicationConfigData d = sample(), before = sample();
    EXPECT_NE(addWifiNetwork(d, "", "password1"), nullptr);
    EXPECT_NE(addWifiNetwork(d, std::string(33, 'n').c_str(), ""), nullptr);
    EXPECT_NE(addWifiNetwork(d, "Net", "short"), nullptr);
    EXPECT_NE(addWifiNetwork(d, "HomeNet", "short"), nullptr);
    EXPECT_EQ(memcmp(&d, &before, sizeof(d)), 0);
}

TEST(WifiNetworks, removeMovesTheOthersUp)
{
    ApplicationConfigData d = sample();
    addWifiNetwork(d, "B", "");
    addWifiNetwork(d, "C", "");

    removeWifiNetwork(d, 0);
    EXPECT_EQ(wifiNetworkCount(d), 2u);
    EXPECT_STREQ(wifiNetwork(d, 0).ssid, "B");
    EXPECT_STREQ(wifiNetwork(d, 1).ssid, "C");
    EXPECT_STREQ(wifiNetwork(d, 2).ssid, "");

    removeWifiNetwork(d, 1);
    removeWifiNetwork(d, 0);
    EXPECT_EQ(wifiNetworkCount(d), 0u);
    EXPECT_EQ(settingsError(d), nullptr);
}

TEST(WifiNetworks, find)
{
    ApplicationConfigData d = sample();
    addWifiNetwork(d, "Office", "");
    EXPECT_EQ(findWifiNetwork(d, "HomeNet"), 0);
    EXPECT_EQ(findWifiNetwork(d, "Office"), 1);
    EXPECT_EQ(findWifiNetwork(d, "office"), -1);
    EXPECT_EQ(findWifiNetwork(d, ""), -1);
}

TEST(WifiNetworks, connectOrderIsStrongestFoundFirst)
{
    ApplicationConfigData d = sample(); // HomeNet
    addWifiNetwork(d, "Office", "");
    addWifiNetwork(d, "Phone", "hotspot99");
    addWifiNetwork(d, "Hidden", "");

    const char *found[] = {"Neighbour", "Phone", "HomeNet", "Office", "HomeNet"};
    const int32_t rssi[] = {-30, -70, -80, -50, -60}; // HomeNet twice: -60 counts
    uint8_t order[WIFI_NETWORKS];
    ASSERT_EQ(wifiConnectOrder(d, found, rssi, 5, order), 4u);
    EXPECT_EQ(order[0], 1); // Office -50
    EXPECT_EQ(order[1], 0); // HomeNet -60
    EXPECT_EQ(order[2], 2); // Phone -70
    EXPECT_EQ(order[3], 3); // Hidden: not found, tried last
}

TEST(WifiNetworks, connectOrderKeepsTheStoredOrderForEqualSignals)
{
    ApplicationConfigData d = sample();
    addWifiNetwork(d, "Office", "");
    const char *found[] = {"Office", "HomeNet"};
    const int32_t rssi[] = {-50, -50};
    uint8_t order[WIFI_NETWORKS];
    ASSERT_EQ(wifiConnectOrder(d, found, rssi, 2, order), 2u);
    EXPECT_EQ(order[0], 0);
    EXPECT_EQ(order[1], 1);
}

TEST(WifiNetworks, connectOrderWithNothingFoundOrNothingStored)
{
    ApplicationConfigData d = sample(), empty;
    configDefaults(empty);
    const char *found[] = {"HomeNet"};
    const int32_t rssi[] = {-40};
    uint8_t order[WIFI_NETWORKS];
    ASSERT_EQ(wifiConnectOrder(d, found, rssi, 0, order), 1u); // still tried: may be hidden
    EXPECT_EQ(order[0], 0);
    EXPECT_EQ(wifiConnectOrder(empty, found, rssi, 1, order), 0u);
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
