#include <gtest/gtest.h>

#include <cstdint>

#include "haylen/core/Fnv1a.hpp"

namespace haylen::core {

// The known values of FNV-1a over text, which the published tables of the hash give, a hash that goes on from an earlier value and the step of a whole number.
TEST(Fnv1aTest, GivesTheKnownValuesOfTheHash) {
    static_assert(Fnv1a<std::uint64_t>().getValue() == 0xcbf29ce484222325ULL);
    Fnv1a<std::uint64_t> wide;
    wide.mix("a");
    EXPECT_EQ(wide.getValue(), 0xaf63dc4c8601ec8cULL);
    wide.mix("bc");
    EXPECT_EQ(wide.getValue(), 0xe71fa2190541574bULL);

    Fnv1a<std::uint64_t> resumed(0xaf63dc4c8601ec8cULL);
    resumed.mix("bc");
    EXPECT_EQ(resumed.getValue(), wide.getValue());

    Fnv1a<std::uint32_t> narrow;
    narrow.mix("foobar");
    EXPECT_EQ(narrow.getValue(), 0xbf9cf968U);

    Fnv1a<std::uint64_t> number;
    number.mix(std::uint64_t{0x61});
    EXPECT_EQ(number.getValue(), 0xaf63dc4c8601ec8cULL);
}

} // namespace haylen::core
