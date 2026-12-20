#include "wifi-portal.h"
#include "app-config.h"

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
    ApplicationConfigData &d = config.get();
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
        ApplicationConfigData &d = config.get();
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
              {
        String body;
        if (server.hasArg("lat") && server.hasArg("lon"))
        {
            float lat = 0.0f, lon = 0.0f;
            if (parseCoordinate(server.arg("lat").c_str(), lat) &&
                parseCoordinate(server.arg("lon").c_str(), lon) &&
                config.setWeather(lat, lon))
            {
                logger.info("STA: weather location " + String(lat, 5) + ", " + String(lon, 5));
                body = "<p>Saved.</p>";
            }
            else
                body = "<p style='color:red'>Latitude: -90 to 90, longitude: -180 to 180, decimal degrees.</p>";
        }

        const ApplicationConfigData &ac = config.get();
        body = "<h2>Clock Settings</h2>" + body;
        body += "<form action='";
        body += PATH_CONFIGURE;
        body += "' method='GET'>";
        body += "Weather lat: <input name='lat' value='" + String(ac.weatherLat, 5) + "'><br>";
        body += "Weather lon: <input name='lon' value='" + String(ac.weatherLon, 5) + "'><br>";
        body += "<input type='submit' value='Save'></form><p><a href='";
        body += PATH_STATUS;
        body += "'>Status</a> | <a href='";
        body += PATH_UPDATE;
        body += "'>Firmware update</a></p>";
        server.send(200, "text/html", page(body)); });

    server.on("/", [this]()
              {
        server.sendHeader("Location", PATH_STATUS);
        server.send(302, "text/plain", "Redirecting..."); });
}
