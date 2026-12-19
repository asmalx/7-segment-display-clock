#include "Arduino.h"
#include <SPI.h>
#include "driver.h"
#include "max7219driver.h"

#include "fonts.h"
#include "logger.h"
#include "application-config.h"
#include "web-client.h"
#include "formatter.h"
#include "climateSensor.h"

#include "clock.h"
#include "ntp-time-source.h"
#include "rtc-store.h"
#include "time-keeper.h"

// POSIX TZ rule: Eastern European Time with daylight saving time.
// Examples: "CET-1CEST,M3.5.0,M10.5.0/3" (Central Europe), "GMT0BST,M3.5.0/1,M10.5.0" (UK)
static const char *TIME_ZONE = "EET-2EEST,M3.5.0/3,M10.5.0/4";
static const char *NTP_SERVER = "pool.ntp.org";

Font font1 = Font(fontBitmap1, fontOffsets1, 33);
Font font2 = Font(fontBitmap2, fontOffsets2, 33);

const int MAX_NUMBERS = 192;
int numberCount = 0;

SPISettings settings = SPISettings(500000, MSBFIRST, SPI_MODE0);

Max7219Driver chipDriver = Max7219Driver(settings, 16, 14, 19, 23);
SegmentDisplayDriver displayDriver = SegmentDisplayDriver(&chipDriver);

SimpleSerialLogger logger(false);
ApplicationConfig config;
EthernetClient client(config, logger);
DataFormatter fmt;
HardwareClock clk;
NtpTimeSource ntp;
TimeKeeper timeKeeper(clk, ntp);

EnvSensorAHT20BMP280 sensor;

char array[64];
uint8_t rawBuffer[192];

tm timeNow;
uint16_t i = 0;

String a = "";

// TODO: to enum
volatile uint8_t viewMode = 0;
volatile uint8_t viewSecoonds = 0;
uint8_t viewLimits[4] = {60, 10, 10, 5};

uint8_t lastSecond = 0;

uint8_t passed250millis = 0;

void updateSecondsBar(tm t);
void putClockText(const char *text);
String timeStatus();

void setup()
{

  Serial.begin(74880);

  String hi = "WiFi";
  Serial.println("Hello, starting init...");
  displayDriver.begin();
  displayDriver.clear();
  displayDriver.putText((char *)(hi.c_str()), &font2, 0, 0, 4);

  displayDriver.update();

  logger.initialize(Serial);

  // local time rule for the display, also before the first NTP sync
  setenv("TZ", TIME_ZONE, 1);
  tzset();

  clk.initialize();
  TimeSnapshot snapshot;
  if (loadTimeSnapshot(snapshot) && timeKeeper.restore(snapshot))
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
  i++;

  client.loop();

  // sets the clock only from a valid NTP result; without Wi-Fi nothing changes
  if (timeKeeper.loop(millis()))
  {
    String msg = "NTP: time synced, ";
    msg += fmt.formatTime(clk.getTime());
    logger.info(msg.c_str());
  }

  tm t = clk.getTime();
  uint8_t pass = clk.event250millis();

  // every sec
  if (lastSecond != t.tm_sec)
  {
    sensor.update();
    lastSecond = t.tm_sec;
    viewSecoonds++;

    // keep the time over software resets
    if (timeKeeper.isTimeKnown())
      saveTimeSnapshot(timeKeeper.snapshot());
  }

  // every 250milis
  if (passed250millis != pass)
  {
    passed250millis = pass;
    displayDriver.clear();

    if (viewMode == 0)
    {
      if (timeKeeper.isTimeKnown())
      {
        String text = fmt.formatTime(t);
        putClockText(text.c_str());
        updateSecondsBar(t);
      }
      else
      {
        putClockText("--:--");
      }
    }
    // sensor values are NaN while unknown: never convert NaN to int
    if (viewMode == 1)
    {
      float v = sensor.getTemperature();
      String text = "t";
      text += isnan(v) ? String("--") : String(v);
      displayDriver.putText(text.c_str(), &font2, 0, 0, 3);
    }
    if (viewMode == 2)
    {
      float v = sensor.getHumidity();
      String text = "h";
      text += isnan(v) ? String("--") : String(lroundf(v));
      text += "%";
      displayDriver.putText(text.c_str(), &font2, 0, 0, 3);
    }
    if (viewMode == 3)
    {
      float v = sensor.getPressure();
      String text = "p";
      text += isnan(v) ? String("--") : String(lroundf(v));
      displayDriver.putText(text.c_str(), &font2, 0, 0, 3);
    }

    displayDriver.update();
  }
  // every N sec
  if (viewSecoonds > viewLimits[viewMode])
  {
    viewMode = (viewMode + 1) % 4;
    viewSecoonds = 0;
  }

  delay(50);
}

// centered; the digits are proportional, so wide times ("00:00") get less spacing
void putClockText(const char *text)
{
  const uint16_t displayWidth = displayDriver.displayPixelsWidth();
  uint8_t spacing = 4;
  while (spacing > 1 && SegmentDisplayDriver::textWidth(text, &font1, spacing) > displayWidth)
    spacing--;
  const uint16_t width = SegmentDisplayDriver::textWidth(text, &font1, spacing);
  const uint8_t x = width < displayWidth ? (displayWidth - width) / 2 : 0;
  displayDriver.putText(text, &font1, x, 0, spacing);
}

void updateSecondsBar(tm t)
{
  uint8_t i = 0;
  float filled = t.tm_sec * displayDriver.displayPixelsWidth() / 60.0;
  while (filled > 0.5)
  {
    displayDriver.setPixel(i, 34, true);
    filled -= 1.0;
    i++;
  }
}

String timeStatus()
{
  String out = "Time: ";
  out += timeKeeper.isTimeKnown() ? fmt.formatTime(clk.getTime()) : String("unknown");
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
