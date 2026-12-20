#include <Arduino.h>

#include "config/app-config.h"
#include "config/board-config.h"

#include "segment-display.h"
#include "transition.h"
#include "display/max7219driver.h"
#include "bitmap-font.h"
#include "fonts.h"

#include "logger.h"
#include "settings/application-config.h"
#include "settings/quick-restart-file.h"
#include "network/wifi-link.h"
#include "web/web-ui.h"
#include "sensors/env-sensor.h"

#include "time/clock.h"
#include "time/ntp-time-source.h"
#include "time/rtc-store.h"
#include "time-keeper.h"
#include "view-cycle.h"
#include "quick-restarts.h"

Font font1 = Font(fontBitmap1, fontOffsets1, FONT1_HEIGHT);
Font font2 = Font(fontBitmap2, fontOffsets2, FONT2_HEIGHT);

Max7219Driver chipDriver = Max7219Driver(DISPLAY_SPI_HZ);
SegmentDisplayDriver displayDriver = SegmentDisplayDriver(&chipDriver);

Logger logger;
ApplicationConfig config;
HardwareClock clk;
NtpTimeSource ntp;
TimeKeeper timeKeeper(clk, ntp);

EnvSensorAHT20BMP280 sensor;

ViewCycle views(config.get().viewSeconds, VIEW_COUNT);

bool setupMode = false;          // the setup access point runs
bool quickRestartPending = false; // the quick-restart count is not reset yet

uint8_t lastSecond = 0;
uint8_t lastQuarter = 0;

// animated change between views (lib/display/transition.h)
TransitionPlayer transition;
PackedBitmap transitionFrame;
uint32_t lastFrameMs = 0;
const uint8_t NO_VIEW = 255, SETUP_HINT = 254;
uint8_t shownView = NO_VIEW; // on the display now: a view, the setup hint or nothing yet
int shownMinute = -1;        // the minute on the clock view, -1 while the time is unknown

void drawView(const tm &t);
void drawClock(const tm &t);
void drawValue(const char *label, float value, bool decimals, const char *unit);
void updateBrightness(const tm &t);
void saveDrift();
String statusJson();

WifiLink wifi(config, logger);
WebUi web(config, logger, statusJson);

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

#if defined(ESP32)
  transition.addEntropy(esp_random());
#else
  transition.addEntropy(ESP.random());
#endif

  bool forceSetup = false;
  const uint8_t restarts = countQuickRestart(readQuickRestarts(), forceSetup);
  writeQuickRestarts(restarts);
  quickRestartPending = restarts != 0;

  displayDriver.begin();
  displayDriver.setBrightness(config.get().brightness);
  displayDriver.putText(forceSetup ? "Setup" : "WiFi", &font2, 0, 0, forceSetup ? 3 : 4);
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

  setupMode = !wifi.begin(forceSetup);
  web.begin(!setupMode);

  // non-blocking: the SDK syncs in the background when Wi-Fi is up
  ntp.begin(config.get().timeZone, NTP_SERVER);

  sensor.initialize();
}

