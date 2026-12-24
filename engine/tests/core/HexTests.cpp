#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/core/Hex.hpp"

namespace haylen::core {

TEST(HexTest, WritesAndReadsTwoDigitsForEachByte) {
    const std::vector<std::uint8_t> bytes{0x00, 0x0F, 0xA5, 0xFF};
    EXPECT_EQ(Hex::encode(bytes), "000fa5ff");
    EXPECT_EQ(Hex::decode("000fa5ff"), bytes);
    EXPECT_EQ(Hex::decode("000FA5fF"), bytes);
    EXPECT_EQ(Hex::decode(""), std::vector<std::uint8_t>{});

    for (const char* text : {"000", "0g", "+1", " 1", "0x"}) {
        EXPECT_EQ(Hex::decode(text), std::nullopt) << text;
    }
}

} // namespace haylen::core
