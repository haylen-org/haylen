#include <gtest/gtest.h>

#include <cstdint>
#include <initializer_list>
#include <span>

#include "haylen/core/ContractError.hpp"
#include "net/BitReader.hpp"
#include "net/BitWriter.hpp"

namespace haylen::net {

class BitStreamTest : public ::testing::Test {
  protected:
    BitWriter writer;
};

TEST_F(BitStreamTest, ReadsTheFieldsThatItWrote) {
    writer.write(5, 3);
    writer.writeFlag(true);
    writer.write(0xDEADBEEF, 32);
    writer.write(0x1FF, 9);
    writer.write(0, 0);

    EXPECT_EQ(writer.getBitCount(), 45U);
    EXPECT_EQ(writer.getBytes().size(), 6U);
    BitReader reader(writer.getBytes());
    EXPECT_EQ(reader.read(3), 5U);
    EXPECT_TRUE(reader.readFlag());
    EXPECT_EQ(reader.read(32), 0xDEADBEEFU);
    EXPECT_EQ(reader.read(9), 0x1FFU);
    EXPECT_EQ(reader.read(0), 0U);
}

TEST_F(BitStreamTest, NumbersTakeFiveBitsForEachFourOfTheirs) {
    for (const std::uint32_t number : {0U, 15U, 16U, 1000U, 0xFFFFFFFFU}) {
        writer.writeNumber(number);
    }

    EXPECT_EQ(writer.getBitCount(), 5U + 5U + 10U + 15U + BitWriter::kMaxNumberBits);
    BitReader reader(writer.getBytes());
    for (const std::uint32_t number : {0U, 15U, 16U, 1000U, 0xFFFFFFFFU}) {
        EXPECT_EQ(reader.readNumber(), number);
    }
}

TEST_F(BitStreamTest, TruncatingDropsTheBitsAfterTheMark) {
    writer.write(2, 2);
    const std::size_t mark = writer.getBitCount();
    writer.write(0xFFFFFF, 24);
    writer.truncate(mark);
    writer.write(0, 6);

    ASSERT_EQ(writer.getBytes().size(), 1U);
    EXPECT_EQ(writer.getBytes()[0], std::byte{2});
}

TEST_F(BitStreamTest, RefusesAReadPastTheEndAndANumberTooLong) {
    writer.write(0xFF, 8);
    BitReader reader(writer.getBytes());
    EXPECT_EQ(reader.read(5), 31U);
    EXPECT_THROW(static_cast<void>(reader.read(4)), core::ContractError);

    writer.clear();
    for (int group = 0; group < 9; ++group) {
        writer.write(0x1F, 5);
    }

    BitReader endless(writer.getBytes());
    EXPECT_THROW(static_cast<void>(endless.readNumber()), core::ContractError);
}

} // namespace haylen::net
