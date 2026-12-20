#include <gtest/gtest.h>

#include "transition.h"

using T = TransitionPlayer;
static const uint16_t W = PackedBitmap::WIDTH, H = PackedBitmap::HEIGHT;

// two different views: a block on the left (old), a frame on the right (new)
static void fillViews(T &t)
{
    t.from().clear();
    t.to().clear();
    for (uint16_t y = 0; y < 33; y++)
        for (uint16_t x = 4; x < 40; x++)
            t.from().set(x, y, true);
    for (uint16_t y = 0; y < 33; y++)
        for (uint16_t x = 70; x < 120; x++)
            t.to().set(x, y, y < 3 || y > 29 || x < 73 || x > 116);
}

static int count(const PackedBitmap &b)
{
    int n = 0;
    for (uint16_t y = 0; y < H; y++)
        for (uint16_t x = 0; x < W; x++)
            n += b.get(x, y);
    return n;
}

TEST(PackedBitmap, setGetAndClear)
{
    PackedBitmap b;
    EXPECT_EQ(count(b), 0);
    b.set(0, 0, true);
    b.set(127, 35, true);
    b.set(5, 7, true);
    b.set(5, 7, false);
    EXPECT_TRUE(b.get(0, 0));
    EXPECT_TRUE(b.get(127, 35));
    EXPECT_FALSE(b.get(5, 7));
    EXPECT_EQ(count(b), 2);
    b.clear();
    EXPECT_EQ(count(b), 0);
}

TEST(Transition, effectsAreRandom)
{
    T t;
    fillViews(t);
    int seen[T::EFFECT_COUNT] = {};
    int repeats = 0;
    uint8_t last = T::EFFECT_COUNT;
    for (uint32_t i = 0; i < 700; i++)
    {
        t.start(1000 + i * 60000);
        ASSERT_LT(t.effect(), T::EFFECT_COUNT);
        repeats += t.effect() == last;
        last = t.effect();
        seen[t.effect()]++;
    }
    EXPECT_GT(repeats, 50); // the same effect again: about 1 in 7
    for (int e = 0; e < T::EFFECT_COUNT; e++)
        EXPECT_GT(seen[e], 50) << e; // each about 100 times
}

TEST(Transition, entropyChangesTheSequence)
{
    T a, b;
    fillViews(a);
    fillViews(b);
    b.addEntropy(12345);
    int same = 0;
    for (uint32_t i = 0; i < 50; i++)
    {
        a.start(i * 1000);
        b.start(i * 1000);
        same += a.effect() == b.effect();
    }
    EXPECT_LT(same, 25); // about 1 in 7 by chance
}

// every effect: the first frame is the old view, the last the new one, and
// it ends after its duration
TEST(Transition, everyEffectGoesFromTheOldToTheNewView)
{
    T t;
    fillViews(t);
    PackedBitmap out;
    for (uint8_t e = 0; e < T::EFFECT_COUNT; e++)
    {
        t.start(5000, (T::Effect)e);
        const uint16_t ms = T::durationMs(t.effect());
        ASSERT_GT(ms, 0) << (int)e;
        ASSERT_LE(ms, 1500) << (int)e;

        EXPECT_TRUE(t.frame(5000, out)) << (int)e;
        EXPECT_TRUE(out == t.from()) << "first frame, effect " << (int)e;

        // the frames in between differ from both views at some time
        bool between = false;
        for (uint32_t ms2 = T::FRAME_MS; ms2 < ms; ms2 += T::FRAME_MS)
        {
            ASSERT_TRUE(t.frame(5000 + ms2, out));
            between = between || (!(out == t.from()) && !(out == t.to()));
        }
        EXPECT_TRUE(between) << (int)e;

        // just before the end, the pixel function already gives the new view
        for (uint16_t y = 0; y < H; y++)
            for (uint16_t x = 0; x < W; x++)
                ASSERT_EQ(t.pixel(x, y, 1000, 99), t.to().get(x, y)) << (int)e << " " << x << "," << y;

        EXPECT_FALSE(t.frame(5000 + ms, out)) << (int)e;
        EXPECT_TRUE(out == t.to()) << (int)e;
        EXPECT_FALSE(t.active());
    }
    t.start(0, T::EFFECT_COUNT); // not an effect: the first one
    EXPECT_EQ(t.effect(), T::DISSOLVE);
}

TEST(Transition, frameAfterTheEndKeepsTheNewView)
{
    T t;
    fillViews(t);
    PackedBitmap out;
    EXPECT_FALSE(t.frame(0, out)); // never started
    EXPECT_TRUE(out == t.to());
}

