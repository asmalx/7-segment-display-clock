#include <gtest/gtest.h>

#include <string.h>

#include <string>
#include <vector>

#include "segment-display.h"
#include "bitmap-font.h"
#include "fonts.h"

/*
Test font, height 9 (the smallest height is 8: see fonts.h).
Symbols '!' (2 x 9) and '"' (3 x 9), encoded like the font generator does:
column by column, LSB first, last byte padded.
*/
static const char *GLYPH_EXCL[] = {"#.", "##", ".#", "..", "..", "..", "..", "..", "#."};
static const char *GLYPH_QUOT[] = {"###", "...", "###", "...", "...", "...", "...", "...", "#.#"};
static const uint8_t TEST_HEIGHT = 9;

static void encode(const char *const *rows, uint8_t width, std::vector<uint8_t> &out)
{
    const size_t start = out.size();
    out.resize(start + (TEST_HEIGHT * width + 7) / 8, 0);
    for (uint8_t j = 0; j < width; j++)
        for (uint8_t i = 0; i < TEST_HEIGHT; i++)
            if (rows[i][j] == '#')
            {
                const int p = i + j * TEST_HEIGHT;
                out[start + p / 8] |= (uint8_t)(1 << (p % 8));
            }
}

static std::vector<uint8_t> makeBitmap()
{
    std::vector<uint8_t> bytes;
    encode(GLYPH_EXCL, 2, bytes); // 18 bits -> 3 bytes
    encode(GLYPH_QUOT, 3, bytes); // 27 bits -> 4 bytes
    return bytes;
}

static const std::vector<uint8_t> testBitmap = makeBitmap();
static const uint16_t testOffsets[] = {0, 3, 7};

class FontTest : public ::testing::Test
{
protected:
    Font font{testBitmap.data(), testOffsets, TEST_HEIGHT, '"'};

    static const uint8_t W = 6, H = 10; // test area 6 x 10
    uint8_t area[W * H];

    void SetUp() override { memset(area, 7, sizeof(area)); } // 7 = untouched

    std::string row(uint8_t r) const
    {
        std::string s;
        for (uint8_t c = 0; c < W; c++)
            s += area[r * W + c] == 7 ? '_' : (area[r * W + c] ? '#' : '.');
        return s;
    }
};

TEST_F(FontTest, widthsFromByteCount)
{
    EXPECT_EQ(font.getSymbolWidth('!'), 2);
    EXPECT_EQ(font.getSymbolWidth('"'), 3);
    EXPECT_EQ(font.getSymbolsHeight('!'), 9);
}

TEST_F(FontTest, drawsEveryRowAndColumn)
{
    EXPECT_TRUE(font.drawSymbol('"', 1, 0, W - 1, H - 1, area));
    EXPECT_EQ(row(0), "_###__");
    EXPECT_EQ(row(1), "_...__");
    EXPECT_EQ(row(2), "_###__");
    EXPECT_EQ(row(8), "_#.#__"); // last row, last column: in the padded byte
    EXPECT_EQ(row(9), "______");
}

TEST_F(FontTest, drawsBitsInColumnOrder)
{
    EXPECT_TRUE(font.drawSymbol('!', 0, 1, W - 1, H - 1, area));
    EXPECT_EQ(row(0), "______");
    EXPECT_EQ(row(1), "#.____");
    EXPECT_EQ(row(2), "##____");
    EXPECT_EQ(row(3), ".#____");
    EXPECT_EQ(row(9), "#.____");
}

// the old code returned false here: "fits" was reversed
TEST_F(FontTest, fitsExactlyAtTheBottomRightCorner)
{
    EXPECT_TRUE(font.drawSymbol('"', W - 3, H - 9, W - 1, H - 1, area));
    EXPECT_EQ(row(1), "___###");
    EXPECT_EQ(row(3), "___###");
    EXPECT_EQ(row(9), "___#.#");
}

TEST_F(FontTest, cutAtTheRightEdge)
{
    EXPECT_FALSE(font.drawSymbol('"', W - 2, 0, W - 1, H - 1, area));
    EXPECT_EQ(row(0), "____##");
    EXPECT_EQ(row(1), "____..");
    EXPECT_EQ(row(2), "____##");
}

TEST_F(FontTest, cutAtTheBottomEdge)
{
    EXPECT_FALSE(font.drawSymbol('"', 0, H - 2, W - 1, H - 1, area));
    EXPECT_EQ(row(7), "______");
    EXPECT_EQ(row(8), "###___");
    EXPECT_EQ(row(9), "...___");
}

