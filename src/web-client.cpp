#include "web-client.h"

// ================================
// small helpers
// ================================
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
    logger.info("STA: HTTP server started");
}

void EthernetClient::startAP()
{
    logger.warn("AP: starting provisioning AP");

    WiFi.disconnect(true, true);
    delay(100);

    WiFi.mode(WIFI_AP);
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
        html += "<html><body><h2>Clock WiFi Setup</h2>";
        html += "<p><a href='";
        html += PATH_WIFI_SETUP;
        html += "'>Open WiFi setup</a></p>";
        html += "</body></html>";

        server.send(200, "text/html", html); });

    // /setup (WiFi credentials)
    server.on(PATH_WIFI_SETUP, [this]()
              {
        logger.info("AP: GET /setup");

        if (server.hasArg("s") && server.hasArg("p"))
        {
            String ssid = server.arg("s");
            String pass = server.arg("p");

            logger.info((String("AP: received credentials ssid=") + ssid).c_str());

            config.setWiFi(ssid.c_str(), pass.c_str());

            String html;
            html.reserve(256);
            html += "<html><body>";
            html += "<h2>Saved</h2>";
            html += "SSID: " + ssid + "<br>";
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
        html += "<html><body><h2>WiFi Setup</h2>";
        html += "<form action='";
        html += PATH_WIFI_SETUP;
        html += "' method='GET'>";
        html += "SSID: <input name='s'><br>";
        html += "Password: <input name='p' type='password'><br>";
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
        out.reserve(3000);

        // time
        struct tm now{};
        if (fetchTime(now))
        {
            out += "Time: ";
            out += fmt.formatTime(now);
            out += "\n";
        }
        else
        {
            out += "Time: unavailable\n";
        }

        // weather lat/lon
        ApplicationConfigData &ac = config.get();
        out += "Weather lat: ";
        out += String(ac.weatherLat);
        out += "\nWeather lon: ";
        out += String(ac.weatherLon);
        out += "\n\n";

        // logs
        out += "--- LOG HISTORY ---\n";
        const String *hist = logger.getHistory();
        if (hist)
            out += *hist;
        else
            out += "<no history>";

        server.send(200, "text/plain", out); });

    // /configure: edit weather lat/lon
    server.on(PATH_CONFIGURE, [this]()
              {
        logger.info("STA: GET /configure");

        if (server.hasArg("lat") && server.hasArg("lon"))
        {
            float lat = server.arg("lat").toFloat();
            float lon = server.arg("lon").toFloat();

            config.get().weatherLat = lat;
            config.get().weatherLon = lon;
            config.save();

            logger.info((String("STA: updated weather lat=") +
                         String(lat) + " lon=" + String(lon)).c_str());

            String html;
            html.reserve(256);
            html += "<html><body><h2>Saved</h2>";
            html += "Lat=" + String(lat) + "<br>";
            html += "Lon=" + String(lon) + "<br>";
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
        html += "<html><body><h2>Clock Settings</h2>";
        html += "<form action='";
        html += PATH_CONFIGURE;
        html += "' method='GET'>";
        html += "Weather lat: <input name='lat' value='" + String(ac.weatherLat) + "'><br>";
        html += "Weather lon: <input name='lon' value='" + String(ac.weatherLon) + "'><br>";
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

// ================================
// NTP
// ================================
bool EthernetClient::fetchTime(struct tm &out)
{
    logger.info("NTP: fetchTime()");

    setenv("TZ", "EET-2EEST,M3.5.0/3,M10.5.0/4", 1);
    tzset();
    configTime(0, 0, "pool.ntp.org");

    struct tm tmp{};
    if (!getLocalTime(&tmp))
    {
        logger.warn("NTP: getLocalTime failed");
        memset(&out, 0, sizeof(out));
        return false;
    }
    tzset();
    // TODO: fix timezone
    tmp.tm_hour = tmp.tm_hour + 2;
    out = tmp;
    tzset();

    logger.info("NTP: time fetched OK");
    return true;
}
