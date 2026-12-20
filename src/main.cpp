#include "Arduino.h"
#include <SPI.h>
#include "driver.h"
#include "max7219driver.h"

#include "fonts.h"
#include "logger.h"
#include "application-config.h"
#include "web-client.h"
#include "climateSensor.h"

#include "clock.h"
#include "ntp-time-source.h"
#include "rtc-store.h"
#include "time-keeper.h"
#include "view-cycle.h"

// POSIX TZ rule: Eastern European Time with daylight saving time.
// Examples: "CET-1CEST,M3.5.0,M10.5.0/3" (Central Europe), "GMT0BST,M3.5.0/1,M10.5.0" (UK)
static const char *TIME_ZONE = "EET-2EEST,M3.5.0/3,M10.5.0/4";
static const char *NTP_SERVER = "pool.ntp.org";

Font font1 = Font(fontBitmap1, fontOffsets1, 33);
Font font2 = Font(fontBitmap2, fontOffsets2, 33);

Max7219Driver chipDriver = Max7219Driver(SPISettings(500000, MSBFIRST, SPI_MODE0), 16, 14, 19, 23);
SegmentDisplayDriver displayDriver = SegmentDisplayDriver(&chipDriver);

Logger logger;
ApplicationConfig config;
EthernetClient client(config, logger);
HardwareClock clk;
NtpTimeSource ntp;
TimeKeeper timeKeeper(clk, ntp);

EnvSensorAHT20BMP280 sensor;

// views: clock, temperature, humidity, pressure; seconds each
enum View : uint8_t { VIEW_CLOCK, VIEW_TEMPERATURE, VIEW_HUMIDITY, VIEW_PRESSURE, VIEW_COUNT };
const uint8_t viewSeconds[VIEW_COUNT] = {60, 10, 10, 5};
ViewCycle views(viewSeconds, VIEW_COUNT);

uint8_t lastSecond = 0;
uint8_t lastQuarter = 0;

void drawClock(const tm &t);
void drawValue(const char *label, float value, bool decimals, const char *unit);
String timeStatus();

static String hhmm(const tm &t)
{
  char buf[6];
  strftime(buf, sizeof(buf), "%H:%M", &t);
  return buf;
}

void setup()
{
  Serial.begin(74880);
  logger.initialize(Serial);

  displayDriver.begin();
  displayDriver.putText("WiFi", &font2, 0, 0, 4);
  displayDriver.update();

  // local time rule for the display, also before the first NTP sync
  setenv("TZ", TIME_ZONE, 1);
  tzset();

  clk.initialize();
  TimeSnapshot snapshot;
  if (resetKeepsTime() && loadTimeSnapshot(snapshot) && timeKeeper.restore(snapshot))
    logger.info("Time restored after reset");
  else
    logger.warn("Time unknown until the first NTP sync");

  config.initialize();
  client.setTimeStatusProvider(timeStatus);
  client.initialize();

  // non-blocking: the SDK syncs in the background when Wi-Fi is up
  ntp.begin(TIME_ZONE, NTP_SERVER);

  sensor.initialize();
}

void loop()
{
  client.loop();

  // sets the clock only from a valid NTP result; without Wi-Fi nothing changes
  if (timeKeeper.loop(millis()))
    logger.info("NTP: time synced, " + hhmm(clk.getTime()));

  const tm t = clk.getTime();

  // every second
  if (lastSecond != t.tm_sec)
  {
    lastSecond = t.tm_sec;
    sensor.update();
    views.tick();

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
  out += "\n";
  return out;
}
