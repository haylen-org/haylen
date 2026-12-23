#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <vector>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/ui/motion/Interpolation.hpp"
#include "haylen/ui/motion/Transition.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"

namespace haylen::ui {

class InterpolationTest : public ::testing::Test {
  protected:
    using Part = ResolvedStyle::Part;
    using Property = Transition::Property;

    static constexpr float kTolerance = 0.002F;

    // The look of a property at a share of the way between two parts, as a motion shows it.
    [[nodiscard]] static Part lerp(Part from, Part to, float share, Property property) {
        Interpolation::align(from, to, property);
        std::vector<float> first;
        std::vector<float> second;
        Interpolation::gather(from, to, property, first);
        Interpolation::gather(to, from, property, second);
        EXPECT_EQ(first.size(), second.size());

        std::vector<float> mixed(first.size());
        for (std::size_t index = 0; index < mixed.size(); ++index) {
            mixed[index] = first[index] + (second[index] - first[index]) * share;
        }

        Part out = to;
        Interpolation::scatter(mixed, from, to, share >= 0.5F, property, out);
        return out;
    }

    static void expectColor(math::Color actual, math::Color expected) {
        EXPECT_NEAR(actual.r, expected.r, kTolerance);
        EXPECT_NEAR(actual.g, expected.g, kTolerance);
        EXPECT_NEAR(actual.b, expected.b, kTolerance);
        EXPECT_NEAR(actual.a, expected.a, kTolerance);
    }
};

// A color that fades out keeps its hue, since the blend premultiplies the alpha, and the ends of a blend are its colors.
TEST_F(InterpolationTest, BlendsColorsInOklabWithPremultipliedAlpha) {
    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    expectColor(Interpolation::lerpColor(red, math::Color::transparent(), 0.5F), {1.0F, 0.0F, 0.0F, 0.5F});
    expectColor(Interpolation::lerpColor(red, math::Color::white(), 0.0F), red);
    expectColor(Interpolation::lerpColor(red, math::Color::white(), 1.0F), math::Color::white());

    // Blue and yellow meet in a color with a hue, never in gray.
    const math::Color middle = Interpolation::lerpColor({0.0F, 0.0F, 1.0F, 1.0F}, {1.0F, 1.0F, 0.0F, 1.0F}, 0.5F);
    EXPECT_GT(middle.g - middle.r, 0.05F);
}

// Gradients with different stops meet over the stops of both, and a color meets a gradient as a gradient of that color.
TEST_F(InterpolationTest, MovesGradientsStopByStop) {
    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    const math::Color green{0.0F, 1.0F, 0.0F, 1.0F};
    const math::Color blue{0.0F, 0.0F, 1.0F, 1.0F};
    Part from;
    from.box.background.gradient = graphics::Gradient({{.offset = 0.0F, .color = red}, {.offset = 1.0F, .color = blue}});
    Part to;
    to.box.background.gradient = graphics::Gradient({{.offset = 0.0F, .color = red}, {.offset = 0.5F, .color = green}, {.offset = 1.0F, .color = blue}});

    const Part start = lerp(from, to, 0.0F, Property::Background);
    ASSERT_TRUE(start.box.background.gradient.has_value());
    ASSERT_EQ(start.box.background.gradient->getStops().size(), 3U);
    expectColor(start.box.background.gradient->getStops()[1].color, from.box.background.gradient->getColor(0.5F));

    const Part end = lerp(from, to, 1.0F, Property::Background);
    ASSERT_TRUE(end.box.background.gradient.has_value());
    expectColor(end.box.background.gradient->getStops()[1].color, green);

    Part plain;
    plain.box.background.color = green;
    const Part grown = lerp(plain, to, 0.0F, Property::Background);
    ASSERT_TRUE(grown.box.background.gradient.has_value());
    expectColor(grown.box.background.gradient->getStops()[0].color, green);
}

// Two polygons morph into each other with the radius of the box, a box that takes a polygon in place of its corners switches halfway, and a polygon that stays draws as it is.
TEST_F(InterpolationTest, MorphsThePolygonsOfTwoLooks) {
    Part star;
    star.box.polygon = std::make_shared<graphics2d::PolygonShape2D>(math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Star, .points = 6}));
    Part circle;
    circle.box.polygon = std::make_shared<graphics2d::PolygonShape2D>(math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Circle}));

    const Part middle = lerp(star, circle, 0.4F, Property::Radius);
    ASSERT_NE(middle.box.polygon, nullptr);
    EXPECT_TRUE(middle.box.polygon->isMorph());
    EXPECT_NEAR(middle.box.polygon->getProgress(), 0.4F, 1.0e-6F);

    const Part plain;
    EXPECT_EQ(lerp(plain, star, 0.4F, Property::Radius).box.polygon, nullptr);
    EXPECT_EQ(lerp(plain, star, 0.6F, Property::Radius).box.polygon, star.box.polygon);
    EXPECT_EQ(lerp(star, star, 0.5F, Property::Radius).box.polygon, star.box.polygon);
}

