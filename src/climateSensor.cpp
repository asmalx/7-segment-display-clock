#include "climateSensor.h"

// -------------------------------------------------------------

void EnvSensorAHT20BMP280::initialize() {
    Wire.begin(SDA_PIN, SCL_PIN);

    reset();

    ahtReady = initAht();
    bmpReady = initBmp();
    lastInitTryMs = millis();
}

// -------------------------------------------------------------

bool EnvSensorAHT20BMP280::initAht() {
    return aht20.begin();
}

bool EnvSensorAHT20BMP280::initBmp() {
    // the I2C address depends on the sensor board (SDO pin), and some
    // "BMP280" boards carry a BME280 (same temperature/pressure registers)
    const uint8_t addresses[] = {0x76, 0x77};
    const uint8_t chipIds[] = {BMP280_CHIPID, 0x60 /* BME280 */};

    for (uint8_t addr : addresses) {
        for (uint8_t id : chipIds) {
            if (bmp280.begin(addr, id)) {
                // hardware oversampling and IIR filter: less noise, no spikes
                bmp280.setSampling(Adafruit_BMP280::MODE_NORMAL,
                                   Adafruit_BMP280::SAMPLING_X2,   // temperature
                                   Adafruit_BMP280::SAMPLING_X16,  // pressure
                                   Adafruit_BMP280::FILTER_X16,
                                   Adafruit_BMP280::STANDBY_MS_500);
                return true;
            }
        }
    }
    return false;
}

// -------------------------------------------------------------

void EnvSensorAHT20BMP280::reset() {
    temperature.reset();
    humidity.reset();
    pressure.reset();

    for (uint8_t i = 0; i < HISTORY; i++)
        history[i] = {NAN, NAN, NAN};

    historyPos = 0;
    lastHistoryMillis = millis();
}

// -------------------------------------------------------------

void EnvSensorAHT20BMP280::readAht() {
    if (!ahtReady) {
        temperature.addFailure();
        humidity.addFailure();
        return;
    }

    sensors_event_t humEvent = {}, tempEvent = {};
    if (!aht20.getEvent(&humEvent, &tempEvent)) {
        temperature.addFailure();
        humidity.addFailure();
    } else {
        temperature.add(tempEvent.temperature);          // Celsius
        humidity.add(humEvent.relative_humidity);        // %
    }

    if (!temperature.isValid() && !humidity.isValid())
        ahtReady = false; // search again later
}

void EnvSensorAHT20BMP280::readBmp() {
    if (!bmpReady) {
        pressure.addFailure();
        return;
    }

    // readPressure() returns NaN for a skipped measurement and garbage if
    // the calibration data is missing: the filter rejects both
    pressure.add(bmp280.readPressure() / 100.0f);       // Pa -> hPa

    if (!pressure.isValid())
        bmpReady = false; // search again later
}

// -------------------------------------------------------------

void EnvSensorAHT20BMP280::update() {
    uint32_t now = millis();

    if ((!ahtReady || !bmpReady) && now - lastInitTryMs >= INIT_RETRY_MS) {
        lastInitTryMs = now;
        if (!ahtReady)
            ahtReady = initAht();
        if (!bmpReady)
            bmpReady = initBmp();
    }

    readAht();
    readBmp();

    // --- Append to 24h history periodically ---
    if (now - lastHistoryMillis >= historyPeriod) {
        appendHistory({temperature.value(), humidity.value(), pressure.value()});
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
