#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <stdexcept>

#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Transform2D.hpp"

namespace haylen::math {

TEST(ColorTest, ParsesTiledNotations) {
    const auto opaque = Color::parse("#ff8000");
    ASSERT_TRUE(opaque.has_value());
    EXPECT_EQ(*opaque, Color::fromRgba8(255, 128, 0, 255));

    const auto translucent = Color::parse("#80ff0000");
    ASSERT_TRUE(translucent.has_value());
    EXPECT_EQ(*translucent, Color::fromRgba8(255, 0, 0, 128));

    EXPECT_EQ(Color::parse("00ff00"), Color::fromRgba8(0, 255, 0));
    EXPECT_FALSE(Color::parse("#12345").has_value());
    EXPECT_FALSE(Color::parse("#zzzzzz").has_value());
}

TEST(ColorTest, PackingAndHelpers) {
    EXPECT_EQ(Color::white().toRgba8(), 0xFFFFFFFFU);
    EXPECT_EQ(Color::black().toRgba8(), 0xFF000000U);
    EXPECT_EQ(Color::transparent().toRgba8(), 0x00000000U);
    EXPECT_EQ((Color{2.0F, -1.0F, 0.0F, 1.0F}).toRgba8(), 0xFF0000FFU);
    EXPECT_EQ((Color{1.0F, std::numeric_limits<float>::quiet_NaN(), 0.0F, 1.0F}).toRgba8(), 0xFF0000FFU);
    EXPECT_EQ(Color::fromHex(0x44112233U), Color::fromRgba8(0x11, 0x22, 0x33, 0x44));
    EXPECT_EQ(Color::white().withAlpha(0.5F).a, 0.5F);
    EXPECT_EQ((Color{1.0F, 0.5F, 0.2F, 0.5F}.getPremultiplied()), (Color{0.5F, 0.25F, 0.1F, 0.5F}));
    EXPECT_EQ(Color::white() * (Color{0.5F, 0.5F, 0.5F, 1.0F}), (Color{0.5F, 0.5F, 0.5F, 1.0F}));
    EXPECT_EQ(Color::lerp(Color::black(), Color::white(), 0.5F), (Color{0.5F, 0.5F, 0.5F, 1.0F}));
}

TEST(ColorTest, ConvertsEveryHueSector) {
    EXPECT_EQ(Color::fromHsv(0.0F, 1.0F, 1.0F), (Color{1.0F, 0.0F, 0.0F, 1.0F}));
    EXPECT_EQ(Color::fromHsv(Math::kTau / 3.0F, 1.0F, 1.0F).g, 1.0F);
    EXPECT_EQ(Color::fromHsv(Math::kTau * 2.0F / 3.0F, 1.0F, 1.0F).b, 1.0F);

    for (int sector = 0; sector < 6; ++sector) {
        const float hue = (static_cast<float>(sector) + 0.5F) * Math::kTau / 6.0F;
        const Color color = Color::fromHsv(hue, 1.0F, 1.0F, 0.25F);
        EXPECT_FLOAT_EQ(color.a, 0.25F);
        EXPECT_FLOAT_EQ(std::max({color.r, color.g, color.b}), 1.0F);
        EXPECT_NEAR(color.toHsv().hue, hue, 1e-5F) << sector;
    }
}

TEST(ColorTest, AHueThatIsNotFiniteGivesChannelsThatAreNotNumbers) {
    for (const float hue : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
        const Color color = Color::fromHsv(hue, 1.0F, 1.0F, 0.5F);
        EXPECT_TRUE(std::isnan(color.r) && std::isnan(color.g) && std::isnan(color.b));
        EXPECT_EQ(color.a, 0.5F);
    }
}

// The contrast rules of accessibility read luminance in linear light, and the text color of a background is the one of black and white with the higher contrast.
TEST(ColorTest, MeasuresLuminanceAndContrast) {
    EXPECT_FLOAT_EQ(Color::black().getLuminance(), 0.0F);
    EXPECT_FLOAT_EQ(Color::white().getLuminance(), 1.0F);
    EXPECT_NEAR(Color::fromHex(0xFF777777U).getLuminance(), 0.1845F, 0.001F);
    EXPECT_FLOAT_EQ(Color::contrast(Color::black(), Color::white()), 21.0F);
    EXPECT_FLOAT_EQ(Color::contrast(Color::white(), Color::black()), 21.0F);
    EXPECT_NEAR(Color::contrast(Color::fromHex(0xFF767676U), Color::white()), 4.54F, 0.01F);

    EXPECT_TRUE(Color::fromHex(0xFF1E2A44U).isDark());
    EXPECT_FALSE(Color::fromHex(0xFFF4EFE3U).isDark());
    EXPECT_FALSE(Color::fromHex(0xFFFFD54FU).isDark());
    EXPECT_EQ(Color::fromHex(0x801E2A44U).getContrastingColor(), Color::white().withAlpha(Color::fromHex(0x801E2A44U).a));
    EXPECT_EQ(Color::fromHex(0xFFFFD54FU).getContrastingColor(), Color::black());
}

// A color of light above 1 is finite, and a channel alone that is not, the alpha too, keeps the color from it.
TEST(ColorTest, TellsWhetherEveryChannelIsFinite) {
    EXPECT_TRUE((Color{4.0F, -1.0F, 0.0F, 1.0F}.isFinite()));
    for (float Color::* channel : {&Color::r, &Color::g, &Color::b, &Color::a}) {
        for (const float value : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
            Color color = Color::white();
            color.*channel = value;
            EXPECT_FALSE(color.isFinite());
        }
    }
}

TEST(Transform2DTest, ComposesAndInverts) {
    const Transform2D transform = Transform2D::compose(Vec2(10.0F, 20.0F), Math::kHalfPi, Vec2(2.0F, 2.0F));
    const Vec2 point = transform.apply(Vec2(1.0F, 0.0F));
    EXPECT_NEAR(point.x, 10.0F, 1e-5F);
    EXPECT_NEAR(point.y, 22.0F, 1e-5F);

    const Vec2 back = transform.getInverse().apply(point);
    EXPECT_NEAR(back.x, 1.0F, 1e-5F);
    EXPECT_NEAR(back.y, 0.0F, 1e-5F);

    const Transform2D combined = Transform2D::translation(Vec2(5.0F, 0.0F)) * Transform2D::scaling(Vec2(3.0F, 3.0F));
    EXPECT_EQ(combined.apply(Vec2(1.0F, 1.0F)), Vec2(8.0F, 3.0F));
    EXPECT_EQ(combined.applyVector(Vec2(1.0F, 1.0F)), Vec2(3.0F, 3.0F));
    EXPECT_EQ(combined.getTranslation(), Vec2(5.0F, 0.0F));
    EXPECT_FLOAT_EQ(combined.getDeterminant(), 9.0F);

    const Vec2 rotated = Transform2D::rotation(Math::kPi).apply(Vec2(1.0F, 0.0F));
    EXPECT_NEAR(rotated.x, -1.0F, 1e-6F);
    EXPECT_EQ(Transform2D::identity().apply(Vec2(4.0F, 5.0F)), Vec2(4.0F, 5.0F));
}

// A transform that squashes the plane has no inverse, and asking for one raises an error instead of a transform of zeros, while a tiny scale that keeps the shape and a very uneven one on either side of a turn still invert.
TEST(Transform2DTest, RefusesTheInverseOfASingularTransform) {
    const Transform2D singular = Transform2D::scaling(Vec2(0.0F, 1.0F));
    EXPECT_FALSE(singular.isInvertible());
    EXPECT_THROW(static_cast<void>(singular.getInverse()), std::invalid_argument);
    EXPECT_FALSE((Transform2D{1.0F, 2.0F, 2.0F, 4.0F, 0.0F, 0.0F}).isInvertible());

    const Transform2D tiny = Transform2D::compose({5.0F, 0.0F}, 0.4F, {1e-4F, 1e-4F});
    ASSERT_TRUE(tiny.isInvertible());
    EXPECT_NEAR(tiny.getInverse().apply(tiny.apply({3.0F, 4.0F})).y, 4.0F, 1e-2F);

    const Transform2D turn = Transform2D::rotation(0.4F);
    const Transform2D uneven = Transform2D::scaling({1e4F, 1e-3F});
    EXPECT_TRUE((turn * uneven).isInvertible());
    EXPECT_TRUE((uneven * turn).isInvertible());
}

TEST(Transform2DTest, SkewShearsTheVerticalAxis) {
    const Transform2D skewed = Transform2D::compose(Vec2{}, 0.0F, Vec2(1.0F, 1.0F), Vec2(Math::kPi / 4.0F, 0.0F));
    const Vec2 top = skewed.apply(Vec2(0.0F, 1.0F));
    EXPECT_NEAR(top.x, -std::sin(Math::kPi / 4.0F), 1e-5F);
}

} // namespace haylen::math
