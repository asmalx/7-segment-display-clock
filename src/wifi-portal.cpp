#include "wifi-portal.h"
#include "app-config.h"
#include "dashboard-page.h"

#include <ArduinoOTA.h>

// text from users (network names) must not become HTML
static String htmlEscape(const String &in)
{
    String out;
    out.reserve(in.length() + 8);
    for (size_t i = 0; i < in.length(); i++)
    {
        char c = in[i];
        switch (c)
        {
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '&': out += "&amp;"; break;
        case '\'': out += "&#39;"; break;
        case '"': out += "&quot;"; break;
        default: out += c;
        }
    }
    return out;
}

// a complete HTML page in UTF-8
static String page(const String &body)
{
    String html;
    html.reserve(body.length() + 80);
    html += "<html><head><meta charset='utf-8'></head><body>";
    html += body;
    html += "</body></html>";
    return html;
}

bool WifiPortal::hasStoredWiFi() const
{
    return config.get().ssid[0] != '\0';
}

// Connects as a station with the stored network. Blocks for up to 15 s.
bool WifiPortal::tryConnectSTA()
{
    const ApplicationConfigData &d = config.get();
    logger.info(String("STA: connecting to '") + d.ssid + "'");

    WiFi.mode(WIFI_STA);
    WiFi.begin(d.ssid, d.password);

    const unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000)
        delay(300);

    if (WiFi.status() != WL_CONNECTED)
    {
        logger.warn("STA: connection failed");
        return false;
    }
    logger.info("STA: connected, IP=" + WiFi.localIP().toString());
    return true;
}

void WifiPortal::startSTAHttp()
{
    // PlatformIO upload (espota). It also starts mDNS: http://clock.local
    ArduinoOTA.setHostname(HOSTNAME);
    ArduinoOTA.setPassword(UPDATE_PASSWORD);
    ArduinoOTA.onStart([this]()
                       { logger.warn("Update: started (PlatformIO)"); });
    ArduinoOTA.onError([this](ota_error_t error)
                       { logger.error("Update: failed, error " + String((int)error)); });
    ArduinoOTA.begin();
    MDNS.addService("http", "tcp", 80);
    logger.info(String("STA: http://") + HOSTNAME + ".local");

    // web page upload
    updateServer.setup(&server, PATH_UPDATE, UPDATE_USER, UPDATE_PASSWORD);

    setupSTAHandlers();
    server.begin();
    staMode = true;
}

void WifiPortal::startAP()
{
    WiFi.disconnect(true, true);
    delay(100);

    // With stored credentials, keep trying to connect as a station while
    // the setup AP runs. Time sync starts as soon as the network is back.
    apWithStaRetry = hasStoredWiFi();
    WiFi.mode(apWithStaRetry ? WIFI_AP_STA : WIFI_AP);
    delay(50);

    if (WiFi.softAP(AP_SSID, AP_PASSWORD))
        logger.warn(String("AP: setup network '") + AP_SSID + "' at " + WiFi.softAPIP().toString());
    else
        logger.error("AP: softAP() failed");

    if (apWithStaRetry)
    {
        WiFi.setAutoReconnect(false); // retries are timed in retryStoredNetwork()
        staRetryActive = false;
        staRetryChangedMs = millis();
        logger.info("AP: the stored network is retried every 2 min");
    }

    // no mDNS in AP mode, it tends to break AP HTTP
    setupAPHandlers();
    server.begin();
}

void WifiPortal::initialize()
{
    if (hasStoredWiFi() && tryConnectSTA())
        startSTAHttp();
    else
        startAP();
}

void WifiPortal::loop()
{
    server.handleClient();

    // also updates the ESP8266 mDNS responder
    if (staMode)
        ArduinoOTA.handle();

    if (apWithStaRetry)
        retryStoredNetwork();
}

void WifiPortal::retryStoredNetwork()
{
    // The stored network is back: restart in station mode, so the setup AP
    // closes and /status and /configure are served. The time survives the
    // restart (RTC snapshot).
    if (WiFi.status() == WL_CONNECTED)
    {
        logger.info("AP: stored network connected, restarting in STA mode");
        delay(200);
        ESP.restart();
    }

    const uint32_t now = millis();
    const bool phoneOnAP = WiFi.softAPgetStationNum() > 0;

    if (staRetryActive && (phoneOnAP || now - staRetryChangedMs >= STA_RETRY_WINDOW_MS))
    {
        WiFi.disconnect(false); // station only, the AP keeps running
        staRetryActive = false;
        staRetryChangedMs = now;
    }
    else if (!staRetryActive && !phoneOnAP && now - staRetryChangedMs >= STA_RETRY_PAUSE_MS)
    {
        const ApplicationConfigData &d = config.get();
        WiFi.begin(d.ssid, d.password);
        staRetryActive = true;
        staRetryChangedMs = now;
    }
}

