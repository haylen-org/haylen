#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

#include "2d/lighting/ShadowMap2D.hpp"
#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/2d/lighting/LightFlicker2D.hpp"
#include "haylen/2d/lighting/Occluder2D.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::lighting2d {

class ShadowMap2DTest : public ::testing::Test {
  protected:
    // Casts the shadow map row of a light over some occluders, the way the renderer does for a canvas that shows the bounds, and reads it the way the light shader does.
    struct CastRow {
        std::vector<float> row = std::vector<float>(ShadowMap2D::kRowTexels);
        ShadowMap2D::Axis axis{};

        CastRow(const Light2D& light, const std::vector<Occluder2D>& occluders, haylen::math::Rect2D bounds = {0.0F, 0.0F, 1000.0F, 1000.0F}) {
            std::vector<ShadowMap2D::Segment> segments;
            for (const Occluder2D& occluder : occluders) {
                ShadowMap2D::appendSegments(occluder, segments);
            }

            axis = ShadowMap2D::cast(light, segments, bounds, row);
        }

        // The shader finds the texel of the direction or of the place across the light, and a point deeper than the occluder depth there plus the bias is shadowed.
        [[nodiscard]] bool shadows(const Light2D& light, haylen::math::Vec2 point) const {
            const auto width = static_cast<float>(ShadowMap2D::kResolution);
            float coordinate = 0.0F;
            float depth = 0.0F;
            if (light.type == Light2D::Type::Directional) {
                const haylen::math::Vec2 direction = haylen::math::Vec2::fromAngle(light.rotation);
                coordinate = (haylen::math::Vec2::dot(point, direction.getPerpendicular()) - axis.acrossStart) / axis.acrossSpan * width;
                depth = (haylen::math::Vec2::dot(point, direction) - axis.alongStart) / axis.alongSpan;
            } else {
                const haylen::math::Vec2 offset = point - light.position;
                coordinate = (std::atan2(offset.y, offset.x) / haylen::math::Math::kTau + 0.5F) * width;
                depth = offset.getLength() / ShadowMap2D::getRange(light);
            }

            const auto size = ShadowMap2D::kResolution;
            const int texel = static_cast<int>(std::floor(coordinate));
            const int wrapped = light.type == Light2D::Type::Directional ? std::clamp(texel, 0, size - 1) : ((texel % size) + size) % size;
            return depth > row[static_cast<std::size_t>(wrapped)] + ShadowMap2D::getBias(light, axis);
        }
    };

    // A 40 by 40 box around a center, wound clockwise on screen.
    [[nodiscard]] static Occluder2D box(haylen::math::Vec2 center, Occluder2D::Cull cull = Occluder2D::Cull::Disabled) {
        return {.points = {{-20.0F, -20.0F}, {20.0F, -20.0F}, {20.0F, 20.0F}, {-20.0F, 20.0F}}, .cull = cull, .position = center};
    }
};

TEST(LightFlicker2DTest, WaversBelowOneDeterministically) {
    float lowest = 2.0F;
    float highest = 0.0F;
    for (int step = 0; step < 200; ++step) {
        const float value = LightFlicker2D::intensity(static_cast<float>(step) * 0.05F, 8.0F, 0.2F, 3);
        lowest = std::min(lowest, value);
        highest = std::max(highest, value);
    }

    EXPECT_GE(lowest, 0.8F);
    EXPECT_LE(highest, 1.0F);
    EXPECT_GT(highest - lowest, 0.05F);
    EXPECT_EQ(LightFlicker2D::intensity(1.5F, 8.0F, 0.2F, 3), LightFlicker2D::intensity(1.5F, 8.0F, 0.2F, 3));
    EXPECT_EQ(LightFlicker2D::intensity(1.5F, 8.0F, 0.0F, 3), 1.0F);

    // Many lights with their own seeds, more than a thread keeps noise for, flicker the same way whether their noise was kept or built again.
    std::vector<float> forward(20);
    std::vector<float> backward(20);

    for (std::size_t seed = 0; seed < forward.size(); ++seed) {
        forward[seed] = LightFlicker2D::intensity(0.7F, 8.0F, 0.5F, seed);
    }

    for (std::size_t seed = backward.size(); seed > 0; --seed) {
        backward[seed - 1] = LightFlicker2D::intensity(0.7F, 8.0F, 0.5F, seed - 1);
    }

    EXPECT_EQ(forward, backward);
    EXPECT_NE(forward[1], forward[2]);
}