// A shadow that only the target has grows out of a transparent copy of itself.
TEST_F(InterpolationTest, PadsShadowListsToOneLength) {
    const graphics2d::Box2D::Shadow low{.offset = {0.0F, 2.0F}, .blur = 4.0F, .color = {0.0F, 0.0F, 0.0F, 0.4F}};
    const graphics2d::Box2D::Shadow high{.offset = {0.0F, 12.0F}, .blur = 24.0F, .color = {0.0F, 0.0F, 0.0F, 0.2F}};
    Part from;
    from.box.shadows = {low};
    Part to;
    to.box.shadows = {low, high};

    const Part middle = lerp(from, to, 0.5F, Property::Shadows);
    ASSERT_EQ(middle.box.shadows.size(), 2U);
    EXPECT_NEAR(middle.box.shadows[1].offset.y, 12.0F, kTolerance);
    EXPECT_NEAR(middle.box.shadows[1].blur, 24.0F, kTolerance);
    EXPECT_NEAR(middle.box.shadows[1].color.a, 0.1F, kTolerance);
}

// Paddings move side by side, a missing padding counting as none, and radii corner by corner.
TEST_F(InterpolationTest, MovesLengthsBySideAndByCorner) {
    Part from;
    Part to;
    to.padding = math::Insets{.left = 10.0F, .top = 20.0F, .right = 30.0F, .bottom = 40.0F};
    const Part padded = lerp(from, to, 0.5F, Property::Padding);
    ASSERT_TRUE(padded.padding.has_value());
    EXPECT_NEAR(padded.padding->left, 5.0F, kTolerance);
    EXPECT_NEAR(padded.padding->top, 10.0F, kTolerance);
    EXPECT_NEAR(padded.padding->right, 15.0F, kTolerance);
    EXPECT_NEAR(padded.padding->bottom, 20.0F, kTolerance);

    to.radius.topStart = Corners::Corner::of(8.0F);
    to.radius.bottomEnd = Corners::Corner{.x = 4.0F, .y = 12.0F};
    const Part rounded = lerp(from, to, 0.5F, Property::Radius);
    EXPECT_NEAR(rounded.radius.topStart.x, 4.0F, kTolerance);
    EXPECT_NEAR(rounded.radius.topEnd.x, 0.0F, kTolerance);
    EXPECT_NEAR(rounded.radius.bottomEnd.x, 2.0F, kTolerance);
    EXPECT_NEAR(rounded.radius.bottomEnd.y, 6.0F, kTolerance);
}

// A round corner that becomes a cut one passes through a superellipse halfway between their exponents.
TEST_F(InterpolationTest, MovesCornerShapesThroughTheirExponents) {
    Part from;
    Part to;
    to.box.corners[0].shape = graphics2d::Box2D::CornerShape::Cut;
    const Part middle = lerp(from, to, 0.5F, Property::Radius);
    EXPECT_EQ(middle.box.corners[0].shape, graphics2d::Box2D::CornerShape::Superellipse);
    EXPECT_NEAR(middle.box.corners[0].exponent, 1.5F, kTolerance);
    EXPECT_EQ(middle.box.corners[1].shape, graphics2d::Box2D::CornerShape::Round);
}

TEST_F(InterpolationTest, MovesTheTransformByItsMoveAndItsScale) {
    Part from;
    Part to;
    to.translate = {10.0F, 20.0F};
    to.scale = {2.0F, 3.0F};
    const Part middle = lerp(from, to, 0.5F, Property::Transform);
    EXPECT_NEAR(middle.translate.x, 5.0F, kTolerance);
    EXPECT_NEAR(middle.translate.y, 10.0F, kTolerance);
    EXPECT_NEAR(middle.scale.x, 1.5F, kTolerance);
    EXPECT_NEAR(middle.scale.y, 2.0F, kTolerance);
}

// What has no number between two looks, such as the style of a border or a margin that one look leaves out, switches halfway.
TEST_F(InterpolationTest, SwitchesDiscreteValuesHalfway) {
    Part from;
    from.box.setBorder(2.0F, math::Color::black());
    Part to = from;
    to.box.border.style = graphics2d::Box2D::BorderStyle::Dashed;
    to.margin = math::Insets::uniform(8.0F);

    EXPECT_EQ(lerp(from, to, 0.4F, Property::Border).box.border.style, graphics2d::Box2D::BorderStyle::Solid);
    EXPECT_EQ(lerp(from, to, 0.6F, Property::Border).box.border.style, graphics2d::Box2D::BorderStyle::Dashed);
    EXPECT_FALSE(lerp(from, to, 0.4F, Property::Margin).margin.has_value());
    EXPECT_TRUE(lerp(from, to, 0.6F, Property::Margin).margin.has_value());
}

} // namespace haylen::ui