// AP: / and /setup
void WifiPortal::setupAPHandlers()
{
    server.on("/", [this]()
              { server.send(200, "text/html", page(String("<h2>Clock WiFi Setup</h2><p><a href='") + PATH_WIFI_SETUP + "'>Open WiFi setup</a></p>")); });

    server.on(PATH_WIFI_SETUP, [this]()
              {
        String error;
        // POST only: a password in the URL stays in the browser history
        if (server.method() == HTTP_POST && server.hasArg("s") && server.hasArg("p"))
        {
            const String ssid = server.arg("s");
            const String pass = server.arg("p");

            if (!isValidSsid(ssid.c_str()))
                error = "Network name: 1 to 32 bytes (letters outside ASCII take 2-4 bytes), no control characters.";
            else if (!isValidPassword(pass.c_str()))
                error = "Password: empty (open network) or 8 to 63 characters.";
            else
            {
                logger.info("AP: saved network '" + ssid + "', restarting");
                config.setWiFi(ssid.c_str(), pass.c_str());
                server.send(200, "text/html", page("<h2>Saved</h2>SSID: " + htmlEscape(ssid) + "<br>Restarting into STA mode..."));
                delay(1000); // let the response go out
                ESP.restart();
                return;
            }
        }

        String body = "<h2>WiFi Setup</h2>";
        if (error.length())
            body += "<p style='color:red'>" + error + "</p>";
        body += "<form action='";
        body += PATH_WIFI_SETUP;
        body += "' method='POST' accept-charset='utf-8'>"
                "SSID: <input name='s' maxlength='32' required><br>"
                "Password: <input name='p' type='password' maxlength='63'><br>"
                "<input type='submit' value='Save'></form>";
        server.send(200, "text/html", page(body)); });
}

// STA: /status, /configure, /
void WifiPortal::setupSTAHandlers()
{
    // time, settings and the log, as plain text
    server.on(PATH_STATUS, [this]()
              {
        const ApplicationConfigData &ac = config.get();
        String out;
        out.reserve(Logger::HISTORY_BYTES + 512);
        out += timeStatus();
        out += "Weather lat: ";
        out += String(ac.weatherLat, 5);
        out += "\nWeather lon: ";
        out += String(ac.weatherLon, 5);
        out += "\n\n--- LOG HISTORY ---\n";
        out += logger.getHistory();
        server.send(200, "text/plain", out); });

    // weather location
    server.on(PATH_CONFIGURE, [this]()
              { handleSettings(); });

    server.on("/", [this]()
              { server.send_P(200, "text/html", DASHBOARD_HTML); });

    server.on(PATH_API_STATUS, [this]()
              {
        server.sendHeader("Cache-Control", "no-store");
        server.send(200, "application/json", statusJson()); });
}

// common time zones for the form; any other POSIX TZ rule can be typed in
static const char *const TIME_ZONES[][2] = {
    {"UTC0", "UTC"},
    {"GMT0BST,M3.5.0/1,M10.5.0", "London, Dublin, Lisbon"},
    {"CET-1CEST,M3.5.0,M10.5.0/3", "Berlin, Paris, Warsaw, Rome"},
    {"EET-2EEST,M3.5.0/3,M10.5.0/4", "Kyiv, Helsinki, Athens, Bucharest"},
    {"<+03>-3", "Istanbul, Minsk"},
    {"MSK-3", "Moscow"},
    {"<+04>-4", "Dubai, Baku"},
    {"IST-5:30", "India"},
    {"CST-8", "China, Singapore"},
    {"JST-9", "Japan"},
    {"AEST-10AEDT,M10.1.0,M4.1.0/3", "Sydney, Melbourne"},
    {"EST5EDT,M3.2.0,M11.1.0", "New York, Toronto"},
    {"CST6CDT,M3.2.0,M11.1.0", "Chicago, Mexico (US rules)"},
    {"MST7MDT,M3.2.0,M11.1.0", "Denver"},
    {"MST7", "Phoenix"},
    {"PST8PDT,M3.2.0,M11.1.0", "Los Angeles, Vancouver"},
};

static String numberInput(const char *name, uint8_t value, uint8_t max)
{
    return String("<input name='") + name + "' type='number' min='0' max='" + max +
           "' value='" + value + "' style='width:4em'>";
}

