#include <gtest/gtest.h>

#include <cstddef>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/MessagePack.hpp"
#include "haylen/core/MessagePackTimestamp.hpp"

namespace haylen::core {

class MessagePackTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<std::byte> bytesOf(std::initializer_list<int> values) {
        std::vector<std::byte> bytes;
        for (const int value : values) {
            bytes.push_back(static_cast<std::byte>(value));
        }

        return bytes;
    }

    [[nodiscard]] static std::string refusal(const std::vector<std::byte>& bytes) {
        try {
            static_cast<void>(MessagePack::decode(bytes));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }
};

TEST_F(MessagePackTest, RoundTripsEveryKindOfValue) {
    const Json value = {{"o", 30}, {"negative", -5}, {"small", -33}, {"wide", 4294967296LL}, {"float", 1.5}, {"text", "héllo"}, {"list", {1, nullptr, true, false}}, {"nested", {{"a", {{"b", Json::array()}}}}}, {"raw", Json::binary({0, 255, 7})}};
    const std::vector<std::byte> encoded = MessagePack::encode(value);
    EXPECT_EQ(MessagePack::decode(encoded), value);

    // Known encodings: a positive and a negative fixed integer, a fixed map with a fixed string key and an unsigned 16-bit integer.
    EXPECT_EQ(MessagePack::decode(bytesOf({0x07})), 7);
    EXPECT_EQ(MessagePack::decode(bytesOf({0xFF})), -1);
    EXPECT_EQ(MessagePack::decode(bytesOf({0x81, 0xA1, 'o', 0xCD, 0x01, 0x00})), (Json{{"o", 256}}));
    EXPECT_EQ(MessagePack::encode(Json(7)), bytesOf({0x07}));
}

// An extension becomes a binary value whose subtype is the byte of its type, so a type below zero, such as the timestamp of type -1, keeps its byte and encodes back to the same bytes.
TEST_F(MessagePackTest, CarriesExtensionsAsBinaryValuesOfTheirType) {
    const std::vector<std::byte> fixed = bytesOf({0xD4, 0x05, 0x2A});
    const Json decoded = MessagePack::decode(fixed);
    ASSERT_TRUE(decoded.is_binary());
    EXPECT_EQ(decoded.get_binary().subtype(), 5U);
    EXPECT_EQ(MessagePack::encode(decoded), fixed);

    const std::vector<std::byte> timestamp = bytesOf({0xD6, 0xFF, 0x00, 0x00, 0x00, 0x01});
    EXPECT_EQ(MessagePack::decode(timestamp).get_binary().subtype(), 0xFFU);
    EXPECT_EQ(MessagePack::encode(MessagePack::decode(timestamp)), timestamp);
    EXPECT_EQ(MessagePackTimestamp::fromJson(MessagePack::decode(timestamp)), MessagePackTimestamp(1));
    EXPECT_EQ(MessagePack::encode(MessagePackTimestamp(1).toJson()), timestamp);
    EXPECT_FALSE(MessagePackTimestamp::fromJson(decoded).has_value());
}

TEST_F(MessagePackTest, RefusesBrokenAndHostileMessages) {
    EXPECT_EQ(refusal({}), "The bytes are not valid MessagePack: it ends before its last value.");
    EXPECT_EQ(refusal(bytesOf({0x07, 0x07})), "The bytes are not valid MessagePack: bytes follow its value.");
    EXPECT_EQ(refusal(bytesOf({0x92, 0x01})), "The bytes are not valid MessagePack: a container claims more items than its bytes hold.");
    EXPECT_EQ(refusal(bytesOf({0xA5, 'a'})), "The bytes are not valid MessagePack: a value runs past its end.");
    EXPECT_EQ(refusal(bytesOf({0xD4, 0x01})), "The bytes are not valid MessagePack: a value runs past its end.");
    EXPECT_EQ(refusal(bytesOf({0xC1})), "The bytes are not valid MessagePack: it holds the byte 0xc1, which no value uses.");
    EXPECT_EQ(refusal(bytesOf({0xDD, 0xFF, 0xFF, 0xFF, 0xFF, 0x01})), "The bytes are not valid MessagePack: a container claims more items than its bytes hold.");
    EXPECT_EQ(refusal(bytesOf({0x81, 0x01, 0x02})).find("The bytes are not valid MessagePack: "), 0U) << "Keys that are not strings have no JSON form.";

    // A million nested arrays never reach the recursion of the decoder.
    std::vector<std::byte> deep(1000000, std::byte{0x91});
    deep.push_back(std::byte{0x00});
    EXPECT_EQ(refusal(deep), "The bytes are not valid MessagePack: it nests deeper than 128 levels.");

    Json nested = Json::array();
    for (int level = 0; level < 200; ++level) {
        nested = Json::array({nested});
    }

    EXPECT_THROW(static_cast<void>(MessagePack::encode(nested)), std::invalid_argument);

    // Both ways count only containers as levels, so 128 nested arrays round-trip and a 129th one fails both ways, even when it is empty.
    Json deepest = Json::array({0});
    for (int level = 1; level < 128; ++level) {
        deepest = Json::array({deepest});
    }

    EXPECT_EQ(MessagePack::decode(MessagePack::encode(deepest)), deepest);
    EXPECT_THROW(static_cast<void>(MessagePack::encode(Json::array({deepest}))), std::invalid_argument);

    std::vector<std::byte> empty(128, std::byte{0x91});
    empty.push_back(std::byte{0x90});
    EXPECT_EQ(refusal(empty), "The bytes are not valid MessagePack: it nests deeper than 128 levels.");
}

} // namespace haylen::core
