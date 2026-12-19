#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "imax7219driver.h"
#include "driver.h"

using ::testing::_;
using ::testing::Return;

class MockMax7219 : public IMax7219Driver
{
public:
    MOCK_METHOD(void, beginData, (), (override));
    MOCK_METHOD(void, endData, (), (override));

    MOCK_METHOD(void, sendByte, (uint8_t address, uint8_t value), (override));
    MOCK_METHOD(void, sendData, (uint8_t address, uint8_t value), (override));
};

class SegmentDisplayDriverTest : public ::testing::Test
{
protected:
    MockMax7219 *mock;
    ;
    SegmentDisplayDriver *driver;

    std::vector<int> rawBufferVector()
    {
        std::vector<uint8_t> temp = std::vector<uint8_t>(driver->rawBuffer, driver->rawBuffer + DIGITS_COUNT);
        return std::vector<int>(temp.begin(), temp.end());
    }
    std::vector<int> empty()
    {
        int *ptr = new int[DIGITS_COUNT];
        memset(ptr, 0, DIGITS_COUNT);
        return std::vector<int>(ptr, ptr + DIGITS_COUNT);
    }

    void SetUp() override
    {
        mock = new MockMax7219;
        driver = new SegmentDisplayDriver(mock);
    }

    void TearDown() override
    {
        delete driver;
    }
};

/*
===================================================================
                        Tests
===================================================================
*/

TEST_F(SegmentDisplayDriverTest, clearMethodTest)
{
    EXPECT_CALL(*mock, beginData).Times(8);
    EXPECT_CALL(*mock, endData).Times(8);
    for (uint8_t di = 1; di <= 8; di++)
        EXPECT_CALL(*mock, sendData(di, 0)).Times(CHIPS_COUNT);

    driver->clear();
}

TEST_F(SegmentDisplayDriverTest, putDigitMethodTest)
{

    driver->putDigit(69, 0, 0);
    driver->putDigit(123, 1, 5);
    driver->putDigit(234, 5, 31);

    // out of bonds are ignored
    driver->putDigit(111, 6, 1);
    driver->putDigit(111, 3, 255);

    std::vector<int> buffer = rawBufferVector();
    std::vector<int> expected = empty();

    expected[169] = 123;
    expected[184] = 69;
    expected[15] = 234;

    EXPECT_THAT(expected, ::testing::ElementsAreArray(buffer));
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleMock(&argc, argv);
    return RUN_ALL_TESTS();
}
