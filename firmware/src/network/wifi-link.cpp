#include "network/wifi-link.h"
#include "config/app-config.h"

bool WifiLink::begin()
{
    if (config.get().ssid[0] != '\0' && connect())
        return true;
    startAccessPoint();
    return false;
}

void WifiLink::loop()
{
    if (retrying)
        retryStoredNetwork();
}

// Connects as a station with the stored network. Blocks for up to 15 s.
bool WifiLink::connect()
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

void WifiLink::startAccessPoint()
{
    WiFi.disconnect(true, true);
    delay(100);

    // With a stored network, keep trying to connect as a station while the
    // setup AP runs. Time sync starts as soon as the network is back.
    retrying = config.get().ssid[0] != '\0';
    WiFi.mode(retrying ? WIFI_AP_STA : WIFI_AP);
    delay(50);

    if (WiFi.softAP(AP_SSID, AP_PASSWORD))
        logger.warn(String("AP: setup network '") + AP_SSID + "' at " + WiFi.softAPIP().toString());
    else
        logger.error("AP: softAP() failed");

    if (retrying)
    {
        WiFi.setAutoReconnect(false); // retries are timed in retryStoredNetwork()
        retryChangedMs = millis();
        logger.info("AP: the stored network is retried every 2 min");
    }
}

void WifiLink::retryStoredNetwork()
{
    // The stored network is back: restart in station mode, so the setup AP
    // closes and the station pages are served. The time survives the
    // restart (RTC snapshot).
    if (WiFi.status() == WL_CONNECTED)
    {
        logger.info("AP: stored network connected, restarting in STA mode");
        delay(200);
        ESP.restart();
    }

    const uint32_t now = millis();
    const bool phoneOnAP = WiFi.softAPgetStationNum() > 0;

    if (retryActive && (phoneOnAP || now - retryChangedMs >= RETRY_WINDOW_MS))
    {
        WiFi.disconnect(false); // station only, the AP keeps running
        retryActive = false;
        retryChangedMs = now;
    }
    else if (!retryActive && !phoneOnAP && now - retryChangedMs >= RETRY_PAUSE_MS)
    {
        const ApplicationConfigData &d = config.get();
        WiFi.begin(d.ssid, d.password);
        retryActive = true;
        retryChangedMs = now;
    }
}
