#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/core/Base64.hpp"

namespace haylen::core {

TEST(Base64Test, DecodesPaddedAndUnpaddedText) {
    EXPECT_EQ(Base64::decode("UE9SVA=="), (std::vector<std::uint8_t>{'P', 'O', 'R', 'T'}));
    EXPECT_EQ(Base64::decode("UE9SVA"), (std::vector<std::uint8_t>{'P', 'O', 'R', 'T'}));
    EXPECT_EQ(Base64::decode("UE9S\n VEU="), (std::vector<std::uint8_t>{'P', 'O', 'R', 'T', 'E'}));
    EXPECT_EQ(Base64::decode(""), std::vector<std::uint8_t>{});
}

// A last group of one character holds less than a byte, and padding only ends the text and fills its last group, so neither hides a truncated or joined text.
TEST(Base64Test, RefusesTextThatIsNotBase64) {
    EXPECT_EQ(Base64::decode("A"), std::nullopt);
    EXPECT_EQ(Base64::decode("UE9SVAA=B"), std::nullopt);
    EXPECT_EQ(Base64::decode("UE==VA=="), std::nullopt);
    EXPECT_EQ(Base64::decode("UE9SVA="), std::nullopt);
    EXPECT_EQ(Base64::decode("UE9S===="), std::nullopt);
    EXPECT_EQ(Base64::decode("UE9S@A=="), std::nullopt);
}

TEST(Base64Test, EncodesBytesWithThePaddingOfTheirLastGroup) {
    const std::vector<std::uint8_t> port{'P', 'O', 'R', 'T'};
    const std::vector<std::uint8_t> porte{'P', 'O', 'R', 'T', 'E'};
    const std::vector<std::uint8_t> every{0x00, 0xFF, 0x10, 0xFB};
    EXPECT_EQ(Base64::encode(port), "UE9SVA==");
    EXPECT_EQ(Base64::encode(porte), "UE9SVEU=");
    EXPECT_EQ(Base64::encode(std::vector<std::uint8_t>{'P', 'O', 'R'}), "UE9S");
    EXPECT_EQ(Base64::encode({}), "");
    EXPECT_EQ(Base64::decode(Base64::encode(every)), every);
}

TEST(Base64Test, WritesTextForAddressesWithoutPadding) {
    const std::vector<std::uint8_t> bytes{0xFB, 0xFF, 0xFE, 0xFF};
    EXPECT_EQ(Base64::encode(bytes, Base64::Alphabet::Url), "-__-_w");
    EXPECT_EQ(Base64::decode("-__-_w", Base64::Alphabet::Url), bytes);
    EXPECT_EQ(Base64::decode("-__-_w"), std::nullopt);
    EXPECT_EQ(Base64::decode("+//+/w==", Base64::Alphabet::Url), std::nullopt);
}

} // namespace haylen::core