TEST(Transition, acrossTheMillisOverflow)
{
    T t;
    fillViews(t);
    PackedBitmap out;
    const uint32_t start = 0xFFFFFFFFu - 100;
    t.start(start);
    EXPECT_TRUE(t.frame(start + 200, out)); // 200 ms in, after the wrap
    EXPECT_FALSE(t.frame(start + 2000, out));
}

static T at(T::Effect e)
{
    T t;
    fillViews(t);
    t.start(0, e);
    EXPECT_EQ(t.effect(), e);
    return t;
}

TEST(Transition, dissolveSwitchesAboutHalfAtTheMiddle)
{
    T t = at(T::DISSOLVE);
    int changed = 0, total = 0;
    for (uint16_t y = 0; y < H; y++)
        for (uint16_t x = 0; x < W; x++)
            if (t.from().get(x, y) != t.to().get(x, y))
            {
                total++;
                changed += t.pixel(x, y, 500, 0) == t.to().get(x, y);
            }
    EXPECT_NEAR((double)changed / total, 0.5, 0.05);
}

TEST(Transition, glitchFlashesAndGoesDark)
{
    T t = at(T::GLITCH);
    for (uint16_t y = 0; y < H; y++)
        for (uint16_t x = 0; x < W; x++)
        {
            ASSERT_TRUE(t.pixel(x, y, 450, 0));
            ASSERT_FALSE(t.pixel(x, y, 520, 0));
        }
    // the noise changes from frame to frame
    int differ = 0;
    for (uint16_t x = 0; x < W; x++)
        differ += t.pixel(x, 20, 250, 1) != t.pixel(x, 20, 250, 2);
    EXPECT_GT(differ, 5);
}

TEST(Transition, rollMovesTheLeftColumnsFirst)
{
    T t = at(T::ROLL);
    // at 30 %, the left digit column has rolled further than the right one
    int leftNew = 0, rightOld = 0;
    for (uint16_t y = 0; y < H; y++)
    {
        leftNew += t.pixel(5, y, 300, 0) != t.from().get(5, y);
        rightOld += t.pixel(100, y, 300, 0) == t.from().get(100, y);
    }
    EXPECT_GT(leftNew, 0);
    EXPECT_EQ(rightOld, H); // the right side has not started
}

TEST(Transition, scannerBarIsLitAcrossTheHeight)
{
    T t = at(T::SCANNER);
    // at 50 % the bar's left edge is at 50 % of 140 - 6 = 64
    for (uint16_t y = 0; y < H; y++)
        for (uint16_t x = 64; x < 68; x++)
            ASSERT_TRUE(t.pixel(x, y, 500, 0)) << x << "," << y;
    EXPECT_EQ(t.pixel(10, 10, 500, 0), t.to().get(10, 10));   // behind: new
    EXPECT_EQ(t.pixel(100, 10, 500, 0), t.from().get(100, 10)); // ahead: old
}

TEST(Transition, rainLetsTheOldViewFall)
{
    T t = at(T::RAIN);
    // early on, the old block has moved down: its top row is empty somewhere
    int topLit = 0;
    for (uint16_t x = 4; x < 40; x++)
        topLit += t.pixel(x, 0, 300, 0);
    EXPECT_LT(topLit, 36);
}

TEST(Transition, irisOpensFromTheCentre)
{
    T t = at(T::IRIS);
    // at 50 % (radius 75), the centre shows the new view, the far corners the old
    EXPECT_EQ(t.pixel(64, 18, 500, 0), t.to().get(64, 18));
    EXPECT_EQ(t.pixel(0, 0, 200, 0), t.from().get(0, 0));
}

TEST(Transition, scrambleKeepsEmptyDigitsDark)
{
    T t = at(T::SCRAMBLE);
    // digits empty in both views stay dark (x 44..67 is empty in both)
    for (uint16_t p = 0; p <= 1000; p += 50)
        for (uint16_t y = 0; y < H; y++)
            for (uint16_t x = 44; x < 68; x++)
                ASSERT_FALSE(t.pixel(x, y, p, p)) << p << " " << x << "," << y;
    // used digits show noise in the middle
    int lit = 0;
    for (uint16_t y = 0; y < 30; y++)
        for (uint16_t x = 4; x < 40; x++)
            lit += t.pixel(x, y, 500, 3) != t.from().get(x, y);
    EXPECT_GT(lit, 0);
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
