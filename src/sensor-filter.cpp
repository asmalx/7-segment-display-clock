#include "sensor-filter.h"

#include <math.h>

static float medianOf(const float *values, uint8_t n)
{
    float sorted[SensorFilter::WINDOW > SensorFilter::CONFIRM_SAMPLES ? SensorFilter::WINDOW : SensorFilter::CONFIRM_SAMPLES];
    for (uint8_t i = 0; i < n; i++)
    {
        // insertion sort, n is small
        float v = values[i];
        uint8_t j = i;
        while (j > 0 && sorted[j - 1] > v)
        {
            sorted[j] = sorted[j - 1];
            j--;
        }
        sorted[j] = v;
    }
    if (n % 2 == 1)
        return sorted[n / 2];
    return (sorted[n / 2 - 1] + sorted[n / 2]) / 2.0f;
}

SensorFilter::SensorFilter(float minValid, float maxValid, float maxStep)
    : minValid(minValid), maxValid(maxValid), maxStep(maxStep)
{
    reset();
}

void SensorFilter::reset()
{
    count = 0;
    pos = 0;
    pendingCount = 0;
    failures = 0;
}

void SensorFilter::push(float sample)
{
    window[pos] = sample;
    pos = (pos + 1) % WINDOW;
    if (count < WINDOW)
        count++;
}

float SensorFilter::median() const
{
    return medianOf(window, count);
}

bool SensorFilter::add(float sample)
{
    if (isnan(sample) || sample < minValid || sample > maxValid)
    {
        rejectedCount++;
        addFailure();
        return false;
    }

    failures = 0;

    if (count == 0 || fabsf(sample - median()) <= maxStep)
    {
        pendingCount = 0;
        push(sample);
        return true;
    }

    // far from the current value: a spike, or the start of a real change
    pending[pendingCount++] = sample;
    if (pendingCount < CONFIRM_SAMPLES)
    {
        rejectedCount++;
        return false;
    }

    // the outlying samples must agree with each other to count as a change
    const float m = medianOf(pending, pendingCount);
    bool consistent = true;
    for (uint8_t i = 0; i < pendingCount; i++)
        if (fabsf(pending[i] - m) > maxStep)
            consistent = false;

    if (!consistent)
    {
        // random noise: drop the oldest pending sample and keep waiting
        for (uint8_t i = 1; i < pendingCount; i++)
            pending[i - 1] = pending[i];
        pendingCount--;
        rejectedCount++;
        return false;
    }

    // real change: restart the window at the new level
    count = 0;
    pos = 0;
    for (uint8_t i = 0; i < pendingCount; i++)
        push(pending[i]);
    pendingCount = 0;
    return true;
}

void SensorFilter::addFailure()
{
    if (failures < MAX_FAILURES)
        failures++;
    if (failures >= MAX_FAILURES)
    {
        count = 0; // too old: forget the value
        pos = 0;
        pendingCount = 0;
    }
}

bool SensorFilter::isValid() const
{
    return count > 0;
}

float SensorFilter::value() const
{
    return count > 0 ? median() : NAN;
}
