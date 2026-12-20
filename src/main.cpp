#include <Arduino.h>

#include "app-config.h"
#include "board-config.h"

#include "segment-display.h"
#include "max7219driver.h"
#include "bitmap-font.h"
#include "fonts.h"

#include "logger.h"
#include "application-config.h"
#include "wifi-portal.h"
#include "env-sensor.h"
#include "weather-client.h"

#include "clock.h"
#include "ntp-time-source.h"
#include "rtc-store.h"
#include "time-keeper.h"
#include "view-cycle.h"

Font font1 = Font(fontBitmap1, fontOffsets1, FONT1_HEIGHT);
Font font2 = Font(fontBitmap2, fontOffsets2, FONT2_HEIGHT);

Max7219Driver chipDriver = Max7219Driver(DISPLAY_SPI_HZ);
SegmentDisplayDriver displayDriver = SegmentDisplayDriver(&chipDriver);

Logger logger;
ApplicationConfig config;
WifiPortal portal(config, logger);
HardwareClock clk;
NtpTimeSource ntp;
TimeKeeper timeKeeper(clk, ntp);

EnvSensorAHT20BMP280 sensor;

WeatherClient weather(config, logger);

// seconds per view, from the settings; the outdoor view only with data
uint8_t viewSeconds[VIEW_COUNT];
ViewCycle views(viewSeconds, VIEW_COUNT);

uint8_t lastSecond = 0;
uint8_t lastQuarter = 0;

void drawClock(const tm &t);
void drawValue(const char *label, float value, bool decimals, const char *unit);
void showUpdateProgress(size_t done, size_t total);
void updateBrightness(const tm &t);
void updateViewSeconds();
void saveDrift();
String timeStatus();
String statusJson();

static String hhmm(const tm &t)
{
  char buf[6];
  strftime(buf, sizeof(buf), "%H:%M", &t);
  return buf;
}

void setup()
{
  Serial.begin(SERIAL_BAUD);
  logger.initialize(Serial);

  config.initialize();

  displayDriver.begin();
  displayDriver.setBrightness(config.get().brightness);
  displayDriver.putText("WiFi", &font2, 0, 0, 4);
  displayDriver.update();

  // local time rule for the display, also before the first NTP sync
  setenv("TZ", config.get().timeZone, 1);
  tzset();

  clk.initialize();
  timeKeeper.setStoredDrift(config.get().driftPpm);
  TimeSnapshot snapshot;
  if (resetKeepsTime() && loadTimeSnapshot(snapshot) && timeKeeper.restore(snapshot))
    logger.info("Time restored after reset");
  else
    logger.warn("Time unknown until the first NTP sync");

  portal.setTimeStatusProvider(timeStatus);
  portal.setStatusJsonProvider(statusJson);
  portal.setUpdateProgress(showUpdateProgress);
  portal.initialize();

  // non-blocking: the SDK syncs in the background when Wi-Fi is up
  ntp.begin(config.get().timeZone, NTP_SERVER);

  sensor.initialize();
}

void loop()
{
  portal.loop();
  weather.loop();

  // sets the clock only from a valid NTP result; without Wi-Fi nothing changes
  if (timeKeeper.loop(millis()))
  {
    logger.info("NTP: time synced, " + hhmm(clk.getTime()));
    saveDrift();
  }

  const tm t = clk.getTime();

  // every second
  if (lastSecond != t.tm_sec)
  {
    lastSecond = t.tm_sec;
    sensor.update();
    updateViewSeconds();
    views.tick();
    updateBrightness(t);

    // keep the time over software resets
    if (timeKeeper.isTimeKnown())
      saveTimeSnapshot(timeKeeper.snapshot());
  }

  // every 250 ms
  const uint8_t quarter = clk.event250millis();
  if (lastQuarter != quarter)
  {
    lastQuarter = quarter;
    displayDriver.clear();

    // sensor values are NaN while unknown
    switch (views.current())
    {
    case VIEW_CLOCK:
      drawClock(t);
      break;
    case VIEW_TEMPERATURE:
      drawValue("t", sensor.getTemperature(), true, "");
      break;
    case VIEW_HUMIDITY:
      drawValue("h", sensor.getHumidity(), false, "%");
      break;
    case VIEW_PRESSURE:
      drawValue("p", sensor.getPressure(), false, "");
      break;
    case VIEW_OUTDOOR:
      drawValue("o", weather.hasData() ? weather.temperature() : NAN, false, "");
      break;
    }

    displayDriver.update();
  }
  delay(50);
}

