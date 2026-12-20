#pragma once

#include <stdint.h>

#include "packed-bitmap.h"

/*
Animated transitions between two views of the display. All effects use
only whole pixels (the chips cannot dim single segments) and integer
maths; the random patterns come from a hash of the pixel position, so no
tables are needed.

Use: fill from() with the old view and to() with the new one, call
start(), then frame() every FRAME_MS until it returns false. Each start()
picks a random effect; the same one can come again.
*/
class TransitionPlayer
{
public:
    enum Effect : uint8_t
    {
        DISSOLVE, // segments switch in random order
        GLITCH,   // noise, one flash and a dark frame, noise fades
        ROLL,     // each digit column rolls up, left to right
        SCANNER,  // a lit bar sweeps across
        RAIN,     // the old pixels fall out, the new ones fall in
        IRIS,     // a ring opens from the centre
        SCRAMBLE, // digits show random segments, then settle
        EFFECT_COUNT
    };

    static const uint8_t FRAME_MS = 40; // 25 frames per second

    static uint16_t durationMs(Effect e);

    PackedBitmap &from() { return oldView; }
    PackedBitmap &to() { return newView; }

    // mixes a random number (from the hardware) into the choice of effects
    void addEntropy(uint32_t value);

    // starts a random effect with from() and to()
    void start(uint32_t nowMs);
    // starts the given effect
    void start(uint32_t nowMs, Effect effect);

    bool active() const { return running; }
    Effect effect() const { return current; }

    // The frame at nowMs into out. Returns false (and out = to()) when the
    // transition is over.
    bool frame(uint32_t nowMs, PackedBitmap &out);

    // one pixel at progress p (0..1000); frameNumber changes the noise
    bool pixel(uint16_t x, uint16_t y, uint16_t p, uint32_t frameNumber) const;

private:
    PackedBitmap oldView, newView;
    uint8_t usedDigits[DIGITS_COUNT / 8 + 1] = {}; // digit cells with pixels in a view (scramble)
    Effect current = EFFECT_COUNT;                 // none yet
    uint32_t startMs = 0;
    uint32_t seed = 0; // new random patterns for each transition
    bool running = false;

    bool usedDigit(uint16_t x, uint16_t y) const;
};
