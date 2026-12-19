#include "climateSensor.h"

// -------------------------------------------------------------

void EnvSensorAHT20BMP280::initialize() {
    Wire.begin(4, 5);  // SDA, SCL

    // AHT20
    aht20.begin();     // returns true/false but internally self-initializes

    // BMP280 FIXME: adress is hardcoded and depends on sensor board
    bmp280.begin(0x77);

    reset();
}

// -------------------------------------------------------------

void EnvSensorAHT20BMP280::reset() {
    windowCount = 0;
    windowPos   = 0;
    filtered = {NAN, NAN, NAN};

    for (uint8_t i = 0; i < K; i++)
        window[i] = {NAN, NAN, NAN};

    for (uint8_t i = 0; i < HISTORY; i++)
        history[i] = {NAN, NAN, NAN};

    historyPos = 0;
    lastHistoryMillis = millis();
}

// -------------------------------------------------------------

float EnvSensorAHT20BMP280::computeAvg(const float arr[], uint8_t n) {
    float sum = 0;
    uint8_t cnt = 0;
    for (uint8_t i = 0; i < n; i++) {
        if (!isnan(arr[i])) {
            sum += arr[i];
            cnt++;
        }
    }
    return cnt ? (sum / cnt) : NAN;
}

// -------------------------------------------------------------

void EnvSensorAHT20BMP280::update() {
    // --- Read AHT20 ---
    sensors_event_t humEvent, tempEvent;
    aht20.getEvent(&humEvent, &tempEvent);

    float t_aht = tempEvent.temperature;          // Celsius
    float h_aht = humEvent.relative_humidity;     // %

    // --- Read BMP280 ---
    float t_bmp = bmp280.readTemperature();       // Celsius
    float p_bmp = bmp280.readPressure() / 100.0f; // hPa

    // Option: fuse AHT20 temperature with BMP temp
    float temp = t_aht;   // choose AHT20 temp (more stable indoors)
    float hum  = h_aht;
    float press = p_bmp;

    EnvSample sample = {temp, hum, press};

    // --- Insert into sliding window ---
    window[windowPos] = sample;
    windowPos = (windowPos + 1) % K;
    if (windowCount < K) windowCount++;

    // --- Compute filtered values ---
    float tarr[K], harr[K], parr[K];

    for (uint8_t i = 0; i < windowCount; i++) {
        tarr[i] = window[i].temperature;
        harr[i] = window[i].humidity;
        parr[i] = window[i].pressure;
    }

    filtered.temperature = computeAvg(tarr, windowCount);
    filtered.humidity    = computeAvg(harr, windowCount);
    filtered.pressure    = computeAvg(parr, windowCount);

    // --- Append to 24h history periodically ---
    uint32_t now = millis();
    if (now - lastHistoryMillis >= historyPeriod) {
        appendHistory(filtered);
        lastHistoryMillis = now;
    }
}

// -------------------------------------------------------------

void EnvSensorAHT20BMP280::appendHistory(const EnvSample& s) {
    history[historyPos] = s;
    historyPos = (historyPos + 1) % HISTORY;
}

// -------------------------------------------------------------

EnvSample EnvSensorAHT20BMP280::getHistory(uint8_t idx) {
    if (idx >= HISTORY)
        idx = HISTORY - 1;
    return history[idx];
}