TEST_F(FontTest, outsideTheAreaDrawsNothing)
{
    EXPECT_FALSE(font.drawSymbol('"', W, 0, W - 1, H - 1, area));
    EXPECT_FALSE(font.drawSymbol('"', 0, H, W - 1, H - 1, area));
    for (uint8_t r = 0; r < H; r++)
        EXPECT_EQ(row(r), "______");
}

// the old code read offsets[-1] for a space and far outside for non-ASCII
TEST_F(FontTest, charactersWithoutSymbolAreEmptyAndSafe)
{
    const char none[] = {' ', '#', '~', '\n', '\x7f', (char)0xC3, (char)0xFF};
    for (char c : none)
    {
        EXPECT_FALSE(font.hasSymbol(c)) << int(c);
        EXPECT_EQ(font.getSymbolWidth(c), TEST_HEIGHT / Font::SPACE_WIDTH_DIVISOR) << int(c);
        EXPECT_TRUE(font.drawSymbol(c, 0, 0, W - 1, H - 1, area)) << int(c);
    }
    for (uint8_t r = 0; r < H; r++)
        EXPECT_EQ(row(r), "______");
}

TEST_F(FontTest, zeroHeightFontIsSafe)
{
    Font empty(testBitmap.data(), testOffsets, 0, '"');
    EXPECT_EQ(empty.getSymbolWidth('!'), 0);
    EXPECT_TRUE(empty.drawSymbol('!', 0, 0, W - 1, H - 1, area));
}

/*
The real fonts: every symbol must be inside its bitmap and its byte count
must be exactly ceil(height * width / 8), so the width is exact.
*/
static void checkFont(const uint8_t *bitmap, const uint16_t *offsets, uint16_t bitmapSize, uint8_t height)
{
    (void)bitmap;
    const int symbols = Font::LAST_CHAR - Font::FIRST_CHAR + 1;
    EXPECT_EQ(offsets[0], 0);
    EXPECT_EQ(offsets[symbols], bitmapSize);
    for (int i = 0; i < symbols; i++)
    {
        const char c = (char)(Font::FIRST_CHAR + i);
        ASSERT_GE(offsets[i + 1], offsets[i]) << c;
        const int bytes = offsets[i + 1] - offsets[i]; // 0: empty symbol
        const int width = bytes * 8 / height;
        EXPECT_EQ(bytes, (height * width + 7) / 8) << "char '" << c << "' width " << width;
    }
}

TEST(RealFonts, font1)
{
    checkFont(fontBitmap1, fontOffsets1, fontBitmap1Size, 33);
}

TEST(RealFonts, font2)
{
    checkFont(fontBitmap2, fontOffsets2, fontBitmap2Size, 33);
}

TEST(RealFonts, digitsAreDrawnInFullWidth)
{
    // before the fix the last column of most symbols was lost
    Font font1(fontBitmap1, fontOffsets1, 33);
    EXPECT_EQ(font1.getSymbolWidth('0'), 27);
    EXPECT_EQ(font1.getSymbolWidth(':'), 8);

    std::vector<uint8_t> area(128 * 36, 0);
    EXPECT_TRUE(font1.drawSymbol('8', 3, 0, 127, 35, area.data()));
}

// main.cpp: putClockText() lowers the spacing from 4 until the text fits
TEST(RealFonts, everyClockTimeFitsTheDisplay)
{
    Font font1(fontBitmap1, fontOffsets1, 33);
    char text[6];
    for (int h = 0; h < 24; h++)
        for (int m = 0; m < 60; m++)
        {
            snprintf(text, sizeof(text), "%02d:%02d", h, m);
            uint8_t spacing = 4;
            while (spacing > 1 && SegmentDisplayDriver::textWidth(text, &font1, spacing) > 128)
                spacing--;
            ASSERT_LE(SegmentDisplayDriver::textWidth(text, &font1, spacing), 128) << text;
            ASSERT_GE(spacing, 3) << text;
        }
    EXPECT_LE(SegmentDisplayDriver::textWidth("--:--", &font1, 4), 128);
}

// main.cpp shows "Setup" with font 2 while the setup access point runs
TEST(FontTables, setupHintFits)
{
    Font font2(fontBitmap2, fontOffsets2, FONT2_HEIGHT);
    EXPECT_LE(SegmentDisplayDriver::textWidth("Setup", &font2, 3), 128);
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
