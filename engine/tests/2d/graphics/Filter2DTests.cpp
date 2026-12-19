#include <gtest/gtest.h>

#include <array>
#include <initializer_list>
#include <numbers>
#include <span>
#include <stdexcept>
#include <string>

#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics2d {

class Filter2DTest : public ::testing::Test {
  protected:
    static constexpr float kTolerance = 1.0e-4F;

    // Returns the message of what folding the functions throws, or an empty message when it throws nothing.
    [[nodiscard]] static std::string getProblem(std::initializer_list<Filter2D::Function> functions) {
        try {
            (void)Filter2D::fold(std::span<const Filter2D::Function>(functions.begin(), functions.size()));
            return {};
        } catch (const std::invalid_argument& error) {
            return error.what();
        }
    }

    static void expectColor(math::Color actual, math::Color expected) {
        EXPECT_NEAR(actual.r, expected.r, kTolerance);
        EXPECT_NEAR(actual.g, expected.g, kTolerance);
        EXPECT_NEAR(actual.b, expected.b, kTolerance);
        EXPECT_NEAR(actual.a, expected.a, kTolerance);
    }
};

// The color functions fold into one matrix in their order, so a brightness before a grayscale grays the brightened color.
TEST_F(Filter2DTest, FoldsColorFunctionsIntoOneMatrixInTheirOrder) {
    const math::Color orange(1.0F, 0.5F, 0.0F, 1.0F);
    const Filter2D bright = Filter2D::fold(std::array{Filter2D::Function{.kind = Filter2D::Kind::Brightness, .amount = 0.5F}});
    expectColor(bright.colors.apply(orange), {0.5F, 0.25F, 0.0F, 1.0F});

    const Filter2D gray = Filter2D::fold(std::array{Filter2D::Function{.kind = Filter2D::Kind::Brightness, .amount = 0.5F}, Filter2D::Function{.kind = Filter2D::Kind::Grayscale, .amount = 1.0F}});
    const math::Color grayed = gray.colors.apply(orange);
    const float luminance = 0.2126F * 0.5F + 0.7152F * 0.25F;
    expectColor(grayed, {luminance, luminance, luminance, 1.0F});

    const Filter2D inverted = Filter2D::fold(std::array{Filter2D::Function{.kind = Filter2D::Kind::Invert, .amount = 1.0F}});
    expectColor(inverted.colors.apply(orange), {0.0F, 0.5F, 1.0F, 1.0F});

    const Filter2D flat = Filter2D::fold(std::array{Filter2D::Function{.kind = Filter2D::Kind::Contrast, .amount = 0.0F}});
    expectColor(flat.colors.apply(orange), {0.5F, 0.5F, 0.5F, 1.0F});

    // A whole turn of the hue and a saturation of 1 keep every color.
    const Filter2D turned = Filter2D::fold(std::array{Filter2D::Function{.kind = Filter2D::Kind::HueRotate, .amount = 2.0F * std::numbers::pi_v<float>}, Filter2D::Function{.kind = Filter2D::Kind::Saturate, .amount = 1.0F}});
    expectColor(turned.colors.apply(orange), orange);
    EXPECT_TRUE(Filter2D::fold(std::array{Filter2D::Function{.kind = Filter2D::Kind::Sepia, .amount = 0.0F}}).isEmpty());
}

TEST_F(Filter2DTest, AppliesAColorMatrixToStraightColors) {
    Filter2D::Function swap{.kind = Filter2D::Kind::ColorMatrix};
    swap.matrix.values = {0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.5F, 0.0F};
    const Filter2D filter = Filter2D::fold(std::array{swap});
    expectColor(filter.colors.apply({1.0F, 0.5F, 0.0F, 1.0F}), {0.0F, 0.5F, 1.0F, 0.5F});
}

// Blurs add up as one blur whose radius is the root of the sum of their squares, and the drop shadow stays apart from the colors.
TEST_F(Filter2DTest, CombinesBlursAndKeepsTheDropShadowApart) {
    Filter2D::Function shadow{.kind = Filter2D::Kind::DropShadow};
    shadow.shadow = {.offset = {0.0F, 4.0F}, .blur = 8.0F, .color = math::Color(0.0F, 0.0F, 0.0F, 0.5F)};
    const Filter2D filter = Filter2D::fold(std::array{Filter2D::Function{.kind = Filter2D::Kind::Blur, .amount = 3.0F}, shadow, Filter2D::Function{.kind = Filter2D::Kind::Blur, .amount = 4.0F}});
    EXPECT_NEAR(filter.blur, 5.0F, kTolerance);
    EXPECT_TRUE(filter.colors.isIdentity());
    ASSERT_TRUE(filter.dropShadow.has_value());
    EXPECT_EQ(*filter.dropShadow, shadow.shadow);
    EXPECT_FALSE(filter.isEmpty());
}

TEST_F(Filter2DTest, NamesEveryFunction) {
    for (const auto& [name, kind] : core::EnumNames<Filter2D::Kind>::kNames) {
        EXPECT_EQ(core::EnumNames<Filter2D::Kind>::fromName(name), kind);
        EXPECT_EQ(core::EnumNames<Filter2D::Kind>::name(kind), name);
    }

    EXPECT_FALSE(core::EnumNames<Filter2D::Kind>::fromName("glow"));
}

TEST_F(Filter2DTest, RejectsAmountsItCannotDraw) {
    Filter2D::Function shadow{.kind = Filter2D::Kind::DropShadow};
    Filter2D::Function blurred{.kind = Filter2D::Kind::DropShadow};
    blurred.shadow.blur = -1.0F;
    EXPECT_EQ(getProblem({{.kind = Filter2D::Kind::Brightness, .amount = -1.0F}}), "The filter function \"brightness\" needs an amount of zero or more.");
    EXPECT_EQ(getProblem({{.kind = Filter2D::Kind::Grayscale, .amount = 2.0F}}), "The filter function \"grayscale\" needs an amount of zero or more, up to 1.");
    EXPECT_EQ(getProblem({blurred}), "A drop shadow needs a finite offset and a blur of zero or more.");
    EXPECT_EQ(getProblem({shadow, shadow}), "A filter takes one drop shadow. Draw the group inside another group to give it a second one.");
    EXPECT_EQ(getProblem({{.kind = Filter2D::Kind::HueRotate, .amount = -1.0F}}), "");
}

} // namespace haylen::graphics2d
