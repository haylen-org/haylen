#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ByteWriter.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::core {

class ByteReaderTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<std::uint8_t> valuesOf(std::span<const std::byte> bytes) {
        std::vector<std::uint8_t> values;
        for (const std::byte byte : bytes) {
            values.push_back(static_cast<std::uint8_t>(byte));
        }

        return values;
    }

    // The message of the refusal of a read, or an empty text when the read goes through.
    [[nodiscard]] static std::string refusalOf(ByteReader& reader, void (*read)(ByteReader&)) {
        try {
            read(reader);
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }
};

TEST_F(ByteReaderTest, WritesIntegersInTheOrderOfTheWriter) {
    ByteWriter little;
    little.writeInteger<std::uint32_t>(0x01020304U);
    EXPECT_EQ(valuesOf(little.getBytes()), (std::vector<std::uint8_t>{4, 3, 2, 1}));

    ByteWriter big(ByteOrder::Big);
    big.writeInteger<std::uint32_t>(0x01020304U);
    big.writeInteger<std::int16_t>(-2);
    EXPECT_EQ(valuesOf(big.getBytes()), (std::vector<std::uint8_t>{1, 2, 3, 4, 0xFF, 0xFE}));
}

TEST_F(ByteReaderTest, ReadsBackEveryFieldThatTheWriterWrote) {
    for (const ByteOrder order : {ByteOrder::Little, ByteOrder::Big}) {
        ByteWriter writer(order);
        writer.writeInteger<std::uint8_t>(200);
        writer.writeInteger<std::int16_t>(-12345);
        writer.writeInteger<std::uint32_t>(4000000000U);
        writer.writeInteger<std::int64_t>(std::numeric_limits<std::int64_t>::min());
        writer.writeInteger<std::uint64_t>(std::numeric_limits<std::uint64_t>::max());
        writer.writeFloat(1.5F);
        writer.writeDouble(-0.125);
        writer.writeVarint(300);
        writer.writeVarint(std::numeric_limits<std::uint64_t>::max());
        writer.writeSignedVarint(-3);
        writer.writeSignedVarint(std::numeric_limits<std::int64_t>::min());
        writer.writeBytes(std::as_bytes(std::span("Name", 4)));

        ByteReader reader(writer.getBytes(), order);
        EXPECT_EQ(reader.readInteger<std::uint8_t>(), 200);
        EXPECT_EQ(reader.readInteger<std::int16_t>(), -12345);
        EXPECT_EQ(reader.readInteger<std::uint32_t>(), 4000000000U);
        EXPECT_EQ(reader.readInteger<std::int64_t>(), std::numeric_limits<std::int64_t>::min());
        EXPECT_EQ(reader.readInteger<std::uint64_t>(), std::numeric_limits<std::uint64_t>::max());
        EXPECT_EQ(reader.readFloat(), 1.5F);
        EXPECT_EQ(reader.readDouble(), -0.125);
        EXPECT_EQ(reader.readVarint(), 300U);
        EXPECT_EQ(reader.readVarint(), std::numeric_limits<std::uint64_t>::max());
        EXPECT_EQ(reader.readSignedVarint(), -3);
        EXPECT_EQ(reader.readSignedVarint(), std::numeric_limits<std::int64_t>::min());
        const std::span<const std::byte> name = reader.readBytes(4);
        EXPECT_EQ(std::string(reinterpret_cast<const char*>(name.data()), name.size()), "Name");
        EXPECT_EQ(reader.getRemaining(), 0U);
    }
}

TEST_F(ByteReaderTest, WritesSmallIntegersOfVariableLengthInFewBytes) {
    ByteWriter writer;
    writer.writeVarint(127);
    writer.writeVarint(128);
    writer.writeSignedVarint(-1);
    writer.writeSignedVarint(1);
    EXPECT_EQ(valuesOf(writer.getBytes()), (std::vector<std::uint8_t>{0x7F, 0x80, 0x01, 0x01, 0x02}));
}

TEST_F(ByteReaderTest, RefusesReadsPastTheEndAndKeepsItsPosition) {
    const std::vector<std::byte> bytes{std::byte{1}, std::byte{2}, std::byte{3}};
    ByteReader reader(bytes);
    reader.skip(1);
    EXPECT_EQ(refusalOf(reader, [](ByteReader& target) { static_cast<void>(target.readInteger<std::uint32_t>()); }), "The read of 4 bytes at byte 1 passes the end of the message of 3 bytes.");
    EXPECT_EQ(reader.getPosition(), 1U);
    EXPECT_EQ(refusalOf(reader, [](ByteReader& target) { target.setPosition(4); }), "The position 4 lies past the end of the message of 3 bytes.");
    reader.setPosition(3);
    EXPECT_EQ(reader.getRemaining(), 0U);
}

TEST_F(ByteReaderTest, RefusesIntegersOfVariableLengthThatEndEarlyOrOverflow) {
    const std::vector<std::byte> open{std::byte{0x80}, std::byte{0x80}};
    ByteReader early(open);
    EXPECT_EQ(refusalOf(early, [](ByteReader& target) { static_cast<void>(target.readVarint()); }), "The message ends inside the integer of variable length at byte 0.");
    EXPECT_EQ(early.getPosition(), 0U);

    std::vector<std::byte> tooLong(10, std::byte{0xFF});
    tooLong.push_back(std::byte{0x01});
    ByteReader overflowing(tooLong);
    EXPECT_EQ(refusalOf(overflowing, [](ByteReader& target) { static_cast<void>(target.readVarint()); }), "The integer of variable length at byte 0 holds more than 64 bits.");
}

TEST_F(ByteReaderTest, WritesAndReadsWithoutAllocatingOnceWarm) {
    ByteWriter writer;
    for (int index = 0; index < 64; ++index) {
        writer.writeVarint(static_cast<std::uint64_t>(index));
        writer.writeFloat(static_cast<float>(index));
    }

    const test::AllocationTracker tracker;
    writer.clear();
    for (int index = 0; index < 64; ++index) {
        writer.writeVarint(static_cast<std::uint64_t>(index));
        writer.writeFloat(static_cast<float>(index));
    }

    ByteReader reader(writer.getBytes());
    float total = 0.0F;
    while (reader.getRemaining() > 0) {
        static_cast<void>(reader.readVarint());
        total += reader.readFloat();
    }

    EXPECT_EQ(tracker.getAllocations(), 0U);
    EXPECT_EQ(total, 2016.0F);
}

} // namespace haylen::core