// Centered "HH:MM" with a seconds bar below, "--:--" while the time is
// unknown. The digits are proportional, so wide times ("00:00") get less
// spacing.
void drawClock(const tm &t)
{
  const bool known = timeKeeper.isTimeKnown();
  const String text = known ? hhmm(t) : String("--:--");

  const uint16_t displayWidth = displayDriver.displayPixelsWidth();
  uint8_t spacing = 4;
  while (spacing > 1 && SegmentDisplayDriver::textWidth(text.c_str(), &font1, spacing) > displayWidth)
    spacing--;
  const uint16_t width = SegmentDisplayDriver::textWidth(text.c_str(), &font1, spacing);
  const uint8_t x = width < displayWidth ? (displayWidth - width) / 2 : 0;
  displayDriver.putText(text.c_str(), &font1, x, 0, spacing);

  if (known)
  {
    const uint16_t filled = (t.tm_sec * displayWidth + 30) / 60;
    for (uint16_t i = 0; i < filled; i++)
      displayDriver.setPixel(i, 34, true);
  }
}

// Stores a new drift estimate, for the time without network after the next
// restart. Only a change of 2 ppm or more (0.17 s per day) is written: the
// EEPROM is flash, with limited write cycles.
void saveDrift()
{
  const DriftEstimator &drift = timeKeeper.driftEstimate();
  if (!drift.hasEstimate() || fabs(drift.ppm() - config.get().driftPpm) < 2.0)
    return;

  ApplicationConfigData c = config.get();
  c.driftPpm = (float)drift.ppm();
  if (!config.update(c))
    logger.info("Clock drift saved: " + String(drift.ppm(), 1) + " ppm");
}

void updateViewSeconds()
{
  for (uint8_t v = 0; v < VIEW_COUNT; v++)
    viewSeconds[v] = viewSecondsOf(config.get(), (View)v);
  if (!weather.hasData())
    viewSeconds[VIEW_OUTDOOR] = 0;
}

// the night brightness in the night hours, if the time is known
void updateBrightness(const tm &t)
{
  const ApplicationConfigData &c = config.get();
  const bool night = timeKeeper.isTimeKnown() && isInHours(t.tm_hour, c.nightFromHour, c.nightToHour);
  const uint8_t level = night ? c.nightBrightness : c.brightness;
  if (level != displayDriver.getBrightness())
    displayDriver.setBrightness(level);
}

// "<label><value><unit>", "--" for an unknown (NaN) value
void drawValue(const char *label, float value, bool decimals, const char *unit)
{
  String text = label;
  if (isnan(value))
    text += "--";
  else
    text += decimals ? String(value) : String(lroundf(value));
  text += unit;
  displayDriver.putText(text.c_str(), &font2, 0, 0, 3);
}

// "u123k": kilobytes of the new firmware written. Runs instead of loop()
// while an update is written, so it draws the frame itself.
void showUpdateProgress(size_t done, size_t total)
{
  static size_t shown = 0;
  if (done != 0 && done - shown < 16 * 1024 && done < total)
    return; // a frame takes ~10 ms: redraw every 16 KB
  shown = done;

  displayDriver.clear();
  const String text = "u" + String((unsigned)(done / 1024)) + "k";
  displayDriver.putText(text.c_str(), &font2, 0, 0, 3);
  displayDriver.update();
}