TEST(Light2DTest, RejectsValuesOutOfRange) {
    EXPECT_NO_THROW(Light2D{}.validate());
    EXPECT_NO_THROW((Light2D{.type = Light2D::Type::Directional, .radius = 0.0F}).validate());
    EXPECT_THROW((Light2D{.radius = 0.0F}).validate(), std::invalid_argument);
    EXPECT_THROW((Light2D{.intensity = -1.0F}).validate(), std::invalid_argument);
    EXPECT_THROW((Light2D{.scale = {0.0F, 1.0F}}).validate(), std::invalid_argument);
    EXPECT_THROW((Light2D{.type = Light2D::Type::Spot, .innerConeAngle = 0.5F, .outerConeAngle = 0.25F}).validate(), std::invalid_argument);
    EXPECT_THROW((Light2D{.type = Light2D::Type::Spot, .outerConeAngle = 3.5F}).validate(), std::invalid_argument);
    EXPECT_THROW((Light2D{.height = -1.0F}).validate(), std::invalid_argument);
    EXPECT_THROW((Light2D{.layerMin = 2, .layerMax = 1}).validate(), std::invalid_argument);
    EXPECT_THROW((Light2D{.shadowSmoothness = -1.0F}).validate(), std::invalid_argument);

    constexpr float kInfinite = std::numeric_limits<float>::infinity();
    EXPECT_THROW((Light2D{.position = {0.0F, std::numeric_limits<float>::quiet_NaN()}}).validate(), std::invalid_argument);
    EXPECT_THROW((Light2D{.rotation = kInfinite}).validate(), std::invalid_argument);
    EXPECT_THROW((Light2D{.scale = {1.0F, kInfinite}}).validate(), std::invalid_argument);
    EXPECT_THROW((Light2D{.height = kInfinite}).validate(), std::invalid_argument);
    EXPECT_THROW((Light2D{.shadowSmoothness = kInfinite}).validate(), std::invalid_argument);
}

TEST(Light2DTest, FallsOffAroundPointsInsideSpotConesAndEverywhereFromDirections) {
    const Light2D point{.position = {100.0F, 100.0F}, .radius = 50.0F};
    EXPECT_FLOAT_EQ(point.getStrengthAt({100.0F, 100.0F}), 1.0F);
    EXPECT_FLOAT_EQ(point.getStrengthAt({125.0F, 100.0F}), Light2D::falloff(0.5F));
    EXPECT_FLOAT_EQ(point.getStrengthAt({160.0F, 100.0F}), 0.0F);
    EXPECT_GT(Light2D::falloff(0.25F), Light2D::falloff(0.75F));

    // A stretched light reaches farther along its stretched axis, turned with its rotation.
    const Light2D stretched{.position = {0.0F, 0.0F}, .radius = 50.0F, .rotation = haylen::math::Math::kHalfPi, .scale = {2.0F, 1.0F}};
    EXPECT_GT(stretched.getStrengthAt({0.0F, 75.0F}), 0.0F);
    EXPECT_FLOAT_EQ(stretched.getStrengthAt({75.0F, 0.0F}), 0.0F);

    // The spot points right and shines up to 30 degrees from its direction, fully up to 15 degrees.
    const Light2D spot{.type = Light2D::Type::Spot, .radius = 100.0F, .innerConeAngle = haylen::math::Math::radians(15.0F), .outerConeAngle = haylen::math::Math::radians(30.0F)};
    EXPECT_FLOAT_EQ(spot.getStrengthAt(haylen::math::Vec2::fromAngle(haylen::math::Math::radians(10.0F), 50.0F)), Light2D::falloff(0.5F));
    EXPECT_FLOAT_EQ(spot.getStrengthAt(haylen::math::Vec2::fromAngle(haylen::math::Math::radians(40.0F), 50.0F)), 0.0F);
    const float edge = spot.getStrengthAt(haylen::math::Vec2::fromAngle(haylen::math::Math::radians(22.0F), 50.0F));
    EXPECT_GT(edge, 0.0F);
    EXPECT_LT(edge, Light2D::falloff(0.5F));
    EXPECT_FLOAT_EQ(spot.getStrengthAt({-50.0F, 0.0F}), 0.0F);

    const Light2D directional{.type = Light2D::Type::Directional, .rotation = 1.0F};
    EXPECT_FLOAT_EQ(directional.getStrengthAt({-5000.0F, 9000.0F}), 1.0F);
}

