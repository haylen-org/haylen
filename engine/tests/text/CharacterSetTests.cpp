#include <gtest/gtest.h>

#include <stdexcept>

#include "text/CharacterSet.hpp"

namespace haylen::text {

// A set holds its single characters and its ranges of any script, and a dash that stands in no range is a character of the set.
TEST(CharacterSetTest, HoldsCharactersAndRanges) {
    const CharacterSet set("0-9a-c_\xD0\xB0-\xD1\x8F-");
    for (const char32_t held : {U'0', U'5', U'9', U'b', U'_', U'\U00000434', U'-'}) {
        EXPECT_TRUE(set.contains(held)) << static_cast<unsigned>(held);
    }

    for (const char32_t left : {U'd', U'A', U' ', U'\U00000414'}) {
        EXPECT_FALSE(set.contains(left)) << static_cast<unsigned>(left);
    }

    EXPECT_TRUE(CharacterSet("-+").contains(U'-'));
    EXPECT_FALSE(CharacterSet().contains(U'a'));
    EXPECT_THROW(CharacterSet("z-a"), std::invalid_argument);
}

} // namespace haylen::text
