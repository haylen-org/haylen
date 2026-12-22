#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/MessagePack.hpp"
#include "haylen/core/MessagePackReader.hpp"
#include "haylen/core/MessagePackTimestamp.hpp"
#include "haylen/core/MessagePackWriter.hpp"

namespace haylen::core {

class MessagePackReaderTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<std::byte> bytesOf(std::initializer_list<int> values) {
        std::vector<std::byte> bytes;
        for (const int value : values) {
            bytes.push_back(static_cast<std::byte>(value));
        }

        return bytes;
    }

    [[nodiscard]] static std::vector<std::byte> copyOf(const MessagePackWriter& writer) {
        const std::span<const std::byte> bytes = writer.getBytes();
        return {bytes.begin(), bytes.end()};
    }

    [[nodiscard]] static std::string textOf(std::span<const std::byte> bytes) {
        return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    }

    [[nodiscard]] static std::string refusal(const std::vector<std::byte>& bytes) {
        try {
            MessagePackReader reader(bytes);
            static_cast<void>(reader.read());
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }
};

// Each value takes its shortest form: fixed integers, maps, arrays and texts in their first byte, and the smallest width that holds a number or a length.
TEST_F(MessagePackReaderTest, WritesEveryValueInItsShortestForm) {
    MessagePackWriter writer;
    writer.writeInteger(7);
    writer.writeInteger(-32);
    writer.writeInteger(-33);
    writer.writeInteger(200);
    writer.writeInteger(-40000);
    writer.writeUnsignedInteger(std::numeric_limits<std::uint64_t>::max());
    EXPECT_EQ(copyOf(writer), bytesOf({0x07, 0xE0, 0xD0, 0xDF, 0xCC, 0xC8, 0xD2, 0xFF, 0xFF, 0x63, 0xC0, 0xCF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}));

    writer.clear();
    writer.writeMap(1);
    writer.writeText("o");
    writer.writeArray(16);
    EXPECT_EQ(copyOf(writer), bytesOf({0x81, 0xA1, 'o', 0xDC, 0x00, 0x10}));

    writer.clear();
    writer.writeText(std::string(32, 'a'));
    EXPECT_EQ(copyOf(writer).size(), 34U);
    EXPECT_EQ(copyOf(writer)[0], std::byte{0xD9});

    writer.clear();
    const std::vector<std::byte> four = bytesOf({1, 2, 3, 4});
    writer.writeExtension(-1, four);
    writer.writeExtension(9, std::span(four).first(3));
    EXPECT_EQ(copyOf(writer), bytesOf({0xD6, 0xFF, 1, 2, 3, 4, 0xC7, 0x03, 0x09, 1, 2, 3}));
}

TEST_F(MessagePackReaderTest, ReadsBackWhatTheWriterWrites) {
    MessagePackWriter writer;
    writer.writeArray(9);
    writer.writeNil();
    writer.writeBoolean(true);
    writer.writeInteger(std::numeric_limits<std::int64_t>::min());
    writer.writeUnsignedInteger(std::numeric_limits<std::uint64_t>::max());
    writer.writeDouble(1.25);
    writer.writeText("stone");
    writer.writeBinary(bytesOf({0, 255}));
    writer.writeExtension(42, bytesOf({7}));
    writer.writeMap(0);
    const std::vector<std::byte> message = copyOf(writer);
    MessagePack::validate(message);

    MessagePackReader reader(message);
    EXPECT_EQ(reader.read().count, 9U);
    EXPECT_EQ(reader.read().kind, MessagePackReader::Kind::Nil);
    EXPECT_TRUE(reader.read().boolean);
    EXPECT_EQ(reader.read().integer, std::numeric_limits<std::int64_t>::min());

    const MessagePackReader::Value large = reader.read();
    EXPECT_EQ(large.kind, MessagePackReader::Kind::UnsignedInteger);
    EXPECT_EQ(large.unsignedInteger, std::numeric_limits<std::uint64_t>::max());
    EXPECT_EQ(reader.read().number, 1.25);
    EXPECT_EQ(textOf(reader.read().bytes), "stone");
    EXPECT_EQ(reader.read().bytes.size(), 2U);

    const MessagePackReader::Value extension = reader.read();
    EXPECT_EQ(extension.kind, MessagePackReader::Kind::Extension);
    EXPECT_EQ(extension.extension, 42);
    EXPECT_EQ(textOf(extension.bytes), "\x07");

    const MessagePackReader::Value map = reader.read();
    EXPECT_EQ(map.kind, MessagePackReader::Kind::Map);
    EXPECT_EQ(map.count, 0U);
    EXPECT_TRUE(reader.isAtEnd());
}

// A timestamp takes the shortest of its three forms: 4 bytes for whole seconds that fit 32 bits, 8 bytes for seconds that fit 34 bits with nanoseconds, and 12 bytes for an instant before 1970 or beyond them.
TEST_F(MessagePackReaderTest, ReadsAndWritesTimestampsInTheirThreeForms) {
    const std::vector<MessagePackTimestamp> instants{MessagePackTimestamp(1700000000), MessagePackTimestamp(1700000000, 500000000), MessagePackTimestamp(-1, 999999999), MessagePackTimestamp(std::int64_t{1} << 34)};
    MessagePackWriter writer;
    for (const MessagePackTimestamp& instant : instants) {
        writer.writeTimestamp(instant);
    }

    const std::vector<std::byte> message = copyOf(writer);
    EXPECT_EQ(std::vector<std::byte>(message.begin(), message.begin() + 6), bytesOf({0xD6, 0xFF, 0x65, 0x53, 0xF1, 0x00}));
    EXPECT_EQ(std::vector<std::byte>(message.begin() + 6, message.begin() + 16), bytesOf({0xD7, 0xFF, 0x77, 0x35, 0x94, 0x00, 0x65, 0x53, 0xF1, 0x00}));
    EXPECT_EQ(std::vector<std::byte>(message.begin() + 16, message.begin() + 31), bytesOf({0xC7, 0x0C, 0xFF, 0x3B, 0x9A, 0xC9, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}));
    EXPECT_EQ(message.size(), 46U);

    MessagePackReader reader(message);
    for (const MessagePackTimestamp& instant : instants) {
        const MessagePackReader::Value value = reader.read();
        EXPECT_EQ(value.kind, MessagePackReader::Kind::Timestamp);
        EXPECT_EQ(value.extension, MessagePackTimestamp::kType);
        EXPECT_EQ(value.timestamp, instant);
    }

    EXPECT_TRUE(reader.isAtEnd());
    EXPECT_LT(MessagePackTimestamp(-1, 999999999), MessagePackTimestamp(0));
}

// The specification refuses a timestamp of another size than its forms and one with more nanoseconds than a second holds.
TEST_F(MessagePackReaderTest, RefusesTimestampsOutsideTheirForms) {
    EXPECT_EQ(refusal(bytesOf({0xD5, 0xFF, 0x00, 0x01})), "The bytes are not valid MessagePack: a timestamp of 2 bytes is none of its forms of 4, 8 and 12 bytes.");
    EXPECT_EQ(refusal(bytesOf({0xD7, 0xFF, 0xFF, 0xFF, 0xFF, 0xFC, 0x00, 0x00, 0x00, 0x00})), "The bytes are not valid MessagePack: a timestamp holds 1073741823 nanoseconds, above 999999999.");
    EXPECT_THROW(MessagePackTimestamp(0, 1000000000), std::invalid_argument);
}

// A read checks the bytes it needs before it takes them, so a count that the message cannot hold fails before a decoder reserves room for it.
TEST_F(MessagePackReaderTest, RefusesValuesThatTheirBytesCannotHold) {
    EXPECT_EQ(refusal({}), "The bytes are not valid MessagePack: it ends before its last value.");
    EXPECT_EQ(refusal(bytesOf({0xCD, 0x01})), "The bytes are not valid MessagePack: a value runs past its end.");
    EXPECT_EQ(refusal(bytesOf({0xDA, 0x01})), "The bytes are not valid MessagePack: it ends inside a length.");
    EXPECT_EQ(refusal(bytesOf({0xDE, 0x00, 0x01, 0x01})), "The bytes are not valid MessagePack: a container claims more items than its bytes hold.");
    EXPECT_EQ(refusal(bytesOf({0xC7, 0x02, 0x01, 0x00})), "The bytes are not valid MessagePack: a value runs past its end.");
}

} // namespace haylen::core