// Reads the settings form into d. Returns an error message or nullptr.
const char *WifiPortal::readSettingsForm(ApplicationConfigData &d)
{
    static const char *const viewArgs[VIEW_COUNT] = {"v0", "v1", "v2", "v3", "v4"};
    for (const char *arg : {"lat", "lon", "tz", "b", "nb", "nf", "nt", "v0", "v1", "v2", "v3", "v4"})
        if (!server.hasArg(arg))
            return "Incomplete form.";

    if (!parseCoordinate(server.arg("lat").c_str(), d.weatherLat) ||
        !parseCoordinate(server.arg("lon").c_str(), d.weatherLon))
        return "Location: decimal degrees, for example 50.45.";

    const String tz = server.arg("tz");
    if (tz.length() >= sizeof(d.timeZone))
        return "Time zone: too long.";
    memset(d.timeZone, 0, sizeof(d.timeZone));
    strncpy(d.timeZone, tz.c_str(), sizeof(d.timeZone) - 1);

    if (!parseNumber(server.arg("b").c_str(), 15, d.brightness) ||
        !parseNumber(server.arg("nb").c_str(), 15, d.nightBrightness))
        return "Brightness: 0 to 15.";
    if (!parseNumber(server.arg("nf").c_str(), 23, d.nightFromHour) ||
        !parseNumber(server.arg("nt").c_str(), 23, d.nightToHour))
        return "Night hours: 0 to 23.";
    for (uint8_t v = 0; v < VIEW_COUNT; v++)
    {
        uint8_t seconds;
        if (!parseNumber(server.arg(viewArgs[v]).c_str(), 255, seconds))
            return "Views: 0 to 255 seconds.";
        setViewSeconds(d, (View)v, seconds);
    }
    return nullptr;
}

// GET: the form. POST: check and save, then the form again.
void WifiPortal::handleSettings()
{
    String message;
    if (server.method() == HTTP_POST)
    {
        ApplicationConfigData candidate = config.get();
        const String oldTimeZone = candidate.timeZone;
        const char *error = readSettingsForm(candidate);
        if (!error)
            error = config.update(candidate);

        if (error)
            message = String("<p style='color:red'>") + error + "</p>";
        else
        {
            message = "<p style='color:green'>Saved.</p>";
            logger.info("Settings saved");
            if (oldTimeZone != config.get().timeZone)
            {
                setenv("TZ", config.get().timeZone, 1);
                tzset();
                logger.info(String("Time zone: ") + config.get().timeZone);
            }
        }
    }

    const ApplicationConfigData &d = config.get();
    String body;
    body.reserve(3000);
    body += "<h2>Clock Settings</h2>";
    body += message;
    body += "<form action='";
    body += PATH_CONFIGURE;
    body += "' method='POST'>";

    body += "<h3>Time zone</h3><input name='tz' list='zones' size='34' maxlength='47' value='";
    body += htmlEscape(d.timeZone);
    body += "'><datalist id='zones'>";
    for (const auto &zone : TIME_ZONES)
        body += String("<option value='") + zone[0] + "' label='" + zone[1] + "'>";
    body += "</datalist><br><small>Choose from the list (delete the text to see all), or type a POSIX TZ rule.</small>";

    body += "<h3>Brightness (0-15)</h3>Day: " + numberInput("b", d.brightness, 15);
    body += " Night: " + numberInput("nb", d.nightBrightness, 15);
    body += "<br>Night from " + numberInput("nf", d.nightFromHour, 23) + ":00 to " + numberInput("nt", d.nightToHour, 23) + ":00";
    body += "<br><small>The same hour twice: no night brightness.</small>";

    body += "<h3>Views (seconds, 0 = off)</h3>";
    body += "Clock: " + numberInput("v0", viewSecondsOf(d, VIEW_CLOCK), 255);
    body += " Temperature: " + numberInput("v1", viewSecondsOf(d, VIEW_TEMPERATURE), 255);
    body += " Humidity: " + numberInput("v2", viewSecondsOf(d, VIEW_HUMIDITY), 255);
    body += " Pressure: " + numberInput("v3", viewSecondsOf(d, VIEW_PRESSURE), 255);
    body += " Outside: " + numberInput("v4", viewSecondsOf(d, VIEW_OUTDOOR), 255);

    body += "<h3>Location (outdoor weather)</h3>Latitude: <input name='lat' value='" + String(d.weatherLat, 5) + "'>";
    body += " Longitude: <input name='lon' value='" + String(d.weatherLon, 5) + "'>";
    body += "<br><small>Decimal degrees, for example 50.45 and 30.52. 0 and 0: no weather. Data: Open-Meteo.</small>";

    body += "<p><input type='submit' value='Save'></p></form><p><a href='";
    body += PATH_STATUS;
    body += "'>Status</a> | <a href='";
    body += PATH_UPDATE;
    body += "'>Firmware update</a> | <a href='/'>Start page</a></p>";
    server.send(200, "text/html", page(body));
}