void loop()
{
  wifi.loop();
  web.loop();

  // sets the clock only from a valid NTP result; without Wi-Fi nothing changes
  if (timeKeeper.loop())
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

    // ran long enough: this start was not a quick one
    if (quickRestartPending && millis() >= QUICK_RESTART_MS)
    {
      writeQuickRestarts(0);
      quickRestartPending = false;
    }
    views.tick();
    updateBrightness(t);

    // keep the time over software resets
    if (timeKeeper.isTimeKnown())
      saveTimeSnapshot(timeKeeper.snapshot());
  }

  // a transition runs at its own frame rate; the views wait until it ends
  if (transition.active())
  {
    const uint32_t now = millis();
    if (now - lastFrameMs >= TransitionPlayer::FRAME_MS)
    {
      lastFrameMs = now;
      transition.frame(now, transitionFrame);
      displayDriver.copyFrom(transitionFrame);
      displayDriver.update();
    }
    delay(5);
    return;
  }

  // every 250 ms
  const uint8_t quarter = clk.event250millis();
  if (lastQuarter != quarter)
  {
    lastQuarter = quarter;

    // the setup access point runs: 5 s of every 30 s, ask to join ClockSetup
    const uint8_t show = setupMode && millis() / 1000 % 30 < 5 ? SETUP_HINT : views.current();
    const int minute = timeKeeper.isTimeKnown() ? t.tm_min : -1;

    // a transition when the view changes, and on the clock view when the
    // minute changes (also from "--:--" to the time)
    const bool viewChanged = show != shownView && show < VIEW_COUNT && shownView < VIEW_COUNT;
    const bool minuteChanged = show == VIEW_CLOCK && shownView == VIEW_CLOCK && minute != shownMinute;
    const bool animate = viewChanged || minuteChanged;
    if (animate)
      displayDriver.copyTo(transition.from());

    displayDriver.clear();
    if (show == SETUP_HINT)
      displayDriver.putText("Setup", &font2, 0, 0, 3);
    else
      drawView(t);
    shownView = show;
    shownMinute = minute;

    if (animate)
    {
      // a random effect, from the last frame on the display to the new one
      displayDriver.copyTo(transition.to());
      lastFrameMs = millis();
      transition.start(lastFrameMs);
      transition.frame(lastFrameMs, transitionFrame);
      displayDriver.copyFrom(transitionFrame);
    }
    displayDriver.update();
  }
  delay(50);
}

// the current view; sensor values are NaN while unknown
void drawView(const tm &t)
{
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
}

// Centered "HH:MM" with a seconds bar below, "--:--" while the time is
// unknown. The digits are proportional, so wide times ("00:00") get less
// spacing.
void drawClock(const tm &t)
{
  const bool known = timeKeeper.isTimeKnown();
  const String text = known ? hhmm(t) : String("--:--");

  const uint16_t displayWidth = displayDriver.displayPixelsWidth();
  const uint8_t spacing = SegmentDisplayDriver::fitSpacing(text.c_str(), &font1, 4, displayWidth);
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

// a JSON number with 1 decimal, null for NaN (unknown)
static void jsonNumber(String &out, float value)
{
  if (isnan(value))
    out += "null";
  else
    out += String(value, 1);
}

static void jsonHistory(String &out, const char *name, float EnvSample::*field)
{
  const auto &history = sensor.getHistory();
  out += '"';
  out += name;
  out += "\":[";
  for (size_t i = 0; i < history.size(); i++)
  {
    if (i > 0)
      out += ',';
    jsonNumber(out, history.at(i).*field);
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
    out += timeKeeper.secondsSinceSync() / 60;
  else
    out += "null";
  out += ",\"rejectedSyncs\":";
  out += timeKeeper.rejectedSamples();

  // driftHours: the measurement baseline, null while the stored value is used
  const DriftEstimator &drift = timeKeeper.driftEstimate();
  out += ",\"driftPpm\":";
  jsonNumber(out, timeKeeper.driftPpm());
  out += ",\"driftHours\":";
  jsonNumber(out, drift.hasEstimate() ? drift.baselineHours() : NAN);

  out += ",\"temperature\":";
  jsonNumber(out, sensor.getTemperature());
  out += ",\"humidity\":";
  jsonNumber(out, sensor.getHumidity());
  out += ",\"pressure\":";
  jsonNumber(out, sensor.getPressure());

  out += ",\"rssi\":";
  if (WiFi.status() == WL_CONNECTED)
    out += WiFi.RSSI();
  else
    out += "null"; // not connected: the ESP8266 gives 31, which is no signal value
  out += ",\"uptime\":";
  out += (uint32_t)(clk.runningUs() / 1000000); // millis() wraps after 49.7 days

  // 64 samples, 22.5 min apart, oldest first
  out += ",\"history\":{";
  jsonHistory(out, "t", &EnvSample::temperature);
  out += ',';
  jsonHistory(out, "h", &EnvSample::humidity);
  out += ',';
  jsonHistory(out, "p", &EnvSample::pressure);
  out += "}}";
  return out;
}