TEST(Light2DTest, CombinesBlendModesInDrawOrderBeyondOne) {
    const haylen::math::Color ambient{0.2F, 0.2F, 0.2F, 1.0F};
    const Light2D bright{.radius = 100.0F, .intensity = 3.0F};
    const Light2D dimmer{.radius = 100.0F, .color = haylen::math::Color::white(), .intensity = 0.5F, .blend = Light2D::Blend::Subtract};
    const Light2D red{.radius = 100.0F, .color = {1.0F, 0.0F, 0.0F, 1.0F}, .blend = Light2D::Blend::Mix};

    // Lights add over the ambient color without saturating, subtract below it and mix toward their own color by their strength.
    EXPECT_FLOAT_EQ(bright.apply(ambient, {}).r, 3.2F);
    EXPECT_FLOAT_EQ(dimmer.apply(ambient, {}).g, -0.3F);
    EXPECT_EQ(red.apply(ambient, {}), (haylen::math::Color{1.0F, 0.0F, 0.0F, 1.0F}));
    EXPECT_EQ(red.apply(ambient, {200.0F, 0.0F}), ambient);
    EXPECT_EQ((Light2D{.visible = false}).apply(ambient, {}), ambient);

    const std::vector<Light2D> lights{bright, red, dimmer};
    const haylen::math::Color lit = Light2D::illuminate(ambient, lights, {});
    EXPECT_FLOAT_EQ(lit.r, 0.5F);
    EXPECT_FLOAT_EQ(lit.g, -0.5F);
    EXPECT_EQ(Light2D::illuminate(ambient, {}, {}), ambient);
}

// A shadowed point gets the shadow color by its alpha, and a mixed light mixes that much less.
TEST(Light2DTest, LeavesTheShadowColorBehindOccluders) {
    const std::vector<Occluder2D> walls{{.points = {{50.0F, -20.0F}, {50.0F, 20.0F}}, .closed = false}};
    const std::vector<Occluder2D> broken{{.points = {{0.0F, 0.0F}}}};
    const math::Vec2 behind{80.0F, 0.0F};
    Light2D light{.type = Light2D::Type::Directional, .castsShadows = true, .shadowColor = {0.2F, 0.2F, 0.2F, 0.5F}};
    EXPECT_FLOAT_EQ(Light2D::illuminate(math::Color::black(), std::vector{light}, {20.0F, 0.0F}, {.occluders = walls}).r, 1.0F);
    EXPECT_FLOAT_EQ(Light2D::illuminate(math::Color::black(), std::vector{light}, behind, {.occluders = walls}).r, 0.6F);

    light.blend = Light2D::Blend::Mix;
    EXPECT_FLOAT_EQ(Light2D::illuminate(math::Color::black(), std::vector{light}, behind, {.occluders = walls}).r, 0.5F);
    light.castsShadows = false;
    EXPECT_FLOAT_EQ(Light2D::illuminate(math::Color::black(), std::vector{light}, behind, {.occluders = walls}).r, 1.0F);
    EXPECT_THROW(static_cast<void>(Light2D::illuminate(math::Color::black(), std::vector{light}, behind, {.occluders = broken})), std::invalid_argument);
}

TEST(Light2DTest, KeepsTheBrighterChannelWithTheMaximumBlend) {
    EXPECT_EQ(core::EnumNames<Light2D::Blend>::fromName("max"), Light2D::Blend::Max);
    const Light2D warm{.radius = 100.0F, .color = {1.0F, 0.5F, 0.0F, 1.0F}, .intensity = 0.8F, .blend = Light2D::Blend::Max};
    const Light2D torch{.position = {40.0F, 0.0F}, .radius = 100.0F, .color = {0.6F, 0.6F, 0.6F, 1.0F}, .blend = Light2D::Blend::Max};
    const haylen::math::Color dark{0.1F, 0.1F, 0.3F, 1.0F};
    const haylen::math::Color lit = Light2D::illuminate(dark, std::vector<Light2D>{warm, torch}, {});
    EXPECT_FLOAT_EQ(lit.r, 0.8F);
    EXPECT_FLOAT_EQ(lit.g, std::max(0.4F, 0.6F * torch.getStrengthAt({})));
    EXPECT_FLOAT_EQ(lit.b, 0.3F);
    const haylen::math::Color again = Light2D::illuminate(lit, std::vector<Light2D>{warm}, {});
    EXPECT_EQ(again, lit);
}

