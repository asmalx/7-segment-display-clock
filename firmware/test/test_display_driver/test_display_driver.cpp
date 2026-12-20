#include <gtest/gtest.h>

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "segment-display.h"
#include "font.h"
#include "imax7219driver.h"

/*
===================================================================
                        Test doubles
===================================================================
*/

// One register write: (address, value).
using Command = std::pair<uint8_t, uint8_t>;
static Command cmd(int address, int value) { return Command((uint8_t)address, (uint8_t)value); }

// One SPI burst: everything sent between beginData() and endData().
using Burst = std::vector<Command>;

// Records all traffic instead of talking to the hardware.
class RecordingMax7219 : public IMax7219Driver
{
public:
    int connects = 0;
    bool inBurst = false;
    std::vector<Burst> bursts;

    void connect() override { connects++; }

    void beginData() override
    {
        EXPECT_FALSE(inBurst) << "beginData() called twice without endData()";
        inBurst = true;
        bursts.emplace_back();
    }

    void endData() override
    {
        EXPECT_TRUE(inBurst) << "endData() called without beginData()";
        inBurst = false;
    }

    void sendData(uint8_t address, uint8_t value) override
    {
        EXPECT_TRUE(inBurst) << "sendData() outside of a burst";
        bursts.back().emplace_back(address, value);
    }
};

// Every glyph is a solid block of width x height pixels.
class SolidFont : public IFont
{
public:
    SolidFont(uint8_t w, uint8_t h) : width(w), height(h) {}

    uint8_t getSymbolWidth(char) override { return width; }

    bool drawSymbol(char, uint8_t xPos, uint8_t yPos, uint8_t xMax, uint8_t yMax, uint8_t *arr) override
    {
        for (uint8_t i = 0; i < height; i++)
            for (uint8_t j = 0; j < width; j++)
                if (yPos + i <= yMax && xPos + j <= xMax)
                    arr[(yPos + i) * (xMax + 1) + xPos + j] = 1;
        return true;
    }

private:
    uint8_t width, height;
};

/*
===================================================================
                        Fixture
===================================================================
*/

static const int ROWS = BLOCKS_VERTICAL * BLOCK_ROWS;        // 6 digit rows
static const int COLS = BLOCKS_HORIZONTAL * BLOCK_COLS;      // 32 digit columns
static const int WIDTH = COLS * PIXELS_COLS;                 // 128 px

// segment bits of the MAX7219 in no-decode mode
static const uint8_t SEG_A = 0x40, SEG_B = 0x20, SEG_C = 0x10, SEG_D = 0x08;
static const uint8_t SEG_E = 0x04, SEG_F = 0x02, SEG_G = 0x01, SEG_DP = 0x80;

class SegmentDisplayDriverTest : public ::testing::Test
{
protected:
    RecordingMax7219 *spi;
    SegmentDisplayDriver *display;

    void SetUp() override
    {
        spi = new RecordingMax7219;
        display = new SegmentDisplayDriver(spi);
    }

    void TearDown() override
    {
        delete display;
        delete spi; // the display does not own the chip driver
    }

    // access to private members (the fixture is a friend of the driver)
    uint8_t raw(int index) { return display->rawBuffer[index]; }
    uint8_t rawIndex(uint8_t row, uint8_t col) { return display->encodeDigitPos(row, col); }

    std::vector<int> rawBuffer()
    {
        return std::vector<int>(display->rawBuffer, display->rawBuffer + DIGITS_COUNT);
    }

    uint8_t digit(uint8_t row, uint8_t col)
    {
        display->flush();
        return raw(rawIndex(row, col));
    }

    std::vector<int> frame()
    {
        display->flush();
        return rawBuffer();
    }

    static constexpr size_t CONFIG_BURSTS = 5;
    static constexpr size_t FRAME_BURSTS = CONFIG_BURSTS + 8;

    // the 5 control register bursts sent with every frame
    static std::vector<Command> configCommands(uint8_t intensity)
    {
        return {
            cmd(0x0F, 0x00),      // display test off
            cmd(0x09, 0x00),      // no decode
            cmd(0x0A, intensity), // intensity
            cmd(0x0B, 0x07),      // scan limit: all digits
            cmd(0x0C, 0x01),      // normal operation
        };
    }

