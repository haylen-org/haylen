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
            (void)reader.read();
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

// A read checks the bytes it needs before it takes them, so a count that the message cannot hold fails before a decoder reserves room for it.
TEST_F(MessagePackReaderTest, RefusesValuesThatTheirBytesCannotHold) {
    EXPECT_EQ(refusal({}), "The bytes are not valid MessagePack: it ends before its last value.");
    EXPECT_EQ(refusal(bytesOf({0xCD, 0x01})), "The bytes are not valid MessagePack: a value runs past its end.");
    EXPECT_EQ(refusal(bytesOf({0xDA, 0x01})), "The bytes are not valid MessagePack: it ends inside a length.");
    EXPECT_EQ(refusal(bytesOf({0xDE, 0x00, 0x01, 0x01})), "The bytes are not valid MessagePack: a container claims more items than its bytes hold.");
    EXPECT_EQ(refusal(bytesOf({0xC7, 0x02, 0x01, 0x00})), "The bytes are not valid MessagePack: a value runs past its end.");
}

} // namespace haylen::core
