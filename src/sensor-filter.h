#pragma once

#include <stdint.h>

/*
Validation and filtering for one sensor value (no hardware dependencies).

- Samples outside [minValid, maxValid] or NaN are rejected.
- The output is the median of the last WINDOW accepted samples, so single
  outliers do not reach the display.
- A sample further than maxStep from the current median is rejected as a
  spike. If CONFIRM_SAMPLES such samples in a row agree with each other,
  the value really changed: the window restarts at the new level.
- After MAX_FAILURES failed reads in a row the value is unknown (NaN).
*/
class SensorFilter
{
public:
    static const uint8_t WINDOW = 9;
    static const uint8_t CONFIRM_SAMPLES = 5;
    static const uint8_t MAX_FAILURES = 10;

    SensorFilter(float minValid, float maxValid, float maxStep);

    // Adds a raw reading. Returns true if the sample was accepted.
    bool add(float sample);

    // The sensor could not be read.
    void addFailure();

    // Filtered value, NaN if unknown.
    float value() const;
    bool isValid() const;

    void reset();

    uint32_t rejected() const { return rejectedCount; }

private:
    float minValid, maxValid, maxStep;

    float window[WINDOW];
    uint8_t count = 0;
    uint8_t pos = 0;

    // samples that disagree with the current median, but maybe a real change
    float pending[CONFIRM_SAMPLES];
    uint8_t pendingCount = 0;

    uint8_t failures = 0;
    uint32_t rejectedCount = 0;

    float median() const;
    void push(float sample);
};
