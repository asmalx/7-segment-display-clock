#include "web-client.h"

// ================================
// small helpers
// ================================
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

bool EthernetClient::hasStoredWiFi() const
{
    const ApplicationConfigData &d = config.get();
    return d.ssid[0] != '\0';
}

// Try to connect as STA with current config.
// Returns true on success, false on failure.
bool EthernetClient::tryConnectSTA()
{
    ApplicationConfigData &d = config.get();

    String msg = "STA: connecting to SSID='";
    msg += d.ssid;
    msg += "'";
    logger.info(msg.c_str());

    WiFi.mode(WIFI_STA);
    WiFi.begin(d.ssid, d.password);

    const unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000)
    {
        logger.info("STA: waiting for connection...");
        delay(300);
    }

    if (WiFi.status() == WL_CONNECTED)
    {
        IPAddress ip = WiFi.localIP();
        logger.info((String("STA: connected, IP=") + ip.toString()).c_str());
        return true;
    }

    logger.warn("STA: connection failed");
    return false;
}

void EthernetClient::startSTAHttp()
{
    logger.info("STA: starting HTTP + mDNS");

    if (!MDNS.begin(STA_HOSTNAME))
    {
        logger.warn("STA: mDNS start failed");
    }
    else
    {
        logger.info("STA: mDNS started as 'clock.local'");
    }

    setupSTAHandlers();
    server.begin();
    staMode = true;
    logger.info("STA: HTTP server started");
}

void EthernetClient::startAP()
{
    logger.warn("AP: starting provisioning AP");

    WiFi.disconnect(true, true);
    delay(100);

    // With stored credentials, keep trying to connect as a station while
    // the setup AP runs. Time sync starts as soon as the network is back.
    const bool retrySTA = hasStoredWiFi();
    apWithStaRetry = retrySTA;
    WiFi.mode(retrySTA ? WIFI_AP_STA : WIFI_AP);
    delay(50);

    const bool ok = WiFi.softAP(AP_SSID, AP_PASSWORD);
    if (!ok)
    {
        logger.error("AP: softAP() failed");
    }
    else
    {
        IPAddress ip = WiFi.softAPIP();
        logger.info((String("AP: started, IP=") + ip.toString()).c_str());
    }

    if (retrySTA)
    {
        WiFi.setAutoReconnect(false); // retries are timed in retryStoredNetwork()
        staRetryActive = false;
        staRetryChangedMs = millis();
        logger.info("AP: the stored network is retried every 2 min");
    }

    // IMPORTANT: no mDNS in AP mode, it tends to break AP HTTP

    setupAPHandlers();
    server.begin();
    logger.info("AP: HTTP server started");
}

// ================================
// public API
// ================================

void EthernetClient::initialize()
{
    logger.info("EthernetClient: initialize()");

    if (!hasStoredWiFi())
    {
        logger.warn("No stored WiFi → AP provisioning");
        startAP();
        return;
    }

    logger.info("WiFi config found, trying STA mode");
    if (tryConnectSTA())
    {
        logger.info("EthernetClient: STA mode OK");
        startSTAHttp();
    }
    else
    {
        logger.warn("EthernetClient: STA failed → AP provisioning");
        startAP();
    }
}

void EthernetClient::loop()
{
    server.handleClient();

#if defined(ESP8266)
    // the ESP8266 mDNS responder only works when it is updated regularly
    if (staMode)
        MDNS.update();
#endif

    if (apWithStaRetry)
        retryStoredNetwork();
}

void EthernetClient::retryStoredNetwork()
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

