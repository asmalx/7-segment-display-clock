#include "web/web-ui.h"
#include "config/app-config.h"
#include "web/dashboard-page.h"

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

static String errorLine(const char *error)
{
    return String("<p style='color:red'>") + error + "</p>";
}

void WebUi::begin(bool stationMode)
{
    station = stationMode;
    if (station)
    {
        if (MDNS.begin(HOSTNAME))
            logger.info(String("STA: http://") + HOSTNAME + ".local");
        else
            logger.warn("STA: mDNS start failed");

        server.on("/", [this]()
                  { server.send_P(200, "text/html", DASHBOARD_HTML); });
        server.on("/api/status", [this]()
                  {
            server.sendHeader("Cache-Control", "no-store");
            server.send(200, "application/json", statusJson()); });
        server.on("/configure", [this]()
                  { handleSettings(); });
        server.on("/wifi", [this]()
                  { handleWifi(); });
        server.on("/status", [this]()
                  { server.send(200, "text/plain", logger.getHistory()); });
    }
    else
    {
        // no mDNS in AP mode, it tends to break AP HTTP
        server.on("/", [this]()
                  { handleWifi(); });

        // Captive portal. A phone checks a known address after it joins a
        // network (for example /generate_204, /hotspot-detect.html); the
        // answer is not the expected one, so it shows the setup page.
        dns.start(53, "*", WiFi.softAPIP());
        server.onNotFound([this]()
                          {
            server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
            server.send(302, "text/plain", ""); });
    }
    server.begin();
}

void WebUi::loop()
{
    server.handleClient();
    if (!station)
        dns.processNextRequest();
#if defined(ESP8266)
    // the ESP8266 mDNS responder only works when it is updated regularly
    if (station)
        MDNS.update();
#endif
}

// The stored networks. POST s=<ssid>&p=<password> adds one, POST
// remove=<ssid> removes one (by name: a reloaded page removes nothing else).
// On the setup AP a change restarts the clock, which then connects with the
// new list.
void WebUi::handleWifi()
{
    String message;
    // POST only: a password in the URL stays in the browser history
    if (server.method() == HTTP_POST)
    {
        ApplicationConfigData candidate = config.get();
        const char *error = nullptr;
        String done;
        if (server.hasArg("remove"))
        {
            const int i = findWifiNetwork(candidate, server.arg("remove").c_str());
            if (i < 0)
                error = "No such network (already removed?).";
            else
            {
                done = "Removed '" + server.arg("remove") + "'";
                removeWifiNetwork(candidate, (size_t)i);
            }
        }
        else
        {
            // both fields: a missing password must not save an open network
            if (!server.hasArg("s") || !server.hasArg("p"))
                error = "Incomplete form.";
            else
                error = addWifiNetwork(candidate, server.arg("s").c_str(), server.arg("p").c_str());
            done = "Saved '" + server.arg("s") + "'";
        }
        if (!error)
            error = config.update(candidate);

        if (error)
            message = errorLine(error);
        else
        {
            logger.info("Wi-Fi: " + done);
            if (!station)
            {
                server.send(200, "text/html", page("<h2>Saved</h2>" + htmlEscape(done) + "<br>Restarting to connect..."));
                delay(1000); // let the response go out
                ESP.restart();
                return;
            }
            message = "<p style='color:green'>" + htmlEscape(done) + ".</p>";
        }
    }

    const ApplicationConfigData &d = config.get();
    const size_t count = wifiNetworkCount(d);
    String body = "<h2>Clock Wi-Fi networks</h2>";
    body += message;
    body += "<p>The clock connects to the strongest stored network it finds.</p><table>";
    for (size_t i = 0; i < count; i++)
    {
        body += "<tr><td>" + htmlEscape(wifiNetwork(d, i).ssid) + "</td><td>";
        body += wifiNetwork(d, i).password[0] ? "" : "(open)";
        body += "</td><td><form method='POST' accept-charset='utf-8'><button name='remove' value='" + htmlEscape(wifiNetwork(d, i).ssid) + "'>Remove</button></form></td></tr>";
    }
    body += "</table>";
    if (count == 0)
        body += "<p>No network stored.</p>";

    body += "<h3>Add a network</h3>";
    if (count == WIFI_NETWORKS)
        body += "<p>All " + String((unsigned)WIFI_NETWORKS) + " places are used: remove a network first. A stored name can get a new password.</p>";
    body += "<form method='POST' accept-charset='utf-8'>"
            "SSID: <input name='s' maxlength='32' required><br>"
            "Password: <input name='p' type='password' maxlength='63'><br>"
            "<input type='submit' value='Save'></form>";
    if (station)
        body += "<p><a href='/'>Start page</a> | <a href='/configure'>Settings</a></p>";
    server.send(200, "text/html", page(body));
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

// the number fields of the settings form
static const char *const NUMBER_ARGS[] = {"b", "nb", "nf", "nt", "v0", "v1", "v2", "v3"};

static uint8_t *numberField(ApplicationConfigData &d, size_t i)
{
    uint8_t *const fields[] = {&d.brightness, &d.nightBrightness, &d.nightFromHour, &d.nightToHour,
                               &d.viewSeconds[0], &d.viewSeconds[1], &d.viewSeconds[2], &d.viewSeconds[3]};
    static_assert(sizeof(fields) / sizeof(fields[0]) == sizeof(NUMBER_ARGS) / sizeof(NUMBER_ARGS[0]), "one field per argument");
    return fields[i];
}

// Reads the settings form into d. Returns an error message or nullptr.
// The ranges are checked by settingsError() when the settings are saved.
const char *WebUi::readSettingsForm(ApplicationConfigData &d)
{
    const String tz = server.arg("tz");
    if (tz.length() >= sizeof(d.timeZone))
        return "Time zone: too long.";
    memset(d.timeZone, 0, sizeof(d.timeZone));
    strncpy(d.timeZone, tz.c_str(), sizeof(d.timeZone) - 1);

    for (size_t i = 0; i < sizeof(NUMBER_ARGS) / sizeof(NUMBER_ARGS[0]); i++)
        if (!parseNumber(server.arg(NUMBER_ARGS[i]).c_str(), 255, *numberField(d, i)))
            return "Numbers: whole numbers from 0 to 255.";
    return nullptr;
}

static String numberInput(const char *name, uint8_t value, uint8_t max)
{
    return String("<input name='") + name + "' type='number' min='0' max='" + max +
           "' value='" + value + "' style='width:4em'>";
}

// GET: the form. POST: check and save, then the form again.
void WebUi::handleSettings()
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
            message = errorLine(error);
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
    body += "<h2>Clock settings</h2>";
    body += message;
    body += "<form method='POST'>";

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
    body += "Clock: " + numberInput("v0", d.viewSeconds[VIEW_CLOCK], 255);
    body += " Temperature: " + numberInput("v1", d.viewSeconds[VIEW_TEMPERATURE], 255);
    body += " Humidity: " + numberInput("v2", d.viewSeconds[VIEW_HUMIDITY], 255);
    body += " Pressure: " + numberInput("v3", d.viewSeconds[VIEW_PRESSURE], 255);

    body += "<p><input type='submit' value='Save'></p></form>";
    body += "<p><a href='/'>Start page</a> | <a href='/wifi'>Wi-Fi</a> | <a href='/status'>Log</a></p>";
    server.send(200, "text/html", page(body));
}