String timeStatus()
{
  String out = "Time: ";
  out += timeKeeper.isTimeKnown() ? hhmm(clk.getTime()) : String("unknown");
  out += "\nTime source: ";
  switch (timeKeeper.state())
  {
  case TimeKeeper::State::Synced:
    out += "NTP";
    break;
  case TimeKeeper::State::Restored:
    out += "restored after reset, not synced yet";
    break;
  default:
    out += "none (no NTP sync since power-on)";
  }
  out += "\nLast NTP sync: ";
  if (timeKeeper.hasSynced())
  {
    out += timeKeeper.secondsSinceSync(millis()) / 60;
    out += " min ago";
  }
  else
  {
    out += "never";
  }
  out += "\nRejected NTP results: ";
  out += timeKeeper.rejectedSamples();
  out += "\nClock drift: ";
  const DriftEstimator &drift = timeKeeper.driftEstimate();
  if (drift.hasEstimate())
  {
    out += String(drift.ppm(), 1);
    out += " ppm (measured over ";
    out += String(drift.baselineHours(), 1);
    out += " h)";
  }
  else
  {
    out += String(timeKeeper.driftPpm(), 1);
    out += " ppm (stored; a new measurement needs 12 h of NTP syncs)";
  }
  out += ", + = the clock runs fast\n";
  return out;
}

// a JSON number, null for NaN (unknown)
static void jsonNumber(String &out, float value, uint8_t decimals)
{
  if (isnan(value))
    out += "null";
  else
    out += String(value, (unsigned)decimals);
}

static void jsonHistory(String &out, const char *name, float EnvSample::*field, uint8_t decimals)
{
  const auto &history = sensor.getHistory();
  out += '"';
  out += name;
  out += "\":[";
  for (size_t i = 0; i < history.size(); i++)
  {
    if (i > 0)
      out += ',';
    jsonNumber(out, history.at(i).*field, decimals);
  }
  out += ']';
}

// /api/status: the values of the start page
String statusJson()
{
  String out;
  out.reserve(1800);

  out += "{\"time\":";
  if (timeKeeper.isTimeKnown())
  {
    char buf[9];
    const tm t = clk.getTime();
    strftime(buf, sizeof(buf), "%H:%M:%S", &t);
    out += '"';
    out += buf;
    out += '"';
  }
  else
    out += "null";

  out += ",\"timeSource\":\"";
  switch (timeKeeper.state())
  {
  case TimeKeeper::State::Synced:
    out += "NTP";
    break;
  case TimeKeeper::State::Restored:
    out += "restored after reset";
    break;
  default:
    out += "none";
  }
  out += "\",\"lastSyncMin\":";
  if (timeKeeper.hasSynced())
    out += timeKeeper.secondsSinceSync(millis()) / 60;
  else
    out += "null";

  out += ",\"driftPpm\":";
  jsonNumber(out, timeKeeper.driftPpm(), 1);
  out += ",\"driftMeasured\":";
  out += timeKeeper.driftEstimate().hasEstimate() ? "true" : "false";

  out += ",\"temperature\":";
  jsonNumber(out, sensor.getTemperature(), 1);
  out += ",\"humidity\":";
  jsonNumber(out, sensor.getHumidity(), 1);
  out += ",\"pressure\":";
  jsonNumber(out, sensor.getPressure(), 1);

  out += ",\"outdoor\":";
  if (weather.hasData())
  {
    out += "{\"temperature\":";
    jsonNumber(out, weather.temperature(), 1);
    out += ",\"code\":";
    out += weather.code();
    out += ",\"ageMin\":";
    out += weather.ageMinutes();
    out += '}';
  }
  else
    out += "null";

  out += ",\"rssi\":";
  out += WiFi.RSSI();
  out += ",\"uptime\":";
  out += millis() / 1000;

  // 64 samples, 22.5 min apart, oldest first
  out += ",\"history\":{";
  jsonHistory(out, "t", &EnvSample::temperature, 1);
  out += ',';
  jsonHistory(out, "h", &EnvSample::humidity, 1);
  out += ',';
  jsonHistory(out, "p", &EnvSample::pressure, 1);
  out += "}}";
  return out;
}
