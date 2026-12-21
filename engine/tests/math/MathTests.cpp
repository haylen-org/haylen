#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

#include "haylen/math/Math.hpp"

namespace haylen::math {

// The sine, cosine and exponential of the engine round to the nearest float of the exact value, the same bits on every platform.
TEST(MathTest, GivesTheNearestFloatOfTheSineCosineAndExponential) {
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::sin(1.0F)), 0x3F576AA4U);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::cos(1.0F)), 0x3F0A5140U);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::sin(100.0F)), 0xBF01A12EU);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::exp(1.0F)), 0x402DF854U);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::exp(-3.5F)), 0x3CF76081U);
    EXPECT_EQ(Math::sin(0.0F), 0.0F);
    EXPECT_EQ(Math::cos(0.0F), 1.0F);
    EXPECT_EQ(Math::exp(0.0F), 1.0F);
}

// Across many turns either way, the functions stay within a float rounding of the values of the C library.
TEST(MathTest, FollowsTheCLibraryAcrossManyTurns) {
    for (int step = -4000; step <= 4000; ++step) {
        const float angle = static_cast<float>(step) * 0.0137F;
        EXPECT_NEAR(Math::sin(angle), static_cast<float>(std::sin(static_cast<double>(angle))), 1e-7F) << angle;
        EXPECT_NEAR(Math::cos(angle), static_cast<float>(std::cos(static_cast<double>(angle))), 1e-7F) << angle;
    }
    for (int step = -800; step <= 800; ++step) {
        const float power = static_cast<float>(step) * 0.1F;
        const double expected = std::exp(static_cast<double>(power));
        EXPECT_NEAR(Math::exp(power) / expected, 1.0, 1e-7) << power;
    }
}

// The arcsine rounds to the nearest float of the exact value on both sides of half, where it changes its method, and refuses values beyond 1.
TEST(MathTest, GivesTheNearestFloatOfTheArcsine) {
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::asin(0.25F)), 0x3E815F4EU);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::asin(0.5F)), 0x3F060A92U);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::asin(-0.7F)), 0xBF468073U);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::asin(1.0F)), 0x3FC90FDBU);
    EXPECT_EQ(Math::asin(0.0F), 0.0F);
    EXPECT_TRUE(std::isnan(Math::asin(1.5F)));
    for (int step = -1000; step <= 1000; ++step) {
        const float value = static_cast<float>(step) / 1000.0F;
        EXPECT_EQ(Math::asin(value), static_cast<float>(std::asin(static_cast<double>(value)))) << value;
    }
}

TEST(MathTest, ExponentialReachesInfinityAndZeroAtTheEndsOfTheFloats) {
    EXPECT_EQ(Math::exp(100.0F), std::numeric_limits<float>::infinity());
    EXPECT_EQ(Math::exp(-200.0F), 0.0F);
    EXPECT_TRUE(std::isnan(Math::exp(std::numeric_limits<float>::quiet_NaN())));
}

} // namespace haylen::math