TEST(Light2DTest, ReachesDrawsByLightMaskAndLayerRange) {
    const Light2D light{.radius = 100.0F, .itemMask = 0b0110, .layerMin = -1, .layerMax = 2};
    EXPECT_TRUE(light.affects(0b0010, 0));
    EXPECT_TRUE(light.affects(0b0100, 2));
    EXPECT_FALSE(light.affects(0b0001, 0));
    EXPECT_FALSE(light.affects(0b0010, 3));
    EXPECT_FALSE(light.affects(0b0010, -2));

    // Layers beyond the range lit canvases tell apart count as the nearest end, so a range from 200 reaches layer 900.
    const Light2D high{.layerMin = 200};
    EXPECT_TRUE(high.affects(1, 900));
    EXPECT_TRUE(high.affects(1, Light2D::kHighestLayer));
    EXPECT_FALSE(high.affects(1, 126));

    const haylen::math::Color ambient = haylen::math::Color::black();
    const std::vector<Light2D> lights{light};
    EXPECT_FLOAT_EQ(Light2D::illuminate(ambient, lights, {}, {.lightMask = 0b0010}).r, 1.0F);
    EXPECT_FLOAT_EQ(Light2D::illuminate(ambient, lights, {}, {.lightMask = 0b0001}).r, 0.0F);
}

TEST_F(ShadowMap2DTest, ShadowsWhatLiesBehindOccludersOfPointLights) {
    const Light2D light{.position = {100.0F, 100.0F}, .radius = 400.0F, .castsShadows = true};
    const std::vector<Occluder2D> occluders{box({300.0F, 100.0F})};
    const CastRow cast(light, occluders);

    // A pixel behind the box is shadowed, and pixels in front of it or beside its shadow are lit, in the map and in the exact query.
    for (const haylen::math::Vec2 point : {haylen::math::Vec2{400.0F, 100.0F}, haylen::math::Vec2{450.0F, 120.0F}}) {
        EXPECT_TRUE(cast.shadows(light, point));
        EXPECT_TRUE(light.isShadowedAt(point, occluders));
    }

    for (const haylen::math::Vec2 point : {haylen::math::Vec2{200.0F, 100.0F}, haylen::math::Vec2{400.0F, 300.0F}, haylen::math::Vec2{100.0F, 300.0F}}) {
        EXPECT_FALSE(cast.shadows(light, point));
        EXPECT_FALSE(light.isShadowedAt(point, occluders));
    }

    // Occluders far beyond the reach of the light cast nothing, and lights without shadows never shadow.
    const CastRow far(light, {box({900.0F, 900.0F})});
    EXPECT_TRUE(std::all_of(far.row.begin(), far.row.end(), [](float depth) { return depth == ShadowMap2D::kClear; }));
    EXPECT_FALSE((Light2D{.position = {100.0F, 100.0F}, .radius = 400.0F}).isShadowedAt({400.0F, 100.0F}, occluders));

    // An occluder with too few points is rejected before it could cast anything.
    const std::vector<Occluder2D> empty{{.closed = false}};
    EXPECT_THROW(static_cast<void>(light.isShadowedAt({400.0F, 100.0F}, empty)), std::invalid_argument);
}

// After the map, every smaller copy keeps in each texel the nearest occluder of the two texels it covers, so the soft filter reads wide windows from few texels and never misses an occluder, even one a texel thin.
TEST_F(ShadowMap2DTest, KeepsTheNearestOccluderInEverySmallerCopy) {
    const Light2D light{.position = {500.0F, 500.0F}, .radius = 400.0F, .castsShadows = true};
    const CastRow cast(light, {box({700.0F, 500.0F}), {.points = {{-1.0F, 0.0F}, {1.0F, 0.0F}}, .closed = false, .position = {500.0F, 200.0F}}});
    const std::vector<float>& row = cast.row;
    std::size_t from = 0;
    std::size_t width = ShadowMap2D::kResolution;
    for (int level = 1; level < ShadowMap2D::kLevels; ++level) {
        for (std::size_t texel = 0; texel < width / 2; ++texel) {
            ASSERT_EQ(row[from + width + texel], std::min(row[from + texel * 2], row[from + texel * 2 + 1])) << level;
        }

        from += width;
        width /= 2;
    }

    EXPECT_LE(from + width, 2U * ShadowMap2D::kResolution);

    // The last copy holds one texel, the nearest occluder of every direction.
    EXPECT_EQ(width, 1U);

    // The farthest occluders of the map follow, 16 texels of the map in each texel of the first copy.
    std::size_t farthest = 2 * ShadowMap2D::kResolution;
    for (std::size_t texels = ShadowMap2D::kFarTexels; texels > 0; texels /= 2) {
        const std::size_t share = ShadowMap2D::kResolution / texels;
        for (std::size_t texel = 0; texel < texels; ++texel) {
            ASSERT_EQ(row[farthest + texel], std::ranges::max(std::span(row).subspan(texel * share, share))) << texels;
        }

        farthest += texels;
    }

    // The occluder a texel thin above the light still shows in the copy of 16 texels, whose texel above the light is as near as the occluder.
    constexpr std::size_t kSmall = 16;
    const std::size_t above = 2 * (ShadowMap2D::kResolution - kSmall) + kSmall / 4;
    EXPECT_NEAR(row[above], 300.0F / 400.0F, 0.01F);
}

