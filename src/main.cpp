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

uint8_t lastHour = 0;
uint8_t lastSecond = 0;

int lastTimeSync = 10000;

uint8_t passed250millis = 0;

void updateSecondsBar(tm t);

void setup()
{

  Serial.begin(74880);

  String hi = "WiFi";
  Serial.println("Hello, starting init...");
  displayDriver.clear();
  displayDriver.putText((char *)(hi.c_str()), &font2, 0, 0, 4);

  displayDriver.update();

  logger.initialize(Serial);

  config.initialize();
  clk.initialize();

  client.initialize();

  tm preciseTime;

  hi = ".../t";
  displayDriver.putText((char *)(hi.c_str()), &font1, 0, 0, 4);


  clk.correctTime(preciseTime);

  String hhmm = "precise time:";
  hhmm += fmt.formatTime(preciseTime);
  logger.warn(hhmm.c_str());

  sensor.initialize();
}


void loop()
{
  i++;

  client.loop();

  tm t = clk.getTime();
  uint8_t pass = clk.event250millis();

  // every sec
  if (lastSecond != t.tm_sec)
  {
    sensor.update();
    lastSecond = t.tm_sec;
    viewSecoonds++;
  }

  // every 250milis
  if (passed250millis != pass)
  {
    displayDriver.configure();

    passed250millis = pass;
    displayDriver.clear();

    if (viewMode == 0)
    {
      String text = fmt.formatTime(t);
      displayDriver.putText((char *)(text.c_str()), &font1, 3, 0, 4);
      updateSecondsBar(t);
    }
    if (viewMode == 1)
    {
      String text = "t";
      text += sensor.getTemperature();
      displayDriver.putText((char *)(text.c_str()), &font2, 0, 0, 3);
    }
    if (viewMode == 2)
    {
      String text = "h";
      text += int(sensor.getHumidity());
      text += "%";
      displayDriver.putText((char *)(text.c_str()), &font2, 0, 0, 3);
    }
    if (viewMode == 3)
    {
      String text = "p";
      text += int(sensor.getPressure());
      displayDriver.putText((char *)(text.c_str()), &font2, 0, 0, 3);
    }

    displayDriver.update();
  }
  // every N sec
  if (viewSecoonds > viewLimits[viewMode])
  {
    viewMode = (viewMode + 1) % 4;
    viewSecoonds = 0;
  }

  // every 10 mins if not synced
  if (t.tm_min % 10 == 0 && lastTimeSync >= 24)
  {
    tm preciseTime;
    if (client.fetchTime(preciseTime))
    {
      lastTimeSync = 0;
      clk.correctTime(preciseTime);

      String hhmm = "precise time:";
      char sep;
      if (t.tm_sec % 2 == 1)
        sep = ':';
      else
        sep = ';';
      hhmm += fmt.formatTime(preciseTime, sep);
      logger.warn(hhmm.c_str());
    }
    else
    {
      String s = "Failed to fetch precise time, haven't synced for " + lastTimeSync;
      s += "hours.";
      logger.error(s.c_str());
    }
  }
  // every hour
  if (lastHour != t.tm_hour)
  {
    lastHour = t.tm_hour;
    lastHour += 1;
  }

  delay(50);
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