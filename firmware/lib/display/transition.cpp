#include "transition.h"

static const uint16_t W = PackedBitmap::WIDTH;
static const uint16_t H = PackedBitmap::HEIGHT;
static const uint16_t FULL = 1000; // progress is 0..FULL

// a well-mixed 32-bit hash (lowbias32)
static uint32_t mix(uint32_t v)
{
    v ^= v >> 16;
    v *= 0x7feb352dU;
    v ^= v >> 15;
    v *= 0x846ca68bU;
    v ^= v >> 16;
    return v;
}

// 0..999, the same for the same arguments
static uint16_t random1000(uint32_t a, uint32_t b = 0, uint32_t c = 0)
{
    return (uint16_t)(mix(a * 0x9E3779B1U ^ mix(b + 0x85EBCA77U * c)) % FULL);
}

static int32_t clamp1000(int32_t v)
{
    return v < 0 ? 0 : (v > FULL ? FULL : v);
}

// cubic ease in and out, 0..1000 -> 0..1000
static int32_t ease(int32_t q)
{
    if (q < 500)
        return (int32_t)(4LL * q * q * q / 1000000);
    const int64_t t = 2000 - 2 * q; // 0..1000
    return FULL - (int32_t)(t * t * t / 2000000);
}

uint16_t TransitionPlayer::durationMs(Effect e)
{
    static const uint16_t ms[EFFECT_COUNT] = {600, 520, 800, 640, 1300, 600, 900};
    return e < EFFECT_COUNT ? ms[e] : 0;
}

void TransitionPlayer::addEntropy(uint32_t value)
{
    seed = mix(seed ^ value);
}

void TransitionPlayer::start(uint32_t nowMs)
{
    // a random effect (the same one can come again)
    seed = mix(seed + nowMs + 1);
    start(nowMs, (Effect)(seed % EFFECT_COUNT));
}

void TransitionPlayer::start(uint32_t nowMs, Effect effect)
{
    current = effect < EFFECT_COUNT ? effect : DISSOLVE;
    startMs = nowMs;
    running = true;

    // the digit cells that show something in either view
    for (uint8_t &b : usedDigits)
        b = 0;
    for (uint16_t y = 0; y < H; y++)
        for (uint16_t x = 0; x < W; x++)
            if (oldView.get(x, y) || newView.get(x, y))
            {
                const uint16_t d = (y / PIXELS_ROWS) * (W / PIXELS_COLS) + x / PIXELS_COLS;
                usedDigits[d >> 3] |= (uint8_t)(1 << (d & 7));
            }
}

bool TransitionPlayer::usedDigit(uint16_t x, uint16_t y) const
{
    const uint16_t d = (y / PIXELS_ROWS) * (W / PIXELS_COLS) + x / PIXELS_COLS;
    return (usedDigits[d >> 3] >> (d & 7)) & 1;
}

bool TransitionPlayer::frame(uint32_t nowMs, PackedBitmap &out)
{
    const uint32_t elapsed = nowMs - startMs;
    if (!running || elapsed >= durationMs(current))
    {
        running = false;
        out = newView;
        return false;
    }
    const uint16_t p = (uint16_t)(elapsed * FULL / durationMs(current));
    const uint32_t frameNumber = elapsed / FRAME_MS;
    for (uint16_t y = 0; y < H; y++)
        for (uint16_t x = 0; x < W; x++)
            out.set(x, y, pixel(x, y, p, frameNumber));
    return true;
}

bool TransitionPlayer::pixel(uint16_t x, uint16_t y, uint16_t p, uint32_t frameNumber) const
{
    const bool a = oldView.get(x, y);
    const bool b = newView.get(x, y);
    const uint32_t i = x + y * W;

    switch (current)
    {
    case DISSOLVE:
        return random1000(i, seed) < p ? b : a;

    case GLITCH:
    {
        if (p >= 420 && p < 500)
            return true; // flash
        if (p >= 500 && p < 560)
            return false; // dark frame
        const int32_t distance = p > 500 ? p - 500 : 500 - p;
        const uint16_t density = (uint16_t)(350 * (FULL - 2 * distance) / FULL);
        const bool noise = random1000(i, seed, frameNumber + 1) < density;
        return (p < 500 ? a : b) != noise;
    }

    case ROLL:
    {
        // column c starts later than column c - 1; old up and out, new from below
        const int32_t c = x / PIXELS_COLS;
        const int32_t q = clamp1000(p * 17 / 10 - c * 700 / (W / PIXELS_COLS));
        const uint16_t k = (uint16_t)(ease(q) * H / FULL);
        return y + k < H ? oldView.get(x, y + k) : newView.get(x, y + k - H);
    }

    case SCANNER:
    {
        const int32_t bar = (int32_t)p * (W + 12) / FULL - 6; // left edge, 4 px wide
        if ((int32_t)x < bar)
            return b;
        return (int32_t)x < bar + 4 ? true : a;
    }

    case RAIN:
    {
        // each column has its own delay; the old pixels fall out, then the new fall in
        const int32_t delay = random1000(x, seed, 7) / 5; // 0..199
        const int32_t q1 = clamp1000((p - delay) * FULL / 350);
        const int32_t q2 = clamp1000((p - 400 - delay) * FULL / 400);
        bool on = false;
        if (q1 < FULL)
        {
            const uint16_t fall = (uint16_t)((int64_t)q1 * q1 * H / 1000000);
            on = y >= fall && oldView.get(x, y - fall);
        }
        if (q2 > 0)
        {
            const uint16_t fall = (uint16_t)((int64_t)(FULL - q2) * (FULL - q2) * H / 1000000);
            on = on || (y + fall < H && newView.get(x, y + fall));
        }
        return on;
    }

    case IRIS:
    {
        // an ellipse: pixels are taller than wide on this display
        const int32_t dx = (int32_t)x - W / 2;
        const int32_t dy = ((int32_t)y * 2 - H) * 11 / 10;
        const int32_t d2 = dx * dx + dy * dy;
        const int32_t r = ease(p) * 150 / FULL;
        if (d2 < r * r)
            return b;
        return (p > 0 && d2 < (r + 3) * (r + 3)) ? true : a;
    }

    case SCRAMBLE:
    {
        if (!usedDigit(x, y))
            return false;
        const uint32_t digit = (y / PIXELS_ROWS) * (W / PIXELS_COLS) + x / PIXELS_COLS;
        const uint16_t r = random1000(digit, seed, 3);
        const uint16_t begin = r * 3 / 10;                                    // 0..299
        const uint16_t end = 450 + r * 45 / 100 + (x / PIXELS_COLS) * 3;     // ..991
        if (p <= begin)
            return a;
        if (p >= end)
            return b;
        return random1000(i, seed, frameNumber + 11) < 500;
    }

    default:
        return b;
    }
}
