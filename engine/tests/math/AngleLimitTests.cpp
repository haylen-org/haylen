#include <gtest/gtest.h>

#include <limits>
#include <string_view>

#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::math {

// The four digits that people write round up past the exact angle, which the code behind a check takes instead.
TEST(AngleLimitTest, TakesATurnAsPeopleWriteItAndHandsOutTheExactOne) {
    struct Case {
        std::string_view name;
        AngleLimit limit;
        float written = 0.0F;
        float exact = 0.0F;
        float past = 0.0F;
    };

    for (const Case& entry : {
             Case{.name = "quarter", .limit = AngleLimit::quarterTurn(), .written = 1.5708F, .exact = Math::kHalfPi, .past = 1.5709F},
             Case{.name = "half", .limit = AngleLimit::halfTurn(), .written = 3.1416F, .exact = Math::kPi, .past = 3.1417F},
             Case{.name = "full", .limit = AngleLimit::fullTurn(), .written = 6.2832F, .exact = Math::kTau, .past = 6.2833F},
         }) {
        EXPECT_TRUE(entry.limit.holds(entry.exact) && entry.limit.holds(entry.written) && entry.limit.holds(0.0F)) << entry.name;
        EXPECT_FALSE(entry.limit.holds(entry.past) || entry.limit.holds(-0.1F) || entry.limit.holds(std::numeric_limits<float>::quiet_NaN())) << entry.name;
        EXPECT_TRUE(entry.limit.holdsEitherWay(-entry.written)) << entry.name;
        EXPECT_FALSE(entry.limit.holdsEitherWay(-entry.past)) << entry.name;
        EXPECT_EQ(entry.limit.toExact(entry.written), entry.exact) << entry.name;
        EXPECT_EQ(entry.limit.toExact(-entry.written), -entry.exact) << entry.name;
        EXPECT_EQ(entry.limit.toExact(1.25F), 1.25F) << entry.name;
    }
}

} // namespace haylen::math