    // every burst [first, first + expected.size()) sends expected[i] to all chips
    void expectConfigBursts(size_t first, uint8_t intensity)
    {
        const std::vector<Command> expected = configCommands(intensity);
        ASSERT_GE(spi->bursts.size(), first + expected.size());
        for (size_t i = 0; i < expected.size(); i++)
        {
            ASSERT_EQ(spi->bursts[first + i].size(), (size_t)CHIPS_COUNT) << "register " << i;
            for (const Command &c : spi->bursts[first + i])
                EXPECT_EQ(c, expected[i]);
        }
    }
};

/*
===================================================================
                        Construction and configuration
===================================================================
*/

TEST_F(SegmentDisplayDriverTest, constructorDoesNotTouchTheHardware)
{
    // global objects are constructed before the SPI bus is ready
    EXPECT_EQ(spi->connects, 0);
    EXPECT_TRUE(spi->bursts.empty());
}

TEST_F(SegmentDisplayDriverTest, beginConnectsConfiguresAndSendsEmptyFrame)
{
    display->begin();

    EXPECT_EQ(spi->connects, 1);
    ASSERT_EQ(spi->bursts.size(), FRAME_BURSTS);
    expectConfigBursts(0, 0);
    for (size_t k = 0; k < 8; k++)
        for (const Command &c : spi->bursts[CONFIG_BURSTS + k])
            EXPECT_EQ(c, cmd(k + 1, 0));
    EXPECT_FALSE(spi->inBurst);
}

TEST_F(SegmentDisplayDriverTest, setBrightnessWritesIntensityToAllChipsInOneBurst)
{
    display->setBrightness(5);

    ASSERT_EQ(spi->bursts.size(), 1u);
    ASSERT_EQ(spi->bursts[0].size(), (size_t)CHIPS_COUNT);
    for (const Command &c : spi->bursts[0])
        EXPECT_EQ(c, cmd(0x0A, 5));
}

TEST_F(SegmentDisplayDriverTest, brightnessIsKeptForLaterFrames)
{
    display->setBrightness(9);
    spi->bursts.clear();

    display->update();
    expectConfigBursts(0, 9);
    EXPECT_EQ(display->getBrightness(), 9);
}

TEST_F(SegmentDisplayDriverTest, brightnessIsLimitedToMaximum)
{
    display->setBrightness(200);
    EXPECT_EQ(display->getBrightness(), 15);
    EXPECT_EQ(spi->bursts[0][0], cmd(0x0A, 15));
}

/*
===================================================================
                        Frame output
===================================================================
*/

TEST_F(SegmentDisplayDriverTest, everyFrameRewritesControlRegistersBeforeDigits)
{
    // a chip with a corrupted register (noise on the chain) is repaired
    // by the next frame
    for (int frameNo = 0; frameNo < 3; frameNo++)
    {
        spi->bursts.clear();
        display->update();

        ASSERT_EQ(spi->bursts.size(), FRAME_BURSTS);
        expectConfigBursts(0, 0);
        for (uint8_t k = 0; k < 8; k++)
        {
            ASSERT_EQ(spi->bursts[CONFIG_BURSTS + k].size(), (size_t)CHIPS_COUNT);
            for (const Command &c : spi->bursts[CONFIG_BURSTS + k])
                EXPECT_EQ(c, cmd(k + 1, 0)) << "digit register " << (int)k;
        }
    }
}

TEST_F(SegmentDisplayDriverTest, updateSendsChipDataInBufferOrder)
{
    // first byte of a burst goes to the last chip of the chain: rawBuffer[0..7]
    SolidFont font(4, 6); // exactly one digit
    display->putText("A", &font, 31 * 4, 5 * 6, 0); // row 5, col 31: raw index 15 -> chip 1, digit 7
    display->update();

    const Burst &digit8 = spi->bursts[CONFIG_BURSTS + 7];
    EXPECT_EQ(digit8[1], cmd(8, 0xFF));
    EXPECT_EQ(digit8[0].second, 0);
}

TEST_F(SegmentDisplayDriverTest, drawingDoesNotSendAnything)
{
    SolidFont font(4, 6);
    display->setPixel(3, 3, true);
    display->putText("AB", &font, 0, 0, 1);

    EXPECT_TRUE(spi->bursts.empty());
}

TEST_F(SegmentDisplayDriverTest, clearEmptiesBuffersWithoutSpiTraffic)
{
    SolidFont font(4, 6);
    display->putText("A", &font, 0, 0, 0);
    display->setPixel(10, 10, true);

    display->clear();

    EXPECT_TRUE(spi->bursts.empty());
    EXPECT_EQ(frame(), std::vector<int>(DIGITS_COUNT, 0));
}

