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
