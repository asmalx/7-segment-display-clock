#pragma once

#include <stdint.h>

/*
Measures how fast or slow the clock runs (no hardware dependencies).

Each time synchronization gives a pair: the true time and the clock's own
running time (never set, only counted). Over a long baseline the
difference gives the rate error in ppm: +10 ppm = the clock gains 10 us
per second, 0.86 s per day.

- An estimate needs a baseline of MIN_BASELINE_US: the network delay
  (some ms) is then small against the baseline.
- After MAX_BASELINE_US the baseline restarts, so a slow change (room
  temperature, aging) is followed.
- An estimate beyond MAX_PPM is not a crystal error (for example a
  restart of the time source): the baseline restarts.
*/
class DriftEstimator
{
public:
    static constexpr int64_t MIN_BASELINE_US = 12LL * 3600 * 1000000;
    static constexpr int64_t MAX_BASELINE_US = 72LL * 3600 * 1000000;
    static constexpr double MAX_PPM = 500.0;

    // Returns true if the pair gave a new estimate.
    bool addSync(int64_t trueUs, int64_t runningUs)
    {
        const int64_t dTrue = trueUs - firstTrueUs;
        const int64_t dRunning = runningUs - firstRunningUs;
        if (!haveFirst || dTrue <= 0 || dRunning <= 0)
        {
            restartAt(trueUs, runningUs);
            return false;
        }
        if (dTrue < MIN_BASELINE_US)
            return false;

        const double ppm = (double)(dRunning - dTrue) * 1e6 / (double)dTrue;
        if (ppm > MAX_PPM || ppm < -MAX_PPM)
        {
            restartAt(trueUs, runningUs);
            return false;
        }

        estimate = ppm;
        estimated = true;
        baselineUs = dTrue;
        if (dTrue >= MAX_BASELINE_US)
            restartAt(trueUs, runningUs);
        return true;
    }

    bool hasEstimate() const { return estimated; }
    double ppm() const { return estimate; }

    // baseline of the last estimate
    double baselineHours() const { return (double)baselineUs / 3.6e9; }

private:
    bool haveFirst = false;
    int64_t firstTrueUs = 0;
    int64_t firstRunningUs = 0;
    bool estimated = false;
    double estimate = 0.0;
    int64_t baselineUs = 0;

    void restartAt(int64_t trueUs, int64_t runningUs)
    {
        haveFirst = true;
        firstTrueUs = trueUs;
        firstRunningUs = runningUs;
    }
};