// A light on a corner or on an edge of an occluder sees the edges through it from the side, so they shadow no direction, while the other edges still cast.
TEST_F(ShadowMap2DTest, LightsAroundTheEdgesThatPassThroughTheLight) {
    const Light2D light{.position = {100.0F, 100.0F}, .radius = 400.0F, .castsShadows = true};
    const std::vector<Occluder2D> corner{box({80.0F, 120.0F})};
    const CastRow cornerCast(light, corner);
    for (const haylen::math::Vec2 point : {haylen::math::Vec2{130.0F, 130.0F}, haylen::math::Vec2{130.0F, 70.0F}, haylen::math::Vec2{70.0F, 70.0F}}) {
        EXPECT_FALSE(cornerCast.shadows(light, point));
        EXPECT_FALSE(light.isShadowedAt(point, corner));
    }

    EXPECT_TRUE(light.isShadowedAt({60.0F, 160.0F}, corner));

    const std::vector<Occluder2D> edge{box({100.0F, 120.0F})};
    const CastRow edgeCast(light, edge);
    for (const haylen::math::Vec2 point : {haylen::math::Vec2{100.0F, 50.0F}, haylen::math::Vec2{160.0F, 80.0F}}) {
        EXPECT_FALSE(edgeCast.shadows(light, point));
        EXPECT_FALSE(light.isShadowedAt(point, edge));
    }

    EXPECT_TRUE(edgeCast.shadows(light, {100.0F, 200.0F}));
    EXPECT_TRUE(light.isShadowedAt({100.0F, 200.0F}, edge));
}

TEST_F(ShadowMap2DTest, SkipsEdgesByCullModeAndMask) {
    const Light2D light{.position = {100.0F, 100.0F}, .radius = 400.0F, .castsShadows = true};
    const haylen::math::Vec2 inside{300.0F, 100.0F};
    const haylen::math::Vec2 behind{400.0F, 100.0F};

    // Without culling the box shadows itself, counterclockwise culling skips the edge facing the light so only what lies behind is dark, and clockwise culling keeps only that edge.
    EXPECT_TRUE(CastRow(light, {box(inside)}).shadows(light, inside));
    const std::vector<Occluder2D> backOnly{box(inside, Occluder2D::Cull::CounterClockwise)};
    EXPECT_FALSE(CastRow(light, backOnly).shadows(light, inside));
    EXPECT_TRUE(CastRow(light, backOnly).shadows(light, behind));
    EXPECT_FALSE(light.isShadowedAt(inside, backOnly));
    const std::vector<Occluder2D> frontOnly{box(inside, Occluder2D::Cull::Clockwise)};
    EXPECT_TRUE(CastRow(light, frontOnly).shadows(light, inside));
    EXPECT_TRUE(light.isShadowedAt(inside, frontOnly));

    // A box that turns around through a mirrored scale keeps lighting itself.
    std::vector<Occluder2D> mirrored = backOnly;
    mirrored.front().scale = {-1.0F, 1.0F};
    EXPECT_FALSE(CastRow(light, mirrored).shadows(light, inside));
    EXPECT_TRUE(CastRow(light, mirrored).shadows(light, behind));

    // Occluders whose mask shares no bit with the shadow mask of the light cast nothing, and open occluders skip the closing edge.
    Occluder2D masked = box(inside);
    masked.mask = 0b10;
    EXPECT_FALSE(CastRow(light, {masked}).shadows(light, behind));
    EXPECT_FALSE(light.isShadowedAt(behind, {&masked, 1}));
    const Occluder2D open{.points = {{280.0F, 50.0F}, {280.0F, 80.0F}}, .closed = false};
    EXPECT_TRUE(CastRow(light, {open}).shadows(light, {400.0F, 30.0F}));
    EXPECT_FALSE(CastRow(light, {open}).shadows(light, behind));
}

