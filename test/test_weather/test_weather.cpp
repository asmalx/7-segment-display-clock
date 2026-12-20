#include <gtest/gtest.h>

#include "weather-parse.h"

// a real response (2026-12-20), units block first
static const char *RESPONSE =
    "{\"latitude\":50.45,\"longitude\":30.52,\"generationtime_ms\":0.09,\"utc_offset_seconds\":0,"
    "\"timezone\":\"GMT\",\"timezone_abbreviation\":\"GMT\",\"elevation\":179.0,"
    "\"current_units\":{\"time\":\"iso8601\",\"interval\":\"seconds\",\"temperature_2m\":\"°C\",\"weather_code\":\"wmo code\"},"
    "\"current\":{\"time\":\"2026-12-20T14:45\",\"interval\":900,\"temperature_2m\":-3.4,\"weather_code\":71}}";

TEST(Weather, readsTheCurrentObjectNotTheUnits)
{
    float t = 0;
    int code = -1;
    ASSERT_TRUE(parseCurrentWeather(RESPONSE, t, code));
    EXPECT_FLOAT_EQ(t, -3.4f);
    EXPECT_EQ(code, 71);
}

TEST(Weather, keysInAnyOrderAndWithSpaces)
{
    float t = 0;
    int code = -1;
    ASSERT_TRUE(parseCurrentWeather("{\"current\": {\"weather_code\" : 3, \"temperature_2m\" : 21}}", t, code));
    EXPECT_FLOAT_EQ(t, 21.0f);
    EXPECT_EQ(code, 3);
}

TEST(Weather, rejectsIncompleteOrErrorResponses)
{
    float t = 5;
    int code = 5;
    EXPECT_FALSE(parseCurrentWeather("", t, code));
    EXPECT_FALSE(parseCurrentWeather("{\"error\":true,\"reason\":\"Latitude must be in range\"}", t, code));
    EXPECT_FALSE(parseCurrentWeather("{\"current\":{\"temperature_2m\":1.0}}", t, code));          // no code
    EXPECT_FALSE(parseCurrentWeather("{\"current\":{\"weather_code\":1}}", t, code));              // no temperature
    EXPECT_FALSE(parseCurrentWeather("{\"current\":{\"temperature_2m\":null,\"weather_code\":1}}", t, code));
    EXPECT_FALSE(parseCurrentWeather("{\"current\":{\"temperature_2m\":1.0,\"weather_code\":1", t, code)); // cut off
    EXPECT_FALSE(parseCurrentWeather("{\"current_units\":{\"temperature_2m\":\"°C\",\"weather_code\":\"wmo code\"}}", t, code));
    EXPECT_FLOAT_EQ(t, 5.0f); // unchanged
    EXPECT_EQ(code, 5);
}

TEST(Weather, rejectsImplausibleValues)
{
    float t = 0;
    int code = 0;
    EXPECT_FALSE(parseCurrentWeather("{\"current\":{\"temperature_2m\":150,\"weather_code\":1}}", t, code));
    EXPECT_FALSE(parseCurrentWeather("{\"current\":{\"temperature_2m\":1,\"weather_code\":100}}", t, code));
    EXPECT_FALSE(parseCurrentWeather("{\"current\":{\"temperature_2m\":1,\"weather_code\":-1}}", t, code));
}

TEST(Weather, keyMustMatchExactly)
{
    float t = 0;
    int code = 0;
    // "apparent_temperature_2m" is not "temperature_2m"
    EXPECT_FALSE(parseCurrentWeather("{\"current\":{\"apparent_temperature_2m\":1,\"weather_code\":1}}", t, code));
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
