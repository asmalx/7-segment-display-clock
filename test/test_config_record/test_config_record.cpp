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
    strcpy(d.ssid, "HomeNet");
    strcpy(d.password, "secret123");
    d.weatherLat = 50.45f;
    d.weatherLon = 30.52f;
    return d;
}

// the older formats, as the earlier firmware wrote them
struct OldData
{
    char ssid[32];
    char password[64];
    float weatherLat;
    float weatherLon;
};

struct OldRecordV1
{
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    OldData data;
    uint32_t checksum;
};

static OldData oldSample()
{
    OldData d;
    memset(&d, 0, sizeof(d));
    strcpy(d.ssid, "HomeNet");
    strcpy(d.password, "secret123");
    d.weatherLat = 50.45f;
    d.weatherLon = 30.52f;
    return d;
}

static OldRecordV1 sealV1(const OldData &d)
{
    OldRecordV1 r;
    memset(&r, 0, sizeof(r));
    r.magic = 0xC10C5E77;
    r.version = 1;
    r.size = sizeof(OldRecordV1);
    r.data = d;
    uint32_t h = 2166136261u;
    const uint8_t *p = (const uint8_t *)&r;
    for (size_t i = 0; i < offsetof(OldRecordV1, checksum); i++)
        h = (h ^ p[i]) * 16777619u;
    r.checksum = h;
    return r;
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
    strcpy(d.ssid, name.c_str());
    StoredConfig rec = sealConfig(d);
    auto e = eepromWith(&rec, sizeof(rec));

    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Valid);
    EXPECT_EQ(std::string(out.ssid), name);
}

TEST(ConfigRecord, roundTrip)
{
    StoredConfig rec = sealConfig(sample());
    auto e = eepromWith(&rec, sizeof(rec));

    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Valid);
    EXPECT_STREQ(out.ssid, "HomeNet");
    EXPECT_STREQ(out.password, "secret123");
    EXPECT_FLOAT_EQ(out.weatherLat, 50.45f);
    EXPECT_FLOAT_EQ(out.weatherLon, 30.52f);
}

// a new chip: all 0xFF. The old firmware took that as a network name.
TEST(ConfigRecord, blankEepromGivesDefaults)
{
    std::vector<uint8_t> e(512, 0xFF);
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Defaults);
    EXPECT_STREQ(out.ssid, "");
    EXPECT_STREQ(out.password, "");
    EXPECT_FLOAT_EQ(out.weatherLat, 0.0f);
}

TEST(ConfigRecord, zeroEepromGivesDefaults)
{
    std::vector<uint8_t> e(512, 0x00);
    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Defaults);
    EXPECT_STREQ(out.ssid, "");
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
TEST(ConfigRecord, unversionedLayoutIsMigrated)
{
    OldData legacy = oldSample();
    auto e = eepromWith(&legacy, sizeof(legacy));

    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Migrated);
    EXPECT_STREQ(out.ssid, "HomeNet");
    EXPECT_STREQ(out.password, "secret123");
    EXPECT_FLOAT_EQ(out.weatherLat, 50.45f);
}

TEST(ConfigRecord, version1RecordIsMigrated)
{
    OldRecordV1 rec = sealV1(oldSample());
    auto e = eepromWith(&rec, sizeof(rec));

    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Migrated);
    EXPECT_STREQ(out.ssid, "HomeNet");
    EXPECT_STREQ(out.password, "secret123");
    EXPECT_FLOAT_EQ(out.weatherLon, 30.52f);
}

TEST(ConfigRecord, damagedVersion1RecordIsNotTrusted)
{
    OldRecordV1 rec = sealV1(oldSample());
    rec.data.weatherLat = 1.0f; // checksum no longer matches
    auto e = eepromWith(&rec, sizeof(rec));

    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Defaults);
}

TEST(ConfigRecord, legacyWithGarbageLocationKeepsWiFi)
{
    OldData legacy = oldSample();
    legacy.weatherLat = NAN;
    legacy.weatherLon = 1e30f;
    auto e = eepromWith(&legacy, sizeof(legacy));

    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Migrated);
    EXPECT_STREQ(out.ssid, "HomeNet");
    EXPECT_FLOAT_EQ(out.weatherLat, 0.0f);
    EXPECT_FLOAT_EQ(out.weatherLon, 0.0f);
}

TEST(ConfigRecord, unterminatedStringsAreRejected)
{
    OldData legacy;
    memset(&legacy, 'A', sizeof(legacy));
    auto e = eepromWith(&legacy, sizeof(legacy));

    ApplicationConfigData out;
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Defaults);
    EXPECT_STREQ(out.ssid, "");
}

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
    EXPECT_STREQ(out.ssid, "Дім");
    EXPECT_STREQ(out.password, "secret123");
    EXPECT_FLOAT_EQ(out.weatherLat, 50.45f);
    EXPECT_FLOAT_EQ(out.weatherLon, 30.52f);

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
    EXPECT_STREQ(out.ssid, "HomeNet");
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
    EXPECT_STREQ(out.ssid, "HomeNet");
    EXPECT_EQ(out.driftPpm, 0.0f); // not read from the 0xFF after the record
}

