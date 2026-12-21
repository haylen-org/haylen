#include <gtest/gtest.h>

#include <cstddef>
#include <initializer_list>
#include <vector>

#include "net/quic/Qpack.hpp"

namespace haylen::net {

// The field sections of HTTP/3 come from the other side of a connection, so the decoder reads them as hostile bytes and refuses every form that needs the dynamic table that the engine never keeps.
class QpackTest : public ::testing::Test {
  protected:
    static constexpr std::size_t kMaxSize = 16384;

    static std::vector<std::byte> bytesOf(std::initializer_list<unsigned> values) {
        std::vector<std::byte> bytes;
        for (const unsigned value : values) {
            bytes.push_back(static_cast<std::byte>(value));
        }
        return bytes;
    }

    static Qpack::Error::Problem problemOf(const std::vector<std::byte>& section, std::size_t maxSize = kMaxSize) {
        std::vector<Qpack::Field> fields;
        try {
            Qpack::decode(section, fields, maxSize);
        } catch (const Qpack::Error& error) {
            return error.getProblem();
        }
        ADD_FAILURE() << "The section decoded.";
        return Qpack::Error::Problem::Truncated;
    }
};

TEST_F(QpackTest, CarriesTheFieldsOfAWebTransportRequestThroughTheStaticTableAndLiterals) {
    const std::vector<Qpack::Field> fields{
        {":method", "CONNECT"}, {":protocol", "webtransport"}, {":scheme", "https"}, {":authority", "example.com:4433"}, {":path", "/game"}, {"sec-webtransport-http3-draft02", "1"},
    };
    std::vector<std::byte> section;
    Qpack::encode(section, fields);

    ASSERT_GE(section.size(), 3U);
    EXPECT_EQ(section[0], std::byte{0});
    EXPECT_EQ(section[1], std::byte{0});
    EXPECT_EQ(section[2], std::byte{0xCF});

    std::vector<Qpack::Field> decoded;
    Qpack::decode(section, decoded, kMaxSize);
    ASSERT_EQ(decoded.size(), fields.size());
    for (std::size_t index = 0; index < fields.size(); ++index) {
        EXPECT_EQ(decoded[index].name, fields[index].name);
        EXPECT_EQ(decoded[index].value, fields[index].value);
    }
}

TEST_F(QpackTest, DecodesTheHuffmanStringsOfTheExamplesOfHpack) {
    const std::vector<std::byte> section = bytesOf({0x00, 0x00, 0x50, 0x8C, 0xF1, 0xE3, 0xC2, 0xE5, 0xF2, 0x3A, 0x6B, 0xA0, 0xAB, 0x90, 0xF4, 0xFF, 0x5F, 0x15, 0x86, 0xA8, 0xEB, 0x10, 0x64, 0x9C, 0xBF});
    std::vector<Qpack::Field> fields;
    Qpack::decode(section, fields, kMaxSize);

    ASSERT_EQ(fields.size(), 2U);
    EXPECT_EQ(fields[0].name, ":authority");
    EXPECT_EQ(fields[0].value, "www.example.com");
    EXPECT_EQ(fields[1].name, "cache-control");
    EXPECT_EQ(fields[1].value, "no-cache");
}

TEST_F(QpackTest, RefusesEveryFormThatNeedsTheDynamicTable) {
    EXPECT_EQ(problemOf(bytesOf({0x01, 0x00})), Qpack::Error::Problem::DynamicTable);
    EXPECT_EQ(problemOf(bytesOf({0x00, 0x00, 0x80})), Qpack::Error::Problem::DynamicTable);
    EXPECT_EQ(problemOf(bytesOf({0x00, 0x00, 0x40, 0x80})), Qpack::Error::Problem::DynamicTable);
    EXPECT_EQ(problemOf(bytesOf({0x00, 0x00, 0x10})), Qpack::Error::Problem::DynamicTable);
    EXPECT_EQ(problemOf(bytesOf({0x00, 0x00, 0x00})), Qpack::Error::Problem::DynamicTable);
}

TEST_F(QpackTest, RefusesHuffmanStringsWithTheEndOfAStringOrPaddingOtherThanOnes) {
    EXPECT_EQ(problemOf(bytesOf({0x00, 0x00, 0x51, 0x81, 0x00})), Qpack::Error::Problem::Huffman);
    EXPECT_EQ(problemOf(bytesOf({0x00, 0x00, 0x51, 0x84, 0xFF, 0xFF, 0xFF, 0xFF})), Qpack::Error::Problem::Huffman);
    EXPECT_EQ(problemOf(bytesOf({0x00, 0x00, 0x51, 0x82, 0x1F, 0xFF})), Qpack::Error::Problem::Huffman);
}

TEST_F(QpackTest, RefusesIndicesPastTheStaticTableTruncatedStringsAndIntegersPastSixtyFourBits) {
    EXPECT_EQ(problemOf(bytesOf({0x00, 0x00, 0xFF, 0x24})), Qpack::Error::Problem::StaticIndex);
    EXPECT_EQ(problemOf(bytesOf({0x00, 0x00, 0x51, 0x05, 0x61})), Qpack::Error::Problem::Truncated);
    EXPECT_EQ(problemOf(bytesOf({0x00, 0x00, 0x51})), Qpack::Error::Problem::Truncated);
    EXPECT_EQ(problemOf(bytesOf({0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01})), Qpack::Error::Problem::Integer);
}

TEST_F(QpackTest, RefusesASectionLargerThanTheLimit) {
    std::vector<std::byte> section;
    const std::vector<Qpack::Field> fields{{"x-name", "value"}};
    Qpack::encode(section, fields);

    EXPECT_EQ(problemOf(section, 40), Qpack::Error::Problem::Size);
    std::vector<Qpack::Field> decoded;
    Qpack::decode(section, decoded, 43);
    EXPECT_EQ(decoded.size(), 1U);
}

} // namespace haylen::net