TEST_F(ShadowMap2DTest, CastsParallelShadowsOfDirectionalLights) {
    // The sun travels down and to the right at 45 degrees.
    const Light2D sun{.type = Light2D::Type::Directional, .rotation = haylen::math::Math::kPi * 0.25F, .castsShadows = true};
    const std::vector<Occluder2D> occluders{box({200.0F, 200.0F})};
    const CastRow cast(sun, occluders);

    EXPECT_TRUE(cast.shadows(sun, {400.0F, 400.0F}));
    EXPECT_TRUE(cast.shadows(sun, {900.0F, 900.0F}));
    EXPECT_FALSE(cast.shadows(sun, {100.0F, 100.0F}));
    EXPECT_FALSE(cast.shadows(sun, {400.0F, 200.0F}));
    EXPECT_TRUE(sun.isShadowedAt({410.0F, 400.0F}, occluders));
    EXPECT_FALSE(sun.isShadowedAt({400.0F, 200.0F}, occluders));
    EXPECT_GT(cast.axis.acrossSpan, 1000.0F);
    EXPECT_GT(ShadowMap2D::getBias(sun, cast.axis), 0.0F);
}

TEST(Occluder2DTest, PlacesPointsAndBuildsFromMaps) {
    const Occluder2D turned{.points = {{10.0F, 0.0F}, {10.0F, 5.0F}}, .closed = false, .position = {100.0F, 100.0F}, .rotation = haylen::math::Math::kHalfPi, .scale = {2.0F, 1.0F}};
    const std::vector<haylen::math::Vec2> placed = turned.getWorldPoints();
    EXPECT_NEAR(placed[0].x, 100.0F, 1e-4F);
    EXPECT_NEAR(placed[0].y, 120.0F, 1e-4F);
    EXPECT_NEAR(placed[1].x, 95.0F, 1e-4F);
    EXPECT_NO_THROW(turned.validate());
    EXPECT_THROW((Occluder2D{.points = {{0.0F, 0.0F}, {1.0F, 0.0F}}}).validate(), std::invalid_argument);
    EXPECT_THROW((Occluder2D{.points = {{0.0F, 0.0F}}, .closed = false}).validate(), std::invalid_argument);
    EXPECT_THROW((Occluder2D{.points = {{0.0F, 0.0F}, {std::numeric_limits<float>::infinity(), 0.0F}}, .closed = false}).validate(), std::invalid_argument);

    // A map gives one occluder per object with an outline, with polylines open and points left out.
    haylen::tiled::Map2D map;
    map.width = 4;
    map.height = 4;
    map.tileSize = {16.0F, 16.0F};
    haylen::tiled::Layer2D walls{.name = "walls", .kind = haylen::tiled::Layer2D::Kind::Object, .offset = {4.0F, 2.0F}};
    walls.objects = {{.id = 1, .position = {10.0F, 10.0F}, .size = {20.0F, 10.0F}}, {.id = 2, .position = {40.0F, 0.0F}, .shape = haylen::tiled::Object2D::Shape::Polyline, .points = {{0.0F, 0.0F}, {0.0F, 30.0F}}}, {.id = 3, .position = {5.0F, 5.0F}, .shape = haylen::tiled::Object2D::Shape::Point}};
    map.layers = {walls};
    const std::vector<Occluder2D> objects = Occluder2D::fromMap(map, "walls");
    ASSERT_EQ(objects.size(), 2U);
    EXPECT_TRUE(objects[0].closed);
    EXPECT_EQ(objects[0].points.front(), (haylen::math::Vec2{14.0F, 12.0F}));
    EXPECT_FALSE(objects[1].closed);
    EXPECT_EQ(objects[1].points.back(), (haylen::math::Vec2{44.0F, 32.0F}));
    EXPECT_THROW(static_cast<void>(Occluder2D::fromMap(map, "missing")), std::invalid_argument);
}

} // namespace haylen::lighting2d