// ================================
// AP handlers: / and /setup
// ================================
void EthernetClient::setupAPHandlers()
{
    // Root → simple link to /setup
    server.on("/", [this]()
              {
        logger.info("AP: GET /");

        String html;
        html.reserve(256);
        html += "<html><head><meta charset='utf-8'></head><body><h2>Clock WiFi Setup</h2>";
        html += "<p><a href='";
        html += PATH_WIFI_SETUP;
        html += "'>Open WiFi setup</a></p>";
        html += "</body></html>";

        server.send(200, "text/html", html); });

    // /setup (WiFi credentials)
    server.on(PATH_WIFI_SETUP, [this]()
              {
        logger.info("AP: /setup");

        String error;
        // POST only: a password in the URL stays in the browser history
        if (server.method() == HTTP_POST && server.hasArg("s") && server.hasArg("p"))
        {
            String ssid = server.arg("s");
            String pass = server.arg("p");

            if (!isValidSsid(ssid.c_str()))
                error = "Network name: 1 to 32 bytes (letters outside ASCII take 2-4 bytes), no control characters.";
            else if (!isValidPassword(pass.c_str()))
                error = "Password: empty (open network) or 8 to 63 characters.";
        }
        if (server.method() == HTTP_POST && error.length() == 0 && server.hasArg("s") && server.hasArg("p"))
        {
            String ssid = server.arg("s");
            String pass = server.arg("p");

            logger.info((String("AP: received credentials ssid=") + ssid).c_str());

            config.setWiFi(ssid.c_str(), pass.c_str());

            String html;
            html.reserve(256);
            html += "<html><head><meta charset='utf-8'></head><body>";
            html += "<h2>Saved</h2>";
            html += "SSID: " + htmlEscape(ssid) + "<br>";
            html += "Restarting into STA mode...";
            html += "</body></html>";

            server.send(200, "text/html", html);

            // small delay to let response flush
            delay(1000);
            logger.info("AP: restarting into STA mode");
            ESP.restart();
            return;
        }

        // Show WiFi form
        String html;
        html.reserve(512);
        html += "<html><head><meta charset='utf-8'></head><body><h2>WiFi Setup</h2>";
        if (error.length())
            html += "<p style='color:red'>" + error + "</p>";
        html += "<form action='";
        html += PATH_WIFI_SETUP;
        html += "' method='POST' accept-charset='utf-8'>";
        html += "SSID: <input name='s' maxlength='32' required><br>";
        html += "Password: <input name='p' type='password' maxlength='63'><br>";
        html += "<input type='submit' value='Save'>";
        html += "</form>";
        html += "</body></html>";

        server.send(200, "text/html", html); });
}

// ================================
// STA handlers: /status, /configure, /
// ================================
void EthernetClient::setupSTAHandlers()
{
    // /status: time + weather + logs
    server.on(PATH_STATUS, [this]()
              {
        logger.info("STA: GET /status");

        String out;
        out.reserve(logger.historySize() + 512);

        // time (from the running clock, no network access here)
        if (timeStatus)
            out += timeStatus();
        else
            out += "Time: unavailable\n";

        // weather lat/lon
        ApplicationConfigData &ac = config.get();
        out += "Weather lat: ";
        out += String(ac.weatherLat, 5);
        out += "\nWeather lon: ";
        out += String(ac.weatherLon, 5);
        out += "\n\n";

        // logs
        out += "--- LOG HISTORY ---\n";
        const char *hist = logger.getHistory();
        if (hist)
            out += hist;
        else
            out += "<no history>";

        server.send(200, "text/plain", out); });

    // /configure: edit weather lat/lon
    server.on(PATH_CONFIGURE, [this]()
              {
        logger.info("STA: /configure");

        String error;
        float lat = 0.0f, lon = 0.0f;
        if (server.hasArg("lat") && server.hasArg("lon"))
        {
            if (!parseCoordinate(server.arg("lat").c_str(), lat) ||
                !parseCoordinate(server.arg("lon").c_str(), lon) ||
                !config.setWeather(lat, lon))
                error = "Latitude: -90 to 90, longitude: -180 to 180, decimal degrees.";
        }
        if (server.hasArg("lat") && server.hasArg("lon") && error.length() == 0)
        {

            logger.info((String("STA: updated weather lat=") +
                         String(lat, 5) + " lon=" + String(lon, 5)).c_str());

            String html;
            html.reserve(256);
            html += "<html><head><meta charset='utf-8'></head><body><h2>Saved</h2>";
            html += "Lat=" + String(lat, 5) + "<br>";
            html += "Lon=" + String(lon, 5) + "<br>";
            html += "<a href='";
            html += PATH_CONFIGURE;
            html += "'>Back</a>";
            html += "</body></html>";

            server.send(200, "text/html", html);
            return;
        }

        ApplicationConfigData &ac = config.get();

        String html;
        html.reserve(512);
        html += "<html><head><meta charset='utf-8'></head><body><h2>Clock Settings</h2>";
        if (error.length())
            html += "<p style='color:red'>" + error + "</p>";
        html += "<form action='";
        html += PATH_CONFIGURE;
        html += "' method='GET'>";
        html += "Weather lat: <input name='lat' value='" + String(ac.weatherLat, 5) + "'><br>";
        html += "Weather lon: <input name='lon' value='" + String(ac.weatherLon, 5) + "'><br>";
        html += "<input type='submit' value='Save'>";
        html += "</form>";
        html += "<p><a href='";
        html += PATH_STATUS;
        html += "'>Status</a></p>";
        html += "</body></html>";

        server.send(200, "text/html", html); });

    // root → redirect to /status
    server.on("/", [this]()
              {
        logger.info("STA: GET / → redirect /status");
        server.sendHeader("Location", PATH_STATUS);
        server.send(302, "text/plain", "Redirecting..."); });
}