TEST(ConfigRecord, version4RecordGetsTheOutdoorViewDefault)
{
    ApplicationConfigData d = sample();
    d.driftPpm = 12.5f;
    setViewSeconds(d, VIEW_OUTDOOR, 99);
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
    EXPECT_EQ(viewSecondsOf(out, VIEW_OUTDOOR), DEFAULT_VIEW_SECONDS[VIEW_OUTDOOR]);
}

TEST(ConfigRecord, viewSecondsAccessors)
{
    ApplicationConfigData d;
    configDefaults(d);
    for (uint8_t v = 0; v < VIEW_COUNT; v++)
        EXPECT_EQ(viewSecondsOf(d, (View)v), DEFAULT_VIEW_SECONDS[v]);
    setViewSeconds(d, VIEW_PRESSURE, 3);
    setViewSeconds(d, VIEW_OUTDOOR, 4);
    EXPECT_EQ(d.viewSeconds[VIEW_PRESSURE], 3);
    EXPECT_EQ(d.outdoorSeconds, 4);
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
    const uint8_t views[VIEW_COUNT] = {30, 0, 5, 0, 7};
    for (uint8_t v = 0; v < VIEW_COUNT; v++)
        setViewSeconds(d, (View)v, views[v]);
    d.driftPpm = -3.5f;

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
    d.outdoorSeconds = 0; // all views off

    StoredConfig rec = sealConfig(d);
    std::vector<uint8_t> e = eepromWith(&rec, sizeof(rec));
    ApplicationConfigData out, defaults;
    configDefaults(defaults);
    EXPECT_EQ(loadConfig(e.data(), e.size(), out), ConfigLoadResult::Valid);
    EXPECT_STREQ(out.ssid, "HomeNet"); // the valid fields stay
    EXPECT_STREQ(out.timeZone, defaults.timeZone);
    EXPECT_EQ(out.brightness, defaults.brightness);
    EXPECT_EQ(out.nightToHour, defaults.nightToHour);
    EXPECT_EQ(memcmp(out.viewSeconds, defaults.viewSeconds, sizeof(out.viewSeconds)), 0);
    EXPECT_EQ(out.outdoorSeconds, defaults.outdoorSeconds);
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
    d.nightFromHour = 24;
    EXPECT_NE(settingsError(d), nullptr);
    d = sample();
    strcpy(d.timeZone, "");
    EXPECT_NE(settingsError(d), nullptr);
    d = sample();
    d.weatherLat = 91.0f;
    EXPECT_NE(settingsError(d), nullptr);
    d = sample();
    for (uint8_t v = 0; v < VIEW_COUNT; v++)
        setViewSeconds(d, (View)v, 0);
    EXPECT_NE(settingsError(d), nullptr);
    setViewSeconds(d, VIEW_OUTDOOR, 1);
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
}

TEST(ConfigValidation, password)
{
    EXPECT_TRUE(isValidPassword(""));
    EXPECT_TRUE(isValidPassword("12345678"));
    EXPECT_TRUE(isValidPassword(std::string(63, 'p').c_str()));
    EXPECT_FALSE(isValidPassword("1234567"));
    EXPECT_FALSE(isValidPassword(std::string(64, 'p').c_str()));
    EXPECT_FALSE(isValidPassword("tab\there1"));
}

TEST(ConfigValidation, location)
{
    EXPECT_TRUE(isValidLocation(0, 0));
    EXPECT_TRUE(isValidLocation(-90, 180));
    EXPECT_FALSE(isValidLocation(90.1f, 0));
    EXPECT_FALSE(isValidLocation(0, -180.1f));
    EXPECT_FALSE(isValidLocation(NAN, 0));
}

TEST(ConfigValidation, parseCoordinate)
{
    float v = 0;
    EXPECT_TRUE(parseCoordinate("50.45", v));
    EXPECT_NEAR(v, 50.45f, 1e-4);
    EXPECT_TRUE(parseCoordinate("-3.7", v));
    EXPECT_NEAR(v, -3.7f, 1e-4);
    EXPECT_TRUE(parseCoordinate(" 30,52 ", v)); // comma from some keyboards
    EXPECT_NEAR(v, 30.52f, 1e-4);
    EXPECT_TRUE(parseCoordinate("+12", v));
    EXPECT_FLOAT_EQ(v, 12.0f);

    // String::toFloat() made all of these 0, a valid location
    const char *bad[] = {"", " ", "abc", "1.2.3", "12abc", "-", ".", "nan", "1e5", "1 2"};
    for (const char *t : bad)
        EXPECT_FALSE(parseCoordinate(t, v)) << '"' << t << '"';
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