TEST_F(SegmentDisplayDriverTest, bitmapCopyRoundTripsEveryPixel)
{
    SolidFont font(4, 6);
    display->putText("AB", &font, 1, 2, 1);
    display->setPixel(127, 35, true);
    const std::vector<int> drawn = frame();

    PackedBitmap copy;
    display->copyTo(copy);
    EXPECT_TRUE(copy.get(127, 35));
    EXPECT_TRUE(copy.get(1, 2));
    EXPECT_FALSE(copy.get(0, 0));

    display->clear();
    display->copyFrom(copy);
    EXPECT_EQ(frame(), drawn);
    EXPECT_TRUE(spi->bursts.empty()); // copying sends nothing
}

/*
===================================================================
                        Digit addressing
===================================================================
*/

TEST_F(SegmentDisplayDriverTest, digitPositionsFollowTheChain)
{
    SolidFont font(4, 6); // exactly one digit
    display->putText("A", &font, 0 * 4, 0 * 6, 0);
    display->putText("A", &font, 5 * 4, 1 * 6, 0);
    display->putText("A", &font, 31 * 4, 5 * 6, 0);

    std::vector<int> expected(DIGITS_COUNT, 0);
    expected[184] = 0xFF; // row 0, col 0
    expected[169] = 0xFF; // row 1, col 5
    expected[15] = 0xFF;  // row 5, col 31

    EXPECT_EQ(frame(), expected);
}

TEST_F(SegmentDisplayDriverTest, everyDigitPositionHasItsOwnBufferIndex)
{
    std::set<int> seen;
    for (uint8_t r = 0; r < ROWS; r++)
        for (uint8_t c = 0; c < COLS; c++)
        {
            int idx = rawIndex(r, c);
            EXPECT_LT(idx, DIGITS_COUNT);
            EXPECT_TRUE(seen.insert(idx).second) << "row " << (int)r << " col " << (int)c;
        }
    EXPECT_EQ(seen.size(), (size_t)DIGITS_COUNT);
}

TEST_F(SegmentDisplayDriverTest, topLeftBoardIsFirstInChain)
{
    // board 1 (top-left) holds the last 3 chips of the buffer: indexes 168..191
    for (uint8_t r = 0; r < BLOCK_ROWS; r++)
        for (uint8_t c = 0; c < BLOCK_COLS; c++)
            EXPECT_GE(rawIndex(r, c), 168);

    // board 8 (bottom-right) holds the first 3 chips: indexes 0..23
    for (uint8_t r = ROWS - BLOCK_ROWS; r < ROWS; r++)
        for (uint8_t c = COLS - BLOCK_COLS; c < COLS; c++)
            EXPECT_LT(rawIndex(r, c), 24);
}

TEST_F(SegmentDisplayDriverTest, boardRowsFollowTheSchematic)
{
    // top row of board 1: U1 DIG0..3 (left module), U3 DIG4..7 (right module)
    // chip-in-board: U1 = 2, U2 = 1, U3 = 0; board 1 starts at index 168
    const int base = 168;
    for (uint8_t c = 0; c < 4; c++)
        EXPECT_EQ(rawIndex(0, c), base + 2 * 8 + c);
    for (uint8_t c = 4; c < 8; c++)
        EXPECT_EQ(rawIndex(0, c), base + 0 * 8 + c);
    // bottom row of board 1: U2 DIG0..7
    for (uint8_t c = 0; c < 8; c++)
        EXPECT_EQ(rawIndex(2, c), base + 1 * 8 + c);
}

/*
===================================================================
                        Pixel to segment encoding
===================================================================
*/

TEST_F(SegmentDisplayDriverTest, eachLivePixelLightsOneSegment)
{
    struct Case { uint8_t x, y, segment; };
    const Case cases[] = {
        {1, 0, SEG_A}, {0, 1, SEG_F}, {2, 1, SEG_B}, {1, 2, SEG_G},
        {0, 3, SEG_E}, {2, 3, SEG_C}, {1, 4, SEG_D}, {2, 4, SEG_DP},
    };
    for (const Case &c : cases)
    {
        display->clear();
        display->setPixel(c.x, c.y, true);
        EXPECT_EQ(digit(0, 0), c.segment) << "pixel " << (int)c.x << "," << (int)c.y;
    }
}

