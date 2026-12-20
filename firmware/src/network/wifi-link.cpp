#include "network/wifi-link.h"
#include "config/app-config.h"

#include <vector>

bool WifiLink::begin(bool forceSetup)
{
    // the networks are in our settings record; by default each WiFi.begin()
    // also writes them to flash, which would wear it while networks rotate
    WiFi.persistent(false);
    if (forceSetup)
    {
        logger.warn("Setup forced (quick power cycles): stored networks wait 10 min");
        pauseMs = FORCED_SETUP_MS;
    }
    station = !forceSetup && connectAtStartup();
    if (!station)
        startAccessPoint();
    return station;
}

void WifiLink::loop()
{
    if (station)
        watchStation();
    else if (wifiNetworkCount(config.get()) > 0)
        retryInAccessPoint();
}

void WifiLink::startNetwork(uint8_t network)
{
    const WifiNetwork &n = wifiNetwork(config.get(), network);
    current = network;
    WiFi.begin(n.ssid, n.password);
}

// Blocks for up to CONNECT_TIMEOUT_MS.
bool WifiLink::connect(uint8_t network)
{
    logger.info(String("STA: connecting to '") + wifiNetwork(config.get(), network).ssid + "'");
    startNetwork(network);

    const uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < CONNECT_TIMEOUT_MS)
        delay(300);

    if (WiFi.status() != WL_CONNECTED)
    {
        logger.warn("STA: connection failed");
        return false;
    }
    logger.info("STA: connected, IP=" + WiFi.localIP().toString());
    return true;
}

bool WifiLink::connectAtStartup()
{
    if (wifiNetworkCount(config.get()) == 0)
        return false;

    WiFi.mode(WIFI_STA);
    const int found = WiFi.scanNetworks(); // blocks for approx. 2 s; < 0 on error
    std::vector<String> names;
    std::vector<const char *> ssids;
    std::vector<int32_t> rssi;
    for (int i = 0; i < found; i++)
    {
        names.push_back(WiFi.SSID(i));
        rssi.push_back(WiFi.RSSI(i));
    }
    WiFi.scanDelete();
    for (const String &name : names)
        ssids.push_back(name.c_str());

    uint8_t order[WIFI_NETWORKS];
    const size_t count = wifiConnectOrder(config.get(), ssids.data(), rssi.data(), ssids.size(), order);
    for (size_t i = 0; i < count; i++)
        if (connect(order[i]))
            return true;
    return false;
}

void WifiLink::startAccessPoint()
{
    WiFi.disconnect(true, true);
    delay(100);

    // With stored networks, keep trying them as a station while the setup
    // AP runs. Time sync starts as soon as a network is back.
    const bool retry = wifiNetworkCount(config.get()) > 0;
    WiFi.mode(retry ? WIFI_AP_STA : WIFI_AP);
    delay(50);

    if (WiFi.softAP(AP_SSID, AP_PASSWORD))
        logger.warn(String("AP: setup network '") + AP_SSID + "' at " + WiFi.softAPIP().toString());
    else
        logger.error("AP: softAP() failed");

    if (retry)
    {
        WiFi.setAutoReconnect(false); // retries are timed in retryInAccessPoint()
        changedMs = millis();
        logger.info("AP: the stored networks are retried in turn: 15 s after each 2 min pause");
        if (pauseMs != RETRY_PAUSE_MS)
            logger.info("AP: the first retry is in 10 min");
    }
}

void WifiLink::retryInAccessPoint()
{
    // A stored network is back: restart in station mode, so the setup AP
    // closes and the station pages are served. The time survives the
    // restart (RTC snapshot).
    if (WiFi.status() == WL_CONNECTED)
    {
        logger.info(String("AP: '") + wifiNetwork(config.get(), current).ssid + "' connected, restarting in STA mode");
        delay(200);
        ESP.restart();
    }

    const uint32_t now = millis();
    const bool phoneOnAP = WiFi.softAPgetStationNum() > 0;

    if (retryActive && (phoneOnAP || now - changedMs >= RETRY_WINDOW_MS))
    {
        WiFi.disconnect(false); // station only, the AP keeps running
        retryActive = false;
        changedMs = now;
    }
    else if (!retryActive && !phoneOnAP && now - changedMs >= pauseMs)
    {
        pauseMs = RETRY_PAUSE_MS;
        startNetwork((current + 1) % wifiNetworkCount(config.get()));
        retryActive = true;
        changedMs = now;
    }
}

void WifiLink::watchStation()
{
    const uint32_t now = millis();
    if (WiFi.status() == WL_CONNECTED)
    {
        if (lostMs != 0)
            logger.info(String("STA: connected to '") + WiFi.SSID() + "'");
        lostMs = 0;
        return;
    }
    if (lostMs == 0)
    {
        lostMs = now | 1; // 0 means connected
        logger.warn("STA: connection lost");
        return;
    }

    // with one network the system reconnects by itself
    const size_t count = wifiNetworkCount(config.get());
    if (count > 1 && now - lostMs >= LOST_BEFORE_SWITCH_MS && now - changedMs >= SWITCH_EVERY_MS)
    {
        startNetwork((current + 1) % count);
        changedMs = now;
        logger.info(String("STA: trying '") + wifiNetwork(config.get(), current).ssid + "'");
    }
}
