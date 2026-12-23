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
        EXPECT_DOUBLE_EQ(Math::log(expected), std::log(expected)) << expected;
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

// The arccosine and the arctangent round to the nearest float of the exact value in every range where they change their method, and the axes and the infinities take the angles of the C library.
TEST(MathTest, GivesTheNearestFloatOfTheArccosineAndTheArctangent) {
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::acos(0.25F)), 0x3FA8B807U);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::acos(-0.7F)), 0x4016280AU);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::atan2(1.0F, 2.0F)), 0x3EED6338U);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::atan2(-3.0F, -0.5F)), 0xBFDE3372U);
    EXPECT_EQ(Math::acos(1.0F), 0.0F);
    EXPECT_TRUE(std::isnan(Math::acos(-1.5F)));
    for (int step = -1000; step <= 1000; ++step) {
        const float value = static_cast<float>(step) / 1000.0F;
        EXPECT_EQ(Math::acos(value), static_cast<float>(std::acos(static_cast<double>(value)))) << value;
    }

    for (int row = -40; row <= 40; ++row) {
        for (int column = -40; column <= 40; ++column) {
            const float y = static_cast<float>(row) * 0.37F;
            const float x = static_cast<float>(column) * 0.29F;
            EXPECT_EQ(Math::atan2(y, x), static_cast<float>(std::atan2(static_cast<double>(y), static_cast<double>(x)))) << y << " " << x;
        }
    }

    const float infinity = std::numeric_limits<float>::infinity();
    for (const float y : {0.0F, -0.0F, 1.0F, -1.0F, infinity, -infinity}) {
        for (const float x : {0.0F, -0.0F, 1.0F, -1.0F, infinity, -infinity}) {
            EXPECT_EQ(std::bit_cast<std::uint32_t>(Math::atan2(y, x)), std::bit_cast<std::uint32_t>(static_cast<float>(std::atan2(static_cast<double>(y), static_cast<double>(x))))) << y << " " << x;
        }
    }
}

TEST(MathTest, ExponentialReachesInfinityAndZeroAtTheEndsOfTheFloats) {
    EXPECT_EQ(Math::exp(100.0F), std::numeric_limits<float>::infinity());
    EXPECT_EQ(Math::exp(-200.0F), 0.0F);
    EXPECT_TRUE(std::isnan(Math::exp(std::numeric_limits<float>::quiet_NaN())));
}

// A base below 0 takes whole exponents alone, so its other powers are not a number, as in the C library.
TEST(MathTest, PowerRoundsToTheNearestFloatForEveryBase) {
    for (const float base : {-7.5F, -1.0F, 0.0F, 0.003F, 0.8F, 1.0F, 2.0F, 900.0F}) {
        for (const float exponent : {-3.0F, -0.5F, 0.0F, 0.25F, 0.8F, 2.0F, 5.0F}) {
            const auto expected = static_cast<float>(std::pow(static_cast<double>(base), static_cast<double>(exponent)));
            const float power = Math::pow(base, exponent);
            EXPECT_TRUE(power == expected || (std::isnan(power) && std::isnan(expected))) << base << " ^ " << exponent << " is " << power;
        }
    }
}

TEST(MathTest, DoubleFormsKeepThePrecisionOfADouble) {
    for (int step = -200; step <= 200; ++step) {
        const double value = 0.173 * step;
        EXPECT_NEAR(Math::sin(value), std::sin(value), 4e-16) << value;
        EXPECT_NEAR(Math::cos(value), std::cos(value), 4e-16) << value;
        EXPECT_NEAR(Math::atan2(value, 3.7), std::atan2(value, 3.7), 4e-16) << value;
    }
}

TEST(MathTest, ScalarHelpers) {
    EXPECT_FLOAT_EQ(Math::lerp(0.0F, 10.0F, 0.25F), 2.5F);
    EXPECT_FLOAT_EQ(Math::inverseLerp(0.0F, 10.0F, 2.5F), 0.25F);
    EXPECT_FLOAT_EQ(Math::inverseLerp(5.0F, 5.0F, 7.0F), 0.0F);
    EXPECT_FLOAT_EQ(Math::remap(5.0F, 0.0F, 10.0F, 100.0F, 200.0F), 150.0F);
    EXPECT_FLOAT_EQ(Math::saturate(2.0F), 1.0F);
    EXPECT_FLOAT_EQ(Math::smoothstep(0.0F, 1.0F, 0.5F), 0.5F);
    EXPECT_FLOAT_EQ(Math::smoothstep(2.0F, 2.0F, 1.0F), 0.0F);
    EXPECT_FLOAT_EQ(Math::smoothstep(2.0F, 2.0F, 2.0F), 1.0F);
    EXPECT_FLOAT_EQ(Math::moveToward(0.0F, 10.0F, 3.0F), 3.0F);
    EXPECT_FLOAT_EQ(Math::moveToward(10.0F, 0.0F, 3.0F), 7.0F);
    EXPECT_FLOAT_EQ(Math::moveToward(1.0F, 2.0F, 5.0F), 2.0F);
    EXPECT_FLOAT_EQ(Math::sign(-3.0F), -1.0F);
    EXPECT_FLOAT_EQ(Math::sign(0.0F), 0.0F);
    EXPECT_FLOAT_EQ(Math::sign(2.0F), 1.0F);
    EXPECT_FLOAT_EQ(Math::degrees(Math::radians(90.0F)), 90.0F);
    EXPECT_TRUE(Math::approximately(1.0F, 1.0F + 1e-7F));
    EXPECT_FALSE(Math::approximately(1.0F, 1.1F));
    EXPECT_NEAR(Math::wrapAngle(Math::kPi * 3.0F), -Math::kPi, 1e-5F);
    EXPECT_NEAR(Math::wrapAngle(-Math::kPi * 0.5F), -Math::kPi * 0.5F, 1e-5F);
    EXPECT_NEAR(Math::dampFactor(10.0F, 0.1F), 1.0F - std::exp(-1.0F), 1e-6F);
}

} // namespace haylen::math
