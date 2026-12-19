#include "climateSensor.h"

#include "aht20-protocol.h"

// -------------------------------------------------------------

void EnvSensorAHT20BMP280::initialize() {
    Wire.begin(SDA_PIN, SCL_PIN);

    reset();

    ahtReady = initAht();
    bmpReady = initBmp();
    lastInitTryMs = millis();
}

// -------------------------------------------------------------

bool EnvSensorAHT20BMP280::ahtWrite(const uint8_t *cmd, uint8_t length) {
    Wire.beginTransmission(aht20::ADDRESS);
    Wire.write(cmd, length);
    return Wire.endTransmission() == 0;
}

bool EnvSensorAHT20BMP280::ahtRead(uint8_t *data, uint8_t length) {
    if (Wire.requestFrom(aht20::ADDRESS, length) != length)
        return false;
    for (uint8_t i = 0; i < length; i++)
        data[i] = Wire.read();
    return true;
}

bool EnvSensorAHT20BMP280::initAht() {
    ahtMeasuring = false;

    uint8_t status;
    if (!ahtRead(&status, 1))
        return false; // no sensor at 0x38

    if (!(status & aht20::STATUS_CALIBRATED)) {
        ahtWrite(aht20::CMD_CALIBRATE, sizeof(aht20::CMD_CALIBRATE));
        delay(10); // once at start or retry, bounded
        if (!ahtRead(&status, 1) || !(status & aht20::STATUS_CALIBRATED))
            return false;
    }
    return true;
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

    history.clear();
    lastHistoryMillis = millis();
}

// -------------------------------------------------------------

void EnvSensorAHT20BMP280::readAht() {
    if (!ahtReady) {
        temperature.addFailure();
        humidity.addFailure();
        return;
    }

    // result of the measurement started at the previous update (>= 80 ms ago)
    const bool expected = ahtMeasuring;
    bool gotValue = false;
    if (expected) {
        uint8_t frame[aht20::FRAME_SIZE];
        float t, h;
        if (ahtRead(frame, sizeof(frame)) && aht20::parse(frame, t, h) == aht20::Result::Ok) {
            temperature.add(t);
            humidity.add(h);
            gotValue = true;
        }
    }

    // start the next measurement
    ahtMeasuring = ahtWrite(aht20::CMD_TRIGGER, sizeof(aht20::CMD_TRIGGER));

    const bool failed = !gotValue && (expected || !ahtMeasuring);
    if (failed) {
        temperature.addFailure();
        humidity.addFailure();
    }

    // values unknown after repeated failures: search the sensor again later
    if (failed && !temperature.isValid() && !humidity.isValid())
        ahtReady = false;
}

void EnvSensorAHT20BMP280::readBmp() {
    if (!bmpReady) {
        pressure.addFailure();
        return;
    }

    // readPressure() returns NaN only before begin(). A failed I2C read or
    // a skipped measurement gives an arbitrary value: the filter's range
    // and spike checks reject it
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
        history.push({temperature.value(), humidity.value(), pressure.value()});
        lastHistoryMillis = now;
    }
}

// -------------------------------------------------------------

EnvSample EnvSensorAHT20BMP280::getHistory(uint8_t idx) {
    if (idx >= history.size())
        return {NAN, NAN, NAN};
    return history.at(idx);
}