TEST_F(SegmentDisplayDriverTest, pixelsWithoutSegmentAreIgnored)
{
    const uint8_t dead[][2] = {{0, 0}, {2, 0}, {3, 0}, {1, 1}, {3, 1}, {0, 2}, {2, 2},
                               {3, 3}, {1, 3}, {0, 4}, {3, 4}, {0, 5}, {1, 5}, {2, 5}, {3, 5}};
    for (const auto &p : dead)
        display->setPixel(p[0], p[1], true);

    EXPECT_EQ(frame(), std::vector<int>(DIGITS_COUNT, 0));
}

TEST_F(SegmentDisplayDriverTest, pixelsMapToTheirDigit)
{
    // pixel (x, y) belongs to digit (y / 6, x / 4)
    display->setPixel(4 * 13 + 1, 6 * 4 + 2, true); // segment g of digit row 4, col 13
    for (uint8_t r = 0; r < ROWS; r++)
        for (uint8_t c = 0; c < COLS; c++)
            EXPECT_EQ(digit(r, c), (r == 4 && c == 13) ? SEG_G : 0);
}

TEST_F(SegmentDisplayDriverTest, setPixelFalseClearsSegment)
{
    display->setPixel(1, 0, true);
    display->setPixel(1, 4, true);
    display->setPixel(1, 0, false);
    EXPECT_EQ(digit(0, 0), SEG_D);
}

TEST_F(SegmentDisplayDriverTest, setPixelOutsideTheDisplayIsIgnored)
{
    display->setPixel(WIDTH, 0, true);
    display->setPixel(0, ROWS * PIXELS_ROWS, true);
    display->setPixel(255, 255, true);

    EXPECT_EQ(frame(), std::vector<int>(DIGITS_COUNT, 0));
}

TEST_F(SegmentDisplayDriverTest, putTextStopsAtTheRightEdge)
{
    // 36 glyphs from x = 120 reach x = 256, which wrapped to x = 0 before
    SolidFont font(4, 6);
    const std::string text(36, 'A');
    display->putText(text.c_str(), &font, 120, 0, 0);

    EXPECT_EQ(digit(0, 30), 0xFF);
    EXPECT_EQ(digit(0, 31), 0xFF);
    for (uint8_t c = 0; c < 30; c++)
        EXPECT_EQ(digit(0, c), 0) << "col " << (int)c;
}

TEST_F(SegmentDisplayDriverTest, putTextFillsAllSegmentsUnderGlyph)
{
    SolidFont font(8, 12); // covers 2 x 2 digits
    display->putText("A", &font, 0, 0, 0);

    for (uint8_t r = 0; r < ROWS; r++)
        for (uint8_t c = 0; c < COLS; c++)
            EXPECT_EQ(digit(r, c), (r < 2 && c < 2) ? 0xFF : 0) << "row " << (int)r << " col " << (int)c;
}

TEST_F(SegmentDisplayDriverTest, putTextAdvancesByWidthPlusSpacing)
{
    SolidFont font(4, 6); // one digit per glyph
    display->putText("AB", &font, 0, 0, 4); // second glyph starts at x = 8 -> digit col 2

    EXPECT_EQ(digit(0, 0), 0xFF);
    EXPECT_EQ(digit(0, 1), 0x00);
    EXPECT_EQ(digit(0, 2), 0xFF);
}

TEST_F(SegmentDisplayDriverTest, displayWidth)
{
    EXPECT_EQ(display->displayPixelsWidth(), WIDTH);
}

TEST(SegmentDisplayDriverText, textWidthAddsSpacingBetweenSymbols)
{
    SolidFont font(4, 6);
    EXPECT_EQ(SegmentDisplayDriver::textWidth("", &font, 2), 0);
    EXPECT_EQ(SegmentDisplayDriver::textWidth("A", &font, 2), 4);
    EXPECT_EQ(SegmentDisplayDriver::textWidth("ABC", &font, 2), 4 * 3 + 2 * 2);
}

TEST(SegmentDisplayDriverText, fitSpacingLowersTheSpacingUntilTheTextFits)
{
    SolidFont font(4, 6); // "ABC": 12 px + 2 spacings
    EXPECT_EQ(SegmentDisplayDriver::fitSpacing("ABC", &font, 4, 20), 4); // 20 px: fits
    EXPECT_EQ(SegmentDisplayDriver::fitSpacing("ABC", &font, 4, 17), 2); // 18 too wide, 16 fits
    EXPECT_EQ(SegmentDisplayDriver::fitSpacing("ABC", &font, 4, 10), 1); // never fits: 1
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
